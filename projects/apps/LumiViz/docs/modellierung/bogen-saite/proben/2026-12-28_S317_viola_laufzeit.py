"""S317, 36-5: hat die Messung von Maestre eine Restlaufzeit? Fit mit freier Laufzeit und mit Laufzeit null, Viola, Violine, Cello.

Aufruf: python -X utf8 -B <diese Datei> <m.npz> <Ordner fuer die Modenlisten>
Ausgabe: Restlaufzeit in us, komplexer Fehler |M - Y| / |Y| je Band in %, Leitwert 3-6 kHz aus Messung und Moden.
"""
import pathlib
import sys
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[7] / "asset" / "loop" / "instrument_bodies"))
import make_violin as v  # noqa: E402
import numpy as np  # noqa: E402

SHIFT = 1.2e-3
BANDS = ((110, 200), (200, 400), (400, 800), (800, 1600), (1600, 3000), (3000, 4500), (4500, 6000))


def job(args):
    file, name, fixed, folder = args
    d = np.load(file)
    f, Y = d[f"{name}_f"], d[f"{name}_Y"]
    v.FROM, v.TO = 110.0, 6000.0
    m = (f >= v.FROM) & (f < v.TO)
    f, Y = f[m], Y[m]
    if fixed is not None:                      # Grenzen der Laufzeit im Fit um den festen Wert zuziehen
        real = v.least_squares

        def tight(fun, x, bounds, **kw):
            lo, hi = bounds[0].copy(), bounds[1].copy()
            lo[-1], hi[-1] = 1.2 + fixed * 1e-3 - 1e-6, 1.2 + fixed * 1e-3 + 1e-6
            x = x.copy()
            x[-1] = 1.2 + fixed * 1e-3
            return real(fun, x, bounds=(lo, hi), **kw)
        v.least_squares = tight
    fj, s, phi, phi0, tau, model = v.fit_modes(f, Y * np.exp(-2j * np.pi * f * SHIFT))
    model = model * np.exp(2j * np.pi * f * SHIFT)
    err = [100 * np.sqrt(np.mean(np.abs((model - Y)[(f >= a) & (f < b)] / Y[(f >= a) & (f < b)]) ** 2)) for a, b in BANDS]
    w = 2 * np.pi * f
    G = v.terms(w, fj, s).real @ phi ** 2
    top = (f >= 3000)
    label = "frei" if fixed is None else f"{fixed:+.0f}us"
    np.savetxt(pathlib.Path(folder) / f"{name}_{label}.txt", np.stack([fj, np.pi * fj / s, 1 / phi ** 2], axis=1), header=f"phi0 {phi0} tau_us {1e6 * (tau - SHIFT)}")
    return (f"{name:7s} {label:6s} Laufzeit {1e6 * (tau - SHIFT):+6.1f} us, {len(fj):3d} Moden ({int((fj > 3000).sum())} ueber 3 kHz), Fehler % " + " ".join(f"{e:5.1f}" for e in err)
            + f" | Re Y 3-6 kHz Messung {Y.real[top].mean():.5f} Moden {G[top].mean():.5f} | Masse des Ganzen {1 / max(phi0, 1e-9) ** 2:.2f} kg")


if __name__ == "__main__":
    print("Baender Hz:", BANDS)
    with ProcessPoolExecutor(6) as pool:
        for text in pool.map(job, [(sys.argv[1], n, t, sys.argv[2]) for n in ("viola", "violin", "cello") for t in (None, 0.0)]):
            print(text, flush=True)
