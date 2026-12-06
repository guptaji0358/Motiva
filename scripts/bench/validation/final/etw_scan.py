"""Streams the tracerpt CSV (15 GB) once: counts events by (name,type,id) and (name,type,id,pid); keeps per-second histograms
for every (key,pid) so present/flip rates over time can be read. Output: etw_scan.json"""
import collections, json, sys
src, dst = sys.argv[1], sys.argv[2]
cnt, bypid, hist = collections.Counter(), collections.Counter(), collections.defaultdict(collections.Counter)
t0 = None; n = 0
with open(src, "r", encoding="utf-8", errors="replace", buffering=1 << 24) as f:
    next(f)
    for line in f:
        p = line.split(",", 17)
        if len(p) < 17: continue
        n += 1
        key = f"{p[0].strip()}|{p[1].strip()}|{p[2].strip()}"
        pid = p[9].strip(); cnt[key] += 1; bypid[f"{key}|{pid}"] += 1
        try: t = int(p[16])
        except ValueError: continue
        if t0 is None: t0 = t
        hist[f"{key}|{pid}"][(t - t0) // 10_000_000] += 1
json.dump({"events": n, "t0_filetime": t0, "count": cnt.most_common(60), "bypid": bypid.most_common(120),
           "hist": {k: dict(v) for k, v in hist.items() if bypid[k] >= 300}}, open(dst, "w"))
print("events", n)
