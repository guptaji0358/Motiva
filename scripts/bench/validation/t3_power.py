"""Test 3: package power via the Windows Energy Meter (Intel RAPL) counters, 1 s sampling.

Measures CPU-package power only (PKG = cores + uncore + iGPU; PP1 = iGPU); not wall/system/display power.
Machine is on AC, so battery discharge cannot be used. Conditions: visible vs fully covered, optimized vs baseline
(MOTIVA_NO_OCCLUSION), muted, ABBA order, with host-free idle windows before/after as drift reference."""
import argparse
import csv
import time

import psutil

import vcommon  # noqa: F401
import bench_win
from bench_scenarios import open_scenario, require_clean
from vcommon import Ctx, Power, run_dir, save_json, start_host

rows, tops = [], []


def cpu_snapshot():
    snap = {}
    for p in psutil.process_iter(["name", "pid"]):
        try:
            t = p.cpu_times()
            snap[p.pid] = (p.info["name"], t.user + t.system)
        except psutil.Error:
            pass
    return snap


def measure(ctx, power, label, seconds, tag, host=None):
    start = time.perf_counter()
    snap0 = cpu_snapshot()
    power.read()
    n = 0
    while n < seconds:
        bench_win.pump(max(0.0, start + n + 1 - time.perf_counter()))
        r = power.read()
        n += 1
        r.update(tag, scenario=label, index=n, system_cpu_pct=psutil.cpu_percent(None),
                 on_ac=psutil.sensors_battery().power_plugged)
        rows.append(r)
    snap1 = cpu_snapshot()
    delta = sorted(((snap1[k][1] - snap0[k][1]) / seconds * 100, snap1[k][0]) for k in snap1 if k in snap0)[::-1]
    hs = host.fresh_sample() if host else {}
    tops.append(dict(tag, scenario=label, host_covered=hs.get("covered"), host_mode=hs.get("playbackMode"),
                     host_decoder_playing=hs.get("decoderPlaying"), top=";".join(f"{n}:{v:.1f}" for v, n in delta[:5])))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--video", required=True)
    ap.add_argument("--reps", type=int, default=4)
    ap.add_argument("--seconds", type=int, default=30)
    a = ap.parse_args()
    bench_win.make_dpi_aware()
    out = run_dir()
    ctx, power, status = Ctx(), Power(), []
    psutil.cpu_percent(None)

    def dump():
        with open(f"{out}/t3_power_samples.csv", "w", newline="") as f:
            wr = csv.DictWriter(f, fieldnames=list(rows[0]))
            wr.writeheader(); wr.writerows(rows)
        save_json(f"{out}/t3_status.json", status)
        with open(f"{out}/t3_top_processes.csv", "w", newline="") as f:
            wr = csv.DictWriter(f, fieldnames=list(tops[0]))
            wr.writeheader(); wr.writerows(tops)

    print("[t3] idle reference (no host)", flush=True)
    require_clean(_Dummy(ctx), "idle")
    measure(ctx, power, "idle_no_host", 30, {"rep": 0, "config": "none"})
    for rep in range(1, a.reps + 1):
        for config in (["optimized", "baseline"] if rep % 2 else ["baseline", "optimized"]):
            tag = {"rep": rep, "config": config}
            ctx.tag = tag
            print(f"[t3] rep={rep} {config}", flush=True)
            host, ready = start_host(ctx, a.video, config, True, 0, f"{out}/t3_host_{config}_{rep}.log")
            rec = dict(tag, ok=False)
            try:
                bench_win.pump(8)
                for sc in (("visible", "fully_covered") if rep % 2 else ("fully_covered", "visible")):
                    require_clean(ctx, sc)
                    open_scenario(ctx.covers, sc)
                    bench_win.pump(6)  # beyond the 2 s decoder-suspend grace
                    measure(ctx, power, sc, a.seconds, tag, host)
                    ctx.covers.close_all()
                    bench_win.pump(2)
                rec["ok"] = True
            except Exception as e:  # noqa: BLE001
                rec["error"] = f"{type(e).__name__}: {e}"
                print("ERROR", rec["error"], flush=True)
            finally:
                ctx.covers.close_all()
                rec["exit"] = host.close()
                status.append(rec)
                dump()
            if "windows on screen" in rec.get("error", ""):
                return 1
    print("[t3] idle reference after", flush=True)
    bench_win.pump(5)
    measure(ctx, power, "idle_no_host_after", 30, {"rep": 99, "config": "none"})
    dump()
    print("[t3] done", all(s["ok"] for s in status), flush=True)
    return 0 if all(s["ok"] for s in status) else 1


class _Dummy:
    def __init__(self, ctx):
        class H:  # require_clean needs host.proc.pid only to exclude our own pid
            class proc:
                pid = 0
        self.host, self.own_pid, self.allow_foreign = H, ctx.own_pid, False


if __name__ == "__main__":
    raise SystemExit(main())
