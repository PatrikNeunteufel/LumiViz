"""Measured input impedance of a soprano and a tenor saxophone per fingering (UNSW, Chen, Smith & Wolfe 2009).

Usage: python 2026-12-30_S325_saxophon_unsw.py <folder with the two .xlsx> <folder of the run rb11 in the Research-Werkbank>

The files stay outside the repository (no licence stated). Printed are derived values per fingering of the normal scale:
peaks of |Z| with the compliance of the reed (1.5 ml soprano, 3.25 ml tenor, methods page of UNSW) and the lowest linear
threshold gamma per mode with a reed under the lip (Munoz Arancon 2017, Tab. 2.6), closing pressure 4.0 kPa, H = 0.64 mm,
width 12 mm, reed area 1 cm^2 (assumption, as in the S324 probe). The flow of the reed already contains its compliance, so the
thresholds use the impedance without the reed volume.
Note names in the files are written pitch; soprano sounds 2, tenor 14 semitones lower.
"""
import pathlib
import sys

import numpy as np
import openpyxl

sys.path.insert(0, sys.argv[2])
from rohr import C, RHO, moden, schwellen  # noqa: E402

FOLDER = pathlib.Path(sys.argv[1])
SEMI = dict(zip("C Cx D Dx E F Fx G Gx A Ax B".split(), range(12)))
SEMI["Bb"] = 10
W, H, PM, K, M, QR = 0.012, 0.644e-3, 4.0e3, 4.8e6, 0.269, 0.88
WR = np.sqrt(K / M)
FACTORS = (0.5, 0.7, 0.85, 1.0, 1.25, 1.5, 2.0, 3.0)  # reed resonance as a multiple of 672 Hz, x = wanted mode starts first
A0 = W * H * np.sqrt(2 / (RHO * PM))


def load(name):
    book = openpyxl.load_workbook(FOLDER / name, read_only=True, data_only=True)
    out = []
    for sheet in ("real", "imaginary"):
        rows = list(book[sheet].iter_rows(values_only=True))
        out.append((rows[0], np.array([r for r in rows[1:] if r[0] is not None], float)))
    assert out[0][0] == out[1][0]
    return out[0][0], out[0][1][:, 0], out[0][1] + 1j * out[1][1]


def midi(label, shift):
    name = label[:2] if label[1] in "xb" else label[:1]
    return SEMI[name] + 12 * (int(label[len(name)]) + 1) - shift


for title, name, shift, reed in (("soprano", "UNSW_ImpedSopranoSax.xlsx", 2, 1.5e-6), ("tenor", "UNSW_ImpedTenorSax.xlsx", 14, 3.25e-6)):
    head, f, z = load(name)
    print(f"\n{title}: {len(head) - 1} fingerings, {f[0]:.0f} to {f[-1]:.0f} Hz, step {f[1] - f[0]:.2f} Hz")
    print("written  sounding | f1 cents f2/f1 f3/f1 |Z| 1/2/3 in MOhm, Q1 | thresholds gamma, first mode, wanted | right at " + "/".join(map(str, FACTORS)) + " | cents without reed")
    for i, label in enumerate(head[1:], 1):
        base = label[:3] if label[1] in "xb" else label[:2]
        if label.startswith("_") or label[len(base):] not in ("", "norm"):
            continue
        key = midi(label, shift)
        want = 440 * 2 ** ((key - 69) / 12)
        with_reed = 1 / (1j * 2 * np.pi * f * reed / (RHO * C * C) + 1 / z[:, i])
        peaks = [p for p in moden(f, with_reed, 12) if p[0] > 0.6 * 440 * 2 ** ((midi(head[1], shift) - 69) / 12)][:3]
        target = int(np.argmin([abs(np.log(p[0] / want)) for p in peaks[:2]]))
        fine = np.arange(f[0], min(1800.0, 1.2 * peaks[2][0]), 0.5)
        zf = np.interp(fine, f, z[:, i].real) + 1j * np.interp(fine, f, z[:, i].imag)
        edges = [max(f[0], 0.7 * peaks[0][0])] + [0.5 * (a[0] + b[0]) for a, b in zip(peaks[:-1], peaks[1:])] + [1.15 * peaks[2][0]]
        windows = list(zip(edges[:-1], edges[1:]))
        run = lambda k: [x[0] if x else 9.0 for x in schwellen(fine, 1 / zf, A0, WR * k, QR, reedfluss=1e-4 * H / PM,
                                                              gammas=np.arange(0.3, 1.2, 0.004), fenster=windows)]
        g = run(1.0)
        right = "".join("x" if min(h := run(k)) < 9 and int(np.argmin(h)) == target else "." for k in FACTORS)
        bare = min(moden(f, z[:, i], 12), key=lambda p: abs(np.log(p[0] / want)))[0]
        first = int(np.argmin(g)) if min(g) < 9 else -1
        print(f"{label:8s} {key:3d} {want:6.1f} | {1200 * np.log2(peaks[target][0] / want):+5.0f} {peaks[1][0] / peaks[0][0]:.2f} {peaks[2][0] / peaks[0][0]:.2f} "
              + "/".join(f"{p[2] / 1e6:.0f}" for p in peaks) + f" Q {peaks[0][1]:.0f} | "
              + "/".join(f"{x:.2f}" if x < 9 else "-" for x in g) + f"  {first + 1} {target + 1} {'ok   ' if first == target else 'OTHER'} | {right} | {1200 * np.log2(bare / want):+.0f}")
