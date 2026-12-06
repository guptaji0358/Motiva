"""Controlled reproduction of 'occlusion did not engage' (host unmodified). Each trial = cold host start.
Variants: settled (Run-A pattern), early (cover 2 s after ready), unaware (DPI-unaware cover process).
Per trial: 100 ms host samples, time-to-covered, independent compute() via 'probe 1' at +1/+4/+9 s, z-order dump."""
import sys as _s, os as _o
_s.path.insert(0, _o.path.dirname(_o.path.dirname(_o.path.abspath(__file__))))
import argparse, csv, json, os, subprocess, sys, time
import win32con, win32gui
import vcommon  # noqa: F401
import bench_win
from bench_scenarios import open_scenario, require_clean
from vcommon import Ctx, save_json, start_host

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.environ["MOTIVA_FINAL_DIR"]


def zorder_dump(n=8):
    rows = []
    def v(h, _):
        if len(rows) >= n: return False
        if win32gui.IsWindowVisible(h):
            rows.append({"cls": win32gui.GetClassName(h), "rect": list(win32gui.GetWindowRect(h)), "iconic": bool(win32gui.IsIconic(h)),
                         "ex": hex(win32gui.GetWindowLong(h, win32con.GWL_EXSTYLE)), "cloaked": bench_win.is_cloaked(h)})
        return True
    try: win32gui.EnumWindows(v, None)
    except win32gui.error: pass
    return rows


def poll(host, seconds, t0, sink, probes=()):
    end = time.perf_counter_ns() + int(seconds * 1e9); pending = list(probes); first_cov = None
    while time.perf_counter_ns() < end:
        bench_win.pump(0.02)
        for m in host.drain():
            if m["type"] == "sample":
                ms = (time.perf_counter_ns() - t0) / 1e6
                sink.append((ms, m["covered"], m["playbackMode"], m["occlusionRunning"], m["clipRects"]))
                if m["covered"] and first_cov is None: first_cov = ms
            elif m["type"] == "probe":
                sink.append(("probe", (time.perf_counter_ns() - t0) / 1e6, m["covered"], m["clipRects"], round(min(m["microseconds"]))))
        while pending and (time.perf_counter_ns() - t0) / 1e9 >= pending[0]:
            host.send("probe 1"); pending.pop(0)
    return first_cov


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--video", required=True); ap.add_argument("--trials", type=int, default=5)
    a = ap.parse_args(); bench_win.make_dpi_aware()
    ctx, results = Ctx(), []
    order = [v for _ in range(a.trials) for v in ("settled", "early", "unaware")]
    for i, variant in enumerate(order, 1):
        print(f"[occ] trial {i}/{len(order)} {variant}", flush=True)
        host, _ = start_host(ctx, a.video, "optimized", True, 0, f"{OUT}/occ_host_{i:02d}_{variant}.log")
        rec = {"trial": i, "variant": variant}; proc = None; stop = os.path.join(OUT, "cover.stop")
        try:
            bench_win.pump(2 if variant == "early" else 8)
            require_clean(ctx, variant)
            vis = []
            if variant != "early":
                poll(host, 5, time.perf_counter_ns(), vis)
            rec["visible_covered_samples"] = sum(1 for s in vis if s[0] != "probe" and s[1])
            rec["zorder_before"] = zorder_dump(4)
            samples = []; t0 = time.perf_counter_ns()
            if variant == "unaware":
                if os.path.exists(stop): os.remove(stop)
                proc = subprocess.Popen([sys.executable, os.path.join(HERE, "cover_proc.py"), stop], stdout=subprocess.PIPE, text=True)
                rec["cover_rect_as_seen_by_unaware_process"] = proc.stdout.readline().strip()
            else:
                open_scenario(ctx.covers, "fully_covered")
            rec["zorder_at_cover"] = zorder_dump(4)
            rec["time_to_covered_ms"] = poll(host, 10, t0, samples, probes=(1, 4, 9))
            rec["probe_compute"] = [s[2] for s in samples if s[0] == "probe"]
            rec["final_mode"] = next((s[2] for s in reversed(samples) if s[0] != "probe"), None)
            rec["engaged"] = rec["time_to_covered_ms"] is not None
            # uncover
            t1 = time.perf_counter_ns(); un = []
            if proc: open(stop, "w").close(); proc.wait(10)
            else: ctx.covers.close_all()
            poll(host, 3, t1, un)
            rec["uncovered_after_ms"] = next((s[0] for s in un if s[0] != "probe" and not s[1]), None)
            rec["ok"] = True
        except Exception as e:  # noqa: BLE001
            rec["ok"] = False; rec["error"] = f"{type(e).__name__}: {e}"
        finally:
            ctx.covers.close_all()
            if proc and proc.poll() is None: open(stop, "w").close(); proc.wait(10)
            rec["exit"] = host.close(); results.append(rec); save_json(f"{OUT}/occ_repro_results.json", results)
        print("   ", {k: rec.get(k) for k in ("engaged", "time_to_covered_ms", "probe_compute", "final_mode", "uncovered_after_ms", "error")}, flush=True)
        bench_win.pump(2)
    return 0


if __name__ == "__main__":
    sys.exit(main())
