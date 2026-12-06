"""Static dependency check: every DLL imported (transitively) by the scratch-built binaries must be a Windows system DLL or
present in the Qt 6.12.1 / MinGW kit; and Deploy.ps1 must mention each non-system DLL family + required plugins. Read-only.
Usage: python check_deps.py <app_build_dir> <out.json>"""
import json, os, re, subprocess, sys
build, outp = sys.argv[1], sys.argv[2]
SYS = os.path.join(os.environ["WINDIR"], "System32")
KITS = [r"C:\Qt\6.12.1\mingw_64\bin", r"C:\Qt\Tools\mingw1510_64\bin"]
OBJ = r"C:\Qt\Tools\mingw1510_64\bin\objdump.exe"
def imports(p):
    o = subprocess.run([OBJ, "-p", p], capture_output=True, text=True).stdout
    return sorted(set(re.findall(r"DLL Name: (\S+)", o)), key=str.lower)
def locate(d):
    if os.path.exists(os.path.join(SYS, d)): return ("system", os.path.join(SYS, d))
    for k in KITS:
        if os.path.exists(os.path.join(k, d)): return ("kit", os.path.join(k, d))
    return None
res = {"binaries": {}, "missing": [], "bundled_closure": []}
seen, queue = set(), [os.path.join(build, f) for f in ("Motiva.exe", "MotivaBrowserHost.exe", "MotivaShell.dll")]
for b in queue[:]: res["binaries"][os.path.basename(b)] = imports(b)
while queue:
    p = queue.pop()
    for d in imports(p):
        if d.lower() in seen: continue
        seen.add(d.lower()); loc = locate(d)
        if loc is None:
            if not d.lower().startswith("api-ms-win"): res["missing"].append({"dll": d, "needed_by": os.path.basename(p)})
        elif loc[0] == "kit":
            res["bundled_closure"].append(d); queue.append(loc[1])
deploy = open(os.path.join(os.path.dirname(build), "..", "..", "scripts", "deploy", "Deploy.ps1"), errors="replace").read() if False else open("scripts/deploy/Deploy.ps1", errors="replace").read()
res["deploy_ps1_mentions"] = {k: (k.lower() in deploy.lower()) for k in ["windeployqt", "qwindows", "ffmpeg", "libgcc_s_seh-1", "libstdc++-6", "libwinpthread-1", "Qt6Svg", "sqlite", "rclone", "D3DCOMPILER"]}
plug = r"C:\Qt\6.12.1\mingw_64\plugins"
res["qt_plugins_present"] = {p: os.path.exists(os.path.join(plug, p)) for p in ["platforms/qwindows.dll", "multimedia/ffmpegmediaplugin.dll", "imageformats/qsvg.dll", "sqldrivers/qsqlite.dll", "styles/qmodernwindowsstyle.dll"]}
res["ok"] = not res["missing"]
json.dump(res, open(outp, "w"), indent=1); print(json.dumps({k: res[k] for k in ("missing", "deploy_ps1_mentions", "qt_plugins_present", "ok")}, indent=1)); print(len(res["bundled_closure"]), "bundled DLLs in closure")
