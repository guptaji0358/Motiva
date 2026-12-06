"""Orchestrator: minimizes other windows (restored afterwards, watchdog-protected), runs one validation test script as a
child process, waits for its real exit, restores windows.

    python scripts/bench/validation/run_validation.py t1_display.py --video <clip> [test args...]
"""
import ctypes
import os
import subprocess
import sys
import time

import vcommon  # noqa: F401  (sets sys.path)
import bench_win

HERE = os.path.dirname(os.path.abspath(__file__))
BENCH = os.path.dirname(HERE)


def main():
    script, rest = sys.argv[1], sys.argv[2:]
    out = vcommon.run_dir()
    state = os.path.join(out, f"minimized_{os.path.splitext(script)[0]}_{int(time.time())}.json")
    bench_win.make_dpi_aware()
    print(f"[run] {script} starts in 10 s - do not use the PC", flush=True)
    time.sleep(10)
    ctypes.windll.kernel32.SetThreadExecutionState(0x80000003)
    subprocess.Popen([sys.executable, os.path.join(BENCH, "run_benchmarks.py"), "--restore", state,
                      "--wait-pid", str(os.getpid())],
                     creationflags=subprocess.CREATE_NO_WINDOW | subprocess.CREATE_NEW_PROCESS_GROUP)
    n = bench_win.minimize_others(state)
    print(f"[run] minimized {n} windows", flush=True)
    time.sleep(3)
    try:
        rc = subprocess.run([sys.executable, os.path.join(HERE, script), *rest], timeout=3 * 3600).returncode
    finally:
        print("[run] restore:", bench_win.restore_minimized(state), flush=True)
        ctypes.windll.kernel32.SetThreadExecutionState(0x80000000)
    print(f"[run] {script} exit code {rc}", flush=True)
    return rc


if __name__ == "__main__":
    sys.exit(main())
