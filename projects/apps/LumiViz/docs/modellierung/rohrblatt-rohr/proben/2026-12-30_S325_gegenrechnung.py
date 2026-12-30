"""37-4 (S325): the equations of the test bench with an independent solver (scipy, LSODA) - three modes, the clarinet reed.

Usage: python -X utf8 2026-12-30_S325_gegenrechnung.py <regime.exe>
"""
import subprocess
import sys

import numpy as np
from scipy.integrate import solve_ivp

lines = subprocess.run([sys.argv[1], "ode"], capture_output=True, text=True).stdout.split("\n")
zc, rho = float(lines[3].split()[1]), float(lines[3].split()[3])
hz, alpha = np.array([200.0, 604.0, 1015.0]), np.array([25.0, 40.0, 55.0])
s = -alpha + 2j * np.pi * hz
c = zc * 831.0
sr = 98.6e-6
mass, k, gap, w = 3.25e-6 / sr, 1.79e7, 0.41e-3, 0.012
damp, kc, begin, rc = 3000.0 * mass, 6.0e6 / sr, 0.41e-3 - 0.246e-3, 2.0


def rhs(t, x):
    y, v = x[0], x[1]
    z = x[2:5] + 1j * x[5:8]
    p = 2 * c * z.real.sum()
    dp = 4500.0 * min(1.0, t / 0.004) - p
    u = w * max(0.0, gap - y) * np.sqrt(2 * abs(dp) / rho) * np.sign(dp) + sr * v
    a = (dp - damp * v - k * y - kc * max(0.0, y - begin) ** 2 * (1 + rc * v)) / mass
    dz = s * z + u
    return np.concatenate([[v, a], dz.real, dz.imag])


r = solve_ivp(rhs, (0, 0.6), np.zeros(8), method="LSODA", rtol=1e-8, atol=[1e-12, 1e-9] + [1e-12] * 6, max_step=2e-5, dense_output=True)
rate = 384000
t = np.arange(int(0.4 * rate), int(0.6 * rate)) / rate
p = 2 * c * r.sol(t)[2:5].sum(axis=0)
x = p - p.mean()
up = np.nonzero((x[:-1] < 0) & (x[1:] >= 0))[0]
cross = t[up] - x[up] / (x[up + 1] - x[up]) / rate
f = 1 / np.median(np.diff(cross))
n = int(round(20 / f * rate))
h = [2 * abs(np.mean(p[-n:] * np.exp(-2j * np.pi * f * j * np.arange(n) / rate))) for j in range(1, 6)]
print("rate      Hz        half swing   partials 1-5 [Pa]")
print("scipy   ", f"{f:.4f} {np.ptp(p) / 2:.2f} " + " ".join(f"{a:.2f}" for a in h))
for q in lines[:3]:
    v = [float(a) for a in q.split()]
    print(q, f"  {1200 * np.log2(v[1] / f):+.2f} cents, partials", " ".join(f"{20 * np.log10(a / b):+.2f}" for a, b in zip(v[3:], h)), "dB")
