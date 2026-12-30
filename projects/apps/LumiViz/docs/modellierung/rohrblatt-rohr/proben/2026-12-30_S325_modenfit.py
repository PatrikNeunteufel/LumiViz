"""37-4 (S325): poles of the input impedance per fingering by vector fitting (Gustavsen & Semlyen, relaxed form left out).

Usage: python -X utf8 2026-12-30_S325_modenfit.py <folder>
Reads names.txt, hz.bin, z.bin (from `2026-12-30_S325_bauart.exe export`), writes poles_<limit>.txt: id, Re s, Im s [rad/s].
"""
import os

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
import sys
import time
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from scipy.signal import find_peaks


def basis(s, p):
    """Real parameters: per pair two columns, 1/(s-p) + 1/(s-p*) and j/(s-p) - j/(s-p*)."""
    a, b = 1.0 / (s[:, None] - p), 1.0 / (s[:, None] - p.conj())
    out = np.empty((len(s), 2 * len(p)), complex)
    out[:, 0::2], out[:, 1::2] = a + b, 1j * (a - b)
    return out


def relocate(s, z, w, p):
    phi = basis(s, p)
    n = phi.shape[1]
    a = np.hstack([phi, np.ones((len(s), 1)), -z[:, None] * phi]) * w[:, None]
    rhs = z * w
    a, rhs = np.vstack([a.real, a.imag]), np.concatenate([rhs.real, rhs.imag])
    scale = np.linalg.norm(a, axis=0)
    x = np.linalg.lstsq(a / scale, rhs, rcond=1e-13)[0] / scale
    c = x[n + 1 :]
    m = np.zeros((n, n))
    m[0::2, 0::2], m[1::2, 1::2] = np.diag(p.real), np.diag(p.real)
    m[0::2, 1::2], m[1::2, 0::2] = np.diag(p.imag), np.diag(-p.imag)
    b = np.zeros(n)
    b[0::2] = 2.0
    e = np.linalg.eigvals(m - np.outer(b, c))
    e = np.where(e.real > 0, -e.conj(), e)
    q = e[e.imag > 1.0]
    return q[np.argsort(q.imag)]


def fit(job):
    name, hz, z, limit = job
    t = time.perf_counter()
    k = hz <= limit * 1.02
    s, v = 2j * np.pi * hz[k], z[k]
    w = np.sqrt(np.gradient(hz[k])) / np.abs(v)
    mag = np.abs(v)
    peaks = find_peaks(np.log(mag), prominence=0.02)[0]
    f = list(hz[k][peaks])
    # fill gaps: above the cut-off the peaks merge, one pole per usual distance
    usual = 0.7 * np.median(np.diff(f[:6]))  # a few more poles than resonances (lattice, losses with sqrt f)
    filled = []
    for a, b in zip(f, f[1:] + [limit]):
        filled.append(a)
        n = int(round((b - a) / usual)) - 1 if a > 2000 else 0
        filled += [a + (b - a) * (i + 1) / (n + 1) for i in range(max(0, n))]
    f = np.array(filled)
    p = -2 * np.pi * f / 40 + 2j * np.pi * f
    for _ in range(12):
        q = relocate(s, v, w, p)
        done = len(q) == len(p) and np.max(np.abs(q - p) / np.abs(p)) < 1e-6
        p = q
        if done:
            break
    p = p[(p.imag < 2 * np.pi * limit * 1.05) & (p.imag > 2 * np.pi * 30)]
    phi = np.hstack([basis(s, p), np.ones((len(s), 1))])
    a, rhs = phi * w[:, None], v * w
    x = np.linalg.lstsq(np.vstack([a.real, a.imag]), np.concatenate([rhs.real, rhs.imag]), rcond=None)[0]
    low = hz[k] < 2000
    err = np.max(np.abs(20 * np.log10(np.abs(phi @ x)[low] / mag[low])))
    return name, p, x, err, time.perf_counter() - t


if __name__ == "__main__":
    folder = sys.argv[1]
    names = open(folder + "/names.txt").read().split()
    hz = np.fromfile(folder + "/hz.bin")
    z = np.fromfile(folder + "/z.bin").reshape(len(names), len(hz), 2)
    z = z[..., 0] + 1j * z[..., 1]
    with ProcessPoolExecutor(10) as pool:
        for limit in (6000, 12000):
            rows = list(pool.map(fit, [(n, hz, z[i], limit) for i, n in enumerate(names)]))
            with open(f"{folder}/poles_{limit}.txt", "w") as out:
                for name, p, *_ in rows:
                    out.writelines(f"{name} {v.real:.12g} {v.imag:.12g}\n" for v in p)
            n = [len(r[1]) for r in rows]
            print(f"{limit} Hz: {min(n)}-{max(n)} pairs, largest error below 2 kHz {max(r[3] for r in rows):.2f} dB,"
                  f" median {np.median([r[3] for r in rows]):.2f} dB, {np.median([r[4] for r in rows]):.2f} s per fingering", flush=True)
