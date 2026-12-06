"""Shared helpers for the four-area validation suite (reuses scripts/bench modules; read-only w.r.t. the app)."""
import ctypes
import json
import os
import sys
import time
from ctypes import wintypes

HERE = os.path.dirname(os.path.abspath(__file__))
BENCH = os.path.dirname(HERE)
ROOT = os.path.dirname(os.path.dirname(BENCH))
sys.path.insert(0, BENCH)

import psutil  # noqa: E402
import win32pdh  # noqa: E402

import bench_win  # noqa: E402
from bench_host_client import Host  # noqa: E402

HOST_EXE = os.path.join(ROOT, "out", "bench-build", "MotivaBenchHost.exe")
QT_BIN = r"C:\Qt\6.12.1\mingw_64\bin"


class Ctx:
    """Minimal stand-in for run_benchmarks.Context used by bench_scenarios."""

    def __init__(self):
        self.samples, self.intervals, self.latency, self.probes, self.verifications = [], [], [], [], []
        self.own_pid = os.getpid()
        self.tag = {}
        self.allow_foreign = False
        self.counters = bench_win.Counters()
        self.covers = bench_win.Covers()
        self.host = None
        self.dwm_pid = next(p.pid for p in psutil.process_iter(["name"]) if p.info["name"] == "dwm.exe")


def start_host(ctx, video, config, muted, volume, log):
    host = Host(HOST_EXE, video, config, muted, volume, log, QT_BIN)
    ctx.host = host
    ready = host.wait_for("ready", 60)
    host.clock_check()
    return host, ready


def run_dir():
    return open(os.path.join(ROOT, "out", ".validation_dir")).read().strip()


# ---- DWM composition statistics (what the compositor really composed / displayed; no elevation needed)
class UNSIGNED_RATIO(ctypes.Structure):
    _pack_ = 1
    _fields_ = [("n", wintypes.DWORD), ("d", wintypes.DWORD)]


class DWM_TIMING(ctypes.Structure):
    _pack_ = 1  # dwmapi.h uses pshpack1.h
    _fields_ = [("cbSize", wintypes.ULONG), ("rateRefresh", UNSIGNED_RATIO), ("qpcRefreshPeriod", ctypes.c_ulonglong),
                ("rateCompose", UNSIGNED_RATIO), ("qpcVBlank", ctypes.c_ulonglong), ("cRefresh", ctypes.c_ulonglong),
                ("cDXRefresh", wintypes.UINT), ("qpcCompose", ctypes.c_ulonglong), ("cFrame", ctypes.c_ulonglong),
                ("cDXPresent", wintypes.UINT), ("cRefreshFrame", ctypes.c_ulonglong),
                ("cFrameSubmitted", ctypes.c_ulonglong), ("cDXPresentSubmitted", wintypes.UINT),
                ("cFrameConfirmed", ctypes.c_ulonglong), ("cDXPresentConfirmed", wintypes.UINT),
                ("cRefreshConfirmed", ctypes.c_ulonglong), ("cDXRefreshConfirmed", wintypes.UINT),
                ("cFramesLate", ctypes.c_ulonglong), ("cFramesOutstanding", wintypes.UINT),
                ("cFrameDisplayed", ctypes.c_ulonglong), ("qpcFrameDisplayed", ctypes.c_ulonglong),
                ("cRefreshFrameDisplayed", ctypes.c_ulonglong), ("cFrameComplete", ctypes.c_ulonglong),
                ("qpcFrameComplete", ctypes.c_ulonglong), ("cFramePending", ctypes.c_ulonglong),
                ("qpcFramePending", ctypes.c_ulonglong), ("cFramesDisplayed", ctypes.c_ulonglong),
                ("cFramesComplete", ctypes.c_ulonglong), ("cFramesPending", ctypes.c_ulonglong),
                ("cFramesAvailable", ctypes.c_ulonglong), ("cFramesDropped", ctypes.c_ulonglong),
                ("cFramesMissed", ctypes.c_ulonglong), ("cRefreshNextDisplayed", ctypes.c_ulonglong),
                ("cRefreshNextPresented", ctypes.c_ulonglong), ("cRefreshesDisplayed", ctypes.c_ulonglong),
                ("cRefreshesPresented", ctypes.c_ulonglong), ("cRefreshStarted", ctypes.c_ulonglong),
                ("cPixelsReceived", ctypes.c_ulonglong), ("cPixelsDrawn", ctypes.c_ulonglong),
                ("cBuffersEmpty", ctypes.c_ulonglong)]


def dwm_timing():
    t = DWM_TIMING()
    t.cbSize = ctypes.sizeof(DWM_TIMING)
    hr = ctypes.windll.dwmapi.DwmGetCompositionTimingInfo(None, ctypes.byref(t))
    if hr:
        raise OSError(f"DwmGetCompositionTimingInfo hr=0x{hr & 0xffffffff:08x}")
    return {k: getattr(t, k) for k in ("cRefresh", "cFrame", "cDXPresent", "cFrameDisplayed", "cFramesDisplayed",
                                       "cFramesDropped", "cFramesMissed", "cFramesLate", "cPixelsDrawn")}


# ---- RAPL / Energy Meter power sampler
class Power:
    PATHS = {"pkg_mw": r"\Energy Meter(RAPL_Package0_PKG)\Power", "pp0_mw": r"\Energy Meter(RAPL_Package0_PP0)\Power",
             "pp1_mw": r"\Energy Meter(RAPL_Package0_PP1)\Power", "dram_mw": r"\Energy Meter(RAPL_Package0_DRAM)\Power",
             "pkg_energy": r"\Energy Meter(RAPL_Package0_PKG)\Energy"}

    def __init__(self):
        self.q = win32pdh.OpenQuery()
        self.c = {k: win32pdh.AddEnglishCounter(self.q, p) for k, p in self.PATHS.items()}
        win32pdh.CollectQueryData(self.q)

    def read(self):
        win32pdh.CollectQueryData(self.q)
        out = {"t_ns": time.perf_counter_ns()}
        for k, h in self.c.items():
            out[k] = win32pdh.GetFormattedCounterValue(h, win32pdh.PDH_FMT_DOUBLE)[1]
        return out


def save_json(path, obj):
    with open(path, "w", encoding="utf-8") as f:
        json.dump(obj, f, indent=2, default=str)
