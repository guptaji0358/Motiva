"""Does the host detect a full-monitor cover that is NOT topmost (a normal app window)? Also records whether Covers.open's
HWND_TOPMOST sticks on repeated host sessions. Run via final/run_safe.py with MOTIVA_FINAL_DIR set."""
import sys as _s, os as _o
_s.path.insert(0, _o.path.dirname(_o.path.dirname(_o.path.abspath(__file__))))
import argparse, json, os, sys
import win32con, win32gui
import vcommon  # noqa: F401
import bench_win
from bench_scenarios import require_clean
from vcommon import Ctx, save_json, start_host
from bench_win import monitor_rects
OUT = os.environ["MOTIVA_FINAL_DIR"]


def tm(h): return bool(win32gui.GetWindowLong(h, win32con.GWL_EXSTYLE) & win32con.WS_EX_TOPMOST)


def zfull(cover):
    rows = []
    def v(h, _):
        c = win32gui.GetClassName(h)
        rows.append({"i": len(rows), "hwnd": h, "cls": c, "title": win32gui.GetWindowText(h)[:24], "vis": bool(win32gui.IsWindowVisible(h)),
                     "rect": list(win32gui.GetWindowRect(h)), "top": tm(h), "cloaked": bench_win.is_cloaked(h), "mine": h == cover})
        return True
    win32gui.EnumWindows(v, None)
    idx = next((r["i"] for r in rows if r["mine"]), None)
    keep = [r for r in rows if r["vis"] and not r["cloaked"] and (r["i"] <= (idx or 0) + 3 or r["cls"] in ("Progman", "WorkerW", "Shell_TrayWnd"))]
    return {"cover_index": idx, "total": len(rows), "relevant": keep}


def hold(host, s, st):
    import time
    end = time.perf_counter() + s
    while time.perf_counter() < end:
        bench_win.pump(0.02)
        for m in host.drain():
            if m["type"] == "sample": st.update(m)
    return {k: st.get(k) for k in ("covered", "playbackMode")}


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--video", required=True); ap.add_argument("--trials", type=int, default=3)
    a = ap.parse_args(); bench_win.make_dpi_aware(); ctx, res = Ctx(), []
    for i in range(1, a.trials + 1):
        host, _ = start_host(ctx, a.video, "optimized", True, 0, f"{OUT}/topmost_host_{i}.log"); rec = {"trial": i}; st = {}
        try:
            bench_win.pump(8); require_clean(ctx, "topmost")
            (l, t, r, b), _ = monitor_rects()
            h = ctx.covers.open(l, t, r - l, b - t)
            rec["topmost_after_open"] = tm(h); hold(host, 1, st)
            rec["A_as_opened"] = hold(host, 4, st); rec["A_topmost"] = tm(h); rec["A_zorder"] = zfull(h)
            win32gui.SetWindowPos(h, win32con.HWND_NOTOPMOST, 0, 0, 0, 0, win32con.SWP_NOMOVE | win32con.SWP_NOSIZE | win32con.SWP_NOACTIVATE)
            rec["B_topmost_flag"] = tm(h); rec["B_notopmost"] = hold(host, 5, st)
            win32gui.SetWindowPos(h, win32con.HWND_TOPMOST, 0, 0, 0, 0, win32con.SWP_NOMOVE | win32con.SWP_NOSIZE | win32con.SWP_NOACTIVATE)
            rec["C_topmost_flag"] = tm(h); rec["C_retopmost"] = hold(host, 5, st)
            rec["ok"] = True
        except Exception as e:  # noqa: BLE001
            rec["ok"] = False; rec["error"] = f"{type(e).__name__}: {e}"
        finally:
            ctx.covers.close_all(); rec["exit"] = host.close(); res.append(rec); save_json(f"{OUT}/topmost_results.json", res)
        print(rec, flush=True); bench_win.pump(2)
    return 0


if __name__ == "__main__":
    sys.exit(main())
