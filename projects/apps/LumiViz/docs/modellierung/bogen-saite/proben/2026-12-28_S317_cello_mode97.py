"""S317, 36-5: die Mode bei 97 Hz an Mansours Messkurve statt an seiner Modellkurve. Aufruf: python -X utf8 -B <diese Datei> <s65.svg>

s65.svg: pdftocairo -svg -f 65 -l 65 <Mansour_2016_...pdf> s65.svg (bleibt ausserhalb des Repos). Angepasst werden Frequenz, Guete und
Masse dieser einen Mode an |Y| der Messung (gruen) von 90 bis 105 Hz, in dB; alle anderen Moden bleiben. Danach die Lautheit ueber
den Umfang fuer zwoelf Ziehungen und je Fassung.
"""
import importlib.util
import os
import pathlib
import sys
from concurrent.futures import ProcessPoolExecutor

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")

import numpy as np
from scipy.optimize import least_squares

HERE = pathlib.Path(__file__).parent


def load(name, file):
    spec = importlib.util.spec_from_file_location(name, HERE / file)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


s = load("s", "2026-12-28_S317_cello_spruenge.py")
BASE = np.array(np.loadtxt(HERE / "2026-12-26_S312_koerper_cello.txt"))


def job(args):
    seed, mode = args
    t = BASE.copy()
    t[1] = mode
    s.c.MODES = t.tolist()
    p2, scale, L = s.run(seed=seed)
    return *s.measures(L), scale, L


if __name__ == "__main__":
    fit = load("fit", "2026-12-26_S312_koerper_fit.py")
    _, (f, y) = fit.lies_kurve(sys.argv[1])
    o = np.argsort(f)
    f, y = f[o], y[o]
    m = (f >= 90) & (f <= 105)
    grid = np.arange(90, 105, 0.25)
    target = 20 * np.log10(np.interp(grid, f[m], y[m]))

    def error(p):
        t = BASE.copy()
        t[1] = [p[0], np.exp(p[1]), np.exp(p[2])]
        return 20 * np.log10(np.abs(fit.admittanz(grid, t.reshape(-1)))) - target

    start = [BASE[1, 0], np.log(BASE[1, 1]), np.log(BASE[1, 2])]
    r = min((least_squares(error, [f0, np.log(q), np.log(5.0)], loss="soft_l1", f_scale=1.0) for f0 in (95, 96, 97) for q in (20, 40, 80)), key=lambda z: z.cost)
    new = [float(r.x[0]), float(np.exp(r.x[1])), float(np.exp(r.x[2]))]
    print(f"Mode bisher {BASE[1]}  rms gegen die Messung 90-105 Hz {np.sqrt(np.mean(error(start) ** 2)):.1f} dB")
    print(f"Mode neu    {np.round(new, 3)}  rms {np.sqrt(np.mean(error(r.x) ** 2)):.1f} dB")
    cases = {"bisher": BASE[1].tolist(), "an der Messung": new}
    with ProcessPoolExecutor(8) as pool:
        out = list(pool.map(job, [(k, v) for v in cases.values() for k in range(1, 13)]))
    for i, name in enumerate(cases):
        part = out[12 * i:12 * i + 12]
        v = np.array([p[:4] for p in part])
        print(f"{name:15s} Spanne {v[:, 0].mean():.1f} ({v[:, 0].min():.1f}-{v[:, 0].max():.1f}), Samen 1 {v[0, 0]:.1f} | groesster {v[:, 1].mean():.1f} "
              f"({v[:, 1].min():.1f}-{v[:, 1].max():.1f}), Samen 1 {v[0, 1]:.1f} | mittlerer {v[:, 2].mean():.1f} | Betrag {v[0, 3]:.3f}")
        print("   je Samen Spanne/groesster: " + " ".join(f"{a:.1f}/{b:.1f}" for a, b in v[:, :2]))
        print("   Tasten, Samen 1: " + " ".join(f"{36 + k}:{x:+.0f}" for k, x in enumerate(part[0][4][:28])))
