"""Crash recovery of the desktop layer: hard-kill (TerminateProcess) vs graceful quit of MotivaBenchHost (own child only).
Pixel check of the desktop before start and 0.5/1/2/5 s after exit; explorer.exe must stay alive and the desktop must not be black.
Run via final/run_safe.py (user windows minimized so the desktop is visible). Not a test of Motiva.exe's own watchdogs."""
import sys as _s, os as _o
_s.path.insert(0, _o.path.dirname(_o.path.dirname(_o.path.abspath(__file__))))
import argparse, os, sys, time
import psutil
from PIL import ImageGrab, ImageChops, ImageStat
import vcommon  # noqa: F401
import bench_win
from vcommon import Ctx, save_json, start_host
OUT = os.environ["MOTIVA_FINAL_DIR"]


def grab():
    return ImageGrab.grab(all_screens=True).convert("L").resize((192, 108))


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--video", required=True); a = ap.parse_args(); bench_win.make_dpi_aware()
    ctx, res = Ctx(), []
    exp0 = {p.pid for p in psutil.process_iter(["name"]) if p.info["name"] == "explorer.exe"}
    for mode in ("graceful", "hardkill", "graceful", "hardkill"):
        host, _ = start_host(ctx, a.video, "optimized", True, 0, f"{OUT}/crash_host_{mode}_{len(res)+1}.log")
        rec = {"mode": mode}
        try:
            bench_win.pump(1); base_probe = grab()  # host running (video visible)
            bench_win.pump(4)
            if mode == "hardkill": host.proc.kill(); host.proc.wait(10)
            else: host.close()
            t0 = time.perf_counter(); rec["after"] = []
            for dt in (0.5, 1, 2, 5):
                while time.perf_counter() - t0 < dt: bench_win.pump(0.02)
                im = grab(); st = ImageStat.Stat(im)
                rec["after"].append({"t": dt, "mean": round(st.mean[0], 1), "stddev": round(st.stddev[0], 1), "black_frac": round(sum(1 for p in im.getdata() if p < 8) / (192 * 108), 3)})
            rec["host_alive"] = host.proc.poll() is None
            rec["explorer_alive"] = any(p.info["name"] == "explorer.exe" for p in psutil.process_iter(["name"]))
            rec["explorer_pids_unchanged"] = {p.pid for p in psutil.process_iter(["name"]) if p.info["name"] == "explorer.exe"} == exp0
            rec["ok"] = True
        except Exception as e:  # noqa: BLE001
            rec["ok"] = False; rec["error"] = f"{type(e).__name__}: {e}"
        res.append(rec); save_json(f"{OUT}/crash_results.json", res); print(rec, flush=True); bench_win.pump(3)
    return 0


if __name__ == "__main__":
    sys.exit(main())
