"""S317, 36-5: die Stegmobilitaet des Kontrabasses aus Guettler, Buen & Askenfelt 2008, Abb. 7 (Vektorgrafik, PDF-S. 7) lesen.

Aufruf: python -X utf8 -B <diese Datei> <gba7.svg> <ziel.npz>
gba7.svg: pdftocairo -svg -f 7 -l 7 <Guettler_Buen_Askenfelt_2008_...pdf> gba7.svg (bleibt ausserhalb des Repos)
Gelesen werden die durchgezogenen Kurven: rot = auf Schaumstoff ("cushion"), gruen = auf dem nachgiebigen Boden ("pliant").
Die Phase liegt zwischen -90 und -270 Grad und steigt ueber einer Resonanz: gezeichnet ist die Phase der Impedanz, Kraft und
Beschleunigung zaehlen gegeneinander. Phase der Mobilitaet = -(Phase + 180 Grad), Re Y >= 0 ueberall.
Probe der Achse: |Y| = 10^(L/10) oder 10^(L/20)? Fuer eine Summe von Moden legt die Phase den Verlauf des Betrags fest.
"""
import importlib.util
import os
import pathlib
import sys
from concurrent.futures import ProcessPoolExecutor

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
import numpy as np  # noqa: E402
from scipy.optimize import nnls  # noqa: E402

spec = importlib.util.spec_from_file_location("m", pathlib.Path(__file__).parent / "2026-12-28_S317_maestre_lesen.py")
m = importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)
RED, GREEN = "rgb(100%, 0%, 0%)", "rgb(0%, 74.899292%, 0%)"
# Gitterlinien der Seite (pt): 20 und 500 Hz; -10 und -40 dB; -90 und -270 Grad
X20, X500, Y10, Y40, P90, P270 = 137.76, 364.2, 126.96, 238.56, 252.84, 296.82


def curves(svg):
    """{Kurve: (f, L in dB, Phase in Grad)} auf einem Raster von 0,5 Hz, 20 bis 498 Hz."""
    f = np.arange(20.0, 498.0, 0.5)
    out = {}
    paths = [(c, x, y) for c, x, y in m.paths(svg) if c in (RED, GREEN) and len(x) > 100 and y.max() < 310]
    for name, colour in (("cushion", RED), ("pliant", GREEN)):
        part = []
        for magnitude in (True, False):
            x, y = next((x, y) for c, x, y in paths if c == colour and (y.max() < 245) == magnitude)
            part.append(np.interp(f, 20 * 25 ** ((x - X20) / (X500 - X20)), y))
        out[name] = (f, -10 - 30 * (part[0] - Y10) / (Y40 - Y10), -90 - 180 * (part[1] - P90) / (P270 - P90))
    return out


def modal(f, Y, poles, qs=(6, 10, 16, 25, 40, 65, 100)):
    """Komplexer Ausgleich mit nichtnegativen Residuen auf einem Raster von Polen: relativer Fehler."""
    w = 2 * np.pi * f[:, None]
    w0 = 2 * np.pi * np.repeat(poles, len(qs))[None, :]
    q = np.tile(qs, len(poles))[None, :]
    A = 1j * w / (w0 ** 2 - w ** 2 + 1j * w * w0 / q)
    A = np.concatenate([A, 1j * w, 1 / (1j * w)], axis=1) / np.abs(Y)[:, None]     # Moden darueber (Steife), Masse darunter
    scale = np.sqrt((np.abs(A) ** 2).sum(axis=0))
    b = Y / np.abs(Y)
    r = nnls(np.concatenate([A.real, A.imag]) / scale, np.concatenate([b.real, b.imag]), maxiter=20000)[1]
    return r / np.sqrt(len(f))


def job(args):
    name, k, f, level, phase = args
    s = (f > 40) & (f < 490)
    Y = 10 ** (level[s] / k) * np.exp(-1j * np.radians(phase[s] + 180))
    return name, k, modal(f[s], Y, 40 * (520 / 40) ** (np.arange(110) / 109))


if __name__ == "__main__":
    c = curves(sys.argv[1])
    np.savez(sys.argv[2], **{f"{n}_{k}": v for n, t in c.items() for k, v in zip(("f", "dB", "deg"), t)})
    for n, (f, level, phase) in c.items():
        s = f > 40
        print(f"{n}: Re Y < 0 an {100 * np.mean(np.cos(np.radians(phase[s] + 180)) < 0):.1f} %; Phase {phase[s].min():.0f} bis {phase[s].max():.0f} Grad")
    with ProcessPoolExecutor(6) as pool:
        for n, k, r in pool.map(job, [(n, k, *t) for n, t in c.items() for k in (7, 10, 14, 20, 28)]):
            print(f"{n:8s} |Y| = 10^(L/{k}): komplexer Fehler des Ausgleichs {100 * r:.1f} %", flush=True)
