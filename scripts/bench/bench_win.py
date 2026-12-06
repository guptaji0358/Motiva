"""Windows helpers for the benchmark: test windows, window inspection, PDH counters."""
import ctypes
import json
import os
import time
from ctypes import wintypes

import psutil
import win32api
import win32con
import win32gui
import win32pdh
import win32process

user32 = ctypes.windll.user32
dwmapi = ctypes.windll.dwmapi
COVER_CLASS = "MotivaBenchCover"
SHELL_CLASSES = {"Progman", "WorkerW", "Shell_TrayWnd", "Shell_SecondaryTrayWnd"}


def make_dpi_aware():
    user32.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))


def pump(seconds):
    """Wait while keeping our test windows responsive."""
    end = time.perf_counter() + seconds
    while True:
        win32gui.PumpWaitingMessages()
        left = end - time.perf_counter()
        if left <= 0:
            return
        time.sleep(min(0.005, left))


def monitor_rects():
    info = win32api.GetMonitorInfo(win32api.MonitorFromPoint((0, 0), win32con.MONITOR_DEFAULTTOPRIMARY))
    return info["Monitor"], info["Work"]


class Covers:
    """Opaque white test windows owned by this process."""

    def __init__(self):
        wc = win32gui.WNDCLASS()
        wc.lpszClassName = COVER_CLASS
        wc.hbrBackground = win32gui.GetStockObject(win32con.WHITE_BRUSH)
        wc.lpfnWndProc = {}
        wc.hInstance = win32api.GetModuleHandle(None)
        win32gui.RegisterClass(wc)
        self.hinstance = wc.hInstance
        self.handles = []

    def open(self, x, y, w, h):
        hwnd = win32gui.CreateWindowEx(win32con.WS_EX_APPWINDOW, COVER_CLASS, "Motiva benchmark cover",
                                       win32con.WS_POPUP, int(x), int(y), int(w), int(h), 0, 0, self.hinstance, None)
        win32gui.ShowWindow(hwnd, win32con.SW_SHOWNOACTIVATE)
        win32gui.SetWindowPos(hwnd, win32con.HWND_TOPMOST, 0, 0, 0, 0,
                              win32con.SWP_NOMOVE | win32con.SWP_NOSIZE | win32con.SWP_NOACTIVATE)
        win32gui.UpdateWindow(hwnd)
        self.handles.append(hwnd)
        pump(0.05)
        return hwnd

    def close_all(self):
        for hwnd in self.handles:
            if win32gui.IsWindow(hwnd):
                win32gui.DestroyWindow(hwnd)
        self.handles = []
        pump(0.05)


def is_cloaked(hwnd):
    value = wintypes.DWORD(0)
    ok = dwmapi.DwmGetWindowAttribute(wintypes.HWND(hwnd), 14, ctypes.byref(value), ctypes.sizeof(value))
    return ok == 0 and value.value != 0


def foreign_windows(own_pids):
    """Windows on screen above the desktop that are not part of the test.

    Only process and class names are recorded (never window titles)."""
    found = []

    def visit(hwnd, _):
        if not win32gui.IsWindowVisible(hwnd) or win32gui.IsIconic(hwnd) or is_cloaked(hwnd):
            return True
        cls = win32gui.GetClassName(hwnd)
        if cls in ("Progman", "WorkerW") and win32gui.FindWindowEx(hwnd, 0, "SHELLDLL_DefView", None):
            return False  # z-order is top to bottom: the rest is behind the desktop
        if cls in SHELL_CLASSES or cls == COVER_CLASS:
            return True
        ex = win32gui.GetWindowLong(hwnd, win32con.GWL_EXSTYLE)
        if ex & (win32con.WS_EX_TRANSPARENT | win32con.WS_EX_TOOLWINDOW):
            return True
        left, top, right, bottom = win32gui.GetWindowRect(hwnd)
        if right - left <= 64 or bottom - top <= 64:
            return True
        pid = win32process.GetWindowThreadProcessId(hwnd)[1]
        if pid in own_pids:
            return True
        try:
            name = psutil.Process(pid).name()
        except psutil.Error:
            name = "?"
        found.append(f"{name}:{cls}")
        return True

    try:
        win32gui.EnumWindows(visit, None)
    except win32gui.error:
        pass  # raised when the callback stops enumeration early
    return sorted(set(found))


def minimize_others(state_path):
    """Minimizes other applications' windows, remembering their placement first."""
    saved = []

    def visit(hwnd, _):
        if (win32gui.IsWindowVisible(hwnd) and not win32gui.IsIconic(hwnd) and not is_cloaked(hwnd)
                and win32gui.GetClassName(hwnd) not in SHELL_CLASSES and win32gui.GetWindowText(hwnd)
                and not win32gui.GetWindowLong(hwnd, win32con.GWL_EXSTYLE) & win32con.WS_EX_TOOLWINDOW):
            placement = win32gui.GetWindowPlacement(hwnd)
            saved.append({"hwnd": hwnd, "pid": win32process.GetWindowThreadProcessId(hwnd)[1],
                          "placement": [placement[0], placement[1], list(placement[2]), list(placement[3]),
                                        list(placement[4])]})
        return True

    win32gui.EnumWindows(visit, None)
    with open(state_path, "w", encoding="utf-8") as f:
        json.dump({"restored": False, "windows": saved}, f)
    for item in saved:
        user32.ShowWindowAsync(item["hwnd"], win32con.SW_SHOWMINNOACTIVE)
    return len(saved)


def restore_minimized(state_path):
    """Puts back the windows recorded by minimize_others. Safe to call twice."""
    if not os.path.exists(state_path):
        return {"restored": 0, "gone": 0, "failed": 0}
    with open(state_path, encoding="utf-8") as f:
        state = json.load(f)
    result = {"restored": 0, "gone": 0, "failed": 0}
    if state.get("restored"):
        return state.get("result", result)
    # Reverse z-order so the previous top window ends up on top again.
    for item in reversed(state["windows"]):
        hwnd = item["hwnd"]
        if not win32gui.IsWindow(hwnd) or win32process.GetWindowThreadProcessId(hwnd)[1] != item["pid"]:
            result["gone"] += 1
            continue
        flags, show, minpos, maxpos, normal = item["placement"]
        try:
            win32gui.SetWindowPlacement(hwnd, (flags, show, tuple(minpos), tuple(maxpos), tuple(normal)))
            time.sleep(0.15)
            result["restored" if not win32gui.IsIconic(hwnd) else "failed"] += 1
        except win32gui.error:
            result["failed"] += 1  # e.g. an elevated window
    state.update(restored=True, result=result)
    with open(state_path, "w", encoding="utf-8") as f:
        json.dump(state, f)
    return result


class LASTINPUTINFO(ctypes.Structure):
    _fields_ = [("cbSize", wintypes.UINT), ("dwTime", wintypes.DWORD)]


def last_input_tick():
    info = LASTINPUTINFO(ctypes.sizeof(LASTINPUTINFO), 0)
    user32.GetLastInputInfo(ctypes.byref(info))
    return info.dwTime


def pixel(x, y):
    dc = user32.GetDC(0)
    value = ctypes.windll.gdi32.GetPixel(dc, int(x), int(y))
    user32.ReleaseDC(0, dc)
    return (value & 255, (value >> 8) & 255, (value >> 16) & 255)


class Counters:
    """Wildcard PDH counters (English names, so localisation does not matter)."""

    PATHS = {
        "gpu_util": r"\GPU Engine(*)\Utilization Percentage",
        "gpu_dedicated": r"\GPU Process Memory(*)\Dedicated Usage",
        "gpu_shared": r"\GPU Process Memory(*)\Shared Usage",
        "proc_cpu": r"\Process(*)\% Processor Time",
        "total_cpu": r"\Processor(_Total)\% Processor Time",
    }

    def __init__(self):
        self.query = win32pdh.OpenQuery()
        self.counters, self.unavailable = {}, {}
        for key, path in self.PATHS.items():
            try:
                self.counters[key] = win32pdh.AddEnglishCounter(self.query, path)
            except Exception as error:  # pywintypes.error
                self.unavailable[key] = str(error)
        self.collect()

    def collect(self):
        """Rate counters cover the time since the previous call."""
        win32pdh.CollectQueryData(self.query)

    def read(self, key):
        if key not in self.counters:
            return None
        try:
            return win32pdh.GetFormattedCounterArray(self.counters[key], win32pdh.PDH_FMT_DOUBLE)
        except Exception:
            return None

    def snapshot(self, app_pid, dwm_pid):
        self.collect()
        out = {}
        engines = self.read("gpu_util")
        if engines is not None:
            sums = {}
            for name, value in engines.items():
                parts = name.split("_")
                if len(parts) < 2 or parts[0] != "pid" or "engtype_" not in name:
                    continue
                pid = int(parts[1])
                engine = name.split("engtype_", 1)[1].lower().replace(" ", "")
                for who in (["app"] if pid == app_pid else ["dwm"] if pid == dwm_pid else []) + ["system"]:
                    sums[(who, engine)] = sums.get((who, engine), 0.0) + value
            for who in ("app", "dwm", "system"):
                out[f"{who}_gpu_3d_pct"] = sums.get((who, "3d"), 0.0)
                out[f"{who}_gpu_videodecode_pct"] = sums.get((who, "videodecode"), 0.0)
                out[f"{who}_gpu_videoprocessing_pct"] = sums.get((who, "videoprocessing"), 0.0)
                out[f"{who}_gpu_copy_pct"] = sums.get((who, "copy"), 0.0)
        for key, column in (("gpu_dedicated", "gpu_dedicated_mb"), ("gpu_shared", "gpu_shared_mb")):
            values = self.read(key)
            if values is not None:
                for who, pid in (("app", app_pid), ("dwm", dwm_pid)):
                    mine = [v for n, v in values.items() if n.startswith(f"pid_{pid}_")]
                    if mine:
                        out[f"{who}_{column}"] = sum(mine) / 2**20
        procs = self.read("proc_cpu")
        if procs is not None and "dwm" in procs:
            out["dwm_cpu_one_core_pct"] = procs["dwm"]
        total = self.read("total_cpu")
        if total:
            out["system_cpu_pct"] = next(iter(total.values()))
        return out
