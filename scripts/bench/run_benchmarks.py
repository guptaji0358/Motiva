"""Motiva occlusion benchmark: collection entry point.

    python scripts/bench/run_benchmarks.py --preflight
    python scripts/bench/run_benchmarks.py --minimize-others

Build the host first (see README.md). Nothing here reads or writes Motiva's
settings or libraries. Exit status: 0 complete, 1 failed, 2 preflight failed.
"""
import argparse
import csv
import ctypes
import datetime
import hashlib
import json
import os
import platform
import subprocess
import sys
import time
import traceback

import psutil
import win32api
import win32con

import bench_win
from bench_host_client import CONFIGS, Host
from bench_scenarios import RESTORE, STEADY, Contaminated, rapid, restoration, steady, verify_restored

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))


class Context:
    def __init__(self):
        self.samples, self.intervals, self.latency, self.probes, self.verifications = [], [], [], [], []
        self.own_pid = os.getpid()
        self.tag = {}


def sha256(path):
    digest = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def environment(args):
    mode = win32api.EnumDisplaySettings(None, win32con.ENUM_CURRENT_SETTINGS)
    battery = psutil.sensors_battery()
    gpu = win32api.EnumDisplayDevices(None, 0).DeviceString
    git = lambda *a: subprocess.run(["git", "-C", ROOT, *a], capture_output=True, text=True).stdout.strip()
    return {
        "started": datetime.datetime.now().isoformat(timespec="seconds"),
        "os": platform.platform(), "cpu": platform.processor(), "logical_cpus": psutil.cpu_count(),
        "ram_gb": round(psutil.virtual_memory().total / 2**30, 1), "gpu": gpu,
        "resolution": [mode.PelsWidth, mode.PelsHeight], "refresh_hz": mode.DisplayFrequency,
        "monitors": len(win32api.EnumDisplayMonitors()),
        "on_ac_power": None if battery is None else bool(battery.power_plugged),
        "git_head": git("rev-parse", "HEAD"), "git_dirty_files": len(git("status", "--porcelain").splitlines()),
        "host_exe": args.host, "host_sha256": sha256(args.host),
        "video": args.video, "video_sha256": sha256(args.video),
        "motiva_instances_running": [p.pid for p in psutil.process_iter(["name"]) if p.info["name"] == "Motiva.exe"],
        "python": sys.version.split()[0],
        "parameters": {k: v for k, v in vars(args).items() if k not in ("restore", "wait_pid")},
    }


def write_csv(path, rows):
    columns = []
    for row in rows:
        columns += [k for k in row if k not in columns]
    with open(path, "w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=columns)
        writer.writeheader()
        writer.writerows(rows)


def save_raw(ctx, out):
    for name in ("samples", "intervals", "latency", "probes", "verifications"):
        write_csv(os.path.join(out, f"raw_{name}.csv"), getattr(ctx, name))


def session(ctx, args, out, rep, config, audio):
    """One fresh host process running every scenario for one configuration."""
    muted = audio == "muted"
    ctx.tag = {"rep": rep, "config": config, "audio": audio}
    log = os.path.join(out, f"host_{audio}_{config}_{rep}.log")
    print(f"[session] rep={rep} config={config} audio={audio}", flush=True)
    host = Host(args.host, args.video, config, muted, 0 if muted else 1, log, args.qt_bin)
    ctx.host = host
    record = dict(ctx.tag, ok=False)
    try:
        ready = host.wait_for("ready", 60)
        record["ready"] = ready
        if ready["occlusionDisabled"] != (config == "baseline"):
            raise RuntimeError("configuration environment did not reach the host")
        record["ping_roundtrip_ms"] = host.clock_check()
        ctx.dwm_pid = next(p.pid for p in psutil.process_iter(["name"]) if p.info["name"] == "dwm.exe")
        bench_win.pump(args.warmup)
        scenarios = STEADY if muted else ["visible", "fully_covered"]
        for scenario in scenarios:
            print(f"  steady {scenario}", flush=True)
            steady(ctx, scenario, args.settle, args.seconds)
        if muted:
            for kind in RESTORE:
                print(f"  {kind} x{args.trials}", flush=True)
                restoration(ctx, kind, args.trials)
            print("  rapid cover/uncover", flush=True)
            rapid(ctx, args.seconds)
        record["restored_ok"] = verify_restored(ctx)
        record["ok"] = record["restored_ok"]
    except Exception as error:
        record["error"] = f"{type(error).__name__}: {error}"
        record["contaminated"] = isinstance(error, Contaminated)
        traceback.print_exc()
    finally:
        ctx.covers.close_all()
        record["exit"] = host.close()
        record["ok"] = record["ok"] and record["exit"]["returncode"] == 0
        save_raw(ctx, out)  # after every session, so a later failure keeps the data
    return record


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--host", default=os.path.join(ROOT, "out", "bench-build", "MotivaBenchHost.exe"))
    parser.add_argument("--video", default=os.path.join(ROOT, "out", "livetest", "test1080.mp4"))
    parser.add_argument("--qt-bin", default=r"C:\Qt\6.12.1\mingw_64\bin")
    parser.add_argument("--out", help="default: out/bench-runs/<timestamp>")
    parser.add_argument("--reps", type=int, default=3)
    parser.add_argument("--seconds", type=int, default=12)
    parser.add_argument("--settle", type=float, default=4.0)
    parser.add_argument("--warmup", type=float, default=5.0)
    parser.add_argument("--trials", type=int, default=7)
    parser.add_argument("--countdown", type=int, default=15)
    parser.add_argument("--no-audible", action="store_true", help="skip the volume-1%% (HoldFrames) sessions")
    parser.add_argument("--minimize-others", action="store_true",
                        help="minimize other windows for the run and restore them afterwards")
    parser.add_argument("--allow-foreign", action="store_true",
                        help="keep measuring with other windows on screen (results are then excluded anyway)")
    parser.add_argument("--preflight", action="store_true", help="check dependencies and inputs, measure nothing")
    parser.add_argument("--restore", help=argparse.SUPPRESS)  # watchdog mode
    parser.add_argument("--wait-pid", type=int, help=argparse.SUPPRESS)
    args = parser.parse_args()
    bench_win.make_dpi_aware()

    if args.restore:  # watchdog: runs even if the benchmark process was killed
        try:
            psutil.Process(args.wait_pid).wait(3600)
        except (psutil.NoSuchProcess, psutil.TimeoutExpired):
            pass
        bench_win.restore_minimized(args.restore)
        return 0

    problems = [f"missing {label}: {path}" for label, path in
                (("host exe", args.host), ("video", args.video), ("Qt bin", args.qt_bin)) if not os.path.exists(path)]
    try:
        import matplotlib  # noqa: F401  (needed by analyze.py)
    except ImportError as error:
        problems.append(str(error))
    counters = bench_win.Counters()
    for key, reason in counters.unavailable.items():
        print(f"[preflight] counter unavailable: {key}: {reason}")
    if problems:
        print("\n".join("[preflight] " + p for p in problems))
        return 2
    env = environment(args)
    if args.preflight:
        bench_win.pump(1)
        snap = counters.snapshot(os.getpid(), 0)
        print(json.dumps(env, indent=2))
        print("counter columns:", sorted(snap))
        print("windows on screen:", bench_win.foreign_windows({os.getpid()}))
        return 0

    out = args.out or os.path.join(ROOT, "out", "bench-runs", datetime.datetime.now().strftime("%Y%m%d-%H%M%S"))
    os.makedirs(out, exist_ok=False)
    print(f"[run] output: {out}", flush=True)
    status = {"ok": False, "sessions": [], "unavailable_counters": counters.unavailable}
    ctx = Context()
    ctx.counters = counters
    ctx.allow_foreign = args.allow_foreign
    state_path = os.path.join(out, "minimized_windows.json")
    try:
        with open(os.path.join(out, "environment.json"), "w", encoding="utf-8") as f:
            json.dump(env, f, indent=2)
        print(f"[run] starting in {args.countdown}s - do not use the PC until it finishes", flush=True)
        time.sleep(args.countdown)
        ctypes.windll.kernel32.SetThreadExecutionState(0x80000003)  # keep display on
        if args.minimize_others:
            subprocess.Popen([sys.executable, os.path.abspath(__file__), "--restore", state_path,
                              "--wait-pid", str(os.getpid())],
                             creationflags=subprocess.CREATE_NO_WINDOW | subprocess.CREATE_NEW_PROCESS_GROUP)
            status["windows_minimized"] = bench_win.minimize_others(state_path)
        ctx.covers = bench_win.Covers()
        bench_win.pump(3)
        on_screen = bench_win.foreign_windows({os.getpid()})
        if on_screen and not args.allow_foreign:
            raise Contaminated(f"before start: other windows on screen: {', '.join(on_screen)}")
        audio_modes = ["muted"] if args.no_audible else ["muted", "audible"]
        for audio in audio_modes:
            for rep in range(1, args.reps + 1):
                order = list(CONFIGS)
                if rep % 2 == 0:
                    order.reverse()  # ABBA: cancels slow drift between configurations
                for config in order:
                    status["sessions"].append(session(ctx, args, out, rep, config, audio))
                    if status["sessions"][-1].get("contaminated"):
                        raise Contaminated("run stopped early: " + status["sessions"][-1]["error"])
        status["ok"] = all(s["ok"] for s in status["sessions"])
    except BaseException as error:
        status["error"] = f"{type(error).__name__}: {error}"
        traceback.print_exc()
    finally:
        if args.minimize_others:
            status["windows_restore"] = bench_win.restore_minimized(state_path)
        ctypes.windll.kernel32.SetThreadExecutionState(0x80000000)
        status["leftover_hosts"] = [p.pid for p in psutil.process_iter(["name"])
                                    if p.info["name"] == "MotivaBenchHost.exe"]
        status["motiva_instances_after"] = [p.pid for p in psutil.process_iter(["name"])
                                            if p.info["name"] == "Motiva.exe"]
        status["finished"] = datetime.datetime.now().isoformat(timespec="seconds")
        save_raw(ctx, out)
        with open(os.path.join(out, "status.json"), "w", encoding="utf-8") as f:
            json.dump(status, f, indent=2)

    if ctx.intervals:
        analysis = subprocess.run([sys.executable, os.path.join(HERE, "analyze.py"), out], timeout=300)
        if analysis.returncode:
            print(f"[run] analysis failed with {analysis.returncode}")
            return 1
    print(f"[run] finished ok={status['ok']} output={out}", flush=True)
    return 0 if status["ok"] else 1


if __name__ == "__main__":
    sys.exit(main())
