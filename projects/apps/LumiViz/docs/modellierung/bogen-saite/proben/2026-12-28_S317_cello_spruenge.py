"""S317, 36-5: woher die Spruenge der Lautheit am gebauten Cello kommen. Aufruf: python -X utf8 -B <diese Datei>

Rechnet mit den Bausteinen aus make_cello.py: Lautheit je Taste, Ziehungen der Vorzeichen, Grenze des Monopols, Guete der tiefsten Moden.
"""
import os
import pathlib
import sys
from concurrent.futures import ProcessPoolExecutor

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[7] / "asset" / "loop" / "instrument_bodies"))
import make_cello as c  # noqa: E402
import make_violin as v  # noqa: E402

fine = np.arange(55.0, 10000.0, 1.0)
bands = list(zip(c.EDGES[:-1], c.EDGES[1:]))
course = 10 ** (np.array(c.RADIATION) / 20)


def run(seed=1, monopole=310.0, q_low=None, no_sign=False):
    t = np.array(c.MODES)
    if q_low:
        t[t[:, 0] < 125, 1] = np.minimum(t[t[:, 0] < 125, 1], q_low)
    f, s, phi = t[:, 0], np.pi * t[:, 0] / t[:, 1], 1 / np.sqrt(t[:, 2])
    _, _, fd, sd, pd = c.figure_body.statistics(c, f, s, phi)
    f, s, phi = np.concatenate([f, fd]), np.concatenate([s, sd]), np.concatenate([phi, pd])
    band = np.clip(np.searchsorted(c.EDGES, f, side="right") - 1, 0, len(bands) - 1)
    v.SEED = seed
    keep = v.Random
    if no_sign:
        class Same(keep):
            def equal(self):
                return 0.25
        v.Random = Same
    p2 = v.radiation(fine, f, s, phi, bands, course * 1e-3, band, monopole, c.FROM)[1]
    v.Random = keep
    share = c.figure_body.largest_share(c, fine, f, s, phi, p2)
    return p2, 1e-3 * np.sqrt(0.97 / share), levels(p2)


def levels(p2):
    """Lautheit je Taste 36 bis 81 (wie loudness_over_range), LU gegen das Mittel."""
    def k(x):
        z = np.exp(-2j * np.pi * x / 48000)
        a = (1.53512485958697 - 2.69169618940638 * z + 1.19839281085285 * z ** 2) / (1 - 1.69065929318241 * z + 0.73248077421585 * z ** 2)
        return np.abs(a * (1 - 2 * z + z ** 2) / (1 - 1.99004745483398 * z + 0.99007225036621 * z ** 2)) ** 2
    out = []
    for key in range(36, 82):
        e = 0.0
        for cent in np.linspace(-15, 15, 7):
            fn = 440 * 2 ** ((key - 69 + cent / 100) / 12) * np.arange(1, 60)
            fn = fn[fn < 10000]
            e += np.sum(np.interp(fn, fine, p2) * k(fn) / np.arange(1, len(fn) + 1) ** 2)
        out.append(10 * np.log10(e / 7))
    return np.array(out) - np.mean(out)


def measures(L):
    d = np.concatenate([np.abs(L[k:] - L[:-k]) for k in range(1, 5)])
    return np.ptp(L), d.max(), np.median(d)


CASES = {"gebaut": {}, "alle Vorzeichen gleich": {"no_sign": True}, "ohne Monopol (Leistung addiert)": {"monopole": 0.0},
         "Monopol bis 200 Hz": {"monopole": 200.0}, "Guete unter 125 Hz hoechstens 30": {"q_low": 30.0},
         "Guete 30, ohne Monopol": {"q_low": 30.0, "monopole": 0.0}}

if __name__ == "__main__":
    with ProcessPoolExecutor(8) as pool:
        work = {name: [pool.submit(run, seed=k, **kw) for k in ([1] if "ohne Monopol" in name or "gleich" in name else range(1, 13))]
                for name, kw in CASES.items()}
        print("gebaut:", " ".join(f"{36 + i}:{x:+.0f}" for i, x in enumerate(work["gebaut"][0].result()[2])))
        for name in CASES:
            res = [w.result() for w in work[name]]
            m = np.array([measures(r[2]) for r in res])
            first = res[0][2]
            print(f"{name:34s} Spanne {m[:, 0].mean():4.1f} ({m[:, 0].min():.1f}-{m[:, 0].max():.1f})  groesster {m[:, 1].mean():4.1f} "
                  f"({m[:, 1].min():.1f}-{m[:, 1].max():.1f})  mittlerer {m[:, 2].mean():.1f}  | Samen 1: leiseste {36 + first.argmin()} "
                  f"lauteste {36 + first.argmax()}  Betrag {res[0][1]:.3f} Pa/N")
