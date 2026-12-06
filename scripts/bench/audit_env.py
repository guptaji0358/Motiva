"""Environment probes for the performance audit (read-only, no elevation, no app changes).

    python scripts/bench/audit_env.py <out_dir>

Writes <out_dir>/environment_audit.json: tracing tools, elevation, displays, power sources,
GPU engine counters visible to this user, and the decoder path recorded in the dataset.
"""
import ctypes
import glob
import json
import os
import shutil
import subprocess
import sys

import psutil
import win32api
import win32con


def run(cmd, timeout=60):
    try:
        p = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout)
        return {"rc": p.returncode, "out": p.stdout.strip()[:4000], "err": p.stderr.strip()[:1000]}
    except Exception as e:  # noqa: BLE001
        return {"rc": None, "error": f"{type(e).__name__}: {e}"}


def tools():
    found = {}
    for name in ("PresentMon", "PresentMon.exe", "wpr", "xperf", "logman", "typeperf", "powercfg"):
        found[name] = shutil.which(name)
    patterns = [r"C:\Program Files\*\PresentMon*.exe", r"C:\Program Files (x86)\*\PresentMon*.exe",
                r"C:\Program Files\*\*\PresentMon*.exe", r"D:\Program Files\*\PresentMon*.exe"]
    found["presentmon_exe_search"] = sorted({p for pat in patterns for p in glob.glob(pat)})
    svc = [p.info for p in psutil.process_iter(["name", "pid", "exe"]) if "presentmon" in p.info["name"].lower()]
    found["presentmon_service_process"] = svc
    found["presentmon_service_note"] = ("A PresentMon service process exists; it belongs to another product "
                                        "(GPU vendor overlay/capture) and is not a CLI this audit may drive.") if svc else None
    return found


def displays():
    out = []
    for i, (hmon, _, rect) in enumerate(win32api.EnumDisplayMonitors()):
        info = win32api.GetMonitorInfo(hmon)
        out.append({"index": i, "rect": list(info["Monitor"]), "work": list(info["Work"]),
                    "primary": bool(info["Flags"] & 1), "device": info["Device"]})
    devices = []
    i = 0
    while True:
        try:
            d = win32api.EnumDisplayDevices(None, i)
        except Exception:  # noqa: BLE001
            break
        if d.StateFlags & 1:  # attached to desktop
            mode = win32api.EnumDisplaySettings(d.DeviceName, win32con.ENUM_CURRENT_SETTINGS)
            devices.append({"name": d.DeviceName, "adapter": d.DeviceString,
                            "width": mode.PelsWidth, "height": mode.PelsHeight, "refresh_hz": mode.DisplayFrequency,
                            "position": [mode.Position_x, mode.Position_y]})
        i += 1
    try:
        ctypes.windll.shcore.SetProcessDpiAwareness(2)
        dpi = ctypes.c_uint(); dpiy = ctypes.c_uint()
        scale = []
        for hmon, _, _ in win32api.EnumDisplayMonitors():
            ctypes.windll.shcore.GetDpiForMonitor(int(hmon), 0, ctypes.byref(dpi), ctypes.byref(dpiy))
            scale.append(round(dpi.value / 96 * 100))
    except Exception as e:  # noqa: BLE001
        scale = f"unavailable: {e}"
    return {"monitor_count": len(out), "monitors": out, "attached_devices": devices, "scaling_percent": scale,
            "multi_monitor_verification": "real" if len(out) > 1 else "NOT POSSIBLE: only one display connected"}


def power():
    b = psutil.sensors_battery()
    res = {"battery": None if b is None else {"percent": b.percent, "plugged": b.power_plugged, "secs_left": b.secsleft}}
    res["wmi_battery"] = run(["powershell", "-NoProfile", "-Command",
        "Get-CimInstance Win32_Battery | Select Name,EstimatedChargeRemaining,BatteryStatus,DesignVoltage | ConvertTo-Json -Compress"])
    res["batterystatus_root_wmi"] = run(["powershell", "-NoProfile", "-Command",
        "Get-CimInstance -Namespace root/wmi -ClassName BatteryStatus -ErrorAction SilentlyContinue | "
        "Select Voltage,DischargeRate,ChargeRate,Charging,Discharging | ConvertTo-Json -Compress"])
    res["power_meter_counters"] = run(["typeperf", "-qx", "Power Meter"])
    res["energy_meter_counters"] = run(["typeperf", "-qx", "Energy Meter"])
    res["verdict"] = ("Plugged in (AC): battery discharge cannot measure app power. No external meter. "
                      "Energy measurement NOT performed." if b is not None and b.power_plugged else
                      "Review raw sources; discharge-rate sampling requires unplugged, equivalent runs.")
    return res


def gpu_counters():
    res = {}
    for obj in ("GPU Engine", "GPU Process Memory", "GPU Adapter Memory"):
        q = run(["typeperf", "-qx", obj], 60)
        lines = [l for l in q.get("out", "").splitlines() if l.strip()]
        res[obj] = {"instances_listed": len(lines)}
    q = run(["typeperf", "-qx", "GPU Engine"], 60)
    engtypes = sorted({l.split("engtype_")[1].split(")")[0] for l in q.get("out", "").splitlines() if "engtype_" in l})
    res["engine_types_visible"] = engtypes
    return res


def decoder_path(dataset):
    path = os.path.join(dataset, "status.json")
    ready = {}
    if os.path.exists(path):
        st = json.load(open(path, encoding="utf-8"))
        for s in st.get("sessions", []):
            r = s.get("ready", {})
            ready[f"{s['audio']}_{s['config']}_{s['rep']}"] = {k: r.get(k) for k in
                ("codec", "frameHandleType", "videoWidth", "videoHeight", "videoFps")}
    return ready


def main():
    out = sys.argv[1]
    dataset = sys.argv[2] if len(sys.argv) > 2 else None
    admin = bool(ctypes.windll.shell32.IsUserAnAdmin())
    env = {"elevated": admin, "tools": tools(), "displays": displays(), "power": power(),
           "gpu_counters": gpu_counters(), "motiva_running": [p.pid for p in psutil.process_iter(["name"])
                                                              if p.info["name"] == "Motiva.exe"]}
    env["etw_note"] = ("wpr/xperf present but require elevation to start a trace; not elevated, so not attempted."
                       if not admin else "Elevated: ETW tracing possible.")
    if dataset:
        env["decoder_path_from_dataset"] = decoder_path(dataset)
    with open(os.path.join(out, "environment_audit.json"), "w", encoding="utf-8") as f:
        json.dump(env, f, indent=2, default=str)
    print("environment_audit.json written")


if __name__ == "__main__":
    main()
