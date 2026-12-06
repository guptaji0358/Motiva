"""Monitor enumeration and preflight for the physical multi-monitor validation (read-only; touches nothing).

Physical-display gate: the run is only allowed when >= 2 ACTIVE, EXTENDED (distinct, non-overlapping) desktop
monitors are attached and none of them looks virtual/indirect. Everything here only reads display state.
"""
import ctypes
import json
import re
from ctypes import wintypes

user32 = ctypes.windll.user32
shcore = ctypes.windll.shcore
user32.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))  # per-monitor v2: physical pixels, like Motiva

VIRTUAL_HINTS = re.compile(r"(indirect|virtual|idd|spacedesk|duet|deskreen|parsec|usbmmidd|rdp|remote|"
                           r"citrix|vmware|hyper-v|basic display|miracast|wireless)", re.I)


class MONITORINFOEXW(ctypes.Structure):
    _fields_ = [("cbSize", wintypes.DWORD), ("rcMonitor", wintypes.RECT), ("rcWork", wintypes.RECT),
                ("dwFlags", wintypes.DWORD), ("szDevice", wintypes.WCHAR * 32)]


class DISPLAY_DEVICEW(ctypes.Structure):
    _fields_ = [("cb", wintypes.DWORD), ("DeviceName", wintypes.WCHAR * 32), ("DeviceString", wintypes.WCHAR * 128),
                ("StateFlags", wintypes.DWORD), ("DeviceID", wintypes.WCHAR * 128), ("DeviceKey", wintypes.WCHAR * 128)]


class DEVMODEW(ctypes.Structure):
    _fields_ = [("dmDeviceName", wintypes.WCHAR * 32), ("dmSpecVersion", wintypes.WORD), ("dmDriverVersion", wintypes.WORD),
                ("dmSize", wintypes.WORD), ("dmDriverExtra", wintypes.WORD), ("dmFields", wintypes.DWORD),
                ("dmPositionX", wintypes.LONG), ("dmPositionY", wintypes.LONG), ("dmDisplayOrientation", wintypes.DWORD),
                ("dmDisplayFixedOutput", wintypes.DWORD), ("dmColor", ctypes.c_short), ("dmDuplex", ctypes.c_short),
                ("dmYResolution", ctypes.c_short), ("dmTTOption", ctypes.c_short), ("dmCollate", ctypes.c_short),
                ("dmFormName", wintypes.WCHAR * 32), ("dmLogPixels", wintypes.WORD), ("dmBitsPerPel", wintypes.DWORD),
                ("dmPelsWidth", wintypes.DWORD), ("dmPelsHeight", wintypes.DWORD), ("dmDisplayFlags", wintypes.DWORD),
                ("dmDisplayFrequency", wintypes.DWORD), ("dmICMMethod", wintypes.DWORD), ("dmICMIntent", wintypes.DWORD),
                ("dmMediaType", wintypes.DWORD), ("dmDitherType", wintypes.DWORD), ("dmReserved1", wintypes.DWORD),
                ("dmReserved2", wintypes.DWORD), ("dmPanningWidth", wintypes.DWORD), ("dmPanningHeight", wintypes.DWORD)]


def _adapter_and_monitor(device):
    """(adapter string, monitor string, monitor device id) for a GDI device name such as \\\\.\\DISPLAY1."""
    a = DISPLAY_DEVICEW(); a.cb = ctypes.sizeof(a)
    adapter = ""
    i = 0
    while user32.EnumDisplayDevicesW(None, i, ctypes.byref(a), 0):
        if a.DeviceName == device:
            adapter = a.DeviceString
            break
        i += 1
    m = DISPLAY_DEVICEW(); m.cb = ctypes.sizeof(m)
    mon, mid = "", ""
    if user32.EnumDisplayDevicesW(device, 0, ctypes.byref(m), 1):  # 1 = EDD_GET_DEVICE_INTERFACE_NAME
        mon, mid = m.DeviceString, m.DeviceID
    return adapter, mon, mid


def enumerate_monitors():
    out = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HMONITOR, wintypes.HDC, ctypes.POINTER(wintypes.RECT), wintypes.LPARAM)
    def cb(hmon, hdc, rect, lp):
        mi = MONITORINFOEXW(); mi.cbSize = ctypes.sizeof(mi)
        user32.GetMonitorInfoW(hmon, ctypes.byref(mi))
        dm = DEVMODEW(); dm.dmSize = ctypes.sizeof(dm)
        user32.EnumDisplaySettingsW(mi.szDevice, -1, ctypes.byref(dm))  # ENUM_CURRENT_SETTINGS
        dx, dy = ctypes.c_uint(0), ctypes.c_uint(0)
        shcore.GetDpiForMonitor(hmon, 0, ctypes.byref(dx), ctypes.byref(dy))
        adapter, mon, mid = _adapter_and_monitor(mi.szDevice)
        r, w = mi.rcMonitor, mi.rcWork
        out.append({"device": mi.szDevice, "primary": bool(mi.dwFlags & 1),
                    "rect": [r.left, r.top, r.right, r.bottom], "work": [w.left, w.top, w.right, w.bottom],
                    "width": r.right - r.left, "height": r.bottom - r.top,
                    "refresh_hz": dm.dmDisplayFrequency, "scale_pct": round(dx.value * 100 / 96),
                    "adapter": adapter, "monitor": mon, "monitor_id": mid,
                    "looks_virtual": bool(VIRTUAL_HINTS.search(adapter + " " + mon + " " + mid))})
        return True

    user32.EnumDisplayMonitors(None, None, cb, 0)
    return sorted(out, key=lambda m: (m["rect"][0], m["rect"][1]))


def _overlap(a, b):
    return a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3]


def preflight():
    """Gate for the physical run. Returns a dict; ok is True only for >= 2 distinct physical extended displays."""
    mons = enumerate_monitors()
    reasons = []
    if len(mons) < 2:
        reasons.append(f"only {len(mons)} active display(s); at least 2 required")
    for i in range(len(mons)):
        for j in range(i + 1, len(mons)):
            if _overlap(mons[i]["rect"], mons[j]["rect"]):
                reasons.append(f"{mons[i]['device']} and {mons[j]['device']} overlap (duplicate/mirror mode, not extended)")
    for m in mons:
        if m["looks_virtual"]:
            reasons.append(f"{m['device']} looks virtual/indirect ({m['adapter']} / {m['monitor']}); a physical panel is required")
    if not any(m["primary"] for m in mons):
        reasons.append("no primary monitor reported")
    return {"ok": not reasons, "reasons": reasons, "monitors": mons}


if __name__ == "__main__":
    print(json.dumps(preflight(), indent=2))
