"""Creates the multi-monitor sync clip: 1080p30 H.264 where every frame carries its index as a 16-bit barcode.

Usage: make_sync_clip.py <out.mp4>
Barcode = 16 cells in a row along the top (big 96x96 black/white blocks, MSB first), plus a white/black guard cell on each
end, so the index survives scaling to any monitor resolution and H.264 compression. Background is mid-grey with a moving bar
so a frozen or black frame is also obvious. The index wraps at 65536 (clip is 40 s = 1200 frames, so no wrap).
"""
import sys

import av
import numpy as np

W, H, FPS, SECONDS, CELL = 1920, 1080, 30, 40, 96


def frame(i):
    img = np.full((H, W, 3), 110, np.uint8)
    x0 = (W - CELL * 18) // 2
    img[0:CELL, x0:x0 + CELL] = 255                              # left guard (white)
    img[0:CELL, x0 + 17 * CELL:x0 + 18 * CELL] = 0               # right guard (black)
    for b in range(16):
        v = 255 if (i >> (15 - b)) & 1 else 0
        img[0:CELL, x0 + (b + 1) * CELL:x0 + (b + 2) * CELL] = v
    bx = (i * 17) % (W - 300)
    img[400:520, bx:bx + 300] = (230, 60, 60)                   # moving bar: visible motion
    return img


if __name__ == "__main__":
    c = av.open(sys.argv[1], "w")
    s = c.add_stream("libx264", rate=FPS)
    s.width, s.height, s.pix_fmt = W, H, "yuv420p"
    s.options = {"profile": "high", "crf": "18", "preset": "veryfast", "g": "30"}
    for i in range(FPS * SECONDS):
        for p in s.encode(av.VideoFrame.from_ndarray(frame(i), format="rgb24")):
            c.mux(p)
    for p in s.encode():
        c.mux(p)
    c.close()
    print("wrote", sys.argv[1])
