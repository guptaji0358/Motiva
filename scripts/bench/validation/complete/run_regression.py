"""Run every built QtTest exe sequentially (no overlap), save per-exe logs and a totals JSON.
Usage: python run_regression.py <build_dir> <out_dir>   (needs Qt 6.12.1 mingw + Tools on PATH)"""
import json, os, re, subprocess, sys, time, glob
build, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
os.makedirs(out, exist_ok=True)
env = dict(os.environ, QT_QPA_PLATFORM=os.environ.get("QT_QPA_PLATFORM", ""))
env["PATH"] = r"C:\Qt\6.12.1\mingw_64\bin;C:\Qt\Tools\mingw1510_64\bin;" + env["PATH"]
rows = []
for exe in sorted(glob.glob(os.path.join(build, "*Tests.exe"))):
    name = os.path.basename(exe)[:-4]
    e = dict(env)
    if name == "VideoPlayerRainTests": e["QT_QPA_PLATFORM"] = "offscreen"
    elif "QT_QPA_PLATFORM" in e and not e["QT_QPA_PLATFORM"]: del e["QT_QPA_PLATFORM"]
    log = os.path.join(out, name + ".txt"); t = time.time()
    try:
        p = subprocess.run([exe, "-o", f"{log},txt"], env=e, cwd=build, capture_output=True, text=True, timeout=600)
        rc = p.returncode
    except subprocess.TimeoutExpired:
        rc = "timeout"
    txt = open(log, errors="replace").read() if os.path.exists(log) else ""
    m = re.search(r"Totals: (\d+) passed, (\d+) failed, (\d+) skipped", txt)
    rows.append({"exe": name, "rc": rc, "passed": int(m[1]) if m else None, "failed": int(m[2]) if m else None,
                 "skipped": int(m[3]) if m else None, "seconds": round(time.time() - t, 1)})
    print(rows[-1], flush=True)
tot = {k: sum(r[k] or 0 for r in rows) for k in ("passed", "failed", "skipped")}
json.dump({"results": rows, "totals": tot}, open(os.path.join(out, "regression.json"), "w"), indent=1)
print(tot)
