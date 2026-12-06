"""Host occlusion vs a real normal (non-topmost, activated) app window. Run via final/run_safe.py with MOTIVA_FINAL_DIR."""
import sys as _s, os as _o
_s.path.insert(0, _o.path.dirname(_o.path.dirname(_o.path.abspath(__file__))))
import argparse, os, subprocess, sys, time
import win32con, win32gui
import vcommon  # noqa: F401
import bench_win
from bench_scenarios import require_clean
from vcommon import Ctx, save_json, start_host
OUT = os.environ["MOTIVA_FINAL_DIR"]; HERE = os.path.dirname(os.path.abspath(__file__))


def hold(host, s, st):
    end = time.perf_counter() + s
    while time.perf_counter() < end:
        bench_win.pump(0.02)
        for m in host.drain():
            if m["type"] == "sample": st.update(m)
    return {k: st.get(k) for k in ("covered", "playbackMode", "clipRects")}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--video", required=True); ap.add_argument("--reps", type=int, default=3); a = ap.parse_args()
    bench_win.make_dpi_aware(); ctx, res = Ctx(), []; stop = os.path.join(OUT, "tk.stop")
    for i, mode in enumerate([m for _ in range(a.reps) for m in ("zoomed", "fullscreen")], 1):
        host, _ = start_host(ctx, a.video, "optimized", True, 0, f"{OUT}/realapp_host_{i:02d}_{mode}.log"); rec = {"trial": i, "mode": mode}; proc = None; st = {}
        try:
            bench_win.pump(6); require_clean(ctx, "realapp"); rec["before"] = hold(host, 2, st)
            if os.path.exists(stop): os.remove(stop)
            proc = subprocess.Popen([sys.executable, os.path.join(HERE, "tk_app_cover.py"), mode, stop], stdout=subprocess.PIPE, text=True)
            rec["app"] = proc.stdout.readline().strip(); rec["covered_state"] = hold(host, 6, st)
            fg = win32gui.GetForegroundWindow(); rec["foreground_title"] = win32gui.GetWindowText(fg)[:40]
            open(stop, "w").close(); proc.wait(10); proc = None
            rec["after"] = hold(host, 5, st); rec["ok"] = True
            rec["pass"] = (not rec["before"]["covered"]) and bool(rec["covered_state"]["covered"]) and (not rec["after"]["covered"]) and rec["after"]["playbackMode"] == 0
        except Exception as e:  # noqa: BLE001
            rec["ok"] = False; rec["error"] = f"{type(e).__name__}: {e}"
        finally:
            if proc and proc.poll() is None: open(stop, "w").close(); proc.wait(10)
            rec["exit"] = host.close(); res.append(rec); save_json(f"{OUT}/realapp_results.json", res)
        print(rec, flush=True); bench_win.pump(2)
    return 0 if all(r.get("pass") for r in res) else 1


if __name__ == "__main__":
    sys.exit(main())
