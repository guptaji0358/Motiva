"""Safe orchestrator: one test script = one SafeSession. Refuses to start while another bench host / Motiva is
running, waits for the child's real exit, restores + verifies windows, and fails (rc 99) if restoration is not clean.

    python run_safe.py [--only-pids 1,2] [--journal path] -- <script.py> [args...]
Env MOTIVA_FINAL_DIR names the run directory (journals/reports are written there).
"""
import argparse
import json
import os
import subprocess
import sys
import time

import psutil

import safe_session as ss

HERE = os.path.dirname(os.path.abspath(__file__))
FORBIDDEN = ("MotivaBenchHost.exe", "Motiva.exe")


def running_forbidden():
    return [f"{p.info['name']}:{p.pid}" for p in psutil.process_iter(["name"]) if p.info["name"] in FORBIDDEN]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--only-pids")
    ap.add_argument("--journal")
    ap.add_argument("--allow-running", action="store_true", help="self-test only")
    ap.add_argument("--settle", type=float, default=3.0)
    ap.add_argument("cmd", nargs=argparse.REMAINDER)
    a = ap.parse_args()
    cmd = a.cmd[1:] if a.cmd and a.cmd[0] == "--" else a.cmd
    out = os.environ["MOTIVA_FINAL_DIR"]
    journal = a.journal or os.path.join(out, f"windows_{os.path.basename(cmd[0])}_{int(time.time())}.json")
    busy = [] if a.allow_running else running_forbidden()
    if busy:
        print("[run_safe] REFUSED: already running:", busy, flush=True)
        return 98
    only = {int(x) for x in a.only_pids.split(",")} if a.only_pids else None
    rc, child = 97, None
    with ss.SafeSession(journal, only) as s:
        print(f"[run_safe] minimized {s.minimized} windows; journal {journal}", flush=True)
        try:
            time.sleep(a.settle)
            child = subprocess.Popen([sys.executable, *cmd])
            rc = child.wait()  # real exit, not a timeout guess
        except BaseException as e:  # noqa: BLE001  (also KeyboardInterrupt)
            print(f"[run_safe] interrupted: {type(e).__name__}: {e}", flush=True)
            rc = 130
            if child and child.poll() is None:  # our own child only; foreign windows are never closed
                child.terminate()
                try:
                    child.wait(20)
                except subprocess.TimeoutExpired:
                    child.kill()
                    child.wait(10)
    res = s.result or {}
    leftovers = [] if a.allow_running else running_forbidden()
    bad = [w for w in res.get("windows", []) if w["status"] not in ("ok", "gone")]
    summary = {"script": cmd, "child_rc": rc, "restore_clean": bool(res.get("clean")), "bad_windows": bad,
               "foreground_restored": res.get("foreground_restored"), "zorder_matches": res.get("zorder_matches"),
               "leftover_processes": leftovers}
    print("[run_safe] RESULT", json.dumps(summary), flush=True)
    with open(journal.replace(".json", ".result.json"), "w") as f:
        json.dump(summary, f, indent=1)
    if bad or leftovers:
        return 99
    return rc


if __name__ == "__main__":
    sys.exit(main())
