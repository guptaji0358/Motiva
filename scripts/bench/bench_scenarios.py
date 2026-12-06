"""Scenario definitions and measurement procedures."""
import time

import psutil
import win32con
import win32gui

from bench_win import foreign_windows, last_input_tick, monitor_rects, pixel, pump

STEADY = ["visible", "small_window", "multiple_small", "half_covered", "fully_covered"]
RESTORE = ["restore_minimize", "restore_move"]
COUNTER_KEYS = ["decoded", "conversions", "presents", "uploads", "shadedPixels", "occlusionChanges", "positionMs"]


def open_scenario(covers, name):
    (left, top, right, bottom), _ = monitor_rects()
    w, h = right - left, bottom - top
    if name == "small_window":
        covers.open(left + w * 0.10, top + h * 0.10, w * 0.20, h * 0.20)
    elif name == "multiple_small":
        for fx, fy in ((0.08, 0.10), (0.40, 0.35), (0.70, 0.60)):
            covers.open(left + w * fx, top + h * fy, w * 0.20, h * 0.22)
    elif name == "half_covered":
        covers.open(left, top, w // 2, h)
    elif name == "fully_covered":
        covers.open(left, top, w, h)


class Contaminated(RuntimeError):
    """Another application's window is on screen, so the scenario is not what it claims to be."""


def require_clean(ctx, where):
    found = foreign_windows({ctx.host.proc.pid, ctx.own_pid})
    if found and not ctx.allow_foreign:
        raise Contaminated(f"{where}: other windows on screen: {', '.join(found)}")
    return found


class Meter:
    """One measured interval: 1 s samples of process/system counters plus host counter deltas."""

    def __init__(self, ctx):
        self.ctx = ctx

    def run(self, scenario, seconds, activity=None):
        ctx, host = self.ctx, self.ctx.host
        proc = psutil.Process(host.proc.pid)
        cores = psutil.cpu_count()
        own = {host.proc.pid, ctx.own_pid}
        foreign = set(foreign_windows(own))
        input_before = last_input_tick()
        start = host.fresh_sample()
        ctx.counters.collect()
        cpu_prev, t_prev = sum(proc.cpu_times()[:2]), time.perf_counter()
        t_start, cpu_start = t_prev, cpu_prev
        samples, states = [], []
        for index in range(int(seconds)):
            deadline = t_start + index + 1
            while time.perf_counter() < deadline:
                if activity:
                    activity()
                else:
                    pump(min(0.1, max(0.0, deadline - time.perf_counter())))
                for message in host.drain():
                    if message["type"] == "sample":
                        states.append((message["covered"], message["clipRects"], message["playbackMode"],
                                       message["decoderPlaying"]))
            now, cpu = time.perf_counter(), sum(proc.cpu_times()[:2])
            mem = proc.memory_info()
            row = {"t_ns": time.perf_counter_ns(), "interval_s": now - t_prev,
                   "app_cpu_one_core_pct": 100 * (cpu - cpu_prev) / (now - t_prev),
                   "app_cpu_total_pct": 100 * (cpu - cpu_prev) / (now - t_prev) / cores,
                   "working_set_mb": mem.rss / 2**20, "private_mb": mem.private / 2**20}
            row.update(ctx.counters.snapshot(host.proc.pid, ctx.dwm_pid))
            row.update(ctx.tag, scenario=scenario, index=index)
            samples.append(row)
            cpu_prev, t_prev = cpu, now
        end = host.fresh_sample()
        foreign |= set(foreign_windows(own))
        elapsed = (end["t"] - start["t"]) / 1e9
        interval = dict(ctx.tag, scenario=scenario, start_ns=start["t"], end_ns=end["t"], seconds=elapsed,
                        app_cpu_one_core_pct=100 * (cpu_prev - cpu_start) / (t_prev - t_start),
                        user_input=last_input_tick() != input_before, foreign_windows=";".join(sorted(foreign)))
        for key in COUNTER_KEYS:
            interval["delta_" + key] = end[key] - start[key]
        interval["covered_fraction"] = sum(s[0] > 0 for s in states) / max(1, len(states))
        interval["max_clip_rects"] = max((s[1] for s in states), default=0)
        interval["playback_modes"] = ";".join(str(m) for m in sorted({s[2] for s in states}))
        interval["decoder_playing_fraction"] = sum(bool(s[3]) for s in states) / max(1, len(states))
        ctx.samples.extend(samples)
        ctx.intervals.append(interval)
        if foreign and not ctx.allow_foreign:
            raise Contaminated(f"{scenario}: other windows on screen: {', '.join(sorted(foreign))}")
        return interval


def steady(ctx, scenario, settle, seconds):
    require_clean(ctx, scenario)
    open_scenario(ctx.covers, scenario)
    pump(settle)  # longer than the 2 s decoder-suspend grace period
    ctx.host.send("probe 200")
    probe = ctx.host.wait_for("probe", 60)
    ctx.probes.extend(dict(ctx.tag, scenario=scenario, i=i, microseconds=us, covered=probe["covered"],
                           clip_rects=probe["clipRects"]) for i, us in enumerate(probe["microseconds"]))
    Meter(ctx).run(scenario, seconds)
    ctx.covers.close_all()
    pump(1.5)


def restoration(ctx, kind, trials):
    """Time from the uncovering call to the next Present, per trial."""
    (left, top, right, bottom), _ = monitor_rects()
    w, h = right - left, bottom - top
    hwnd = ctx.covers.open(left, top, w, h)
    host = ctx.host
    flags = win32con.SWP_NOSIZE | win32con.SWP_NOACTIVATE | win32con.SWP_NOZORDER
    for trial in range(trials):
        if kind == "restore_minimize":
            win32gui.ShowWindow(hwnd, win32con.SW_RESTORE)
        else:
            win32gui.SetWindowPos(hwnd, 0, left, top, 0, 0, flags)
        pump(3.5)
        host.send("fast")
        host.wait_for("ack", 5)
        pump(0.1)
        host.drain()
        before = dict(host.last)
        t0 = time.perf_counter_ns()
        if kind == "restore_minimize":
            win32gui.ShowWindow(hwnd, win32con.SW_MINIMIZE)
        else:
            win32gui.SetWindowPos(hwnd, 0, right + 50, top, 0, 0, flags)
        events = []
        end = time.perf_counter() + 1.5
        while time.perf_counter() < end:
            pump(0.01)
            events += [m for m in host.drain() if m["type"] == "fast"]
        presented = [m for m in events if m["t"] >= t0 and m["presents"] > before["presents"]]
        second = [m for m in presented if m["presents"] > before["presents"] + 1]
        revealed = [m for m in events if m["t"] >= t0 and m["covered"] == 0 and before["covered"] > 0]
        rgb = pixel(left + w / 2, top + h / 2)
        foreign = require_clean(ctx, f"{kind} trial {trial}")

        def ms(found):
            return (found[0]["t"] - t0) / 1e6 if found else None

        ctx.latency.append(dict(ctx.tag, scenario=kind, trial=trial, t0_ns=t0, foreign_windows=";".join(foreign),
                                covered_before=before["covered"], mode_before=before["playbackMode"],
                                decoder_playing_before=before["decoderPlaying"],
                                first_present_ms=ms(presented), second_present_ms=ms(second),
                                uncover_detected_ms=ms(revealed),
                                cover_gone_from_screen=rgb != (255, 255, 255), pixel_rgb=str(rgb)))
        host.send("slow")
        host.wait_for("ack", 5)
    ctx.covers.close_all()
    pump(1.5)


def rapid(ctx, seconds):
    """Cover and uncover the whole monitor about four times a second."""
    (left, top, right, bottom), _ = monitor_rects()
    hwnd = ctx.covers.open(left, top, right - left, bottom - top)
    flags = win32con.SWP_NOSIZE | win32con.SWP_NOACTIVATE | win32con.SWP_NOZORDER
    state = {"covered": True, "toggles": 0}

    def toggle():
        state["covered"] = not state["covered"]
        state["toggles"] += 1
        win32gui.SetWindowPos(hwnd, 0, left if state["covered"] else right + 50, top, 0, 0, flags)
        pump(0.125)

    interval = Meter(ctx).run("rapid_cover_uncover", seconds, activity=toggle)
    interval["toggles"] = state["toggles"]
    ctx.covers.close_all()
    pump(1.5)


def verify_restored(ctx):
    """After all covering: visible, decoder running, frames still advancing."""
    pump(2.0)
    a = ctx.host.fresh_sample()
    pump(2.0)
    b = ctx.host.fresh_sample()
    result = dict(ctx.tag, covered=b["covered"], playback_mode=b["playbackMode"],
                  decoder_playing=b["decoderPlaying"], presents_in_2s=b["presents"] - a["presents"],
                  decoded_in_2s=b["decoded"] - a["decoded"])
    result["ok"] = (b["covered"] == 0 and b["playbackMode"] == 0 and b["decoderPlaying"]
                    and result["presents_in_2s"] > 0)
    ctx.verifications.append(result)
    return result["ok"]
