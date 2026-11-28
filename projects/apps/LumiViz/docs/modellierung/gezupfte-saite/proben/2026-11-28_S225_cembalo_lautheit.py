"""S225, 34k-7d-4 (d) — welches Band traegt den Unterschied der Lautheit am Hoerort zwischen Kern und Bezug?

Aufruf (vom Projekt-Root):
    python -X utf8 -B <dieses Skript> <ordner> [<fall> ...]
<ordner> enthaelt die Stegkraft des Kerns je Fall als <fall>.f64 (N, 48 kHz, ab dem Anfang wie der Bezug), geschrieben vom
Fall „InstrumentModels 34k-7d-4 Hoerort und Lautheit gegen den Bezug“ mit LUMIVIZ_34K7D4_KRAFT=<ordner>. Ohne Faelle:
cembalo_36, cembalo_60, cembalo_84, gitarre_57 (Gegenprobe).

Je Fall: die Lautheit (Momentary-Maximum) am Hoerort aus der Kraft des Kerns und aus der des Bezugs, beide mit derselben
Abstrahlung p = Fz * Hz auf der Geraden w - i s0 (wie `rechne` im Bezug); der Pegel der Kraft und des Drucks je Oktave
im Fenster 0,02-0,42 s (Kern minus Bezug); und die Lautheit, wenn in der Kraft des Kerns ein Band durch das des Bezugs
ersetzt wird — das Band, das den Unterschied traegt, bringt ihn auf null.
"""
import importlib.util
import pathlib
import sys

import numpy as np

ROOT = pathlib.Path.cwd()
P = ROOT / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("bezug", P / "2026-11-26_S222_bezug_zupf.py")
bz = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bz)
ps, kd = bz.ps, bz.kd

BAENDER = [(0, 20), (20, 250), (250, 1000), (1000, 2000), (2000, 4000), (4000, 8000), (8000, 12000), (12000, 16000), (16000, 24001)]


def bezugskraft(instrument, taste, stufe, w):
    """Die Stegkraft senkrecht des Bezugs als Zeitreihe und die Abstrahlung Hz am Stegpunkt (wie `rechne`)."""
    import json
    saiten, laengen, stegtaste, xp, d, winkel, breite, tempo, neigung = bz.eingaben(instrument, taste, stufe)
    koerper = bz.KOERPER[instrument]
    kp = ps.lade_koerper(koerper)
    roh = json.loads((ps.KOERPER / f"{koerper}.lvinstbody").read_text(encoding="utf-8"))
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
        for j in range(S):
            Y[:, 2 * i, 2 * j] += yd
    F = bz.stegkraft(saiten, laengen, xp, d, winkel, breite, tempo, neigung, Y, w, kipp=bz.KIPP[instrument])
    Fz = F[:, 0::2].sum(axis=1)
    _, Hz, _ = ps.koerper_kurven2(kp, punkt, w, tan)
    return ps.zeit(Fz[:, None])[:, 0], Hz


def druck(kraft, Hz):
    return ps.zeit(kd.spektrum_s0(kraft[:, None]) * Hz)


def band(x, lo, hi):
    X = np.fft.rfft(x)
    hz = np.fft.rfftfreq(len(x), 1 / ps.FS)
    X[(hz < lo) | (hz >= hi)] = 0
    return np.fft.irfft(X, len(x))


def band_db(x, lo, hi, von, bis):
    s = x[int(von * ps.FS):int(bis * ps.FS)]
    if s.ndim == 1:
        s = s[:, None]
    S2 = (np.abs(np.fft.rfft(s * np.hanning(len(s))[:, None], axis=0)) ** 2).sum(axis=1)
    hz = np.fft.rfftfreq(len(s), 1 / ps.FS)
    return 10 * np.log10(S2[(hz >= lo) & (hz < hi)].sum() + 1e-300)


def main():
    ordner = pathlib.Path(sys.argv[1])
    namen = sys.argv[2:] or ["cembalo_36", "cembalo_60", "cembalo_84", "gitarre_57"]
    w = ps.frequenzen()
    faelle = {f[0]: f for f in bz.faelle()}
    v = ps.VORLAUF
    for name in namen:
        _, instrument, taste, stufe = faelle[name]
        fb, Hz = bezugskraft(instrument, taste, stufe, w)
        fk = np.fromfile(ordner / f"{name}.f64", dtype=np.float64)
        n = min(len(fb), len(fk))
        fb, fk = fb[:n], fk[:n]
        pb, pk = druck(fb, Hz), druck(fk, Hz)
        lb, lk = ps.momentary_max(pb), ps.momentary_max(pk)
        print(f"{name}: Lautheit Bezug {lb:.4f} LUFS, Kern {lk:.4f} LUFS, Kern minus Bezug {lk - lb:+.4f} LU", flush=True)
        print("    Band Hz            Kraft dB  Druck dB  (0,02-0,42 s, Kern minus Bezug) | Druck Bezug dB | Lautheit mit Band des Bezugs LU")
        for lo, hi in BAENDER:
            dk = band_db(fk, lo, hi, v, v + 0.4) - band_db(fb, lo, hi, v, v + 0.4)
            dp = band_db(pk, lo, hi, v, v + 0.4) - band_db(pb, lo, hi, v, v + 0.4)
            gemischt = fk + band(fb - fk, lo, hi)
            lm = ps.momentary_max(druck(gemischt, Hz))
            print(f"    {lo:5d}-{hi:5d}      {dk:+8.3f}  {dp:+8.3f}                              | {band_db(pb, lo, hi, v, v + 0.4):8.1f}       | {lm - lb:+.4f}",
                  flush=True)


if __name__ == "__main__":
    main()
