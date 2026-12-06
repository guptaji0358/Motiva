"""Physical multi-monitor validation driver (test harness only; never edits Motiva, its settings or its sources).

  python mm_validate.py --preflight              read-only: enumerate displays, print gate verdict (exit 3 = blocked)
  python mm_validate.py --selftest               NO physical claims: decoder + scenario plan + safety checks (see selftest)
  python mm_validate.py --run --video V --out D  PHYSICAL run; refuses unless preflight passes. Launch via run_safe.py
                                                 (minimizes + verifiably restores user windows), not directly, on a real desktop.
Per-monitor evidence = pixel strips of that monitor's own rectangle. Host telemetry (covered count, playback mode, presents,
CPU) is AGGREGATE: MotivaBenchHost reports no per-surface state, and ETW/DWM counters are system-wide, so neither is used to
claim per-monitor presentation. Per-monitor occlusion is established by the commanded cover + aggregate count + pixel liveness
of the monitor that should still be visible.
"""
import argparse
import json
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))
import mm_capture as cap  # noqa: E402
import mm_common  # noqa: E402
import mm_scenarios  # noqa: E402


def plan_check(monitors):
    """Static check that every scenario only addresses monitors that exist. Returns list of problems."""
    n, bad = len(monitors), []
    for s in mm_scenarios.S:
        for label, actions, expect, _ in s["steps"]:
            for a in actions:
                for v in a[1:3] if a[0] == "move" else a[1:2]:
                    if isinstance(v, int) and v >= n:
                        bad.append(f"{s['name']}/{label}: monitor {v} >= {n}")
    return bad


class Runner:
    def __init__(self, monitors, host, covers, out):
        import win32con, win32gui
        self.w32c, self.w32g = win32con, win32gui
        self.mons, self.host, self.covers, self.out = monitors, host, covers, out
        self.win = {}                       # monitor index -> hwnd (own cover windows only)
        self.obs = cap.Observer(monitors)
        self.rows = []

    # --- actions on harness-owned windows only
    def rect_for(self, mon, frac=1.0, work=False):
        x0, y0, x1, y1 = self.mons[mon]["work" if work else "rect"]
        return x0, y0, int((x1 - x0) * frac), y1 - y0

    def act(self, a):
        k = a[0]
        if k == "cover":
            self.close(a[1]); self.win[a[1]] = self.covers.open(*self.rect_for(a[1]))
        elif k == "cover_max":
            self.close(a[1]); x, y, w, h = self.rect_for(a[1], 0.5, True)
            hw = self.covers.open(x + 20, y + 20, w, h // 2)
            self.w32g.ShowWindow(hw, self.w32c.SW_MAXIMIZE); self.win[a[1]] = hw
        elif k == "partial":
            self.close(a[1]); self.win[a[1]] = self.covers.open(*self.rect_for(a[1], a[2], True))
        elif k == "uncover":
            self.close(a[1])
        elif k == "move":
            hw = self.win.pop(a[1]); x, y, _, _ = self.rect_for(a[2])
            self.w32g.SetWindowPos(hw, 0, x, y, 0, 0, self.w32c.SWP_NOSIZE | self.w32c.SWP_NOACTIVATE | self.w32c.SWP_NOZORDER)
            self.win[a[2]] = hw
        elif k == "wait":
            self.pump_observe(a[1], keep=False)
        elif k == "toggle":
            for i in range(a[2]):
                mons = [0, 1] if a[1] is None else [i % 2] if a[1] == "alt" else [a[1]]
                for m in mons:
                    self.act(("cover", m))
                self.pump_observe(a[3], keep=True)
                for m in mons:
                    self.act(("uncover", m))
                self.pump_observe(a[3], keep=True)

    def close(self, mon):
        hw = self.win.pop(mon, None)
        if hw:
            self.w32g.DestroyWindow(hw)

    # --- observation
    def pump_observe(self, seconds, keep=True):
        import bench_win
        end = time.perf_counter() + seconds
        while time.perf_counter() < end:
            bench_win.pump(0.003)
            got = self.obs.grab_all()
            if keep:
                self.cur.extend(got)
            for m in self.host.drain():
                if m["type"] in ("sample", "fast"):
                    self.host.last = m
                    if keep:
                        self.hs.append(m)

    def run_step(self, scen, label, actions, expect, seconds):
        self.cur, self.hs = [], []
        h0 = self.host.fresh_sample()
        t_act = time.perf_counter_ns()
        for a in actions:
            self.act(a)
        self.pump_observe(seconds)
        h1 = self.host.fresh_sample()
        t1 = self.cur[-1][0] if self.cur else t_act
        tail_from = t1 - int(1.5e9)               # settled window: last 1.5 s of the step
        row = {"scenario": scen, "step": label, "t_action_ns": t_act, "expect": {str(k): v for k, v in expect.items()},
               "host_covered_end": h1["covered"], "host_mode_end": h1["playbackMode"], "host_clipRects_end": h1["clipRects"],
               "host_presents_delta_AGGREGATE": h1["presents"] - h0["presents"],
               "host_decoded_delta_AGGREGATE": h1["decoded"] - h0["decoded"],
               "per_monitor": {}, "violations": []}
        want_cov = sum(1 for k, v in expect.items() if isinstance(k, int) and v)
        if h1["covered"] != want_cov:
            row["violations"].append(f"host covered {h1['covered']} != expected {want_cov}")
        if (h1["playbackMode"] == 2) != expect["mode2"]:
            row["violations"].append(f"playbackMode {h1['playbackMode']} vs expected mode2={expect['mode2']}")
        first = self.hs[0]["t"] if self.hs else None
        for i in range(len(self.mons)):
            st = cap.summarize(self.cur, i, tail_from)
            row["per_monitor"][str(i)] = st
            live_expected = not any(a[0] in ("cover", "cover_max") and a[1] == i for a in actions) and not expect.get(i, False)
            if expect.get(i) is False and st.get("samples") and live_expected and not any(
                    a[0] in ("partial",) and a[1] == i for a in actions):
                if st["distinct_per_s"] < 15:
                    row["violations"].append(f"D{i + 1} should be playing but only {st['distinct_per_s']:.1f} distinct frames/s")
                if st["black"]:
                    row["violations"].append(f"D{i + 1} black captures: {st['black']}")
                if st["backwards_steps"]:
                    row["violations"].append(f"D{i + 1} frame index went backwards {st['backwards_steps']}x (stale frame)")
        row["sync_D1_D2"] = cap.paired_sync(self.cur, 0, 1, tail_from) if len(self.mons) > 1 else {}
        if row["sync_D1_D2"].get("pairs", 0) > 10 and row["sync_D1_D2"]["within_2_frames_pct"] < 95:
            row["violations"].append(f"sync: only {row['sync_D1_D2']['within_2_frames_pct']:.0f}% of pairs within 2 frames")
        # restoration latency: first decodable frame per monitor after the action (only meaningful for uncover steps)
        row["first_frame_after_action_ms"] = {}
        for i in range(len(self.mons)):
            f = next((x for x in self.cur if x[1] == i and x[3] is not None and x[0] >= t_act), None)
            row["first_frame_after_action_ms"][str(i)] = None if f is None else round((f[0] - t_act) / 1e6, 1)
        row["raw_samples"] = len(self.cur)
        self.rows.append(row)
        with open(os.path.join(self.out, "mm_samples.jsonl"), "a", encoding="utf-8") as fh:
            fh.write(json.dumps({"scenario": scen, "step": label, "t_action_ns": t_act,
                                 "samples": [list(x) for x in self.cur], "host": self.hs[-200:]}) + "\n")
        return row


def do_run(a):
    pf = mm_common.preflight()
    if not pf["ok"]:
        print("BLOCKED:", *pf["reasons"], sep="\n  ")
        return 3
    import bench_win
    from vcommon import Ctx, start_host
    bench_win.make_dpi_aware()
    os.makedirs(a.out, exist_ok=True)
    json.dump(pf, open(os.path.join(a.out, "mm_config.json"), "w"), indent=2)
    ctx = Ctx()
    host, ready = start_host(ctx, a.video, "optimized", True, 0, os.path.join(a.out, "mm_host.log"))
    surfaces = ready.get("surfaces", [])
    json.dump({"ready": ready}, open(os.path.join(a.out, "mm_host_ready.json"), "w"), indent=2)
    if len(surfaces) != len(pf["monitors"]):
        print("surfaces != monitors", surfaces); host.close(); return 4
    r = Runner(pf["monitors"], host, ctx.covers, a.out)
    try:
        host.send("slow"); bench_win.pump(6)
        for s in mm_scenarios.S:
            if a.only and s["name"].split("_")[0] not in a.only.split(","):
                continue
            print("[mm]", s["name"], flush=True)
            for label, actions, expect, secs in s["steps"]:
                row = r.run_step(s["name"], label, actions, expect, secs)
                print("   ", label, "VIOLATIONS" if row["violations"] else "ok", row["violations"], flush=True)
    finally:
        ctx.covers.close_all(); r.obs.close()
        json.dump(r.rows, open(os.path.join(a.out, "mm_results.json"), "w"), indent=2)
        host.close()
    return 0 if not any(x["violations"] for x in r.rows) else 1


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--preflight", action="store_true")
    ap.add_argument("--selftest", action="store_true")
    ap.add_argument("--run", action="store_true")
    ap.add_argument("--video"); ap.add_argument("--out"); ap.add_argument("--only")
    a = ap.parse_args()
    if a.preflight:
        pf = mm_common.preflight(); print(json.dumps(pf, indent=2)); sys.exit(0 if pf["ok"] else 3)
    if a.selftest:
        import mm_selftest; sys.exit(mm_selftest.main(a))
    if a.run:
        sys.exit(do_run(a))
    ap.print_help()
