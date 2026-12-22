"""Gegenprobe zu Bericht 54 (Ballade Op. 23): eigene Ausrichtung Noten -> Aufnahme, ohne Code der Werkbank.

Verfahren: Halbton-Spektrum (MIDI 28-100, log, je Band und Rahmen mittelwertfrei) gegen eine Schablone je Sechzehntel
(Grundton und vier Teiltoene der klingenden Noten), dazu der Anstieg in den Baendern der neu angeschlagenen Noten.
Viterbi ueber (Viertel, Tempostufe, Zeit): jedes Viertel hat EIN Tempo, der Wechsel von Viertel zu Viertel kostet nach
dem Logarithmus des Verhaeltnisses. Damit kann die Ausrichtung keinen Takt auf Zehntelsekunden zusammendruecken, wie es
die DTW des Berichts tut.

Aufruf: python 2026-12-21_S302_gegenprobe_ballade.py <mp3> <loop-ordner> <ausgabe.tsv> <erster Takt|frei> <letzter Takt|frei> [Strafe]
"""
import importlib.util
import math
import subprocess
import sys

import numpy as np

RATE, HOP, N = 8000, 160, 1600          # 20 ms Schritt, 200 ms Fenster
TIEF, HOCH = 28, 100
STUFEN = np.geomspace(22.0, 620.0, 49)  # Viertel je Minute, rund 7 % je Stufe
SPRUNG = 7                              # so viele Stufen darf das Tempo je Viertel wechseln


def lies(pfad):
    roh = subprocess.run(["ffmpeg", "-v", "error", "-i", pfad, "-ac", "1", "-ar", str(RATE), "-f", "f32le", "-"],
                         capture_output=True, check=True).stdout
    return np.frombuffer(roh, np.float32)


def merkmale(x):
    n = 1 + (len(x) - N) // HOP
    fenster = np.hanning(N)
    nfft = 8192
    f = np.fft.rfftfreq(nfft, 1 / RATE)
    midi = 69 + 12 * np.log2(np.maximum(f, 1) / 440)
    lage = [np.where(np.abs(midi - m) <= 0.5)[0] for m in range(TIEF, HOCH + 1)]
    s = np.zeros((n, len(lage)), np.float32)
    for a in range(0, n, 500):
        idx = np.arange(a, min(n, a + 500))[:, None] * HOP + np.arange(N)[None]
        p = np.abs(np.fft.rfft(x[idx] * fenster, nfft)) ** 2
        for j, l in enumerate(lage):
            s[a:a + 500, j] = p[:, l].max(1) if len(l) else 0
    s = np.log10(s + 1e-7 * s.max())
    s -= np.median(s, 0)                 # Rauschen und Frequenzgang der Platte je Band
    s = np.maximum(s, 0)
    anstieg = np.zeros_like(s)
    anstieg[3:-3] = np.maximum(s[6:] - s[:-6], 0)
    def norm(m):
        m = m - m.mean(1, keepdims=True)
        return m / (np.linalg.norm(m, axis=1, keepdims=True) + 0.5)
    return norm(s), norm(anstieg)


def noten(ordner):
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location("ball", ordner + "/ballade_op23.py")
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    name = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
    def midi(t):
        return 12 * (int(t[-1]) + 1) + name[t[0]] + t.count("#") - t[1:].count("b")
    ort, viertel, alle = 0, [], []
    for t in sorted(m.TAKTE):
        d = m.TAKTE[t]
        breite = int(round(16 * d.get("takte", 1)))
        for feld in ("rh", "lh"):
            for e in d.get(feld, []):
                alle.append((ort + e[0], e[1], [midi(z) for z in e[2]]))
        viertel += [(t, k) for k in range(breite // 4)]
        ort += breite
    klang = np.zeros((ort + 64, HOCH - TIEF + 1))
    neu = np.zeros_like(klang)
    teil = [(0, 1.0), (12, .6), (19, .4), (24, .3), (28, .2)]
    for a, dauer, hs in alle:
        i = int(a + 1e-3)
        for h in hs:
            for dh, g in teil:
                j = h + dh - TIEF
                if 0 <= j < klang.shape[1]:
                    e = max(i + 1, int(math.ceil(a + dauer - 1e-3)))
                    klang[i:e, j] = np.maximum(klang[i:e, j], g * 0.93 ** np.arange(e - i))
                    neu[i, j] = max(neu[i, j], g)
    klang, neu = klang[:ort], neu[:ort]
    def norm(m):
        voll = m.sum(1, keepdims=True) > 0
        m = m - m.mean(1, keepdims=True)
        return np.where(voll, m / (np.linalg.norm(m, axis=1, keepdims=True) + 1e-9), 0)
    return viertel, norm(klang), norm(neu)


def main():
    mp3, ordner, aus, erster, letzter = sys.argv[1:6]
    strafe = float(sys.argv[6]) if len(sys.argv) > 6 else 40.0
    x = lies(mp3)
    s, d = merkmale(x)
    viertel, klang, neu = noten(ordner)
    q0 = 0 if erster == "frei" else viertel.index((int(erster), 0))
    q1 = len(viertel) if letzter == "frei" else max(i for i, v in enumerate(viertel) if v[0] == int(letzter)) + 1
    ende = np.where(np.abs(x) > 0.1 * np.abs(x).max())[0][-1] // HOP
    T, V = len(s), len(STUFEN)
    frames = 60 / STUFEN / (HOP / RATE)
    dauer = np.maximum(1, np.round(frames)).astype(int)
    W = -1e9
    D = np.full((V, T + 1), W, np.float32)
    zurueck = np.zeros((q1 - q0, V, T + 1), np.int8)
    startfenster = int(6 / 0.02)
    D[:, :startfenster] = 0
    beginn = np.zeros((q1 - q0,), bool)
    beste = (W, None)
    kosten = strafe * np.log(STUFEN[1] / STUFEN[0]) ** 2 * np.arange(-SPRUNG, SPRUNG + 1) ** 2
    for q in range(q0, q1):
        if q > q0 and erster == "frei" and viertel[q][0] <= 160:
            # freier Anfang: die Seite darf hier beginnen (Markierung 100 im Rueckweg)
            frei = np.zeros(startfenster, np.float32)
        else:
            frei = None
        # Beobachtung je Sechzehntel, aufsummiert
        ks = np.concatenate([np.zeros((4, 1)), np.cumsum(klang[4 * q:4 * q + 4] @ s.T, 1)], 1)
        an = neu[4 * q:4 * q + 4] @ d.T
        an = np.concatenate([an, np.zeros((4, 1))], 1)
        E = np.full_like(D, W)
        R = np.zeros((V, T + 1), np.int8)
        for k in range(-SPRUNG, SPRUNG + 1):
            ziel = slice(max(0, k), min(V, V + k))
            quelle = slice(max(0, -k), min(V, V - k))
            w = D[quelle] - kosten[k + SPRUNG]
            besser = w > E[ziel]
            E[ziel] = np.where(besser, w, E[ziel])
            R[ziel] = np.where(besser, k, R[ziel])
        if frei is not None:
            besser = frei > E[:, :startfenster]
            E[:, :startfenster] = np.where(besser, 0, E[:, :startfenster])
            R[:, :startfenster][besser] = 100
        zurueck[q - q0] = R
        D = np.full_like(D, W)
        for v in range(V):
            L = dauer[v]
            if L >= T:
                continue
            t0 = np.arange(0, T + 1 - L)
            w = E[v, t0].copy()
            for i in range(4):
                a = t0 + int(round(i * frames[v] / 4))
                b = t0 + int(round((i + 1) * frames[v] / 4)) if i < 3 else t0 + L
                w += ks[i, b] - ks[i, a] + 6.0 * an[i, np.minimum(a, T)]
            D[v, L:] = w
        if q >= q1 - 1 or letzter == "frei":
            fenster = D[:, max(0, ende - 100):min(T + 1, ende + 100)] if letzter == "frei" else D[:, ende - 700:]
            versatz = max(0, ende - 100) if letzter == "frei" else ende - 700
            i = np.unravel_index(fenster.argmax(), fenster.shape)
            if fenster[i] > beste[0]:
                beste = (float(fenster[i]), (q, int(i[0]), int(i[1]) + versatz))
    q, v, t = beste[1]
    weg = []
    while q >= q0:
        anfang = t - dauer[v]
        guete = float(np.mean([klang[4 * q + i] @ s[anfang + int(i * dauer[v] / 4):max(anfang + int(i * dauer[v] / 4) + 1,
                      anfang + int((i + 1) * dauer[v] / 4))].mean(0) for i in range(4)]))
        weg.append((viertel[q][0], viertel[q][1] + 1, anfang * 0.02 + 0.1, STUFEN[v], guete))
        k = int(zurueck[q - q0, v, anfang])
        if k == 100:
            break
        v, t, q = v - k, anfang, q - 1
    weg.reverse()
    with open(aus, "w", encoding="utf-8", newline="\n") as f:
        f.write("Takt\tViertel\tZeit_s\tTempo\tGuete\n")
        for w in weg:
            f.write("%d\t%d\t%.2f\t%.0f\t%.3f\n" % w)
    print(aus, "Takte", weg[0][0], "-", weg[-1][0], "Zeit %.2f-%.2f" % (weg[0][2], t * 0 + weg[-1][2]), "Summe %.0f" % beste[0],
          "Guete %.3f" % np.mean([w[4] for w in weg]))


main()
