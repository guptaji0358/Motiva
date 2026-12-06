"""AUTOMATED self-test of the multi-monitor harness. These are software checks only; they prove nothing about physical
multi-monitor behaviour. Safe: opens no windows, starts no Motiva/host process, writes nothing outside --out.
"""
import hashlib
import json
import os
import re
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "final"))
import mm_capture as cap  # noqa: E402
import mm_common  # noqa: E402
import mm_scenarios  # noqa: E402
import make_sync_clip  # noqa: E402


def motiva_registry_hash():
    try:
        import winreg
        h = hashlib.sha256()
        for root in (r"Software\Motiva", r"Software\MotivaBench"):
            def walk(path):
                try:
                    k = winreg.OpenKey(winreg.HKEY_CURRENT_USER, path)
                except OSError:
                    h.update(f"{path}:absent".encode()); return
                n_sub, n_val, _ = winreg.QueryInfoKey(k)
                for i in range(n_val):
                    name, val, typ = winreg.EnumValue(k, i); h.update(f"{path}|{name}|{typ}|{val!r}".encode())
                for i in range(n_sub):
                    walk(path + "\\" + winreg.EnumKey(k, i))
            walk(root)
        return h.hexdigest()
    except Exception as e:  # noqa: BLE001
        return f"error:{e}"


def window_state():
    import safe_session as ss
    return [(w["exe"], w["cls"], w["iconic"], w["zoomed"], tuple(w["rect"]), w["foreground"]) for w in ss.snapshot_windows()]


def check_decoder(res):
    import cv2  # noqa: F401  (only for resize; optional)
    return


def decoder_tests():
    out = {"cases": 0, "failed": []}
    rng = np.random.default_rng(3)
    for (w, h) in ((1920, 1080), (2560, 1440), (3840, 2160), (1366, 768), (1280, 1024)):
        for idx in (0, 1, 255, 256, 1199, 43690, 65535):
            frame = make_sync_clip.frame(idx)
            xs = (np.arange(w) * 1920 // w); ys = (np.arange(h) * 1080 // h)
            img = frame[ys][:, xs]                                   # nearest-neighbour scale to the monitor size
            noisy = np.clip(img.astype(np.int16) + rng.integers(-12, 13, img.shape), 0, 255).astype(np.uint8)
            strip = noisy[int(h * 0.045):int(h * 0.045) + 3]
            out["cases"] += 1
            got = cap.decode_strip(strip)
            if got != idx:
                out["failed"].append({"res": [w, h], "idx": idx, "got": got})
    for name, arr in (("white", np.full((3, 1920, 3), 255, np.uint8)), ("black", np.zeros((3, 1920, 3), np.uint8)),
                      ("grey", np.full((3, 1920, 3), 110, np.uint8))):
        out["cases"] += 1
        if cap.decode_strip(arr) is not None:
            out["failed"].append({"non_frame": name})
        if cap.classify(arr, None) != {"white": "white", "black": "black", "grey": "other"}[name]:
            out["failed"].append({"classify": name})
    out["passed"] = not out["failed"]
    return out


def stats_tests():
    ms = lambda v: int(v * 1e6)
    s = [(ms(t), m, "frame", 100 + t // 33 + (1 if m else 0), 0) for t in range(0, 1000, 5) for m in (0, 1)]
    sync = cap.paired_sync(s, 0, 1)
    ok = sync["pairs"] > 100 and sync["max_abs_diff"] == 1 and sync["within_2_frames_pct"] == 100
    s2 = [(ms(t), m, "frame", 100 + t // 33 + (40 if m else 0), 0) for t in range(0, 1000, 5) for m in (0, 1)]
    bad = cap.paired_sync(s2, 0, 1)
    ok = ok and bad["within_2_frames_pct"] == 0
    return {"passed": bool(ok), "sync_in_sync": sync, "sync_40_frames_apart": bad}


def static_safety_scan():
    """The harness sources must not contain calls that could alter foreign windows, processes or Motiva state."""
    banned = [r"TerminateProcess", r"\.kill\(", r"\.terminate\(", r"PostMessage", r"SendMessage", r"WM_CLOSE", r"SC_CLOSE",
              r"winreg\.(SetValue|CreateKey|DeleteKey|DeleteValue)", r"os\.remove", r"shutil\.rmtree", r"SetForegroundWindow",
              r"ShowWindow\(.*SW_MINIMIZE", r"QSettings", r"Motiva\.exe"]
    hits = []
    for fn in ("mm_common.py", "mm_capture.py", "mm_scenarios.py", "mm_validate.py"):
        src = open(os.path.join(HERE, fn), encoding="utf-8").read()
        for pat in banned:
            for m in re.finditer(pat, src):
                hits.append(f"{fn}: {pat}")
    # DestroyWindow is allowed only on handles in Runner.win (created by Covers.open in this process)
    src = open(os.path.join(HERE, "mm_validate.py"), encoding="utf-8").read()
    uses = len(re.findall(r"DestroyWindow", src))
    return {"passed": not hits and uses == 1, "banned_hits": hits, "DestroyWindow_call_sites": uses}


def main(a):
    out = a.out or os.getcwd()
    os.makedirs(out, exist_ok=True)
    before = {"windows": window_state(), "registry": motiva_registry_hash()}
    procs_before = subprocess.run(["tasklist", "/FI", "IMAGENAME eq Motiva*"], capture_output=True, text=True).stdout
    res = {"note": "AUTOMATED SOFTWARE CHECKS ONLY. No physical multi-monitor claim.",
           "decoder": decoder_tests(), "stats": stats_tests(), "static_safety": static_safety_scan()}
    real = mm_common.enumerate_monitors()
    pf = mm_common.preflight()
    res["real_displays"] = {"count": len(real), "gate_ok": pf["ok"], "gate_reasons": pf["reasons"]}
    res["plan_vs_real_monitors"] = mm_scenarios and __import__("mm_validate").plan_check(real)
    sim = [{"rect": [0, 0, 1920, 1080], "work": [0, 0, 1920, 1040]}, {"rect": [1920, 0, 3840, 1080], "work": [1920, 0, 3840, 1040]}]
    res["plan_vs_SIMULATED_two_monitors"] = {"label": "geometry simulation only", "problems": __import__("mm_validate").plan_check(sim)}
    n_steps = sum(len(s["steps"]) for s in mm_scenarios.S)
    res["scenarios"] = {"count": len(mm_scenarios.S), "steps": n_steps}
    # the physical run must refuse on this machine (no windows are opened by the refusal path)
    rc = subprocess.run([sys.executable, os.path.join(HERE, "mm_validate.py"), "--run", "--video", "x", "--out", os.path.join(out, "_refuse_probe")],
                        capture_output=True, text=True)
    res["run_refusal_probe"] = {"exit_code": rc.returncode, "expected_exit_when_single_display": 3, "stdout": rc.stdout.strip()[:400],
                                "created_out_dir": os.path.exists(os.path.join(out, "_refuse_probe"))}
    after = {"windows": window_state(), "registry": motiva_registry_hash()}
    procs_after = subprocess.run(["tasklist", "/FI", "IMAGENAME eq Motiva*"], capture_output=True, text=True).stdout
    res["non_interference"] = {"windows_unchanged": before["windows"] == after["windows"],
                               "motiva_registry_unchanged": before["registry"] == after["registry"],
                               "motiva_processes_unchanged": procs_before == procs_after,
                               "window_count": len(after["windows"])}
    res["passed"] = (res["decoder"]["passed"] and res["stats"]["passed"] and res["static_safety"]["passed"]
                     and not res["plan_vs_SIMULATED_two_monitors"]["problems"] and res["run_refusal_probe"]["exit_code"] == (3 if not pf["ok"] else res["run_refusal_probe"]["exit_code"])
                     and all(res["non_interference"].values()))
    json.dump(res, open(os.path.join(out, "mm_selftest_results.json"), "w"), indent=2)
    print(json.dumps({k: (v if not isinstance(v, dict) else v.get("passed", v)) for k, v in res.items()}, indent=1, default=str))
    return 0 if res["passed"] else 1
