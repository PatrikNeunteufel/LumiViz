import sys, math
from PIL import Image
im = Image.open(sys.argv[1]).convert("RGB")
W, H = im.size
s = W / 1511.0
x100, x1000 = 235.5 * s, 460.4 * s
y0, y70 = 177.5 * s, 532.0 * s
def xf(f): return x100 + (x1000 - x100) * math.log10(f / 100.0)
def db(y): return -70.0 * (y - y0) / (y70 - y0)
def blau(r, g, b): return b > 150 and r < 90 and g < 90
fs = [float(a) for a in sys.argv[2:]] or [140, 150, 160, 180, 200, 210, 220, 230, 235, 240, 245, 247, 250, 255, 260, 265, 270, 275, 280, 290, 300, 320, 340, 360]
for f in fs:
    x = int(round(xf(f)))
    ys = [y for y in range(int(y0), int(y70)) for xx in (x - 1, x, x + 1) if blau(*im.getpixel((xx, y)))]
    if ys:
        print(f"{f:6.1f} Hz  blau {db(min(ys)):6.1f} .. {db(max(ys)):6.1f} dB")
    else:
        print(f"{f:6.1f} Hz  keine blaue Spur")
