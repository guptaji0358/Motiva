"""Runs the full local audit: python scripts/bench/run_audit.py [dataset_dir]
Creates out/bench-runs/<date>-audit/ (never overwrites), runs audit_env.py and audit_data.py,
then writes consolidated report.json and audit.md."""
import datetime
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
ds = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "out", "bench-runs", "20261206-132835")
out = os.path.join(ROOT, "out", "bench-runs", datetime.datetime.now().strftime("%Y%m%d-%H%M%S") + "-audit")
os.makedirs(out, exist_ok=False)
steps = {}
for name, args in (("audit_env", [ds]), ("audit_data", [ds])):
    a = [sys.executable, os.path.join(HERE, name + ".py")] + ([out, ds] if name == "audit_env" else [ds, out])
    p = subprocess.run(a, capture_output=True, text=True, timeout=600)
    steps[name] = {"rc": p.returncode, "stdout": p.stdout[-1500:], "stderr": p.stderr[-2500:]}
    print(name, p.returncode, flush=True)
load = lambda n: json.load(open(os.path.join(out, n), encoding="utf-8")) if os.path.exists(os.path.join(out, n)) else None
rep = {"dataset": ds, "steps": steps, **{k: load(f) for k, f in (("validation", "validation.json"),
       ("visible_cpu", "visible_cpu.json"), ("environment", "environment_audit.json"), ("graph_audit", "graph_audit.json"))}}
json.dump(rep, open(os.path.join(out, "report.json"), "w"), indent=2, default=str)
print("OUT", out)
sys.exit(0 if all(s["rc"] == 0 for s in steps.values()) else 1)
