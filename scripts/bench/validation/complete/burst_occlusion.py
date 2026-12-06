"""Single-monitor rapid cover/uncover burst reliability (host unmodified). Run via final/run_safe.py with MOTIVA_FINAL_DIR set.
Per trial: cold host, settle 8 s, N toggles of a full-monitor cover (moved on/off screen) at a fixed or random period,
then final-state assertions: covered hold -> host covered==1 (mode!=0 after delay), uncover -> covered==0, mode==0, presents advance."""
import sys as _s, os as _o
_s.path.insert(0, _o.path.dirname(_o.path.dirname(_o.path.abspath(__file__))))
_s.path.insert(0, _o.path.join(_o.path.dirname(_o.path.dirname(_o.path.abspath(__file__))), "final"))
import argparse, json, os, random, sys, time
import win32con, win32gui
import vcommon  # noqa: F401
import bench_win
from bench_scenarios import require_clean
from vcommon import Ctx, save_json, start_host
from bench_win import monitor_rects

OUT = os.environ["MOTIVA_FINAL_DIR"]
FLAGS = win32con.SWP_NOSIZE | win32con.SWP_NOACTIVATE | win32con.SWP_NOZORDER


def zorder(n=8):
    rows = []
    def v(h, _):
        if len(rows) >= n: return False
        if win32gui.IsWindowVisible(h):
            rows.append({"hwnd": h, "cls": win32gui.GetClassName(h), "title": win32gui.GetWindowText(h)[:30], "rect": list(win32gui.GetWindowRect(h)),
                         "topmost": bool(win32gui.GetWindowLong(h, win32con.GWL_EXSTYLE) & win32con.WS_EX_TOPMOST)})
        return True
    try: win32gui.EnumWindows(v, None)
    except win32gui.error: pass
    return rows


def last_sample(host, hold, keep):
    end = time.perf_counter() + hold
    while time.perf_counter() < end:
        bench_win.pump(0.02)
        for m in host.drain():
            if m["type"] == "sample": keep.update(m)
    return keep


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--video", required=True); ap.add_argument("--seed", type=int, default=7)
    ap.add_argument("--burst-seconds", type=float, default=10); ap.add_argument("--periods", default="0.05,0.1,0.25,0.5,1.0,random,0.05,random"); ap.add_argument("--tag", default="burst")
    a = ap.parse_args(); bench_win.make_dpi_aware(); rnd = random.Random(a.seed)
    ctx, results = Ctx(), []
    periods = [x if x == "random" else float(x) for x in a.periods.split(",")]
    for i, per in enumerate(periods, 1):
        print(f"[burst] trial {i}/{len(periods)} period={per}", flush=True)
        host, _ = start_host(ctx, a.video, "optimized", True, 0, f"{OUT}/{a.tag}_host_{i:02d}.log")
        rec = {"trial": i, "period": per}; st = {}
        try:
            bench_win.pump(8); require_clean(ctx, "burst")
            (l, t, r, b), _ = monitor_rects()
            hwnd = ctx.covers.open(l, t, r - l, b - t)
            tries = 0
            while not (win32gui.GetWindowLong(hwnd, win32con.GWL_EXSTYLE) & win32con.WS_EX_TOPMOST) and tries < 10:
                win32gui.SetWindowPos(hwnd, win32con.HWND_TOPMOST, 0, 0, 0, 0, win32con.SWP_NOMOVE | win32con.SWP_NOSIZE | win32con.SWP_NOACTIVATE)
                bench_win.pump(0.1); tries += 1
            rec["topmost_retries"] = tries
            rec["topmost_ok"] = bool(win32gui.GetWindowLong(hwnd, win32con.GWL_EXSTYLE) & win32con.WS_EX_TOPMOST)
            win32gui.SetWindowPos(hwnd, 0, r + 50, t, 0, 0, FLAGS)  # start uncovered (off-screen)
            bench_win.pump(1)
            covered_now = False; toggles = 0; seen_cov = 0; seen_unc = 0
            end = time.perf_counter() + a.burst_seconds
            while time.perf_counter() < end:
                covered_now = not covered_now; toggles += 1
                win32gui.SetWindowPos(hwnd, 0, l if covered_now else r + 50, t, 0, 0, FLAGS)
                d = rnd.uniform(0.03, 1.5) if per == "random" else per
                s = {}; last_sample(host, d, s)
                if s.get("covered"): seen_cov += 1
                elif s: seen_unc += 1
            rec.update(toggles=toggles, samples_seen_covered=seen_cov, samples_seen_uncovered=seen_unc)
            # final: covered hold
            win32gui.SetWindowPos(hwnd, 0, l, t, 0, 0, FLAGS)
            last_sample(host, 2, st)
            rec["diag_cover_window"] = {"visible": bool(win32gui.IsWindowVisible(hwnd)), "rect": list(win32gui.GetWindowRect(hwnd)), "iconic": bool(win32gui.IsIconic(hwnd)),
                                        "cloaked": bench_win.is_cloaked(hwnd), "topmost": bool(win32gui.GetWindowLong(hwnd, win32con.GWL_EXSTYLE) & win32con.WS_EX_TOPMOST), "monitor": [l, t, r, b], "hwnd": hwnd, "zorder_top": zorder()}
            last_sample(host, 4, st); rec["final_cover"] = {k: st.get(k) for k in ("covered", "playbackMode", "occlusionRunning", "presents")}
            p0 = st.get("presents")
            # final: uncovered
            win32gui.SetWindowPos(hwnd, 0, r + 50, t, 0, 0, FLAGS)
            last_sample(host, 4, st); p1 = st.get("presents"); time.sleep(0)
            last_sample(host, 2, st); p2 = st.get("presents")
            rec["final_uncover"] = {k: st.get(k) for k in ("covered", "playbackMode", "presents")}
            rec["presents_advance_after_uncover"] = (p2 is not None and p1 is not None and p2 > p1)
            rec["pass_cover"] = bool(rec["final_cover"]["covered"]) and rec["final_cover"]["playbackMode"] not in (0, None)
            rec["pass_uncover"] = (not rec["final_uncover"]["covered"]) and rec["final_uncover"]["playbackMode"] == 0 and rec["presents_advance_after_uncover"]
            rec["ok"] = True
        except Exception as e:  # noqa: BLE001
            rec["ok"] = False; rec["error"] = f"{type(e).__name__}: {e}"
        finally:
            ctx.covers.close_all(); rec["host_exit"] = host.close(); results.append(rec)
            save_json(f"{OUT}/{a.tag}_results.json", results)
        print("   ", {k: rec.get(k) for k in ("topmost_retries", "topmost_ok", "toggles", "final_cover", "final_uncover", "pass_cover", "pass_uncover", "error", "host_exit")}, flush=True)
        bench_win.pump(2)
    ok = all(r.get("pass_cover") and r.get("pass_uncover") for r in results)
    print("[burst] ALL PASS" if ok else "[burst] FAILURES", flush=True)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
