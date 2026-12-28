"""S317, 36-5: Rohdaten von Rau, Smith & Abel 2023 (Kontrabass, Viola, zwei Celli): Kanaele, Skalierung, Uebertragungsfunktionen.

Aufruf: python -X utf8 -B <diese Datei> <Rau_FA2023_Impulsantworten> <ziel.npz> [<m.npz aus maestre_lesen> <g.npz aus guettler_lesen>]
Je Datei vier Kanaele, 4 s, 48 kHz: Kraft, Geschwindigkeit (Laser), Beschleunigung, Schalldruck. Je Instrument
H1 = sum(Y X*) / sum(X X*) ueber die fuenf Messungen, dazu die Kohaerenz. Vergleich mit Mansour 2016 (Moden in make_cello.py),
Maestre 2013 und Guettler 2008.
"""
import pathlib
import re
import sys

import numpy as np
from scipy.io import loadmat

NAMES = {"bass": "BassWanBernadel", "viola": "ViolaVuillaume", "cello_f": "CelloFischer", "cello_g": "CelloGaurneriusCopy"}
RATE, N = 48000, 1 << 18
BANDS = [45, 63, 90, 125, 180, 250, 355, 500, 710, 1000, 1400, 2000, 2800, 4000, 5600, 8000]
HERE = pathlib.Path(__file__).resolve().parent


def raw(root, name):
    return [loadmat(p)["indata"] for p in sorted((pathlib.Path(root) / "MeasurementsLab" / "OtherInstruments" / name).glob("*.mat"))]


def transfer(root, name, seconds=1.5):
    """f, H[v, a, p], Kohaerenz[v, a, p]. Kraft 4 ms lang, Antwort bis `seconds` mit weichem Ende; Nullwert aus der letzten Sekunde."""
    n = int(seconds * RATE)
    end = np.ones(n)
    t = n // 4
    end[-t:] = 0.5 + 0.5 * np.cos(np.pi * np.arange(t) / t)
    F, R = [], []
    for x in raw(root, name):
        x = x - x[-RATE:].mean(axis=0)
        hit = x[:192].copy()
        hit[-48:] *= (0.5 + 0.5 * np.cos(np.pi * np.arange(48) / 48))[:, None]
        F.append(np.fft.rfft(hit[:, 0], N))
        R.append(np.fft.rfft(x[:n, 1:] * end[:, None], N, axis=0))
    F, R = np.array(F), np.array(R)
    sxx = (np.abs(F) ** 2).sum(0)
    sxy = (R * np.conj(F)[..., None]).sum(0)
    syy = (np.abs(R) ** 2).sum(0)
    return np.fft.rfftfreq(N, 1 / RATE), sxy / sxx[:, None], np.abs(sxy) ** 2 / sxx[:, None] / syy


def level(f, y):
    return [10 * np.log10(np.mean(np.abs(y[(f >= a) & (f < b)]) ** 2)) if ((f >= a) & (f < b)).any() else np.nan for a, b in zip(BANDS[:-1], BANDS[1:])]


def line(name, v, fmt="6.1f"):
    print(f"{name:34s}" + "".join(f"{x:{fmt}} " if np.isfinite(x) else "     - " for x in v))


if __name__ == "__main__":
    out = {}
    print(f"{'Band ab Hz':34s}" + "".join(f"{b:6d} " for b in BANDS[:-1]))
    for key, name in NAMES.items():
        f, H, coh = transfer(sys.argv[1], name)
        v, a, p = H.T
        out.update({f"{key}_f": f, f"{key}_v": v, f"{key}_a": a, f"{key}_p": p, f"{key}_coh": coh})
        s = f > 0
        ratio = np.zeros(len(f), complex)
        ratio[s] = a[s] / (2j * np.pi * f[s] * v[s])
        sel = lambda q, g: [g(q[(f >= x) & (f < y)]) for x, y in zip(BANDS[:-1], BANDS[1:])]
        line(f"{key} |Y| dB re 1 s/kg", level(f, v))
        line("  Re(-Y) < 0, %", sel(v, lambda q: 100 * np.mean(-q.real < 0)))
        line("  |a / (i w v)| Median dB", sel(ratio, lambda q: 20 * np.log10(np.median(np.abs(q)))))
        line("  Phase davon, Grad", sel(ratio, lambda q: np.degrees(np.angle(np.median((q / np.abs(q)).real) + 1j * np.median((q / np.abs(q)).imag)))))
        for k, n in enumerate(("v", "a", "p")):
            line(f"  Kohaerenz {n} Median", sel(coh[:, k], np.median), "6.2f")
        line("  |p / F| dB re 1 Pa/N", level(f, p))
        x = raw(sys.argv[1], name)[0][:, 3]
        x = x - x[-RATE:].mean()
        quiet = x[-RATE:].std()
        print(f"  Schall beginnt nach {np.argmax(np.abs(x) > 6 * quiet) / 48:.2f} ms, Rauschen {1000 * quiet:.1f} mPa")
    text = (HERE.parents[6] / "asset" / "loop" / "instrument_bodies" / "make_cello.py").read_text(encoding="utf-8")
    m = np.array([[float(q) for q in t] for t in re.findall(r"\(([\d.]+), ([\d.]+), ([\d.]+)\)", text[text.index("MODES = ["):text.index("# Iowa ff")])])
    f = np.arange(45.0, 7000.0, 0.5)
    w, w0 = 2 * np.pi * f[:, None], 2 * np.pi * m[None, :, 0]
    line("Cello Mansour (Moden)", level(f, (1j * w / (w0 ** 2 - w ** 2 + 1j * w * w0 / m[None, :, 1]) / m[None, :, 2]).sum(1)))
    if len(sys.argv) > 4:
        d, g = np.load(sys.argv[3]), np.load(sys.argv[4])
        for n in ("cello", "viola"):
            line(f"{n} Maestre", level(d[f"{n}_f"], d[f"{n}_Y"]))
        for n in ("cushion", "pliant"):
            line(f"Kontrabass Guettler {n}", level(g[f"{n}_f"], 10 ** (g[f"{n}_dB"] / 10)))
    np.savez(sys.argv[2], **out)
