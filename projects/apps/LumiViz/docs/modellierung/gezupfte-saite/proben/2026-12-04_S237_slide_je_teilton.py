# -*- coding: utf-8 -*-
"""S237, GW4 a: glattes Gleiten je Teilton — die Saite mit bewegtem Ende exakt gegen Abbilder des Rings.

Frage (GW4 a): Warum liegen am Kern nach einem glatten Slide Grundton und Teiltoene je Teilton neben 20 lg(L0 / L1), obwohl
der Pegel im Band stimmt?

Befund zur Probe S236 (`2026-12-04_S236_slide_glatt.py`): ihr Abbild des Rings schrieb v = −rueck in den Ring. Am starren Steg
gilt aber ring = u − v⁺ = −v⁺ = rueck: der Umlauf traegt +1, nicht −1. Mit −1 schwingt der Ring auf (k + ½) f_s / N — an
n f₀ steht nichts, die Messung je Teilton griff an den Rand ihres Suchfensters. Im Band (Energie) fiel das nicht auf.

Abbilder hier (ohne Verlust, ohne Dispersion, 96 kHz, Lage je 24 Takte auf 1/1024 Halbton, Faktor exp(m(t) − m(t − N))):
  ganz      nur der ganzzahlige Verzug round(2 L f_s / c)
  thiran    wie der Kern: N = floor(D_ges − 4,5), Thiran 5 in transponierter Direktform II, bei neuen Beiwerten bleibt der
            Zustand (`Iir::setzeBeiwerte`)
  thiran1   dasselbe Thiran in Direktform I: die Eingaenge liest es im Ring (bei einem Sprung von N ruecken sie mit), sein
            Zustand sind nur die eigenen letzten Ausgaenge — die sind bei stetigem Gesamtverzug dieselben
  thiranfest  wie thiran, aber N bleibt ueber den ganzen Weg fest (D wandert): trennt den Sprung von N vom Wandern der Beiwerte
  lagrange  N und ein Lagrange 5. Ordnung, der im Ring an der gebrochenen Stelle liest (kein Zustand)
Je Abbild: Pegel im Band und je Teilton nachher gegen vorher. Ohne Verlust gibt es kein Abklingen, die vier Stuecke der
Messung muessen gleich sein (gemeldet wird ihre Spanne).

Aufruf: python -X utf8 -B 2026-12-04_S237_slide_je_teilton.py <merkordner> [ausgabe.txt] [ms je Halbton]
        (der Merkordner haelt die exakten Loesungen als .npy, sie rechnen je rund eine Minute)
"""
import importlib.util
import os
import sys
from math import comb

import numpy as np

HIER = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("s236", os.path.join(HIER, "2026-12-04_S236_slide_glatt.py"))
s236 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(s236)

FS = s236.FS
C = s236.C
L0 = s236.L0
VORHER = s236.VORHER
SCHRITT = s236.SCHRITT
TEILE = 1024.0
ORDNUNG = 5


def thiran(D, N=ORDNUNG):
    a = [1.0]
    for k in range(1, N + 1):
        p = 1.0
        for n in range(N + 1):
            p *= (D - N + n) / (D - N + k + n)
        a.append((-1.0 if k % 2 else 1.0) * comb(N, k) * p)
    return a


def lagrange(f, N=ORDNUNG):
    """Gewichte fuer den Verzug f + (N − 1) / 2 … an den Stuetzen 0 … N, d = f + 2 (f in [0, 1))."""
    d = f + (N - 1) // 2
    h = []
    for k in range(N + 1):
        w = 1.0
        for m in range(N + 1):
            if m != k:
                w *= (d - m) / (k - m)
        h.append(w)
    return h


def ring(halbtoene, dauer, ende, art, faktor=True, umgestimmt=False):
    """art: 'ganz', 'thiran', 'lagrange'. umgestimmt: beim Sprung von N wird der Zustand des Thiran neu aus dem Ring belegt."""
    n = int(ende * FS)

    def lage(t):  # Halbtoene ueber der Anfangslage, auf 1/1024 gerundet (wie `gerundet` in der Schleife)
        w = min(max((t / FS - VORHER) / dauer, 0.0), 1.0)
        return round(halbtoene * w * TEILE) / TEILE

    def umlauf(l):
        return 2.0 * L0 * 2.0 ** (-l / 12.0) / C * FS

    def mass(t):
        w = min(max((t / FS - VORHER) / dauer, 0.0), 1.0)
        return halbtoene * w * np.log(2.0) / 12.0

    D0 = umlauf(0.0)
    R = int(max(D0, umlauf(halbtoene))) + 16
    r = [0.0] * R
    # die Anfangswelle: v⁺ am Steg ueber einen Umlauf aus dem exakten g, auf das Raster des Rings interpoliert (periodisch)
    m = int(s236.FS_EXAKT / FS)
    g0 = s236.anfang(int(round(2 * L0 / C * s236.FS_EXAKT)), 1.0 / s236.FS_EXAKT)
    v_fein = -np.gradient(g0, 1.0 / s236.FS_EXAKT)
    per = len(v_fein)
    stelle = 0
    for k in range(R):  # die letzten R Takte vor t = 0: v(t) periodisch mit D0
        tt = (k - R) * m  # in feinen Takten
        r[k] = float(v_fein[tt % per])
    stelle = 0  # naechster Schreibplatz (der Ring ist voll, r[stelle] ist der aelteste)
    aus = np.zeros(n)
    z = [0.0] * (ORDNUNG + 1)
    yh = [0.0] * ORDNUNG  # thiran1: die letzten Ausgaenge, juengster zuerst
    Nfest = int(np.floor(min(D0, umlauf(halbtoene)) - (ORDNUNG - 0.5)))
    b = a = None
    h = None
    N = None
    gl = 1.0
    letzte = None
    for t in range(n):
        if t % SCHRITT == 0:
            l = lage(t)
            if l != letzte:
                letzte = l
                Dg = umlauf(l)
                if art == "ganz":
                    N = int(round(Dg))
                elif art in ("thiran", "thiran1", "thiranfest"):
                    Nneu = Nfest if art == "thiranfest" else int(np.floor(Dg - (ORDNUNG - 0.5)))
                    a = thiran(Dg - Nneu)
                    b = a[::-1]
                    if umgestimmt and N is not None and Nneu != N:
                        # der Zustand, den das neue Glied haette, wenn es die letzten Takte des Rings schon gelesen haette:
                        # 64 Takte Vorlauf aus dem Ring (ohne Faktor — er liegt nahe 1)
                        z = [0.0] * (ORDNUNG + 1)
                        for j in range(64, 0, -1):
                            x = r[(stelle - Nneu - j) % R]
                            y = b[0] * x + z[0]
                            for k in range(1, ORDNUNG + 1):
                                z[k - 1] = b[k] * x - a[k] * y + (z[k] if k < ORDNUNG else 0.0)
                    N = Nneu
                else:
                    Nneu = int(np.floor(Dg)) - (ORDNUNG - 1) // 2
                    h = lagrange(Dg - np.floor(Dg))
                    N = Nneu
            if faktor:
                nn = int(round(umlauf(lage(t))))
                gl = float(np.exp(mass(t) - mass(t - nn)))
        if art == "ganz":
            rueck = r[(stelle - N) % R]
        elif art == "thiran1":
            rueck = 0.0
            for k in range(ORDNUNG + 1):
                rueck += b[k] * r[(stelle - N - k) % R]
            for k in range(1, ORDNUNG + 1):
                rueck -= a[k] * yh[k - 1]
            yh = [rueck] + yh[:-1]
        elif art in ("thiran", "thiranfest"):
            x = r[(stelle - N) % R]
            y = b[0] * x + z[0]
            for k in range(1, ORDNUNG + 1):
                z[k - 1] = b[k] * x - a[k] * y + (z[k] if k < ORDNUNG else 0.0)
            rueck = y
        else:
            rueck = 0.0
            for k in range(ORDNUNG + 1):
                rueck += h[k] * r[(stelle - N - k) % R]
        if art == "thiran1":
            pass  # der Faktor wirkt hinter dem Glied; yh haelt den Ausgang des Glieds selbst
        rueck *= gl
        aus[t] = rueck
        r[stelle] = rueck
        stelle = (stelle + 1) % R
    return aus


def zerlege(x, f0, n, von, bis):
    """Wie `teiltonAuf`: Frequenz am Gipfel, Pegel in vier Stuecken. Gibt Frequenz, Mittel und Spanne der Stuecke."""
    a, e = int(von * FS), int(bis * FS)
    Nf = 1 << 18
    s = x[a:e] * np.hanning(e - a)
    X = np.abs(np.fft.rfft(s, Nf))
    f = np.fft.rfftfreq(Nf, 1.0 / FS)
    sel = np.where((f > f0 * (n - 0.3)) & (f < f0 * (n + 0.3)))[0]
    bb = sel[np.argmax(X[sel])]
    y0, y1, y2 = np.log(X[bb - 1:bb + 2] + 1e-300)
    fn = (bb + 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2)) * FS / Nf
    m = (e - a) // 4
    w = np.hanning(m)
    ys = []
    for k in range(4):
        i = np.arange(a + k * m, a + (k + 1) * m)
        ys.append(20 * np.log10(np.abs(np.sum(x[i] * np.exp(-2j * np.pi * fn * i / FS) * w)) + 1e-300))
    return fn, float(np.mean(ys)), float(np.max(ys) - np.min(ys))


def exakt_gemerkt(ordner, ht, dauer, ende, ms):
    datei = os.path.join(ordner, f"exakt_{ht:+d}_{ms:g}.npy")
    if os.path.exists(datei):
        return np.load(datei)
    F = s236.exakt(ht, dauer, ende)
    np.save(datei, F)
    return F


def main():
    ordner = sys.argv[1]
    out = open(sys.argv[2], "w", encoding="utf-8") if len(sys.argv) > 2 else sys.stdout
    ms = float(sys.argv[3]) if len(sys.argv) > 3 else 40.0
    f00 = C / (2 * L0)
    print(f"S237 glattes Gleiten je Teilton, ohne Verlust: c = {C:.2f} m/s, L0 = {L0} m, f0 = {f00:.2f} Hz, {ms:g} ms je Halbton", file=out)
    print("je Zeile: Band nachher − vorher | je Teilton 1–6 nachher − vorher minus Soll (groesste Spanne der vier Stuecke)", file=out)
    arten = (("exakt", None), ("ganz", dict(art="ganz")), ("thiran", dict(art="thiran")), ("thiran, N fest", dict(art="thiranfest")),
             ("thiran Direktform I", dict(art="thiran1")), ("lagrange", dict(art="lagrange")), ("thiran ohne Faktor", dict(art="thiran", faktor=False)))
    for ht in (1, 3, 7, -1, -3, -7):
        dauer = abs(ht) * ms / 1000.0
        ende = VORHER + dauer + 0.3
        soll = 20 * np.log10(np.exp2(ht / 12.0))
        f1 = f00 * np.exp2(ht / 12.0)
        print(f"{ht:+d} Halbtoene, soll {soll:+.3f} dB", file=out)
        for name, kw in arten:
            x = exakt_gemerkt(ordner, ht, dauer, ende, ms) if kw is None else ring(ht, dauer, ende, **kw)
            band = s236.band_db(x, VORHER + dauer + 0.05, VORHER + dauer + 0.25) - s236.band_db(x, VORHER - 0.2, VORHER)
            teile, spanne, stark = [], 0.0, []
            for n in range(1, 7):
                fv, yv, sv = zerlege(x, f00, n, VORHER - 0.25, VORHER - 0.01)
                fn, yn, sn = zerlege(x, f1, n, VORHER + dauer + 0.01, VORHER + dauer + 0.25)
                teile.append(yn - yv - (soll if not (kw and kw.get("faktor") is False) else 0.0))
                stark.append(yv)
                spanne = max(spanne, sv, sn)
            rel = " ".join(f"{v - max(stark):+.0f}" for v in stark)
            print(f"  {name:20s} {band:+7.3f} | " + " ".join(f"{v:+6.2f}" for v in teile) + f" ({spanne:.2f}) | Staerke vorher {rel}", file=out, flush=True)


if __name__ == "__main__":
    main()
