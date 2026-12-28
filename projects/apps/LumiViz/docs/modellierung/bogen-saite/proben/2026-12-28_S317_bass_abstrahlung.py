"""S317, 36-5: Abstrahlung des Kontrabasses je Mode aus dem Schalldruck bei Rau u. a. 2023, und wie laut die gemessenen Instrumente
selbst ueber den Umfang waeren.

Aufruf: python -X utf8 -B <diese Datei> <rau.npz> <Ordner mit rau.txt und wolf_a.txt>
1. Lautheit (Saegezahn gleicher Stegkraft) aus der gemessenen Kurve |p / F| von Bass, Viola und zwei Celli.
2. Kontrabass: reelle Gewichte je Mode bis FEST aus p / F (Laufzeit frei), darueber der Verlauf nach Iowa, angeschlossen im Band
   davor. Je FEST: Fehler, Lautheit, groesster Anteil der abgestrahlten Leistung bei Kugelausbreitung ab dem Mikrofon.
"""
import os
import pathlib
import sys

os.environ.setdefault("OPENBLAS_NUM_THREADS", "4")
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[7] / "asset" / "loop" / "instrument_bodies"))
import make_violin as v  # noqa: E402
import numpy as np  # noqa: E402

d = np.load(sys.argv[1])
folder = pathlib.Path(sys.argv[2])
EDGES = [40, 60, 85, 120, 170, 240, 340, 480, 680, 1000, 1400, 2000, 2800, 4000, 5600, 8000, 10000]
IOWA = np.array([-7.2, 7.8, 8.9, 6.0, 4.3, -4.9, 0.7, -2.7, -3.4, 1.5, -0.6, -5.2, -9.1, -8.8, -8.6, -5.9])


def loud(f, p2, keys):
    """Wie make_violin.loudness_over_range, dazu Pegel je Taste und das Paar mit dem groessten Sprung."""
    out = v.loudness_over_range(f, p2, keys)

    def k(x):
        z = np.exp(-2j * np.pi * x / 48000)
        a = (1.53512485958697 - 2.69169618940638 * z + 1.19839281085285 * z ** 2) / (1 - 1.69065929318241 * z + 0.73248077421585 * z ** 2)
        return np.abs(a * (1 - 2 * z + z ** 2) / (1 - 1.99004745483398 * z + 0.99007225036621 * z ** 2)) ** 2
    level = []
    for key in keys:
        e = 0.0
        for cent in np.linspace(-15, 15, 7):
            fn = 440 * 2 ** ((key - 69 + cent / 100) / 12) * np.arange(1, 60)
            fn = fn[fn < v.DRAWN_TO]
            e += np.sum(np.interp(fn, f, p2) * k(fn) / np.arange(1, len(fn) + 1) ** 2)
        level.append(10 * np.log10(e / 7))
    level = np.array(level)
    worst = max(((abs(level[a + j] - level[a]), keys[a], keys[a + j]) for j in range(1, 5) for a in range(len(level) - j)))
    return out, level, worst


print("1. gemessene Kurven |p / F| selbst: Spanne / groesster / mittlerer Sprung in LU")
for n, keys in (("bass", range(28, 73)), ("viola", range(48, 97)), ("cello_f", range(36, 82)), ("cello_g", range(36, 82))):
    out, level, worst = loud(d[f"{n}_f"], np.abs(d[f"{n}_p"]) ** 2, keys)
    print(f"   {n:8s} {out}  Paar {worst[1]}-{worst[2]}  bis Taste {keys[0] + 24}: {loud(d[f'{n}_f'], np.abs(d[f'{n}_p']) ** 2, range(keys[0], keys[0] + 25))[0]}")

t = np.loadtxt(folder / "wolf_a.txt")                              # Moden bis 10 kHz einschliesslich der gezogenen
fj, s, phi = t[:, 0], np.pi * t[:, 0] / t[:, 1], 1 / np.sqrt(t[:, 2])
fine = np.arange(40.0, 10000.0, 1.0)
B = v.terms(2 * np.pi * fine, fj, s) * phi
received = (B.real @ phi)
draw = np.random.default_rng(1)
print("\n2. Kontrabass, Gewichte aus dem Mikrofon")
for top in (240.0, 340.0, 480.0):
    m = (d["bass_f"] >= 45) & (d["bass_f"] < top)
    f, p = d["bass_f"][m][::2], d["bass_p"][m][::2]
    w = 2 * np.pi * f
    low = fj < top * 1.15
    A = v.terms(w, fj[low], s[low]) * phi[low] * 1j * w[:, None]
    g = 1 / (np.abs(p) + 0.1 * np.abs(p).max())
    best = None
    for ms in np.arange(0.0, 3.0, 0.05):
        q = p * np.exp(1j * w * ms * 1e-3)
        M = np.concatenate([(A * g[:, None]).real, (A * g[:, None]).imag])
        x = np.linalg.lstsq(M, np.concatenate([(q * g).real, (q * g).imag]), rcond=1e-3)[0]
        e = np.sqrt(np.mean(np.abs((A @ x - q) * g) ** 2) / np.mean(np.abs(q * g) ** 2))
        if best is None or e < best[0]:
            best = e, ms, x
    e, ms, x = best
    r = 0.343 * ms                                                 # m, aus der Laufzeit
    keep = fj[low] < top
    weight = np.zeros(len(fj))
    weight[np.flatnonzero(low)[keep]] = x[keep] * r / 1.2          # auf 1,2 m
    P = B * 1j * (2 * np.pi * fine)[:, None]
    lowp2 = np.abs(P[:, fj < top] @ weight[fj < top]) ** 2
    j = EDGES.index(int(top))
    inside = lambda b: (fine >= EDGES[b]) & (fine < EDGES[b + 1])
    join = np.sqrt(lowp2[inside(j - 1) | inside(j - 2)]).mean() / np.mean(10 ** (IOWA[j - 2:j] / 20))
    level = np.zeros(len(IOWA))
    band = np.clip(np.searchsorted(EDGES, fj, side="right") - 1, 0, len(IOWA) - 1)
    level[j:] = 0.02
    high = fj >= top
    H = np.abs(P[:, high]) ** 2
    target = join * 10 ** (IOWA / 20)
    for _ in range(60):
        p2 = lowp2 + H @ level[band[high]] ** 2
        for b in range(j, len(IOWA)):
            level[b] *= np.clip(target[b] / np.sqrt(p2[inside(b)]).mean(), 0.5, 2) ** 0.7
    p2 = lowp2 + H @ level[band[high]] ** 2
    share = p2 * v.POWER / received
    out, lv, worst = loud(fine, p2, range(28, 73))
    bands = " ".join(f"{EDGES[b]}: {20 * np.log10(np.sqrt(p2[inside(b)]).mean()):.0f}" for b in range(9))
    print(f"   bis {top:.0f} Hz: Fehler {100 * e:.0f} %, Laufzeit {ms:.2f} ms ({r:.2f} m), Anteil groesster {100 * share.max():.0f} % bei {fine[share.argmax()]:.0f} Hz, "
          f"ueber 97 % an {100 * np.mean(share > 0.97):.1f} % der Punkte\n      Lautheit {out}, Paar {worst[1]}-{worst[2]}; dB re 1 Pa/N in 1,2 m ab {bands}")
    print("      Pegel je Taste ab 28: " + " ".join(f"{x - lv.mean():.0f}" for x in lv))
