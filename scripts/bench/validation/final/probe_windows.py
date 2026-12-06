"""Harmless controlled windows for testing the restore safeguard: A normal (odd position), B maximized, C minimized.
Prints their PID; runs until the file given as argv[1] appears."""
import ctypes
import os
import sys
import time

import win32api
import win32con
import win32gui

ctypes.windll.user32.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
wc = win32gui.WNDCLASS()
wc.lpszClassName = "MotivaSafetyProbe"
wc.hbrBackground = win32gui.GetStockObject(win32con.GRAY_BRUSH)
wc.lpfnWndProc = {}
wc.hInstance = win32api.GetModuleHandle(None)
win32gui.RegisterClass(wc)


def make(title, x, y, w, h, show):
    hwnd = win32gui.CreateWindowEx(0, wc.lpszClassName, title, win32con.WS_OVERLAPPEDWINDOW | win32con.WS_VISIBLE,
                                   x, y, w, h, 0, 0, wc.hInstance, None)
    win32gui.ShowWindow(hwnd, show)
    return hwnd


a = make("probe A normal", 137, 211, 640, 420, win32con.SW_SHOWNOACTIVATE)
b = make("probe B maximized", 300, 150, 700, 500, win32con.SW_SHOWMAXIMIZED)
c = make("probe C minimized", 500, 300, 500, 300, win32con.SW_SHOWMINNOACTIVE)
win32gui.SetWindowPos(a, win32con.HWND_TOP, 0, 0, 0, 0, win32con.SWP_NOMOVE | win32con.SWP_NOSIZE | win32con.SWP_NOACTIVATE)
print(os.getpid(), a, b, c, flush=True)
stop = sys.argv[1]
while not os.path.exists(stop):
    win32gui.PumpWaitingMessages()
    time.sleep(0.02)
