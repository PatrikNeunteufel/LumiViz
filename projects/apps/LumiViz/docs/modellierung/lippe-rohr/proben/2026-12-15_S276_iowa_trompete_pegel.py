"""Iowa MIS Trompete in B 2003 (ohne Vibrato), AR3 a (S276): Tonleiterstuecke in Einzeltoene zerlegen und je Ton den
Pegel messen wie an der Posaune (`2026-12-15_S276_iowa_posaune_pegel.py`): K-Bewertung (BS.1770) bei 48 kHz,
Momentary 0,4 s im Schritt 0,1 s; L_max der hoechste Wert, L_dauer der Median der Werte bis 10 dB darunter. Dazu das
Rauschen zwischen den Toenen (gleich bewertet) und die gemessene Tonhoehe gegen die erwartete (die Dateinamen nennen
klingende Toene: E3 ist der tiefste Ton der Trompete in B, notiert Fis3).

    python 2026-12-15_S276_iowa_trompete_pegel.py <ordner mit Trumpet.novib.<st>.<teil>.aiff> <ausgabe.tsv>
"""
import aifc
import sys
import warnings
from pathlib import Path

import numpy as np
from scipy.signal import lfilter, resample_poly

warnings.filterwarnings("ignore", category=DeprecationWarning)
ORDNER, AUS = Path(sys.argv[1]), sys.argv[2]
# je Staerke die Dateien und ihre Toene (die obersten Stuecke sind je Staerke verschieden lang)
OBEN = {"pp": ("C6Eb6", range(84, 88)), "mf": ("C6D6", range(84, 87)), "ff": ("C6Eb6", range(84, 88))}
TEILE = [("E3B3", range(52, 60)), ("C4B4", range(60, 72)), ("C5B5", range(72, 84))]
B1 = [1.53512485958697, -2.69169618940638, 1.19839281085285]
A1 = [1.0, -1.69065929318241, 0.73248077421585]
B2, A2 = [1.0, -2.0, 1.0], [1.0, -1.99004745483398, 0.99007225036621]
FS = 48000


def lies(pfad):
    with aifc.open(str(pfad)) as f:
        n, kan, breite, rate = f.getnframes(), f.getnchannels(), f.getsampwidth(), f.getframerate()
        roh = f.readframes(n)
    assert breite == 2 and rate == 44100, (pfad, breite, rate)
    x = np.frombuffer(roh, dtype=">i2").astype(float).reshape(-1, kan).mean(axis=1) / 32768
    return resample_poly(x, 160, 147)


def momentary(y):
    c = np.concatenate([[0.0], np.cumsum(y ** 2)])
    n, h = int(0.4 * FS), int(0.1 * FS)
    return -0.691 + 10 * np.log10(np.maximum((c[n::h] - c[: -n : h][: len(c[n::h])]) / n, 1e-20))


def grundton(x):
    """Grundton aus dem Spektrum (Harmonic Product Spectrum ueber 4 Teiltoene), Mitte des Tons."""
    m = len(x) // 2
    s = x[max(0, m - 8192): m + 8192] * np.hanning(min(16384, len(x)))[: len(x[max(0, m - 8192): m + 8192])]
    X = np.abs(np.fft.rfft(s, 1 << 17))
    hps = X.copy()
    for k in (2, 3, 4):
        hps[: len(X[::k])] *= X[::k]
    f = np.fft.rfftfreq(1 << 17, 1 / FS)
    bereich = (f > 120) & (f < 1400)
    return f[bereich][np.argmax(hps[bereich])]


zeilen = ["staerke\tmidi\tf_gemessen\tcent\tL_max\tL_dauer\tL_rauschen\tdauer_s"]
for st in ("pp", "mf", "ff"):
    for teil, toene in TEILE + [OBEN[st]]:
        x = lies(ORDNER / f"Trumpet.novib.{st}.{teil}.aiff")
        y = lfilter(B2, A2, lfilter(B1, A1, x))
        # Huelle in 50 ms, Schwelle zwischen Rauschboden und Toenen
        rahmen = int(0.05 * FS)
        e = 10 * np.log10(np.maximum(np.add.reduceat(y ** 2, np.arange(0, len(y), rahmen)) / rahmen, 1e-20))
        boden, oben = np.percentile(e, 10), np.percentile(e, 95)
        schwelle = boden + 0.35 * (oben - boden)
        an = e > schwelle
        # zusammenhaengende Stuecke, Luecken unter 150 ms schliessen, Stuecke unter 300 ms verwerfen
        stuecke, i = [], 0
        while i < len(an):
            if an[i]:
                j = i
                while j < len(an) and (an[j] or (j + 3 < len(an) and an[j:j + 3].any())):
                    j += 1
                if (j - i) * 0.05 >= 0.3:
                    stuecke.append((i * rahmen, j * rahmen))
                i = j
            else:
                i += 1
        # zu wenige Stuecke: das laengste an der tiefsten Stelle der Huelle in seiner Mitte teilen (zwei Toene ohne Pause)
        while len(stuecke) < len(toene):
            k = max(range(len(stuecke)), key=lambda q: stuecke[q][1] - stuecke[q][0])
            a, b = stuecke[k]
            ia, ib = a // rahmen, b // rahmen
            mitte = ia + (ib - ia) // 4 + int(np.argmin(e[ia + (ib - ia) // 4: ib - (ib - ia) // 4]))
            stuecke[k:k + 1] = [(a, mitte * rahmen), ((mitte + 1) * rahmen, b)]
            print(f"{st} {teil}: Stueck {k} bei {mitte * 0.05:.2f} s geteilt", file=sys.stderr)
        if len(stuecke) != len(toene):
            print(f"{st} {teil}: {len(stuecke)} Stuecke statt {len(toene)}", file=sys.stderr)
        stille = np.ones(len(y), bool)
        for a, b in stuecke:
            stille[max(0, a - FS // 5): b + FS // 5] = False
        rausch = -0.691 + 10 * np.log10(np.mean(y[stille] ** 2)) if stille.sum() > FS else float("nan")
        for (a, b), midi in zip(stuecke, toene):
            m = momentary(y[a:b]) if b - a > 0.45 * FS else np.array([-0.691 + 10 * np.log10(np.mean(y[a:b] ** 2))])
            lmax = m.max()
            ldauer = float(np.median(m[m > lmax - 10]))
            f0 = grundton(x[a:b])
            soll = 440 * 2 ** ((midi - 69) / 12)
            cent = 1200 * np.log2(f0 / soll)
            zeilen.append(f"{st}\t{midi}\t{f0:.1f}\t{cent:.0f}\t{lmax:.2f}\t{ldauer:.2f}\t{rausch:.2f}\t{(b - a) / FS:.2f}")
Path(AUS).write_text("\n".join(zeilen) + "\n", encoding="utf-8")
print(f"{len(zeilen) - 1} Toene -> {AUS}")
