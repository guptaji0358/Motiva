"""Read-only evidence audit: recomputes headline numbers straight from raw data and compares them with the earlier reports.
Usage: python -I audit_evidence.py <bench-runs dir> <out dir>"""
import csv, glob, json, math, os, re, statistics as st, sys
import numpy as np
from scipy import stats

B, OUT = sys.argv[1], sys.argv[2]
FV, V1 = f"{B}/20261206-final-validation", f"{B}/20261206-145145-validation"
res = {}

# ---- A. power: raw energy counter -> W, using the validity flags frozen in analyze_final.py output (combined/t3f_analysis_intervals.json)
J = 3.6e-9
an = json.load(open(f"{FV}/combined/t3f_analysis_intervals.json"))
rawcsv = {}
for batch in ("batch1", "batch2"):
    for r in csv.DictReader(open(f"{FV}/{batch}/t3f_intervals.csv")):
        rawcsv[(batch, int(r["session"]), r["scenario"])] = r
res["power_intervals_total"] = len(an)
res["power_valid_total"] = sum(1 for a in an if a["valid"])
res["power_rejected_by_rule"] = {}
for a in an:
    if not a["valid"]:
        k = a["reject"].split()[0]
        res["power_rejected_by_rule"][k] = res["power_rejected_by_rule"].get(k, 0) + 1
tbl = {}
for a in an:
    # recompute watts from the raw counters stored in the analysis row itself
    w = (float(a["energy_end_raw"]) - float(a["energy_start_raw"])) * J / a["seconds"]
    a["_w_recomputed"] = w
    res.setdefault("max_watts_recompute_mismatch", 0.0)
    res["max_watts_recompute_mismatch"] = max(res["max_watts_recompute_mismatch"], abs(w - a["watts_from_energy"]))
    if a["valid"]:
        tbl.setdefault((a["config"], a["scenario"]), []).append(w)
res["power_table"] = {}
for (c, s), v in sorted(tbl.items()):
    n = len(v); m = st.mean(v); sd = st.stdev(v)
    h = stats.t.ppf(.975, n - 1) * sd / math.sqrt(n)
    res["power_table"][f"{c}/{s}"] = dict(n=n, mean_w=round(m, 3), sd=round(sd, 3), ci=[round(m - h, 3), round(m + h, 3)])
oc, bc = tbl[("optimized", "covered")], tbl[("baseline", "covered")]
t = stats.ttest_ind(oc, bc, equal_var=False)
d = st.mean(oc) - st.mean(bc)
res["covered_delta_w"] = round(d, 3); res["covered_delta_pct"] = round(100 * d / st.mean(bc), 1); res["covered_welch_p"] = float(t.pvalue)
# sensitivity: bootstrap CI and "all optimized-covered intervals regardless of V4 background load" (V1 still required)
rng = np.random.default_rng(1)
bs = [np.mean(rng.choice(oc, len(oc))) - np.mean(rng.choice(bc, len(bc))) for _ in range(10000)]
res["covered_delta_bootstrap95"] = [round(float(np.percentile(bs, 2.5)), 3), round(float(np.percentile(bs, 97.5)), 3)]
allv1 = [a for a in an if a["config"] == "optimized" and a["scenario"] == "covered" and not any(x.startswith("V1") for x in [a.get("reject", "")])]
res["opt_covered_any_validity_V1_ok"] = dict(n=len(allv1), mean_w=round(st.mean(a["_w_recomputed"] for a in allv1), 3),
                                              max_w=round(max(a["_w_recomputed"] for a in allv1), 3))
res["power_quantity"] = "Intel RAPL package energy counter (Energy Meter RAPL_Package0_PKG) - CPU package incl. iGPU, NOT total system power"

# ---- B. H.264: VideoDecode engine from raw samples
rows = list(csv.DictReader(open(f"{V1}/t2_samples.csv")))
g = {}
for r in rows:
    g.setdefault((r["audio"], r["config"], r["scenario"]), []).append(r)
res["h264"] = {}
for k, v in sorted(g.items()):
    f = lambda c: round(st.mean(float(x[c]) for x in v), 2)
    res["h264"]["/".join(k)] = dict(n=len(v), app_videodecode_pct=f("app_gpu_videodecode_pct"), system_videodecode_pct=f("system_gpu_videodecode_pct"),
                                    app_3d_pct=f("app_gpu_3d_pct"), app_cpu_core_pct=f("app_cpu_one_core_pct"))
logs = glob.glob(f"{V1}/t2_host_*.log")
res["h264_log_evidence"] = dict(logs=len(logs), d3d11va_selected=sum(1 for p in logs if "Selected format d3d11 for hw d3d11va" in open(p, errors="replace").read()),
                                h264_codec=sum(1 for p in logs if "h264" in open(p, errors="replace").read()))

# ---- C. occlusion engagement across ALL optimized host logs after Run A (and Run A itself)
def engaged(p):
    t = open(p, errors="replace").read()
    return bool(re.search(r"covered surfaces 1 of", t))
groups = {
    "runA_20261206-145145/t3_runA_fixed_order": glob.glob(f"{V1}/t3_runA_fixed_order/t3_host_optimized_*.log"),
    "runB_unvalidated_state": glob.glob(f"{V1}/t3_runB_unvalidated_state/t3_host_optimized_*.log"),
    "t3_clean_6reps": glob.glob(f"{V1}/t3_host_optimized_*.log"),
    "final_occ_repro_15": glob.glob(f"{FV}/occ_host_*.log"),
    "final_power_batch1_optimized": glob.glob(f"{FV}/batch1/t3f_host_*_optimized.log"),
    "final_power_batch2_optimized": glob.glob(f"{FV}/batch2/t3f_host_*_optimized.log"),
    "t1_elevated_optimized": [f"{FV}/t1_host_optimized.log"],
}
res["engagement_by_group"] = {k: dict(sessions=len(v), engaged=sum(engaged(p) for p in v)) for k, v in groups.items()}
post = [p for k, v in groups.items() if not k.startswith("runA") for p in v]
n, e = len(post), sum(engaged(p) for p in post)
res["engagement_after_runA"] = dict(sessions=n, engaged=e, failures=n - e)
# exact (Clopper-Pearson) one-sided 95 % upper bound on failure rate with 0 failures: 1-0.05^(1/n)
res["failure_rate_upper95_if_zero"] = round(1 - 0.05 ** (1 / n), 4) if e == n else None
# Is Run A (0/4) compatible with the post-Run-A rate? P(4 of 4 fail | p) with p = upper bound
res["runA_prob_if_p_equals_upper_bound"] = round((1 - 0.05 ** (1 / n)) ** 4, 8) if e == n else None
# Fisher exact: Run A 0/4 engaged vs after 'e'/n engaged
res["runA_fisher_p"] = float(stats.fisher_exact([[0, 4], [e, n - e]])[1])

# ---- D. ETW presentation call counts (DXGI Present Start only, process scoped) - source checks
etw = {}
for l in open(f"{FV}/etw/dxgi_present_start.csv"):
    p, t = l.strip().split(","); etw[p] = etw.get(p, 0) + 1
res["etw_dxgi_present_start_by_pid"] = etw

# ---- E. restoration results across all run_safe results
rest = []
for p in sorted(glob.glob(f"{FV}/**/*.result.json", recursive=True)):
    j = json.load(open(p))
    if "restore_clean" in j:
        rest.append(dict(file=os.path.relpath(p, B), restore_clean=j["restore_clean"], bad_windows=j.get("bad_windows"),
                         foreground_restored=j.get("foreground_restored"), zorder_matches=j.get("zorder_matches"),
                         leftover=j.get("leftover_processes"), child_rc=j.get("child_rc")))
res["restoration"] = rest
json.dump(res, open(f"{OUT}/evidence_audit.json", "w"), indent=1)
print(json.dumps(res, indent=1)[:9000])
