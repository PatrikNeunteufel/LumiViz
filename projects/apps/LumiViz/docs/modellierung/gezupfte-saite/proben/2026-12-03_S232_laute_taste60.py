"""S232, LH1 a: der Druck der Laute an Taste 60 (Messfall 34k-7f: -43,3 Cent, Stegkraft +0,4 Cent).

Rechnet die Tasten der Laute wie der Bezug S222 (`2026-11-26_S222_bezug_zupf.py`, `rechne`: Stegkraft der Saiten am Koerper,
Druck am ersten Hoerort, ohne Mitschwingen) und misst den Grundton wie `grundtonAusTeiltoenen` (InstrumentMeasure/Grundton:
Hann 0,1-0,5 s nach dem Einsatz, Spitze je Teilton in +-50 Cent um k * Schaetzung, Gerade (f_k/k)^2 = f0^2 + f0^2 B k^2 mit
Gewicht Amplitude^2, zweiter Durchgang +-20 Cent) an der Stegkraft und am Druck. Je Teilton Lage (Cent gegen k * f0 der
gleichstufigen Note) und Pegel. Gegenprobe: dieselbe Taste mit der Deckenmode bei 264 Hz an anderer Lage (`--mode <Hz>`).

Aufruf aus dem Projekt-Root:
  python -X utf8 -B <dieses Skript> [taste ...] [--mode <Hz>]
"""
import importlib.util
import json
import pathlib
import sys

import numpy as np

ROOT = pathlib.Path.cwd()
P = ROOT / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("bezug", P / "2026-11-26_S222_bezug_zupf.py")
bz = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bz)
ps = bz.ps
FS = ps.FS


def spitze(seg, f_lo, f_hi):
    """Lage und Betrag der groessten Spitze von |X(f)| in [f_lo, f_hi] (Raster 0,05 Cent, dann Parabel)."""
    n = np.arange(len(seg)) / FS
    f = f_lo * 2 ** (np.arange(0, 1200 * np.log2(f_hi / f_lo), 0.05) / 1200)
    a = np.abs(np.exp(-2j * np.pi * f[:, None] * n[None, :]) @ seg)
    i = int(np.argmax(a))
    if i == 0 or i == len(a) - 1:
        return None, a[i]
    y0, y1, y2 = np.log(a[i - 1:i + 2])
    d = 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2)
    return f[i] * 2 ** (d * 0.05 / 1200), a[i]


def grundton(x, schaetz, ab=0.1, dauer=0.4, hoechstens=8, unten=60.0):
    v = int((ps.VORLAUF + ab) * FS)
    seg = x[v:v + int(dauer * FS)] * np.hanning(int(dauer * FS))
    f0, B, breite, teile = schaetz, 0.0, 50.0, []
    for _ in range(2):
        teile = []
        for k in range(1, hoechstens + 1):
            m = k * f0 * np.sqrt(1.0 + B * k * k)
            fk, a = spitze(seg, m * 2 ** (-breite / 1200), m * 2 ** (breite / 1200))
            if fk is not None:
                teile.append((k, fk, a))
        amax = max(t[2] for t in teile)
        teile = [t for t in teile if 20 * np.log10(t[2] / amax) > -unten]
        k = np.array([t[0] for t in teile], float)
        y = np.array([(t[1] / t[0]) ** 2 for t in teile])
        g = np.array([t[2] for t in teile]) ** 2
        if len(teile) > 1:
            A = np.stack([np.ones_like(k), k ** 2], axis=1) * np.sqrt(g)[:, None]
            c = np.linalg.lstsq(A, y * np.sqrt(g), rcond=None)[0]
            f0, B = np.sqrt(c[0]), c[1] / c[0]
        else:
            f0 = teile[0][1]
        breite = 20.0
    return f0, teile, amax


def fall(taste, mode=None):
    kp = ps.lade_koerper("lute")
    roh = json.loads((ps.KOERPER / "lute.lvinstbody").read_text(encoding="utf-8"))
    if mode is not None:
        j = int(np.argmin(np.abs(kp["f"] - 264.0)))
        kp["f"] = kp["f"].copy()
        kp["f"][j] = mode
    w = ps.frequenzen()
    saiten, laengen, stegtaste, xp, d, winkel, breite, tempo, neigung = bz.eingaben("laute", taste, 0.0)
    punkt = kp["tasten"].index(stegtaste)
    datei = len(roh["modes"])
    tan = ps.richtung_von(kp)
    nur = {"f": kp["f"][:datei], "eta": kp["eta"][:datei], "steg": kp["steg"][:datei], "G": kp["G"][:datei]}
    S = len(saiten)
    Y, _ = ps.koerper_matrix(nur, w, tan[:datei], [punkt] * S)
    _, phi2 = bz.daempfer(roh["statistical"], punkt)
    wn = 2 * np.pi * bz.DAEMPFER_MITTEN
    yd = (1j * w[:, None] / (wn[None, :] ** 2 - w[:, None] ** 2 + 1j * bz.DAEMPFER_ETA * wn[None, :] * w[:, None])) @ phi2
    for i in range(S):
        for jj in range(S):
            Y[:, 2 * i, 2 * jj] += yd
    F = bz.stegkraft(saiten, laengen, xp, d, winkel, breite, tempo, neigung, Y, w, kipp=bz.KIPP["laute"])
    Fz = F[:, 0::2].sum(axis=1)
    _, Hz, _ = ps.koerper_kurven2(kp, punkt, w, tan)
    kraft = ps.zeit(Fz[:, None])[:, 0]
    p = ps.zeit(Fz[:, None] * Hz[:, :1])[:, 0]
    soll = 440.0 * 2 ** ((taste - 69) / 12)
    cent = lambda a, b: 1200 * np.log2(a / b)  # noqa: E731
    kopf = f"Taste {taste} ({soll:.2f} Hz)" + ("" if mode is None else f", Deckenmode 264 -> {mode:.1f} Hz")
    print(kopf)
    for name, x in (("Stegkraft", kraft), ("Druck", p)):
        f0, teile, amax = grundton(x, soll)
        lagen = " ".join(f"{t[0]}:{cent(t[1], t[0] * soll):+.1f}/{20 * np.log10(t[2] / amax):.0f}" for t in teile)
        print(f"  {name:9s} Grundton {cent(f0, soll):+6.1f} Cent   Teilton:Cent/dB  {lagen}")
    # das Spektrum des Drucks um den Grundton ueber 0,1-0,5 s und 0,1-2 s: die Spitzen
    for ab, dauer in ((0.1, 0.4), (0.1, 2.0)):
        v = int((ps.VORLAUF + ab) * FS)
        seg = p[v:v + int(dauer * FS)] * np.hanning(int(dauer * FS))
        f = np.arange(240.0, 290.0, 0.1)
        a = 20 * np.log10(np.abs(np.exp(-2j * np.pi * f[:, None] * (np.arange(len(seg)) / FS)[None, :]) @ seg) + 1e-30)
        gipfel = [i for i in range(1, len(a) - 1) if a[i] > a[i - 1] and a[i] >= a[i + 1] and a[i] > a.max() - 30]
        print(f"  Druck {ab:.1f}-{ab + dauer:.1f} s, Spitzen 240-290 Hz: " + ", ".join(f"{f[i]:.1f} Hz {a[i] - a.max():+.1f} dB" for i in gipfel))


def main():
    args = sys.argv[1:]
    mode = None
    if "--mode" in args:
        i = args.index("--mode")
        mode = float(args[i + 1])
        del args[i:i + 2]
    for t in (int(a) for a in args) if args else (59, 60, 61):
        fall(t, mode)


if __name__ == "__main__":
    main()
