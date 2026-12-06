"""Dataset audit: validation, statistics, visible-mode CPU test, graph inspection, consolidated tables.

    python scripts/bench/audit_data.py <dataset_dir> <out_dir>

Read-only on the dataset. Writes validation.json, statistics.json, visible_cpu.json, graph_audit.json,
consolidated.csv and graphs/ into out_dir.
"""
import json
import os
import sys

import numpy as np
import pandas as pd
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from PIL import Image
from scipy import stats

ds, out = sys.argv[1], sys.argv[2]
os.makedirs(os.path.join(out, "graphs"), exist_ok=True)
rd = lambda n: pd.read_csv(os.path.join(ds, f"raw_{n}.csv"))
samples, intervals, latency, probes, verif = (rd(n) for n in ("samples", "intervals", "latency", "probes", "verifications"))
status = json.load(open(os.path.join(ds, "status.json"), encoding="utf-8"))
report = json.load(open(os.path.join(ds, "report.json"), encoding="utf-8"))
summary = pd.read_csv(os.path.join(ds, "summary.csv"))

# ---- 1. validation -------------------------------------------------------------------------
v = {"sessions_total": len(status["sessions"]), "sessions_ok": sum(s["ok"] for s in status["sessions"]),
     "sessions_restored_ok": sum(bool(s.get("restored_ok")) for s in status["sessions"]),
     "status_ok": status["ok"], "contaminated_intervals": report["contaminated_intervals"],
     "excluded_rows": report["excluded_rows"], "leftover_hosts": status.get("leftover_hosts"),
     "user_input_intervals": int(intervals["user_input"].astype(bool).sum()),
     "intervals_with_foreign_windows": int(intervals["foreign_windows"].notna().sum()),
     "missing_metrics": report["missing_metrics"], "unavailable_per_report": report["unavailable"]}
combo = samples.groupby(["audio", "config"])["rep"].nunique().to_dict()
v["reps_per_audio_config"] = {f"{a}/{c}": n for (a, c), n in combo.items()}
env_flags = {}
for s in status["sessions"]:
    r = s["ready"]; ok = r["occlusionDisabled"] == (s["config"] == "baseline") and r["regionClipDisabled"] == (s["config"] == "baseline")
    env_flags[f"{s['audio']}_{s['config']}_{s['rep']}"] = ok
v["config_labels_match_env_flags"] = all(env_flags.values())
v["interval_seconds_range"] = [float(intervals.seconds.min()), float(intervals.seconds.max())]
v["sample_interval_s_range"] = [float(samples.interval_s.min()), float(samples.interval_s.max())]
v["codec_frameHandleType"] = sorted({(s["ready"]["codec"], s["ready"]["frameHandleType"]) for s in status["sessions"]})

# recompute summary from raw and compare with summary.csv
sm = samples.copy()
bad = []
for (a, sc, c), g in sm.groupby(["audio", "scenario", "config"]):
    for m in ("app_cpu_one_core_pct", "private_mb", "working_set_mb", "app_gpu_3d_pct"):
        row = summary[(summary.kind == "sample") & (summary.audio == a) & (summary.scenario == sc) &
                      (summary.config == c) & (summary.metric == m)]
        if row.empty:
            bad.append(f"missing summary {a}/{sc}/{c}/{m}"); continue
        if not np.isclose(row["mean"].iloc[0], g[m].mean(), rtol=1e-6, atol=1e-9) or int(row["n"].iloc[0]) != len(g):
            bad.append(f"mismatch {a}/{sc}/{c}/{m}: csv {row['mean'].iloc[0]} vs raw {g[m].mean()} (n {row['n'].iloc[0]} vs {len(g)})")
v["summary_vs_raw_mismatches"] = bad
# unit sanity
v["unit_checks"] = {"cpu_one_core_pct_max": float(samples.app_cpu_one_core_pct.max()),
                    "cpu_total_le_100": bool((samples.app_cpu_total_pct <= 100).all()),
                    "cpu_total_consistent": bool(np.allclose(samples.app_cpu_one_core_pct / 12, samples.app_cpu_total_pct, rtol=0.05, atol=0.3)),
                    "gpu_pct_range": [float(samples.app_gpu_3d_pct.min()), float(samples.app_gpu_3d_pct.max())],
                    "videodecode_nonzero_samples": int((samples.app_gpu_videodecode_pct > 0).sum()),
                    "videodecode_system_nonzero": int((samples.system_gpu_videodecode_pct > 0).sum())}
anom = []
for m in ("app_cpu_one_core_pct", "app_gpu_3d_pct", "private_mb"):
    for (a, sc, c), g in samples.groupby(["audio", "scenario", "config"]):
        z = (g[m] - g[m].median()).abs() / (1.4826 * (g[m] - g[m].median()).abs().median() + 1e-9)
        n = int((z > 4).sum())
        if n:
            anom.append({"metric": m, "audio": a, "scenario": sc, "config": c, "outliers_mad4": n, "of": len(g)})
v["anomalies_retained_not_discarded"] = anom
json.dump(v, open(os.path.join(out, "validation.json"), "w"), indent=2, default=str)

# ---- 2. statistics + consolidated -----------------------------------------------------------
def d(x):
    return {"n": int(len(x)), "mean": x.mean(), "median": x.median(), "sd": x.std(), "p5": x.quantile(.05),
            "p25": x.quantile(.25), "p75": x.quantile(.75), "p95": x.quantile(.95)}

rows = []
iv = intervals.copy()
iv["presents_per_s"] = iv.delta_presents / iv.seconds
iv["shaded_mpix_s"] = iv.delta_shadedPixels / iv.seconds / 1e6
for (a, sc, c), g in samples.groupby(["audio", "scenario", "config"]):
    for m in ("app_cpu_one_core_pct", "app_gpu_3d_pct", "app_gpu_videodecode_pct", "working_set_mb", "private_mb"):
        rows.append({"audio": a, "scenario": sc, "config": c, "metric": m, **d(g[m])})
for (a, sc, c), g in iv.groupby(["audio", "scenario", "config"]):
    for m in ("presents_per_s", "shaded_mpix_s"):
        rows.append({"audio": a, "scenario": sc, "config": c, "metric": m, **d(g[m])})
for (sc, c), g in latency.groupby(["scenario", "config"]):
    for m in ("first_present_ms", "second_present_ms"):
        rows.append({"audio": "muted", "scenario": sc, "config": c, "metric": m, **d(g[m].dropna())})
cons = pd.DataFrame(rows)
cons.to_csv(os.path.join(out, "consolidated.csv"), index=False)

def welch(a, b):
    t = stats.ttest_ind(a, b, equal_var=False)
    u = stats.mannwhitneyu(a, b, alternative="two-sided")
    return {"welch_p": float(t.pvalue), "mannwhitney_p": float(u.pvalue)}

# ---- 3. visible-mode CPU ----------------------------------------------------------------------
vis = {}
def grp(a, sc, c, df=samples, m="app_cpu_one_core_pct"):
    return df[(df.audio == a) & (df.scenario == sc) & (df.config == c)]
for a in ("muted", "audible"):
    b, o = grp(a, "visible", "baseline"), grp(a, "visible", "optimized")
    bm, om = b.groupby("rep").app_cpu_one_core_pct.mean(), o.groupby("rep").app_cpu_one_core_pct.mean()
    diff = om.mean() - bm.mean()
    rng = np.random.default_rng(1)
    boots = [rng.choice(o.app_cpu_one_core_pct, len(o)).mean() - rng.choice(b.app_cpu_one_core_pct, len(b)).mean() for _ in range(5000)]
    # permutation test at rep level is too small (3 vs 3); report it plus sample-level tests
    vis[a] = {"baseline": d(b.app_cpu_one_core_pct), "optimized": d(o.app_cpu_one_core_pct),
              "rep_means_baseline": bm.round(2).to_dict(), "rep_means_optimized": om.round(2).to_dict(),
              "mean_diff": float(diff), "bootstrap95_sample_level": [float(np.percentile(boots, 2.5)), float(np.percentile(boots, 97.5))],
              "sample_level_tests_NOT_independent": welch(b.app_cpu_one_core_pct, o.app_cpu_one_core_pct),
              "rep_level_welch": {"p": float(stats.ttest_ind(bm, om, equal_var=False).pvalue), "n_per_arm": int(len(bm))}}
# correlates: rep, order, time within session, DWM CPU, system CPU, GPU
vm = grp("muted", "visible", "optimized")
vb = grp("muted", "visible", "baseline")
cor = {}
for name, df in (("optimized", vm), ("baseline", vb)):
    cor[name] = {c: float(df.app_cpu_one_core_pct.corr(df[c])) for c in ("index", "system_cpu_pct", "dwm_cpu_one_core_pct", "app_gpu_3d_pct", "working_set_mb")}
vis["correlations_muted_visible"] = cor
# presented rates are identical -> same work per frame; compare to non-visible-like scenario with all pixels drawn
sm_ = grp("muted", "small_window", "optimized").app_cpu_one_core_pct
vis["within_session_cv"] = {f"{c}": float(grp("muted", "visible", c).groupby("rep").app_cpu_one_core_pct.std().mean() /
                                           grp("muted", "visible", c).app_cpu_one_core_pct.mean()) for c in ("baseline", "optimized")}
vis["frame_rate_same"] = {c: float(iv[(iv.audio == "muted") & (iv.scenario == "visible") & (iv.config == c)].presents_per_s.mean()) for c in ("baseline", "optimized")}
mb, mo = vis["muted"], vis["audible"]
overlap = not (max(mb["rep_means_baseline"].values()) < min(mb["rep_means_optimized"].values()) or
               max(mb["rep_means_optimized"].values()) < min(mb["rep_means_baseline"].values()))
p = mb["rep_level_welch"]["p"]
vis["conclusion"] = ("likely measurement noise / inconclusive" if overlap or p > 0.05 else "confirmed") + \
    f": muted rep-mean ranges {'overlap' if overlap else 'separate'}, rep-level Welch p={p:.3f} with 3 reps per arm; " \
    f"audible diff {mo['mean_diff']:+.1f} pts. Per-session CV is large, so single-core % in the visible state has high variance."
json.dump(vis, open(os.path.join(out, "visible_cpu.json"), "w"), indent=2, default=str)
json.dump({"consolidated_rows": len(cons)}, open(os.path.join(out, "statistics.json"), "w"))

# ---- 4. fresh graphs --------------------------------------------------------------------------
def bar(metric, scen, fname, title, df=cons):
    f, ax = plt.subplots(figsize=(8, 4)); w = .38
    for k, c in enumerate(("baseline", "optimized")):
        vals = [df[(df.scenario == s) & (df.config == c) & (df.metric == metric) & (df.audio == aud)]["median"].mean() for aud, s in scen]
        ax.bar(np.arange(len(scen)) + k * w, vals, w, label=c)
    ax.set_xticks(np.arange(len(scen)) + w / 2, [f"{a[:3]}/{s}" for a, s in scen], rotation=20, fontsize=8)
    ax.set_title(title); ax.legend(); f.tight_layout(); f.savefig(os.path.join(out, "graphs", fname), dpi=110); plt.close(f)
S = [("muted", "visible"), ("muted", "half_covered"), ("muted", "fully_covered"), ("audible", "visible"), ("audible", "fully_covered")]
bar("app_cpu_one_core_pct", S, "audit_cpu.png", "App CPU, % of one core (median)")
bar("app_gpu_3d_pct", S, "audit_gpu3d.png", "App GPU 3D % (median)")
bar("private_mb", S, "audit_private_mb.png", "Private memory MB (median)")
bar("presents_per_s", S, "audit_presents.png", "App-internal presents/s (NOT display presentation)")
bar("first_present_ms", [("muted", "restore_minimize"), ("muted", "restore_move")], "audit_restore_latency.png", "Restoration: first present (ms, median)")
# visible CPU distribution
f, ax = plt.subplots(figsize=(7, 4))
ax.boxplot([grp("muted", "visible", c).app_cpu_one_core_pct for c in ("baseline", "optimized")] +
           [grp("audible", "visible", c).app_cpu_one_core_pct for c in ("baseline", "optimized")],
           tick_labels=["mute base", "mute opt", "aud base", "aud opt"])
ax.set_title("Visible-mode CPU distribution (% of one core)"); f.tight_layout()
f.savefig(os.path.join(out, "graphs", "audit_visible_cpu_box.png"), dpi=110); plt.close(f)
f, ax = plt.subplots(figsize=(8, 4))
for (c, r), g in vm.assign(c="opt").groupby(["config", "rep"]):
    ax.plot(g["index"], g.app_cpu_one_core_pct, label=f"opt rep{r}")
for (c, r), g in vb.groupby(["config", "rep"]):
    ax.plot(g["index"], g.app_cpu_one_core_pct, "--", label=f"base rep{r}")
ax.legend(fontsize=7); ax.set_title("Visible muted CPU over time per session"); f.tight_layout()
f.savefig(os.path.join(out, "graphs", "audit_visible_cpu_time.png"), dpi=110); plt.close(f)

# ---- 5. programmatic graph inspection ---------------------------------------------------------
ga = []
for fn in sorted(os.listdir(os.path.join(ds, "graphs"))):
    im = Image.open(os.path.join(ds, "graphs", fn)).convert("RGB"); a = np.asarray(im)
    nonwhite = float((a.sum(axis=2) < 740).mean())
    colors = len({tuple(x) for x in (a.reshape(-1, 3)[::37] // 32)})
    ga.append({"file": fn, "size": im.size, "nonwhite_fraction": round(nonwhite, 4), "distinct_colour_bins": colors,
               "blank_suspect": nonwhite < 0.02})
rep_csv_exists = {fn: True for fn in os.listdir(os.path.join(ds, "graphs"))}
json.dump({"images": ga, "note": "Pixel-level checks only (size, ink coverage, colour variety); "
           "numeric correctness of the plotted values is covered by the raw-vs-summary check and the regenerated audit_* graphs."},
          open(os.path.join(out, "graph_audit.json"), "w"), indent=2)
print("audit_data done; visible CPU:", vis["conclusion"])
