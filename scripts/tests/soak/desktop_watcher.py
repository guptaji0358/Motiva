"""Independent watcher for the desktop icon positions, used around the Explorer soak (M06-T01).

Reads the desktop list view directly (not through the soak tool or its COM code), so it can
confirm the tool's restore. Snapshots hold icon names: keep them out of the repository.

  snapshot FILE                 save the current positions
  diff FILE                     compare with a snapshot (exit 1 if an own icon moved or is gone)
  restore FILE                  write the saved positions back, then diff
  watch FILE --run-dir DIR      poll until DIR/WATCH-END exists; create DIR/STOP when own icons move

Items named MotivaSoak-* are the soak's test files and are ignored.
"""
import argparse, ctypes, json, os, sys, time
from ctypes import wintypes as W

u32 = ctypes.WinDLL("user32", use_last_error=True)
k32 = ctypes.WinDLL("kernel32", use_last_error=True)
u32.FindWindowExW.restype = W.HWND
u32.FindWindowExW.argtypes = [W.HWND, W.HWND, W.LPCWSTR, W.LPCWSTR]
u32.SendMessageTimeoutW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM, W.UINT, W.UINT, ctypes.POINTER(ctypes.c_size_t)]
k32.OpenProcess.restype = W.HANDLE
k32.VirtualAllocEx.restype = ctypes.c_void_p
k32.VirtualAllocEx.argtypes = [W.HANDLE, ctypes.c_void_p, ctypes.c_size_t, W.DWORD, W.DWORD]
k32.VirtualFreeEx.argtypes = [W.HANDLE, ctypes.c_void_p, ctypes.c_size_t, W.DWORD]
k32.ReadProcessMemory.argtypes = [W.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p]
k32.WriteProcessMemory.argtypes = [W.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p]
k32.CloseHandle.argtypes = [W.HANDLE]

LVM_GETITEMCOUNT, LVM_GETITEMPOSITION, LVM_GETITEMTEXTW = 0x1004, 0x1010, 0x1073
LVM_SETITEMPOSITION32 = 0x1031
TEXT_CHARS = 520


class LVITEMW(ctypes.Structure):
    _fields_ = [("mask", W.UINT), ("iItem", ctypes.c_int), ("iSubItem", ctypes.c_int), ("state", W.UINT),
                ("stateMask", W.UINT), ("pszText", ctypes.c_void_p), ("cchTextMax", ctypes.c_int),
                ("iImage", ctypes.c_int), ("lParam", W.LPARAM), ("iIndent", ctypes.c_int),
                ("iGroupId", ctypes.c_int), ("cColumns", W.UINT), ("puColumns", ctypes.c_void_p),
                ("piColFmt", ctypes.c_void_p), ("iGroup", ctypes.c_int)]


class NotReady(Exception):
    pass


def find_listview():
    child = lambda parent, cls: u32.FindWindowExW(parent, None, cls, None)
    view = child(child(None, "Progman"), "SHELLDLL_DefView")
    worker = None
    while not view:
        worker = u32.FindWindowExW(None, worker, "WorkerW", None)
        if not worker:
            raise NotReady("no desktop view")
        view = child(worker, "SHELLDLL_DefView")
    lv = child(view, "SysListView32")
    if not lv:
        raise NotReady("no desktop list view")
    return lv


def send(hwnd, msg, wparam=0, lparam=0):
    result = ctypes.c_size_t()
    if not u32.SendMessageTimeoutW(hwnd, msg, wparam, lparam, 0x0002, 3000, ctypes.byref(result)):
        raise NotReady("desktop not answering")
    return result.value


class Desktop:
    def __enter__(self):
        self.lv = find_listview()
        pid = W.DWORD()
        u32.GetWindowThreadProcessId(self.lv, ctypes.byref(pid))
        self.proc = k32.OpenProcess(0x0008 | 0x0010 | 0x0020, False, pid.value)
        if not self.proc:
            raise NotReady("cannot open Explorer")
        self.mem = k32.VirtualAllocEx(self.proc, None, 4096, 0x3000, 0x04)
        if not self.mem:
            raise NotReady("cannot allocate in Explorer")
        return self

    def __exit__(self, *exc):
        k32.VirtualFreeEx(self.proc, self.mem, 0, 0x8000)
        k32.CloseHandle(self.proc)

    def _write(self, address, obj):
        if not k32.WriteProcessMemory(self.proc, address, ctypes.byref(obj), ctypes.sizeof(obj), None):
            raise NotReady("write failed")

    def _read(self, address, obj):
        if not k32.ReadProcessMemory(self.proc, address, ctypes.byref(obj), ctypes.sizeof(obj), None):
            raise NotReady("read failed")
        return obj

    def items(self):
        """[(key, index, x, y)]; key is name plus occurrence, so duplicate names stay apart."""
        out, seen = [], {}
        for i in range(send(self.lv, LVM_GETITEMCOUNT)):
            text_at = self.mem + 1024
            self._write(self.mem, LVITEMW(iItem=i, pszText=text_at, cchTextMax=TEXT_CHARS))
            send(self.lv, LVM_GETITEMTEXTW, i, self.mem)
            name = self._read(text_at, ctypes.create_unicode_buffer(TEXT_CHARS)).value
            point = W.POINT()
            if not send(self.lv, LVM_GETITEMPOSITION, i, self.mem + 512):
                raise NotReady("no position")
            self._read(self.mem + 512, point)
            seen[name] = seen.get(name, 0) + 1
            out.append((f"{name}#{seen[name]}", i, point.x, point.y))
        if not out:
            raise NotReady("desktop empty")
        return out

    def move(self, index, x, y):
        self._write(self.mem, W.POINT(x, y))
        send(self.lv, LVM_SETITEMPOSITION32, index, self.mem)


def read_own():
    with Desktop() as d:
        return {k: (x, y) for k, _, x, y in d.items() if not k.startswith("MotivaSoak-")}


def compare(baseline, current, tolerance=2):
    moved = [k for k, p in baseline.items()
             if k in current and max(abs(current[k][0] - p[0]), abs(current[k][1] - p[1])) > tolerance]
    gone = [k for k in baseline if k not in current]
    return moved, gone


def load(path):
    with open(path, encoding="utf-8") as f:
        return {k: tuple(v) for k, v in json.load(f).items()}


def report(label, baseline):
    moved, gone = compare(baseline, read_own())
    print(f"{label}: {len(baseline)} own icons, moved={len(moved)}, gone={len(gone)}", flush=True)
    return 1 if moved or gone else 0


def watch(baseline, run_dir, interval=2.0):
    stop, end = os.path.join(run_dir, "STOP"), os.path.join(run_dir, "WATCH-END")
    bad = 0
    with open(os.path.join(run_dir, "watcher.log"), "a", encoding="utf-8") as log:
        while not os.path.exists(end):
            try:
                moved, gone = compare(baseline, read_own())
                line = f"moved={len(moved)} gone={len(gone)}"
                bad = bad + 1 if moved or gone else 0
            except NotReady as e:
                line = f"not ready: {e}"
            log.write(f"{time.strftime('%H:%M:%S')} {line}\n")
            log.flush()
            # Three reads in a row: ignores the half-loaded view right after a restart.
            if bad >= 3 and not os.path.exists(stop):
                open(stop, "w").close()
                log.write(f"{time.strftime('%H:%M:%S')} STOP created\n")
                print("STOP created: own icons moved", flush=True)
            time.sleep(interval)
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=["snapshot", "diff", "restore", "watch"])
    parser.add_argument("file")
    parser.add_argument("--run-dir")
    args = parser.parse_args()
    u32.SetProcessDPIAware()
    if args.command == "snapshot":
        if os.path.exists(args.file):
            sys.exit("refused: the snapshot file already exists")
        own = read_own()
        with open(args.file, "w", encoding="utf-8") as f:
            json.dump(own, f, ensure_ascii=False, indent=1)
        print(f"saved {len(own)} own icons")
        return 0
    baseline = load(args.file)
    if args.command == "diff":
        return report("diff", baseline)
    if args.command == "restore":
        with Desktop() as d:
            for key, index, x, y in d.items():
                if key in baseline and (x, y) != baseline[key]:
                    d.move(index, *baseline[key])
        time.sleep(2)
        return report("after restore", baseline)
    if not args.run_dir:
        sys.exit("watch needs --run-dir")
    return watch(baseline, args.run_dir)


if __name__ == "__main__":
    sys.exit(main())
