"""Creates a realistic 1080p30 H.264 (High profile, yuv420p) test clip with PyAV/libx264. Usage: make_h264.py <out.mp4>"""
import sys
import av
import numpy as np

out = sys.argv[1]
W, H, FPS, SECONDS = 1920, 1080, 30, 40
c = av.open(out, "w")
s = c.add_stream("libx264", rate=FPS)
s.width, s.height, s.pix_fmt = W, H, "yuv420p"
s.options = {"profile": "high", "crf": "20", "preset": "veryfast", "g": "60"}
rng = np.random.default_rng(1)
noise = rng.integers(0, 40, (H, W, 3), dtype=np.uint8)
yy, xx = np.mgrid[0:H, 0:W]
for i in range(FPS * SECONDS):
    t = i / FPS
    img = np.empty((H, W, 3), np.uint8)
    img[..., 0] = (128 + 100 * np.sin((xx + 12 * i) / 90.0)).astype(np.uint8)
    img[..., 1] = (128 + 100 * np.sin((yy - 7 * i) / 70.0)).astype(np.uint8)
    img[..., 2] = (128 + 100 * np.sin((xx + yy) / 150.0 + t)).astype(np.uint8)
    img = np.clip(img.astype(np.int16) + np.roll(noise, i * 13, 0), 0, 255).astype(np.uint8)
    img[40:140, (i * 17) % (W - 200):(i * 17) % (W - 200) + 200] = 255  # moving block: visible change per frame
    for p in s.encode(av.VideoFrame.from_ndarray(img, format="rgb24")):
        c.mux(p)
for p in s.encode():
    c.mux(p)
c.close()
print("wrote", out)
