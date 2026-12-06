"""Verified window-restoration safety for benchmark sessions (test harness only; never touches Motiva itself).

- Records placement / minimized / maximized state / z-order of every user window BEFORE anything is changed,
  persisted to a journal file (so an out-of-process watchdog can finish the job if this process dies).
- Only ever minimizes (SW_SHOWMINNOACTIVE) and restores; it never closes, destroys or moves-by-hand a foreign window.
- Restoration is VERIFIED by re-reading IsIconic / IsZoomed / GetWindowRect, retried, and reported per window.
- Cleanup runs on normal exit, exceptions, KeyboardInterrupt, CTRL_BREAK/SIGTERM, atexit and (watchdog) hard kill.
"""
import argparse
import atexit
import ctypes
import json
import os
import signal
import subprocess
import sys
import time

import psutil
import win32api
import win32con
import win32gui
import win32process

user32 = ctypes.windll.user32
dwmapi = ctypes.windll.dwmapi
SHELL_CLASSES = {"Progman", "WorkerW", "Shell_TrayWnd", "Shell_SecondaryTrayWnd"}
TOL = 3  # px tolerance when comparing rectangles


def make_dpi_aware():
    user32.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))


def _cloaked(hwnd):
    v = ctypes.c_uint(0)
    return dwmapi.DwmGetWindowAttribute(ctypes.c_void_p(hwnd), 14, ctypes.byref(v), 4) == 0 and v.value != 0


def _exe(pid):
    try:
        return psutil.Process(pid).name()
    except psutil.Error:
        return "?"


def snapshot_windows(exclude_pids=(), only_pids=None):
    """User-visible top-level windows (including already-minimized ones), in z-order (top first). No titles stored."""
    out, fg = [], win32gui.GetForegroundWindow()

    def visit(hwnd, _):
        if not win32gui.IsWindowVisible(hwnd) or _cloaked(hwnd):
            return True
        cls = win32gui.GetClassName(hwnd)
        if cls in SHELL_CLASSES or not win32gui.GetWindowText(hwnd):
            return True
        if win32gui.GetWindowLong(hwnd, win32con.GWL_EXSTYLE) & win32con.WS_EX_TOOLWINDOW:
            return True
        pid = win32process.GetWindowThreadProcessId(hwnd)[1]
        if pid in exclude_pids or (only_pids is not None and pid not in only_pids):
            return True
        pl = win32gui.GetWindowPlacement(hwnd)
        out.append({"hwnd": hwnd, "pid": pid, "exe": _exe(pid), "cls": cls, "z": len(out),
                    "foreground": hwnd == fg, "iconic": bool(win32gui.IsIconic(hwnd)),
                    "zoomed": bool(user32.IsZoomed(hwnd)), "rect": list(win32gui.GetWindowRect(hwnd)),
                    "placement": [pl[0], pl[1], list(pl[2]), list(pl[3]), list(pl[4])],
                    "create_time": psutil.Process(pid).create_time() if psutil.pid_exists(pid) else 0})
        return True

    win32gui.EnumWindows(visit, None)
    return out


def _write(path, obj):
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump(obj, f, indent=1)
        f.flush()
        os.fsync(f.fileno())
    os.replace(tmp, path)


def _same_window(item):
    hwnd = item["hwnd"]
    if not win32gui.IsWindow(hwnd):
        return False
    pid = win32process.GetWindowThreadProcessId(hwnd)[1]
    return pid == item["pid"] and abs(psutil.Process(pid).create_time() - item["create_time"]) < 1.0


def _state_of(item):
    """Current state compared against the snapshot -> (status, detail)."""
    if not _same_window(item):
        return "gone", ""
    if win32gui.IsIconic(item["hwnd"]) and not item["iconic"]:
        return "STILL_MINIMIZED", ""
    if bool(user32.IsZoomed(item["hwnd"])) != item["zoomed"]:
        return "DISPLACED", "maximized state differs"
    if item["iconic"]:
        return ("ok", "") if win32gui.IsIconic(item["hwnd"]) else ("DISPLACED", "was minimized, now restored")
    now, was = win32gui.GetWindowRect(item["hwnd"]), item["rect"]
    if any(abs(a - b) > TOL for a, b in zip(now, was)):
        return "DISPLACED", f"rect {list(now)} != {was}"
    return "ok", ""


def verify(journal_path):
    """Independent verification pass (no changes made). Returns {'clean': bool, 'windows': [...]}."""
    j = json.load(open(journal_path, encoding="utf-8"))
    res = []
    for item in j["snapshot"]:
        st, detail = _state_of(item)
        res.append({"exe": item["exe"], "cls": item["cls"], "hwnd": item["hwnd"], "status": st, "detail": detail,
                    "was_iconic": item["iconic"], "was_zoomed": item["zoomed"]})
    return {"clean": all(r["status"] in ("ok", "gone") for r in res), "windows": res}


def restore(journal_path, attempts=3):
    """Restores windows this session minimized, then verifies. Safe to call repeatedly / from several processes."""
    j = json.load(open(journal_path, encoding="utf-8"))
    mine = set(j.get("minimized", []))
    for attempt in range(attempts):
        for item in reversed(j["snapshot"]):  # bottom of z-order first -> original top window ends on top
            if item["hwnd"] not in mine or not _same_window(item) or not win32gui.IsIconic(item["hwnd"]):
                continue
            try:
                win32gui.SetWindowPlacement(item["hwnd"], tuple([item["placement"][0], item["placement"][1],
                                                                 tuple(item["placement"][2]),
                                                                 tuple(item["placement"][3]),
                                                                 tuple(item["placement"][4])]))
            except win32gui.error:
                pass  # e.g. elevated window; reported by verify
        deadline = time.time() + 2.0
        while time.time() < deadline:
            v = verify(journal_path)
            if v["clean"]:
                break
            time.sleep(0.2)
        if v["clean"]:
            break
    fg = next((i for i in j["snapshot"] if i["foreground"]), None)
    fg_ok = None
    if fg and _same_window(fg):
        try:
            win32gui.SetForegroundWindow(fg["hwnd"])
        except win32gui.error:
            pass
        fg_ok = win32gui.GetForegroundWindow() == fg["hwnd"]
    v["foreground_restored"] = fg_ok
    # z-order of the windows we touched should equal the recorded order
    order_now = [w["hwnd"] for w in snapshot_windows(only_pids={i["pid"] for i in j["snapshot"]})]
    order_then = [i["hwnd"] for i in j["snapshot"] if _same_window(i)]
    v["zorder_matches"] = [h for h in order_now if h in order_then] == order_then
    j.update(restored=True, restore_result=v, restored_at=time.time())
    _write(journal_path, j)
    return v


class SafeSession:
    def __init__(self, journal_path, only_pids=None, exclude_pids=()):
        self.path, self.only, self.excl = journal_path, only_pids, set(exclude_pids) | {os.getpid()}
        self.result, self._active = None, False
        self.watchdog = None

    def __enter__(self):
        make_dpi_aware()
        snap = snapshot_windows(self.excl, self.only)
        to_min = [i["hwnd"] for i in snap if not i["iconic"]]
        _write(self.path, {"owner_pid": os.getpid(), "started": time.time(), "snapshot": snap, "minimized": to_min,
                           "restored": False})  # journal exists BEFORE the first window is touched
        self.watchdog = subprocess.Popen([sys.executable, os.path.abspath(__file__), "--watchdog", self.path,
                                          "--wait-pid", str(os.getpid())],
                                         creationflags=subprocess.CREATE_NO_WINDOW | subprocess.CREATE_NEW_PROCESS_GROUP)
        self._active = True
        atexit.register(self._cleanup)
        for sig in (signal.SIGINT, signal.SIGTERM, getattr(signal, "SIGBREAK", signal.SIGTERM)):
            signal.signal(sig, self._on_signal)
        for hwnd in to_min:
            user32.ShowWindowAsync(hwnd, win32con.SW_SHOWMINNOACTIVE)
        time.sleep(1.0)
        self.minimized = len(to_min)
        return self

    def _on_signal(self, signum, frame):
        self._cleanup()
        raise KeyboardInterrupt(f"signal {signum}")

    def _cleanup(self):
        if self._active:
            self._active = False
            self.result = restore(self.path)

    def __exit__(self, *exc):
        self._cleanup()
        return False


def watchdog(path, wait_pid):
    """Separate process: if the owner dies without restoring, finish the job."""
    while psutil.pid_exists(wait_pid):
        time.sleep(0.5)
    time.sleep(1.5)
    j = json.load(open(path, encoding="utf-8"))
    if not j.get("restored"):
        restore(path)
        j = json.load(open(path, encoding="utf-8"))
        j["restored_by"] = "watchdog"
        _write(path, j)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--watchdog")
    ap.add_argument("--wait-pid", type=int)
    ap.add_argument("--verify")
    a = ap.parse_args()
    make_dpi_aware()
    if a.watchdog:
        watchdog(a.watchdog, a.wait_pid)
    elif a.verify:
        print(json.dumps(verify(a.verify), indent=1))
