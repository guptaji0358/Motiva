"""Self-test of the restore safeguard using harmless probe windows only (--only-pids restricts it to them).
Scenarios: normal exit, failing child, CTRL_BREAK interruption, hard-killed orchestrator (watchdog), tamper detection."""
import json
import os
import signal
import subprocess
import sys
import time

import ctypes
import win32gui
user32 = ctypes.windll.user32

import safe_session as ss

ss.make_dpi_aware()
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.environ["MOTIVA_FINAL_DIR"]
results = []


def start_probe():
    stop = os.path.join(OUT, "probe.stop")
    if os.path.exists(stop):
        os.remove(stop)
    p = subprocess.Popen([sys.executable, os.path.join(HERE, "probe_windows.py"), stop], stdout=subprocess.PIPE, text=True)
    pid, a, b, c = map(int, p.stdout.readline().split())
    time.sleep(1.0)
    return p, stop, pid, (a, b, c)


def states(h):
    a, b, c = h
    return {"A_normal": (not win32gui.IsIconic(a) and not user32.IsZoomed(a), list(win32gui.GetWindowRect(a))),
            "B_zoomed": bool(user32.IsZoomed(b)) and not win32gui.IsIconic(b), "C_iconic": bool(win32gui.IsIconic(c))}


def scenario(name, child_code, how):
    p, stop, pid, h = start_probe()
    before = states(h)
    assert before['B_zoomed'] and before['C_iconic'] and before['A_normal'][0], f'probe precondition failed {before}'
    journal = os.path.join(OUT, f"selftest_{name}.json")
    for f in (journal, journal.replace(".json", ".result.json")):
        if os.path.exists(f):
            os.remove(f)
    env = dict(os.environ)
    runner = subprocess.Popen([sys.executable, os.path.join(HERE, "run_safe.py"), "--only-pids", str(pid), "--allow-running",
                               "--journal", journal, "--settle", "1", "--", "-c", child_code], env=env,
                              creationflags=subprocess.CREATE_NEW_PROCESS_GROUP)
    minimized_seen = None
    if how in ("interrupt", "hardkill"):
        time.sleep(5)
        minimized_seen = [bool(win32gui.IsIconic(x)) for x in h]
        if how == "interrupt":
            os.kill(runner.pid, signal.CTRL_BREAK_EVENT)
        else:
            runner.kill()
    runner.wait(60)
    if how == "hardkill":  # the orphaned test child is ours: stop it, then let the watchdog finish
        subprocess.run(["powershell", "-NoProfile", "-Command",
                        "Get-CimInstance Win32_Process -Filter \"Name='python.exe'\" | Where-Object {$_.CommandLine -like '*time.sleep(120)*'} | ForEach-Object {Stop-Process -Id $_.ProcessId -Force}"])
        time.sleep(6)
    time.sleep(0.5)
    after = states(h)
    ver = ss.verify(journal)
    j = json.load(open(journal))
    ok = after == before and ver["clean"] and j.get("restored")
    results.append({"scenario": name, "runner_rc": runner.returncode, "restored_by": j.get("restored_by", "session"),
                    "minimized_while_running": minimized_seen, "before": before, "after": after,
                    "independent_verify_clean": ver["clean"], "PASS": bool(ok)})
    print(name, "PASS" if ok else "FAIL", flush=True)
    return p, stop, h, journal


def finish(p, stop):
    open(stop, "w").close()
    p.wait(10)


for name, code, how in (("normal", "import time; time.sleep(2)", "normal"),
                        ("child_fails", "raise SystemExit(1)", "normal"),
                        ("ctrl_break", "import time; time.sleep(120)", "interrupt"),
                        ("hard_kill", "import time; time.sleep(120)", "hardkill")):
    p, stop, h, journal = scenario(name, code, how)
    finish(p, stop)

# tamper detection: the verifier must REPORT a displaced / minimized window rather than trust a success code
p, stop, pid, h = start_probe()
journal = os.path.join(OUT, "selftest_tamper.json")
with ss.SafeSession(journal, {pid}):
    pass
win32gui.MoveWindow(h[0], 10, 10, 640, 420, True)
import win32con  # noqa: E402
win32gui.ShowWindow(h[0], win32con.SW_SHOWMINNOACTIVE)
v = ss.verify(journal)
results.append({"scenario": "tamper_detection", "detected": [(w["cls"], w["status"]) for w in v["windows"] if w["status"] != "ok"],
                "PASS": (not v["clean"]) and any(w["status"] == "STILL_MINIMIZED" for w in v["windows"])})
print("tamper", results[-1]["PASS"], flush=True)
finish(p, stop)
json.dump(results, open(os.path.join(OUT, "selftest_safety_results.json"), "w"), indent=1)
print("ALL PASS" if all(r["PASS"] for r in results) else "SOME FAILED")
