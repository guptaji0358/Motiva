"""Build a self-contained folder to run the bench harness on ANOTHER Windows machine (needs only Python 3.11+ with
psutil pywin32 pillow numpy on the target). Layout mirrors the repo so vcommon.ROOT resolves:
  <dest>/out/bench-build/MotivaBenchHost.exe (+ Qt runtime via windeployqt), <dest>/scripts/bench/**, <dest>/media/h264_1080p30.mp4
Usage: python make_portable_bundle.py <dest>   (read-only on the repo; copies only)"""
import os, shutil, subprocess, sys
repo = os.path.abspath(os.path.join(os.path.dirname(__file__), *[".."] * 4)); dest = os.path.abspath(sys.argv[1])
host = os.path.join(repo, "out", "bench-build", "MotivaBenchHost.exe")
bd = os.path.join(dest, "out", "bench-build"); os.makedirs(bd, exist_ok=True)
shutil.copy2(host, bd)
env = dict(os.environ, PATH=r"C:\Qt\6.12.1\mingw_64\bin;C:\Qt\Tools\mingw1510_64\bin;" + os.environ["PATH"])
subprocess.run([r"C:\Qt\6.12.1\mingw_64\bin\windeployqt.exe", "--release", "--no-translations", os.path.join(bd, "MotivaBenchHost.exe")], check=True, env=env)
for d in os.listdir(r"C:\Qt\Tools\mingw1510_64\bin"):
    if d in ("libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll"): shutil.copy2(os.path.join(r"C:\Qt\Tools\mingw1510_64\bin", d), bd)
shutil.copytree(os.path.join(repo, "scripts", "bench"), os.path.join(dest, "scripts", "bench"), dirs_exist_ok=True, ignore=shutil.ignore_patterns("__pycache__"))
os.makedirs(os.path.join(dest, "media"), exist_ok=True)
shutil.copy2(os.path.join(repo, "out", "bench-runs", "20261206-145145-validation", "media", "h264_1080p30.mp4"), os.path.join(dest, "media"))
print("bundle ready:", dest)
