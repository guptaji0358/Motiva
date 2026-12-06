"""A real third-party-style normal app window (Python tkinter, own process, activated, NOT topmost) as the cover.
modes: zoomed (maximized, taskbar visible) | fullscreen (-fullscreen). argv: mode stopfile"""
import os, sys, time, tkinter as tk
mode, stop = sys.argv[1], sys.argv[2]
r = tk.Tk(); r.configure(bg="white"); r.title("Motiva test app window")
if mode == "fullscreen": r.attributes("-fullscreen", True)
else: r.state("zoomed")
r.update(); r.lift(); r.focus_force(); print("ready", r.winfo_width(), r.winfo_height(), flush=True)
while not os.path.exists(stop):
    r.update(); time.sleep(0.01)
r.destroy()
