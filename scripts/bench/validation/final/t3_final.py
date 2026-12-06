"""Final Test 3: CPU-package energy (Intel RAPL via Windows Energy Meter), counterbalanced, state-verified per interval.
Measures CPU PACKAGE energy only (cores+uncore+iGPU); NOT wall / system / display power.
Design: blocks of 4 = {config order opt-first, base-first} x {scenario order visible-first, covered-first}; each host session
runs both scenarios in its block order. Every interval records: raw cumulative RAPL energy at start/end, PDH power samples,
host state at start/mid/end, presents delta, independent compute() probe, cover presence, per-process CPU of everything
(foreground attribution), user-input ticks, foreign windows at start/end. Rejection rules are fixed in analyze_final.py."""
import sys as _s, os as _o
_s.path.insert(0, _o.path.dirname(_o.path.dirname(_o.path.abspath(__file__))))
import argparse, csv, json, os, sys, time
import psutil
import vcommon  # noqa: F401
import bench_win
from bench_scenarios import open_scenario
from bench_win import foreign_windows, last_input_tick
from vcommon import Ctx, Power, save_json, start_host

OUT = os.environ["MOTIVA_FINAL_DIR"]


def cpu_snapshot():
    s = {}
    for p in psutil.process_iter(["name", "pid"]):
        try:
            t = p.cpu_times(); s[p.pid] = (p.info["name"], t.user + t.system)
        except psutil.Error:
            pass
    return s


def hstate(host, probe=False):
    s = host.fresh_sample()
    r = {k: s.get(k) for k in ("covered", "playbackMode", "decoderPlaying", "presents", "decoded", "occlusionRunning", "clipRects")}
    if probe:
        host.send("probe 1"); r["probe_covered"] = host.wait_for("probe", 5)["covered"]
    return r


def cover_present(ctx):
    (l, t, rr, b), _ = bench_win.monitor_rects()
    import win32gui
    for h in ctx.covers.handles:
        r = win32gui.GetWindowRect(h)
        if win32gui.IsWindowVisible(h) and r[0] <= l and r[1] <= t and r[2] >= rr and r[3] >= b: return True
    return False


def interval(ctx, power, host, label, seconds, tag, samples, intervals):
    own = {host.proc.pid, ctx.own_pid}
    rec = dict(tag, scenario=label)
    rec["foreign_windows_start"] = ";".join(foreign_windows(own))
    rec["input_start"] = last_input_tick()
    rec["state_start"] = json.dumps(hstate(host))
    snap0 = cpu_snapshot(); power.read(); p0 = power.read(); rec["t_start_ns"] = p0["t_ns"]; rec["energy_start_raw"] = p0["pkg_energy"]
    t0 = time.perf_counter(); rows = []; mid = None
    for n in range(1, seconds + 1):
        bench_win.pump(max(0.0, t0 + n - time.perf_counter()))
        r = power.read(); r.update(tag, scenario=label, index=n, system_cpu_pct=psutil.cpu_percent(None)); rows.append(r)
        if n == seconds // 2: mid = hstate(host)
    snap1 = cpu_snapshot()
    rec["state_mid"] = json.dumps(mid)
    end = hstate(host, probe=(tag["config"] == "optimized")); rec["state_end"] = json.dumps(end)
    rec["t_end_ns"] = rows[-1]["t_ns"]; rec["energy_end_raw"] = rows[-1]["pkg_energy"]
    rec["cover_window_present"] = cover_present(ctx) if label == "covered" else None
    rec["foreign_windows_end"] = ";".join(foreign_windows(own)); rec["input_end"] = last_input_tick()
    rec["on_ac"] = psutil.sensors_battery().power_plugged
    d = {k: (snap1[k][0], (snap1[k][1] - snap0[k][1]) / seconds * 100) for k in snap1 if k in snap0}
    rec["cpu_by_process_json"] = json.dumps(sorted(((round(v, 2), n, k) for k, (n, v) in d.items() if v >= 0.5), reverse=True)[:12])
    rec["presents_delta"] = (end["presents"] or 0) - (json.loads(rec["state_start"])["presents"] or 0)
    samples.extend(rows); intervals.append(rec)


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--video", required=True)
    ap.add_argument("--cycles", type=int, default=3); ap.add_argument("--seconds", type=int, default=30)
    a = ap.parse_args(); bench_win.make_dpi_aware()
    ctx, power, samples, intervals, status = Ctx(), Power(), [], [], []
    psutil.cpu_percent(None)
    blocks = [(c, s) for c in ("optimized", "baseline") for s in ("visible", "covered")]
    plan = []
    for cyc in range(a.cycles):
        for bi, (first_cfg, first_sc) in enumerate(blocks):
            cfgs = [first_cfg, "baseline" if first_cfg == "optimized" else "optimized"]
            for k, cfg in enumerate(cfgs): plan.append((cyc * 4 + bi + 1, cfg, first_sc, k))
    def dump():
        for name, rows in (("t3f_power_samples.csv", samples), ("t3f_intervals.csv", intervals)):
            if rows:
                with open(f"{OUT}/{name}", "w", newline="") as f:
                    w = csv.DictWriter(f, fieldnames=list(rows[0])); w.writeheader(); w.writerows(rows)
        save_json(f"{OUT}/t3f_status.json", status)
    print(f"[t3f] {len(plan)} sessions planned", flush=True)
    for n, (block, cfg, first_sc, pos) in enumerate(plan, 1):
        tag = {"block": block, "session": n, "config": cfg, "order_in_block": pos, "scenario_first": first_sc}
        print(f"[t3f] {n}/{len(plan)} block={block} {cfg} first={first_sc}", flush=True)
        host, _ = start_host(ctx, a.video, cfg, True, 0, f"{OUT}/t3f_host_{n:02d}_{cfg}.log")
        rec = dict(tag, ok=False)
        try:
            bench_win.pump(8)
            for sc in ((first_sc, "covered" if first_sc == "visible" else "visible")):
                if sc == "covered": open_scenario(ctx.covers, "fully_covered")
                bench_win.pump(6)
                interval(ctx, power, host, sc, a.seconds, tag, samples, intervals)
                ctx.covers.close_all(); bench_win.pump(2)
            rec["ok"] = True
        except Exception as e:  # noqa: BLE001
            rec["error"] = f"{type(e).__name__}: {e}"; print("ERROR", rec["error"], flush=True)
        finally:
            ctx.covers.close_all(); rec["exit"] = host.close(); status.append(rec); dump()
        bench_win.pump(3)
    print("[t3f] done", all(s["ok"] for s in status), flush=True)
    return 0 if all(s["ok"] for s in status) else 1


if __name__ == "__main__":
    sys.exit(main())
