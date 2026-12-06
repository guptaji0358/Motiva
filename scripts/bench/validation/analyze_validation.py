"""Tables (tables.md, summary.json) and graphs for the four-area validation run.  usage: analyze_validation.py [dir]"""
import json
import os
import re
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
from scipy import stats

R = sys.argv[1] if len(sys.argv) > 1 else open(os.path.join(os.path.dirname(__file__), "..", "..", "..", "out", ".validation_dir")).read().strip()
G = os.path.join(R, "graphs"); os.makedirs(G, exist_ok=True)
md, summ = [], {}
def table(title, df, idx=True):
    md.append(f"\n### {title}\n\n" + df.to_markdown(index=idx) + "\n")

# ---------------- T1
s = pd.read_csv(f"{R}/t1_steady.csv"); r = pd.read_csv(f"{R}/t1_restore.csv")
table("T1 steady state: app Present vs compositor counters vs captured pixels", s[[
    "config", "scenario", "app_presents_per_s", "app_decoded_per_s", "distinct_pixel_changes_per_s", "dwm_frames_per_s",
    "black_captures", "white_captures", "capture_rate_hz", "playback_mode"]].round(2), idx=False)
cols = ["app_first_present_ms", "first_noncover_pixels_ms", "first_advancing_frame_ms"]
g = r.groupby(["config", "kind"])[cols].agg(["median", "min", "max"]).round(1)
g.columns = [f"{a}.{b}" for a, b in g.columns]; table("T1 uncover -> display (ms after the uncover call; n=10 trials per row)", g)
bad = r[["black_captures_after_uncover", "black_after_first_wallpaper", "white_after_first_wallpaper"]].sum()
summ["t1"] = {"trials": len(r), "black_frames_total": int(bad.iloc[0]), "black_after_first_wallpaper": int(bad.iloc[1]),
              "white_after_first_wallpaper": int(bad.iloc[2]), "stale_first_frame_trials": int(r.first_wallpaper_matches_pre_cover_frame.sum())}
fig, ax = plt.subplots(1, 2, figsize=(11, 4))
lab = [f"{c}\n{k}" for (c, k), _ in r.groupby(["config", "kind"])]
for j, (col, ttl) in enumerate((("app_first_present_ms", "App first Present"), ("first_advancing_frame_ms", "First advancing pixel frame (capture)"))):
    ax[j].boxplot([x[col].dropna() for _, x in r.groupby(["config", "kind"])], tick_labels=lab)
    ax[j].set_title(ttl); ax[j].set_ylabel("ms after uncover"); ax[j].tick_params(axis="x", labelsize=7)
fig.tight_layout(); fig.savefig(f"{G}/t1_restoration.png", dpi=110); plt.close(fig)
fig, ax = plt.subplots(figsize=(8, 4)); x = np.arange(len(s))
ax.bar(x - 0.2, s.app_presents_per_s, 0.4, label="app Present/s"); ax.bar(x + 0.2, s.distinct_pixel_changes_per_s, 0.4, label="distinct captured frames/s")
ax.set_xticks(x); ax.set_xticklabels([f"{c[:3]}\n{n}" for c, n in zip(s.config, s.scenario)], fontsize=7); ax.legend(); fig.tight_layout()
fig.savefig(f"{G}/t1_steady.png", dpi=110); plt.close(fig)

# ---------------- T2
i2 = pd.read_csv(f"{R}/t2_intervals.csv"); s2 = pd.read_csv(f"{R}/t2_samples.csv")
a = s2.groupby(["audio", "config", "scenario"])[["app_cpu_one_core_pct", "app_gpu_3d_pct", "app_gpu_videodecode_pct", "system_gpu_videodecode_pct",
                                                 "system_gpu_videoprocessing_pct", "system_gpu_3d_pct"]].mean()
b = i2.groupby(["audio", "config", "scenario"]).agg(decoded=("delta_decoded", "mean"), presents=("delta_presents", "mean"), seconds=("seconds", "mean"),
                                                   decoder_playing=("decoder_playing_fraction", "mean"), mode=("playback_modes", "first"))
b["decoded_per_s"] = b.decoded / b.seconds; b["presents_per_s"] = b.presents / b.seconds
t2 = a.join(b[["decoded_per_s", "presents_per_s", "decoder_playing", "mode"]]).round(2)
table("T2 H.264 1080p30: means over 3 reps x 15 s (GPU values are % of engine, PDH)", t2.reset_index(), idx=False)
st = json.load(open(f"{R}/t2_status.json")); summ["t2"] = {"codec": sorted({(x["ready"]["codec"], x["ready"]["frameHandleType"]) for x in st}), "sessions_ok": sum(x["ok"] for x in st), "sessions": len(st)}
fig, ax = plt.subplots(figsize=(10, 4)); m = t2.reset_index(); m = m[m.config == "optimized"]
lbl = [f"{au}\n{sc}" for au, sc in zip(m.audio, m.scenario)]; x = np.arange(len(m))
ax.bar(x - 0.2, m.system_gpu_videodecode_pct, 0.4, label="VideoDecode engine %"); ax.bar(x + 0.2, m.system_gpu_3d_pct, 0.4, label="3D engine %")
ax.set_xticks(x); ax.set_xticklabels(lbl, fontsize=8); ax.set_title("H.264, optimized config"); ax.legend(); fig.tight_layout()
fig.savefig(f"{G}/t2_gpu_engines.png", dpi=110); plt.close(fig)

# ---------------- T3
p = pd.read_csv(f"{R}/t3_power_samples.csv"); p["w"] = p.pkg_mw / 1000; top = pd.read_csv(f"{R}/t3_top_processes.csv")
TEST = ("system idle process", "motivabenchhost", "system", "dwm", "python", "audiodg")
def bg(row):
    tot = 0.0
    for part in str(row).split(";"):
        n, v = part.rsplit(":", 1)
        if n.lower().replace(".exe", "") not in TEST: tot += float(v)
    return tot
top["bg_cpu"] = top.top.map(bg)
top["state_ok"] = np.where((top.scenario == "fully_covered") & (top.config == "optimized"), (top.host_covered == 1) & (top.host_mode == 2) & (top.host_decoder_playing == False),  # noqa: E712
                           np.where(top.scenario == "visible", (top.host_covered == 0) & (top.host_decoder_playing == True), True))  # noqa: E712
top["clean"] = (top.bg_cpu <= 10) & top.state_ok
per = p.groupby(["config", "scenario", "rep"]).w.mean().reset_index().merge(top[["config", "scenario", "rep", "bg_cpu", "state_ok", "clean"]], on=["config", "scenario", "rep"], how="left")
table("T3 per-interval package power (W) and validation (30 s each; clean = background CPU <=10 % of a core in top-5 and host state as claimed)", per.round(2), idx=False)
c = per[per.config.isin(["optimized", "baseline"]) & per.clean.fillna(False).astype(bool)]
agg = c.groupby(["config", "scenario"]).w.agg(["count", "mean", "std", "min", "max"]).round(2)
table("T3 clean intervals: package power W (interval means)", agg)
def diff(sc, a_, b_):
    x = c[(c.scenario == sc) & (c.config == a_)].w.values; y = c[(c.scenario == sc) & (c.config == b_)].w.values
    d = x.mean() - y.mean(); se = np.sqrt(x.var(ddof=1) / len(x) + y.var(ddof=1) / len(y)); t = stats.ttest_ind(x, y, equal_var=False)
    df = len(x) + len(y) - 2; ci = stats.t.interval(0.95, df, d, se)
    return {"n": [len(x), len(y)], "diff_W": round(d, 2), "ci95_W": [round(ci[0], 2), round(ci[1], 2)], "welch_p": float(f"{t.pvalue:.3g}")}
summ["t3"] = {"covered_optimized_minus_baseline": diff("fully_covered", "optimized", "baseline"),
              "visible_optimized_minus_baseline": diff("visible", "optimized", "baseline"),
              "excluded_intervals": int((~per.clean.fillna(False).astype(bool) & per.config.isin(["optimized", "baseline"])).sum()),
              "total_intervals": int(per.config.isin(["optimized", "baseline"]).sum()),
              "idle_no_host_W": p[p.scenario.str.startswith("idle")].groupby("scenario").w.mean().round(2).to_dict()}
fig, ax = plt.subplots(figsize=(8, 4.5))
for k, (cfg, sc) in enumerate([(a_, b_) for b_ in ("visible", "fully_covered") for a_ in ("baseline", "optimized")]):
    allv = per[(per.config == cfg) & (per.scenario == sc)]; ok = allv[allv.clean.astype(bool)]; bad_ = allv[~allv.clean.astype(bool)]
    ax.scatter([k] * len(ok), ok.w, c="tab:blue", label="clean" if k == 0 else None)
    ax.scatter([k] * len(bad_), bad_.w, c="tab:red", marker="x", label="rejected (background load/state)" if k == 0 else None)
ax.set_xticks(range(4)); ax.set_xticklabels(["baseline\nvisible", "optimized\nvisible", "baseline\ncovered", "optimized\ncovered"])
ax.set_ylabel("RAPL package power (W), 30 s mean"); ax.legend(); fig.tight_layout(); fig.savefig(f"{G}/t3_package_power.png", dpi=110); plt.close(fig)

# ---------------- Run A anomaly: did the host ever log a covered event?
anom = {}
for f in sorted(os.listdir(f"{R}/t3_runA_fixed_order")):
    if f.startswith("t3_host_optimized"):
        txt = open(f"{R}/t3_runA_fixed_order/{f}", errors="replace").read()
        anom[f] = len(re.findall(r"covered surfaces 1 of 1", txt))
summ["t3_runA_covered_events_per_optimized_host_log"] = anom
open(f"{R}/tables.md", "w").write("\n".join(md)); json.dump(summ, open(f"{R}/summary.json", "w"), indent=2, default=str)
print(json.dumps(summ, indent=2, default=str))
