"""S317, 36-5 (BO13 a): die gemessenen Verlaeufe der Abstrahlung am Koerper Mansour 2016, Lautheit und Energieprobe.

Aufruf: python -X utf8 -B <diese Datei> <kurven.json aus S317_cello_abstrahlung_ecke.py>

Wie S315 an der Violine: je Mode eine Staerke und eine gezogene Phase, je Band so gestellt, dass das Mittel ueber 16 Orte die
gemessene Kurve trifft. Lautheit: Saegezahn gleicher Stegkraft an den Tasten 36 bis 81, K-gewichtet, ohne Rueckwirkung des
Koerpers auf die Saite und ohne Bogenfuehrung - eine Schaetzung. "mit Ecke": der Saegezahn faellt ueber n wie bei Iowa ff.
Betrag: der Verlauf laesst eine Zahl frei. Gezeigt wird die groesste, bei der kein Punkt mehr abstrahlt, als hineingeht.
"""
import json
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).parent
ORTE, SAMEN = 16, 6
f = np.arange(50.0, 8000.0, 1.0)
w = 2 * np.pi * f
data = json.load(open(sys.argv[1]))
EDGES = np.array(data["edges"], float)
BANDS = list(zip(EDGES[:-1], EDGES[1:]))
CORNER_N, CORNER_DB = [4, 5.5, 8, 11.5, 16, 22, 30, 60], [0, -1.2, -2.4, -3.7, -6.0, -7.3, -9.8, -13]
m = np.loadtxt(HERE / "2026-12-26_S312_koerper_cello.txt")
fj, s, phi = m[:, 0], np.pi * m[:, 0] / m[:, 1], 1 / np.sqrt(m[:, 2])


def kweight(x):
    z = np.exp(-2j * np.pi * x / 48000)
    h1 = (1.53512485958697 - 2.69169618940638 * z + 1.19839281085285 * z ** 2) / (1 - 1.69065929318241 * z + 0.73248077421585 * z ** 2)
    h2 = (1 - 2 * z + z ** 2) / (1 - 1.99004745483398 * z + 0.99007225036621 * z ** 2)
    return np.abs(h1 * h2) ** 2


D = (2 * np.pi * fj) ** 2 - w[:, None] ** 2 + 2j * s * w[:, None]
ACC = -w[:, None] ** 2 / D
REY = np.sum((1j * w[:, None] / D).real * phi ** 2, axis=1)


def body(curve, seed):
    target = np.where(np.isfinite(curve), curve, np.nanmin(curve[:3]))
    target = 10 ** (target / 20)
    rng = np.random.default_rng(seed)
    G = (rng.normal(size=(ORTE, len(fj))) + 1j * rng.normal(size=(ORTE, len(fj)))) / np.sqrt(2)
    low = fj < 250
    G[:, low] = np.exp(2j * np.pi * rng.uniform(size=low.sum()))[None, :]
    to = np.clip(np.digitize(fj, EDGES) - 1, 0, len(BANDS) - 1)
    g = np.full(len(BANDS), 0.05)
    for _ in range(60):
        P2 = np.mean(np.abs((ACC * (phi * g[to])[None, :]) @ G.T) ** 2, axis=1)
        have = np.array([np.sqrt(P2[(f >= a) & (f < b)].mean()) for a, b in BANDS])
        have /= np.exp(np.mean(np.log(have[3:9] / target[3:9])))
        g *= np.clip(target / have, 0.5, 2) ** 0.7
    return P2, 20 * np.log10(have / target)


def loudness(P2, corner):
    out = []
    for key in range(36, 82):
        total = 0.0
        for cent in np.linspace(-15, 15, 7):
            n = np.arange(1, 120)
            fn = 440 * 2 ** ((key - 69 + cent / 100) / 12) * n
            n, fn = n[fn < 7900], fn[fn < 7900]
            force = 1 / n ** 2
            if corner:
                force = force * 10 ** (np.interp(n, CORNER_N, CORNER_DB) / 10)
            total += np.sum(np.interp(fn, f, P2) * kweight(fn) * force)
        out.append(10 * np.log10(total / 7))
    L = np.array(out)
    d = np.concatenate([np.abs(L[k:] - L[:-k]) for k in range(1, 5)])
    return L, L.max() - L.min(), d.max(), np.median(d)


if __name__ == "__main__":
    curves = {k: np.array(v, float) for k, v in data["curves"].items()}
    curves["glatt (0 dB)"] = np.zeros(len(BANDS))
    print("Schwelle BO2 a (mf, ff): Spanne 15 / groesster 12 / mittlerer Sprung 3 LU; Mittel und schlechteste von 6 Ziehungen")
    for name in ("iowa ff", "iowa mf", "tu ff", "tu pp", "tinysol ff", "glatt (0 dB)"):
        for corner in (False, True):
            res, L, eta, err = [], [], [], 0
            for seed in range(SAMEN):
                P2, e = body(curves[name], seed)
                l, *k = loudness(P2, corner)
                res.append(k)
                L.append(l)
                err = max(err, np.abs(e[1:]).max())
                use = (f > 90) & (f < 7500)
                P2 = P2 / np.max(P2[use] / REY[use])
                eta.append([P2[(f >= a) & (f < b)].sum() / REY[(f >= a) & (f < b)].sum() for a, b in BANDS])
            R, L = np.array(res), np.mean(L, axis=0)
            slope = np.polyfit(np.arange(len(L)) / 12, L, 1)[0]
            print(f"{name:13s} {'mit Ecke ' if corner else 'ohne Ecke'} Spanne {R[:, 0].mean():4.1f} ({R[:, 0].max():4.1f})  groesster "
                  f"{R[:, 1].mean():4.1f} ({R[:, 1].max():4.1f})  mittlerer {R[:, 2].mean():3.1f} ({R[:, 2].max():3.1f})  je Oktave {slope:+.1f}  "
                  f"Bandfehler {err:.1f} dB  leiseste {36 + L.argmin()} lauteste {36 + L.argmax()}")
        print("   hoechster Anteil abgestrahlter Leistung je Band, wenn kein Punkt ueber 1 liegt: "
              + " ".join(f"{x:.2f}" for x in np.mean(eta, axis=0)))
