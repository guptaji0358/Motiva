"""White opaque cover in its own process; DPI-UNAWARE on purpose (argv[1]=stop file). Prints its rect."""
import os, sys, time
import win32api, win32con, win32gui
wc = win32gui.WNDCLASS(); wc.lpszClassName = "MotivaBenchCoverUnaware"
wc.hbrBackground = win32gui.GetStockObject(win32con.WHITE_BRUSH); wc.lpfnWndProc = {}; wc.hInstance = win32api.GetModuleHandle(None)
win32gui.RegisterClass(wc)
w, h = win32api.GetSystemMetrics(0), win32api.GetSystemMetrics(1)
hwnd = win32gui.CreateWindowEx(win32con.WS_EX_APPWINDOW, wc.lpszClassName, "Motiva benchmark cover (unaware)", win32con.WS_POPUP, 0, 0, w, h, 0, 0, wc.hInstance, None)
win32gui.ShowWindow(hwnd, win32con.SW_SHOWNOACTIVATE)
win32gui.SetWindowPos(hwnd, win32con.HWND_TOPMOST, 0, 0, 0, 0, win32con.SWP_NOMOVE | win32con.SWP_NOSIZE | win32con.SWP_NOACTIVATE)
print(w, h, win32gui.GetWindowRect(hwnd), flush=True)
while not os.path.exists(sys.argv[1]):
    win32gui.PumpWaitingMessages(); time.sleep(0.01)
win32gui.DestroyWindow(hwnd)
