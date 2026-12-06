"""Analysis of t3_final output. Validity rules are FIXED here, before any statistics are looked at:
 V1 host state matches the condition at start, mid and end (optimized covered: covered=1, mode=2, probe compute()=1, presents<=5;
    visible: covered=0, mode=0 and >=90% of 30 fps presented; baseline covered: opaque cover window present AND >=90% presented)
 V2 no foreign window on screen at interval start or end;  V3 no user input (GetLastInputInfo unchanged)
 V4 foreign CPU (all processes except MotivaBenchHost, python, dwm, System) <= 10 % of one core;  V5 on AC;  V6 session ok.
Energy: counter 'Energy Meter(RAPL_Package0_PKG)\\Energy' is in pico-watt-hours: 1 unit = 3.6e-9 J (checked: ratio to the PDH power
counter over 754 consecutive samples of the earlier run = 277,777,778 +- 0.05 % = 1e9/3.6)."""
import csv, json, math, os, sys, statistics as st
import numpy as np
from scipy import stats
D = sys.argv[1]; J_PER = 3.6e-9
iv = list(csv.DictReader(open(f"{D}/t3f_intervals.csv")))
sm = list(csv.DictReader(open(f"{D}/t3f_power_samples.csv")))
status = json.load(open(f"{D}/t3f_status.json")); ok_session = {s["session"]: s["ok"] for s in status}
EXCL = {"MotivaBenchHost.exe", "python.exe", "dwm.exe", "System", "System Idle Process"}
out = []
for r in iv:
    n = 30; c = r["scenario"]; cfg = r["config"]
    S = [json.loads(r[k]) for k in ("state_start", "state_mid", "state_end")]
    reasons = []
    exp_presents = 0.9 * 30 * n
    if cfg == "optimized" and c == "covered":
        if not all(s["covered"] == 1 and s["playbackMode"] == 2 for s in S[1:]): reasons.append("V1 occlusion not engaged (mid/end)")
        if S[2].get("probe_covered") != 1: reasons.append("V1 compute() probe says not covered")
        if r["presents_delta"] and float(r["presents_delta"]) > 5 + 0: reasons.append(f"V1 presents during cover={r['presents_delta']}")
    elif cfg == "optimized":
        if not all(s["covered"] == 0 and s["playbackMode"] == 0 for s in S): reasons.append("V1 visible state wrong")
        if float(r["presents_delta"]) < exp_presents: reasons.append("V1 visible presents low")
    else:
        if c == "covered" and r["cover_window_present"] != "True": reasons.append("V1 baseline cover window missing")
        if float(r["presents_delta"]) < exp_presents: reasons.append("V1 baseline not rendering")
    if r["foreign_windows_start"] or r["foreign_windows_end"]: reasons.append("V2 foreign window " + (r["foreign_windows_start"] or r["foreign_windows_end"]))
    if r["input_start"] != r["input_end"]: reasons.append("V3 user input")
    procs = json.loads(r["cpu_by_process_json"]); foreign = [(v, nm) for v, nm, _ in procs if nm not in EXCL]
    fsum = sum(v for v, _ in foreign)
    if fsum > 10: reasons.append(f"V4 foreign CPU {fsum:.0f}% core: " + ", ".join(f"{nm}:{v}" for v, nm in foreign[:3]))
    if r["on_ac"] != "True": reasons.append("V5 not on AC")
    if not ok_session.get(int(r["session"]), False): reasons.append("V6 session error")
    dt = (float(r["t_end_ns"]) - float(r["t_start_ns"])) / 1e9
    dE = (float(r["energy_end_raw"]) - float(r["energy_start_raw"])) * J_PER
    pdh = [float(x["pkg_mw"]) / 1000 for x in sm if x["session"] == r["session"] and x["scenario"] == c]
    out.append(dict(session=int(r["session"]), block=int(r["block"]), config=cfg, scenario=c, order=int(r["order_in_block"]),
                    energy_start_raw=r["energy_start_raw"], energy_end_raw=r["energy_end_raw"], seconds=round(dt, 3), joules=round(dE, 2),
                    watts_from_energy=round(dE / dt, 3), watts_pdh_mean=round(np.mean(pdh), 3), foreign_cpu_pct=round(fsum, 1),
                    valid=not reasons, reject="; ".join(reasons)))
json.dump(out, open(f"{D}/t3f_analysis_intervals.json", "w"), indent=1)

def ci(x):
    x = np.array(x); n = len(x)
    if n < 2: return (float("nan"),) * 2
    h = stats.t.ppf(0.975, n - 1) * x.std(ddof=1) / math.sqrt(n); return x.mean() - h, x.mean() + h
L = ["# T3 final: CPU-PACKAGE energy (RAPL), not wall/system power", "", f"Intervals: {len(out)}, valid {sum(o['valid'] for o in out)}, rejected {sum(not o['valid'] for o in out)}", "",
     "| config | condition | n valid / n total | mean W (from energy) | sd | 95% CI W | mean J / 30 s |", "|---|---|---|---|---|---|---|"]
G = {}
for cfg in ("baseline", "optimized"):
    for c in ("visible", "covered"):
        a = [o for o in out if o["config"] == cfg and o["scenario"] == c]; v = [o["watts_from_energy"] for o in a if o["valid"]]
        G[(cfg, c)] = v
        if v:
            lo, hi = ci(v); L.append(f"| {cfg} | {c} | {len(v)} / {len(a)} | {np.mean(v):.2f} | {np.std(v, ddof=1) if len(v) > 1 else float('nan'):.2f} | {lo:.2f} .. {hi:.2f} | {np.mean([o['joules'] for o in a if o['valid']]):.1f} |")
        else: L.append(f"| {cfg} | {c} | 0 / {len(a)} | - | - | - | - |")
L += ["", "## Differences (optimized - baseline), Welch 95% CI", ""]
for c in ("visible", "covered"):
    x, y = np.array(G[("optimized", c)]), np.array(G[("baseline", c)])
    if len(x) > 1 and len(y) > 1:
        d = x.mean() - y.mean(); se = math.sqrt(x.var(ddof=1) / len(x) + y.var(ddof=1) / len(y))
        dfw = se**4 / ((x.var(ddof=1) / len(x))**2 / (len(x) - 1) + (y.var(ddof=1) / len(y))**2 / (len(y) - 1)); h = stats.t.ppf(.975, dfw) * se
        p = stats.ttest_ind(x, y, equal_var=False).pvalue
        L.append(f"- {c}: {d:+.2f} W (CI {d - h:+.2f} .. {d + h:+.2f}), Welch p={p:.2g}, n={len(x)} vs {len(y)}; relative {100 * d / y.mean():+.1f} %")
# paired by block (same block = same ordering pattern, opt vs base sessions adjacent in time)
for c in ("visible", "covered"):
    d = []
    for b in {o["block"] for o in out}:
        o_ = [o for o in out if o["block"] == b and o["scenario"] == c and o["config"] == "optimized" and o["valid"]]
        b_ = [o for o in out if o["block"] == b and o["scenario"] == c and o["config"] == "baseline" and o["valid"]]
        if o_ and b_: d.append(o_[0]["watts_from_energy"] - b_[0]["watts_from_energy"])
    if len(d) > 1:
        lo, hi = ci(d); L.append(f"- paired by block, {c}: mean {np.mean(d):+.2f} W (CI {lo:+.2f} .. {hi:+.2f}), n pairs={len(d)}")
L += ["", "## Order effects (valid intervals, mean W)", ""]
for cfg in ("baseline", "optimized"):
    for c in ("visible", "covered"):
        for pos in (0, 1):
            v = [o["watts_from_energy"] for o in out if o["valid"] and o["config"] == cfg and o["scenario"] == c and o["order"] == pos]
            L.append(f"- {cfg}/{c}, session-order-in-block {pos}: n={len(v)} mean={np.mean(v) if v else float('nan'):.2f}")
L += ["", "## Rejected intervals", "", "| session | config | cond | W (energy) | foreign CPU % | reason |", "|---|---|---|---|---|---|"]
L += [f"| {o['session']} | {o['config']} | {o['scenario']} | {o['watts_from_energy']} | {o['foreign_cpu_pct']} | {o['reject']} |" for o in out if not o["valid"]]
L += ["", "## All intervals (raw energy counter in pWh, 1 unit = 3.6e-9 J)", "", "| s | cfg | cond | raw start | raw end | s | J | W(energy) | W(PDH) | valid |", "|---|---|---|---|---|---|---|---|---|---|"]
L += [f"| {o['session']} | {o['config']} | {o['scenario']} | {o['energy_start_raw']} | {o['energy_end_raw']} | {o['seconds']} | {o['joules']} | {o['watts_from_energy']} | {o['watts_pdh_mean']} | {o['valid']} |" for o in out]
open(f"{D}/t3f_tables.md", "w").write("\n".join(L)); print("\n".join(L[:30]))
