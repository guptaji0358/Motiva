"""Shared helpers for LIAS git/build automations (not an automation itself)."""
import functools
import glob
import os
import re
import shutil
import subprocess

TRAILER = "Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>"
PR_FOOTER = "Generated with [Claude Code](https://claude.com/claude-code)"
SECRET_HINTS = (".env", "id_rsa", ".pem", ".pfx", "credentials", "secret", "token")


def tool(name, extra=()):
    p = shutil.which(name)
    if p:
        return p
    for d in extra:
        c = os.path.join(d, name + ".exe")
        if os.path.isfile(c):
            return c
    return None


DEFAULT_QT_ROOT = r"E:\Tools\Frameworks\Qt"


def qt_root():
    """Folder holding Tools\\ and <version>\\. env MOTIVA_QT_ROOT / QT_ROOT wins if it exists, else the default."""
    for var in ("MOTIVA_QT_ROOT", "QT_ROOT"):
        p = os.environ.get(var)
        if p and os.path.isdir(p):
            return p
    return DEFAULT_QT_ROOT


def qt_dirs(root=None):
    """Existing PATH dirs for the Qt build: newest msvc*_64 kit, plus Qt's CMake and Ninja as a fallback."""
    root = root or qt_root()

    def newest(pattern):
        found = glob.glob(os.path.join(glob.escape(root), *pattern))
        return sorted(found, key=lambda p: [int(x) for x in re.findall(r"\d+", p[len(root):])])[-1:]

    return newest(("[0-9]*", "msvc*_64", "bin")) + newest(("Tools", "CMake_64", "bin")) + newest(("Tools", "Ninja"))


def vs_path():
    """Newest Visual Studio with the C++ x64 tools, or None."""
    vswhere = os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"),
                           "Microsoft Visual Studio", "Installer", "vswhere.exe")
    if not os.path.isfile(vswhere):
        return None
    r = subprocess.run([vswhere, "-latest", "-products", "*", "-requires",
                        "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"],
                       capture_output=True, text=True, errors="replace", timeout=30)
    return r.stdout.strip() or None


@functools.lru_cache(maxsize=1)
def _msvc_vars():
    """Environment after vcvars64.bat, keys upper-cased, VS's CMake and Ninja first on PATH. {} if unavailable."""
    vs = vs_path()
    bat = os.path.join(vs or "", "VC", "Auxiliary", "Build", "vcvars64.bat")
    if not vs or not os.path.isfile(bat):
        return {}
    r = subprocess.run('cmd /d /s /c ""%s" >nul 2>&1 && set"' % bat, capture_output=True, text=True,
                       errors="replace", timeout=90)
    env = {k.upper(): v for k, v in (ln.split("=", 1) for ln in r.stdout.splitlines() if "=" in ln[1:])}
    if r.returncode or "PATH" not in env:
        return {}
    cm = os.path.join(vs, "Common7", "IDE", "CommonExtensions", "Microsoft", "CMake")
    env["PATH"] = os.pathsep.join([os.path.join(cm, "CMake", "bin"), os.path.join(cm, "Ninja"), env["PATH"]])
    return env


def msvc_env():
    """A copy of this process's environment with the MSVC developer variables applied (keys upper-cased)."""
    env = {k.upper(): v for k, v in os.environ.items()}
    env.update(_msvc_vars())
    return env


def qt_env():
    env = msvc_env()
    env["PATH"] = os.pathsep.join(qt_dirs() + [env.get("PATH", "")])
    return env


def run(cmd, cwd, timeout=120, env=None):
    if env is not None:  # Windows looks the program up on the PARENT's PATH, so resolve it against env's
        cmd = [shutil.which(cmd[0], path=env.get("PATH")) or cmd[0]] + list(cmd[1:])
    r =subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, encoding="utf-8", errors="replace",
                       timeout=timeout, env=env)
    return r.returncode, (r.stdout or "") + (r.stderr or "")
