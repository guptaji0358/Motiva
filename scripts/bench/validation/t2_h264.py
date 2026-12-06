"""Test 2: H.264 decode path. Same host/scenarios as the main benchmark, H.264 High-profile 1080p30 clip, with
GPU VideoDecode / VideoProcessing / 3D engine counters recorded separately (system-wide and per process) and
Qt's ffmpeg log (hwaccel selection) captured from the host's stderr."""
import argparse
import csv
import os

import vcommon  # noqa: F401
import bench_win
from bench_scenarios import steady, verify_restored
from vcommon import Ctx, run_dir, save_json, start_host


def dump(out, ctx):
    for name in ("samples", "intervals", "verifications"):
        rows = getattr(ctx, name)
        if rows:
            cols = []
            for r in rows:
                cols += [k for k in r if k not in cols]
            with open(f"{out}/t2_{name}.csv", "w", newline="") as f:
                wr = csv.DictWriter(f, fieldnames=cols)
                wr.writeheader(); wr.writerows(rows)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--video", required=True)
    ap.add_argument("--reps", type=int, default=3)
    ap.add_argument("--seconds", type=int, default=15)
    a = ap.parse_args()
    bench_win.make_dpi_aware()
    out = run_dir()
    os.environ["QT_LOGGING_RULES"] = "qt.multimedia.ffmpeg*=true;qt.multimedia.*=true"
    ctx = Ctx()
    status = []
    for rep in range(1, a.reps + 1):
        for config in (["optimized", "baseline"] if rep % 2 else ["baseline", "optimized"]):
            for audio in ("muted", "audible"):
                ctx.tag = {"rep": rep, "config": config, "audio": audio}
                print(f"[t2] rep={rep} {config} {audio}", flush=True)
                host, ready = start_host(ctx, a.video, config, audio == "muted", 0 if audio == "muted" else 1,
                                         f"{out}/t2_host_{audio}_{config}_{rep}.log")
                rec = dict(ctx.tag, ready=ready, ok=False)
                try:
                    bench_win.pump(5)
                    for sc in (["visible", "half_covered", "fully_covered"] if audio == "muted"
                               else ["visible", "fully_covered"]):
                        print(f"  {sc}", flush=True)
                        steady(ctx, sc, 4.0, a.seconds)
                    rec["ok"] = verify_restored(ctx)
                except Exception as e:  # noqa: BLE001
                    rec["error"] = f"{type(e).__name__}: {e}"
                    print("ERROR", rec["error"], flush=True)
                finally:
                    ctx.covers.close_all()
                    rec["exit"] = host.close()
                    status.append(rec)
                    dump(out, ctx)
                    save_json(f"{out}/t2_status.json", status)
                if "windows on screen" in rec.get("error", ""):
                    return 1
    print("[t2] done", all(s["ok"] for s in status), flush=True)
    return 0 if all(s["ok"] for s in status) else 1


if __name__ == "__main__":
    raise SystemExit(main())
