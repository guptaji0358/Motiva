"""Read-only re-analysis of the preserved elevated ETW capture (no new trace, no Motiva changes).

Clock alignment: logman -ct perf => ETW timestamps are QPC ticks (10 MHz). tracerpt reports them as FILETIME using the ETL header
(StartTime @ byte 368, PerfFreq @ 360, StartPerfClock @ 88 of motiva_presentation.etl). The host logs use QPC ns (perf_counter_ns, 100 ns granularity).
=> FILETIME = StartTime + (qpc_ns/100 - StartPerfClock). Validated below against the host's own cumulative present counter.
Usage: python -I etw_align.py <final-validation dir> <out dir>
"""
import bisect, csv, json, re, statistics as st, struct, sys

src, out = sys.argv[1], sys.argv[2]
hdr = open(f"{src}/etw/motiva_presentation.etl", "rb").read(1024)
start_qpc = struct.unpack_from("<Q", hdr, 88)[0]
freq = struct.unpack_from("<Q", hdr, 360)[0]
start_ft = struct.unpack_from("<Q", hdr, 368)[0]
assert freq == 10_000_000
OFF = start_ft - start_qpc  # FILETIME(100ns) = qpc_ns/100 + OFF


def ft(qpc_ns): return qpc_ns // 100 + OFF


ev = {}
for l in open(f"{src}/etw/dxgi_present_start.csv"):
    p, t = l.strip().split(",")
    ev.setdefault(p, []).append(int(t))
for v in ev.values(): v.sort()
PID = {"optimized": "0x00001C24", "baseline": "0x00000160"}
res = {"header": {"start_qpc_ticks": start_qpc, "perf_freq": freq, "start_filetime": start_ft, "offset": OFF}}


def parse_log(cfg):
    rows = []
    for l in open(f"{src}/t1_host_{cfg}.log", errors="replace"):
        m = re.match(r"(\d+) \[Occlusion\] covered surfaces (\d+) of (\d+).*?playbackMode= (\d+) clipRects= (\d+).*?presents= (\d+)", l)
        if m:
            t, cov, n, mode, clip, pres = map(int, m.groups())
            rows.append(dict(qpc=t, ft=ft(t), covered=cov, mode=mode, clip=clip, presents=pres))
    return rows


def ms(a, b): return (b - a) / 1e4  # filetime 100ns -> ms


# 1. Validate alignment with the host's cumulative present counter (independent of the offset derivation).
chk = []
for cfg in PID:
    T = ev[PID[cfg]]
    first_log = None
    for r in parse_log(cfg):
        # ETW count of this process' presents with timestamp <= host log time, versus the host counter
        n_etw = bisect.bisect_right(T, r["ft"])
        chk.append(dict(cfg=cfg, qpc=r["qpc"], host_presents=r["presents"], etw_count_at_log=n_etw, diff=n_etw - r["presents"]))
d = [c["diff"] for c in chk if c["cfg"] == "optimized"]
res["counter_crosscheck_optimized"] = dict(n=len(d), min=min(d), max=max(d), median=st.median(d))

# 2. Per-transition analysis (optimized host; baseline has no occlusion lines).
log = parse_log("optimized"); T = ev[PID["optimized"]]
trans = []
prev = None
for r in log:
    if prev is not None and r["covered"] != prev["covered"]:
        i = bisect.bisect_right(T, r["ft"])
        last_before = T[i - 1] if i else None
        first_after = T[i] if i < len(T) else None
        trans.append(dict(kind="cover" if r["covered"] else "uncover", log_ft=r["ft"], log_qpc=r["qpc"],
                          last_present_before_log_ms=None if last_before is None else ms(last_before, r["ft"]),
                          first_present_after_log_ms=None if first_after is None else ms(r["ft"], first_after),
                          host_presents=r["presents"], etw_presents=i))
    prev = r
res["transitions"] = trans

# 3. Presentation gaps (all Present Start events of the process), with absolute positions.
gaps = [(T[i], T[i + 1], ms(T[i], T[i + 1])) for i in range(len(T) - 1) if ms(T[i], T[i + 1]) > 150]
res["gaps_over_150ms"] = [dict(start_ft=a, end_ft=b, ms=g) for a, b, g in gaps]

# 4. Pair each gap with the host's covered=1 -> covered=0 log pair.
pairs = []
covers = [t for t in trans if t["kind"] == "cover"]; uncovers = [t for t in trans if t["kind"] == "uncover"]
for g in gaps:
    c = [t for t in covers if abs(ms(t["log_ft"], g[0])) < 1500]
    u = [t for t in uncovers if abs(ms(t["log_ft"], g[1])) < 1500]
    pairs.append(dict(gap_ms=g[2], gap_start_ft=g[0], gap_end_ft=g[1],
                      cover_log_to_last_present_ms=None if not c else ms(g[0], c[0]["log_ft"]),
                      uncover_log_to_first_present_ms=None if not u else ms(u[0]["log_ft"], g[1]),
                      cover_matched=bool(c), uncover_matched=bool(u)))
res["gap_pairs"] = pairs

# 5. Per-trial correlation with pixel-capture (t1_restore.csv). Trials are matched BY ORDER (gap #2..#21 = minimize x10, move x10)
#    because absolute per-trial t0 was not stored; only relative metrics exist in the CSV.
rest = [r for r in csv.DictReader(open(f"{src}/t1_restore.csv")) if r["config"] == "optimized"]
trial_gaps = pairs[1:]  # pairs[0] is the steady fully-covered phase
corr = []
for r, p in zip(rest, trial_gaps):
    corr.append(dict(kind=r["kind"], trial=int(r["trial"]), app_first_present_ms_host=float(r["app_first_present_ms"]),
                     first_wallpaper_ms_pixel=float(r["first_wallpaper_ms"]),
                     first_advancing_frame_ms_pixel=float(r["first_advancing_frame_ms"]),
                     etw_gap_ms=p["gap_ms"], etw_uncover_log_to_first_present_ms=p["uncover_log_to_first_present_ms"],
                     etw_cover_log_to_last_present_ms=p["cover_log_to_last_present_ms"]))
res["trial_correlation"] = corr

# 6. Cadence per phase from the ETW stream (optimized): intervals between consecutive Presents split by whether a covered span is active.
def span_cadence(cfg):
    TT = ev[PID[cfg]]
    iv = [ms(TT[i], TT[i + 1]) for i in range(len(TT) - 1)]
    ok = [x for x in iv if x < 150]
    return dict(n=len(TT), intervals_lt150=len(ok), median_ms=st.median(ok), mean_ms=st.mean(ok),
                p95_ms=sorted(ok)[int(.95 * len(ok))], p99_ms=sorted(ok)[int(.99 * len(ok))], max_lt150_ms=max(ok),
                long_gaps=len([x for x in iv if x >= 150]))
res["cadence"] = {c: span_cadence(c) for c in PID}

# 7. Post-resume cadence: first 8 intervals after each gap end vs the median.
post = []
for a, b, g in gaps:
    i = bisect.bisect_left(T, b)
    post.append([ms(T[j], T[j + 1]) for j in range(i, min(i + 8, len(T) - 1))])
res["post_resume_intervals_ms"] = post
flat = [x for p in post for x in p]
res["post_resume_summary"] = dict(n=len(flat), median=st.median(flat), max=max(flat), over_66ms=len([x for x in flat if x > 66.7]))

json.dump(res, open(f"{out}/etw_alignment.json", "w"), indent=1)
with open(f"{out}/etw_trial_correlation.csv", "w", newline="") as f:
    w = csv.DictWriter(f, fieldnames=list(corr[0])); w.writeheader(); w.writerows(corr)
print(json.dumps({k: res[k] for k in ("header", "counter_crosscheck_optimized", "cadence", "post_resume_summary")}, indent=1))
for t in trans[:6]: print(t)
print(len(trans), "transitions;", len(gaps), "gaps;", sum(p["cover_matched"] for p in pairs), "cover-matched;", sum(p["uncover_matched"] for p in pairs), "uncover-matched")
for c in corr[:4] + corr[10:14]: print(c)
