"""Per-monitor pixel observation: decodes the frame-index barcode (see make_sync_clip.py) from a thin strip of each monitor.

Pure functions (decode_strip, classify) are unit-testable on synthetic arrays; Observer needs real monitors (mss).
A monitor's pixels come from that monitor's own screen rectangle, so these observations ARE distinguishable per monitor
(unlike ETW/DWM counters, which are system-wide and are never used for per-monitor claims here).
"""
import time
import zlib

import numpy as np

GREY, CELLS = 110, 18


def decode_strip(strip):
    """strip: HxWx3|4 uint8 (a few rows of the monitor top). Returns frame index (0..65535) or None."""
    a = np.asarray(strip)[..., :3].astype(np.int16)
    row = a.mean(axis=(0, 2))                       # mean over rows and channels -> W
    ink = np.abs(row - GREY) > 50                   # white (>=160) or black (<=60) cell pixels; grey background excluded
    xs = np.flatnonzero(ink)
    if xs.size < CELLS * 4:
        return None
    x0, x1 = int(xs[0]), int(xs[-1]) + 1
    cell = (x1 - x0) / CELLS
    if cell < 4 or not (row[int(x0 + cell * 0.5)] > 180) or not (row[int(x0 + cell * 17.5)] < 60):
        return None                                  # guards missing: partly hidden, cropped or not our video
    bits = [1 if row[int(x0 + cell * (k + 1.5))] > 128 else 0 for k in range(16)]
    return int("".join(map(str, bits)), 2)


def classify(strip, idx):
    """'frame' (barcode decoded) | 'white' (opaque test cover) | 'black' | 'other' (grey/unknown, e.g. partial/other window)."""
    if idx is not None:
        return "frame"
    a = np.asarray(strip)[..., :3]
    m, s = float(a.mean()), float(a.std())
    if m > 250 and s < 1.5:
        return "white"
    if m < 8 and s < 3:
        return "black"
    return "other"


class Observer:
    """Round-robin strip capture of every monitor. One sample = (t_ns, monitor_index, state, frame_idx, crc)."""

    def __init__(self, monitors, strip_frac=0.045, strip_rows=3):
        import mss
        self.sct = mss.mss()
        self.monitors = monitors
        self.regions = []
        for m in monitors:
            x0, y0, x1, y1 = m["rect"]
            y = y0 + int((y1 - y0) * strip_frac)
            self.regions.append({"left": x0, "top": y, "width": x1 - x0, "height": strip_rows})

    def grab_all(self):
        out = []
        for i, reg in enumerate(self.regions):
            t = time.perf_counter_ns()
            shot = self.sct.grab(reg)
            arr = np.frombuffer(bytes(shot.raw), np.uint8).reshape(shot.height, shot.width, 4)
            idx = decode_strip(arr)
            out.append((t, i, classify(arr, idx), idx, zlib.crc32(arr.tobytes())))
        return out

    def close(self):
        self.sct.close()


def summarize(samples, mon, t_from=None, t_to=None):
    """Per-monitor stats over [t_from, t_to] ns: counts by state, distinct frame indices, frozen/black flags."""
    s = [x for x in samples if x[1] == mon and (t_from is None or x[0] >= t_from) and (t_to is None or x[0] <= t_to)]
    if not s:
        return {"samples": 0}
    states = [x[2] for x in s]
    idxs = [x[3] for x in s if x[3] is not None]
    span = max((s[-1][0] - s[0][0]) / 1e9, 1e-9)
    return {"samples": len(s), "frame": states.count("frame"), "white": states.count("white"),
            "black": states.count("black"), "other": states.count("other"),
            "distinct_frames": len(set(idxs)), "distinct_per_s": len(set(idxs)) / span,
            "first_idx": idxs[0] if idxs else None, "last_idx": idxs[-1] if idxs else None,
            "backwards_steps": sum(1 for a, b in zip(idxs, idxs[1:]) if 0 < a - b < 30000)}


def paired_sync(samples, mon_a, mon_b, t_from=None, t_to=None, max_skew_ms=8.0):
    """Frame-index difference between near-simultaneous captures of two monitors (clone playback => ~0)."""
    a = [x for x in samples if x[1] == mon_a and x[3] is not None and (t_from is None or x[0] >= t_from) and (t_to is None or x[0] <= t_to)]
    b = [x for x in samples if x[1] == mon_b and x[3] is not None and (t_from is None or x[0] >= t_from) and (t_to is None or x[0] <= t_to)]
    diffs, j = [], 0
    for x in a:
        while j + 1 < len(b) and abs(b[j + 1][0] - x[0]) <= abs(b[j][0] - x[0]):
            j += 1
        if b and abs(b[j][0] - x[0]) / 1e6 <= max_skew_ms:
            diffs.append(x[3] - b[j][3])
    if not diffs:
        return {"pairs": 0}
    d = np.abs(np.array(diffs))
    return {"pairs": len(diffs), "max_abs_diff": int(d.max()), "p95_abs_diff": float(np.percentile(d, 95)),
            "within_2_frames_pct": float((d <= 2).mean() * 100)}
