"""Test 1: what reaches the display. Compares the app's own Present count with the compositor's (DWM) frame counters
and with captured desktop pixels, while visible / half / fully covered, and times uncover -> first correct frame.

Limits (recorded in the report): no ETW/PresentMon (not elevated, no PresentMon CLI), so scan-out is not observed;
screen capture reads the DWM-composed desktop, DwmGetCompositionTimingInfo is the compositor's own counters.
"""
import argparse
import csv
import time
import zlib

import vcommon  # noqa: F401  (sets sys.path)
import mss
import numpy as np
import win32con
import win32gui

import bench_win
from bench_scenarios import open_scenario, require_clean
from vcommon import Ctx, dwm_timing, run_dir, save_json, start_host

REGION = {"left": 880, "top": 460, "width": 160, "height": 160}  # centre of the 1920x1080 desktop (wallpaper only)


def classify(img):
    a = np.asarray(img)[..., :3]
    m, s = float(a.mean()), float(a.std())
    if m > 250 and s < 1.5:
        return "white"      # the opaque test cover
    if m < 8 and s < 3:
        return "black"
    return "wallpaper"


def grab(sct):
    t = time.perf_counter_ns()
    shot = sct.grab(REGION)
    raw = bytes(shot.raw)
    return t, classify(np.frombuffer(raw, np.uint8).reshape(shot.height, shot.width, 4)), zlib.crc32(raw)


def steady(ctx, sct, scenario, settle, seconds, rows):
    require_clean(ctx, scenario)
    open_scenario(ctx.covers, scenario)
    bench_win.pump(settle)
    h0 = ctx.host.fresh_sample()
    d0 = dwm_timing()
    caps = []
    end = time.perf_counter() + seconds
    while time.perf_counter() < end:
        caps.append(grab(sct))
        bench_win.pump(0.004)
    d1 = dwm_timing()
    h1 = ctx.host.fresh_sample()
    dt = (h1["t"] - h0["t"]) / 1e9
    states = [c[1] for c in caps]
    crcs = [c[2] for c in caps]
    changes = sum(1 for a, b in zip(crcs, crcs[1:]) if a != b)
    span = (caps[-1][0] - caps[0][0]) / 1e9
    rows.append({"config": ctx.tag["config"], "scenario": scenario, "seconds": round(dt, 2),
                 "app_presents_per_s": (h1["presents"] - h0["presents"]) / dt,
                 "app_decoded_per_s": (h1["decoded"] - h0["decoded"]) / dt,
                 "dwm_frames_per_s": (d1["cFrame"] - d0["cFrame"]) / dt,
                 "dwm_dxpresent_per_s": (d1["cDXPresent"] - d0["cDXPresent"]) / dt,
                 "dwm_frames_dropped": d1["cFramesDropped"] - d0["cFramesDropped"],
                 "dwm_frames_missed": d1["cFramesMissed"] - d0["cFramesMissed"],
                 "captures": len(caps), "capture_rate_hz": len(caps) / span,
                 "distinct_pixel_changes_per_s": changes / span,
                 "black_captures": states.count("black"), "white_captures": states.count("white"),
                 "wallpaper_captures": states.count("wallpaper"), "covered_flag_mean": h1["covered"],
                 "playback_mode": h1["playbackMode"], "decoder_playing": h1["decoderPlaying"]})
    ctx.covers.close_all()
    bench_win.pump(1.5)


def restoration(ctx, sct, kind, trials, rows, samples):
    (left, top, right, bottom), _ = bench_win.monitor_rects()
    w, h = right - left, bottom - top
    flags = win32con.SWP_NOSIZE | win32con.SWP_NOACTIVATE | win32con.SWP_NOZORDER
    for trial in range(trials):
        require_clean(ctx, f"{kind} trial {trial}")
        pre = []
        for _ in range(30):                       # frames shown before covering (stale reference)
            pre.append(grab(sct)[2])
            bench_win.pump(0.02)
        hwnd = ctx.covers.open(left, top, w, h)
        bench_win.pump(3.5)                       # decoder suspended
        ctx.host.send("fast"); ctx.host.wait_for("ack", 5); bench_win.pump(0.1); ctx.host.drain()
        before = dict(ctx.host.last)
        d0 = dwm_timing()
        t0 = time.perf_counter_ns()
        if kind == "restore_minimize":
            win32gui.ShowWindow(hwnd, win32con.SW_MINIMIZE)
        else:
            win32gui.SetWindowPos(hwnd, 0, right + 50, top, 0, 0, flags)
        caps, events = [], []
        end = time.perf_counter() + 1.5
        while time.perf_counter() < end:
            caps.append(grab(sct))
            events += [m for m in ctx.host.drain() if m["type"] == "fast"]
        d1 = dwm_timing()
        stale = set(pre[-10:])
        first_nonwhite = next((c for c in caps if c[0] >= t0 and c[1] != "white"), None)
        first_wall = next((c for c in caps if c[0] >= t0 and c[1] == "wallpaper"), None)
        first_advancing = next((c for c in caps if first_wall and c[0] > first_wall[0] and c[1] == "wallpaper"
                                and c[2] != first_wall[2]), None)  # picture differs from the first revealed one
        after = [c for c in caps if first_wall and c[0] >= first_wall[0]]
        black_after_cover = sum(1 for c in caps if c[0] >= t0 and c[1] == "black")
        white_after_wall = sum(1 for c in after if c[1] == "white")
        black_after_wall = sum(1 for c in after if c[1] == "black")
        pres = next((m for m in events if m["t"] >= t0 and m["presents"] > before["presents"]), None)
        ms = lambda c: None if c is None else (c[0] - t0) / 1e6
        rows.append({"config": ctx.tag["config"], "kind": kind, "trial": trial,
                     "app_first_present_ms": None if pres is None else (pres["t"] - t0) / 1e6,
                     "first_noncover_pixels_ms": ms(first_nonwhite), "first_wallpaper_ms": ms(first_wall),
                     "first_advancing_frame_ms": ms(first_advancing),
                     "first_wallpaper_matches_pre_cover_frame": bool(first_wall and first_wall[2] in stale),
                     "black_captures_after_uncover": black_after_cover, "black_after_first_wallpaper": black_after_wall,
                     "white_after_first_wallpaper": white_after_wall,
                     "dwm_frames_in_window": d1["cFrame"] - d0["cFrame"], "captures": len(caps)})
        samples.extend({"config": ctx.tag["config"], "kind": kind, "trial": trial, "t_ms": (c[0] - t0) / 1e6,
                        "state": c[1], "crc": c[2]} for c in caps)
        ctx.host.send("slow"); ctx.host.wait_for("ack", 5)
        ctx.covers.close_all()
        bench_win.pump(1.0)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--video", required=True)
    ap.add_argument("--trials", type=int, default=10)
    ap.add_argument("--seconds", type=int, default=10)
    ap.add_argument("--configs", default="optimized,baseline")
    a = ap.parse_args()
    bench_win.make_dpi_aware()
    out = run_dir()
    ctx = Ctx()
    steady_rows, rest_rows, samples = [], [], []
    status = []
    with mss.mss() as sct:
        for config in a.configs.split(","):
            ctx.tag = {"config": config}
            print(f"[t1] session {config}", flush=True)
            host, ready = start_host(ctx, a.video, config, True, 0, f"{out}/t1_host_{config}.log")
            rec = {"config": config, "ready": ready, "ok": False}
            try:
                bench_win.pump(5)
                for sc in ("visible", "half_covered", "fully_covered", "visible"):
                    print(f"  steady {sc}", flush=True)
                    steady(ctx, sct, sc, 4.0, a.seconds, steady_rows)
                for kind in ("restore_minimize", "restore_move"):
                    print(f"  {kind} x{a.trials}", flush=True)
                    restoration(ctx, sct, kind, a.trials, rest_rows, samples)
                rec["ok"] = True
            except Exception as e:  # noqa: BLE001
                rec["error"] = f"{type(e).__name__}: {e}"
                print("ERROR", rec["error"], flush=True)
            finally:
                ctx.covers.close_all()
                rec["exit"] = host.close()
                status.append(rec)
                for name, rows in (("steady", steady_rows), ("restore", rest_rows), ("capture_samples", samples)):
                    if rows:
                        with open(f"{out}/t1_{name}.csv", "w", newline="") as f:
                            wr = csv.DictWriter(f, fieldnames=list(rows[0]))
                            wr.writeheader(); wr.writerows(rows)
                save_json(f"{out}/t1_status.json", status)
            if "error" in rec and "windows on screen" in rec["error"]:
                break
    print("[t1] done", all(s["ok"] for s in status), flush=True)
    return 0 if all(s["ok"] for s in status) else 1


if __name__ == "__main__":
    raise SystemExit(main())
