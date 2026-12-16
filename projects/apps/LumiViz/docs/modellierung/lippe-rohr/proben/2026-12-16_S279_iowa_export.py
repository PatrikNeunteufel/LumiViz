"""S279 (AT1 a / AT2 a): Iowa-MIS-Tonleiterstuecke (Trompete ohne Vibrato, Tenorposaune) in Einzeltoene zerlegen wie
in S276 (`2026-12-15_S276_iowa_trompete_pegel.py`, `…_posaune_pegel.py`) und je Ton als rohe float32-Datei (mono,
44,1 kHz, 0,3 s Vorlauf fuer den Rauschboden) mit Verzeichnis ausschreiben — dasselbe Format wie `tu_export.m`.

    python iowa_export.py <ordner trompete> <ordner posaune> <zielordner>
"""
import aifc
import sys
import warnings
from pathlib import Path

import numpy as np
from scipy.signal import lfilter

warnings.filterwarnings("ignore", category=DeprecationWarning)
TROMPETE, POSAUNE, ZIEL = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
FS = 44100
B1 = [1.53512485958697, -2.69169618940638, 1.19839281085285]
A1 = [1.0, -1.69065929318241, 0.73248077421585]
B2, A2 = [1.0, -2.0, 1.0], [1.0, -1.99004745483398, 0.99007225036621]

DATEIEN = []
for st, oben in (("pp", ("C6Eb6", range(84, 88))), ("mf", ("C6D6", range(84, 87))), ("ff", ("C6Eb6", range(84, 88)))):
    for teil, toene in [("E3B3", range(52, 60)), ("C4B4", range(60, 72)), ("C5B5", range(72, 84)), oben]:
        DATEIEN.append(("trumpet", st, TROMPETE / f"Trumpet.novib.{st}.{teil}.aiff", toene))
for st in ("pp", "mf", "ff"):
    for teil, toene in {"E2B2": range(40, 48), "C3B3": range(48, 60), "C4B4": range(60, 72), "C5": range(72, 73)}.items():
        DATEIEN.append(("trombone", st, POSAUNE / f"TenorTrombone.{st}.{teil}.aiff", toene))


def lies(pfad):
    with aifc.open(str(pfad)) as f:
        n, kan, breite, rate = f.getnframes(), f.getnchannels(), f.getsampwidth(), f.getframerate()
        roh = f.readframes(n)
    assert breite == 2 and rate == FS, (pfad, breite, rate)
    return np.frombuffer(roh, dtype=">i2").astype(float).reshape(-1, kan).mean(axis=1) / 32768


def stuecke_von(x, anzahl, name):
    y = lfilter(B2, A2, lfilter(B1, A1, x))
    rahmen = int(0.05 * FS)
    e = 10 * np.log10(np.maximum(np.add.reduceat(y ** 2, np.arange(0, len(y), rahmen)) / rahmen, 1e-20))
    boden, oben = np.percentile(e, 10), np.percentile(e, 95)
    an = e > boden + 0.35 * (oben - boden)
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
    while len(stuecke) < anzahl:
        k = max(range(len(stuecke)), key=lambda q: stuecke[q][1] - stuecke[q][0])
        a, b = stuecke[k]
        ia, ib = a // rahmen, b // rahmen
        mitte = ia + (ib - ia) // 4 + int(np.argmin(e[ia + (ib - ia) // 4: ib - (ib - ia) // 4]))
        stuecke[k:k + 1] = [(a, mitte * rahmen), ((mitte + 1) * rahmen, b)]
        print(f"{name}: Stueck {k} bei {mitte * 0.05:.2f} s geteilt", file=sys.stderr)
    if len(stuecke) != anzahl:
        print(f"{name}: {len(stuecke)} Stuecke statt {anzahl} — Datei ausgelassen", file=sys.stderr)
        return None
    return stuecke


ZIEL.mkdir(parents=True, exist_ok=True)
zeilen = ["datei\tinstrument\tstaerke\tmidi\trate\tkanaele\trahmen\tsteady_a\tsteady_b"]
for inst, st, pfad, toene in DATEIEN:
    x = lies(pfad)
    st_liste = stuecke_von(x, len(toene), pfad.name)
    if st_liste is None:
        continue
    for (a, b), midi in zip(st_liste, toene):
        a0 = max(0, a - int(0.3 * FS))
        stueck = x[a0:b + int(0.05 * FS)].astype(np.float32)
        name = f"iowa_{inst}_{st}_{midi}.f32"
        stueck.tofile(ZIEL / name)
        zeilen.append(f"{name}\t{inst}\t{st}\t{midi}\t{FS}\t1\t{len(stueck)}\t0\t0")
(ZIEL / "verzeichnis.tsv").write_text("\n".join(zeilen) + "\n", encoding="utf-8")
print(f"{len(zeilen) - 1} Toene -> {ZIEL}")
