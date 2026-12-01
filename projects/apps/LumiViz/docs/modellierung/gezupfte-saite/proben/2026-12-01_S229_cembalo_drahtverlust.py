# Wirkung von eta_B (1e-3 fest gegen Zener + phi0) und E (Eisen 170/190) an der gelenkigen Saite, ohne Boden
import math

import pathlib

W = pathlib.Path(__file__).parent.parent / "recherche/2026-12-01_S229_cembalo_drahtverluste_werkbank/zener.py"
src = open(W, encoding="utf8").read().split('print("## Tabelle Z1')[0]
exec(src)


def draht(t):
    for b, d, w in kDraht:
        if t <= b:
            return d / 1e3, w


th = {"r": "Messing rot (CuZn15)", "g": "Messing gelb (CuZn30)", "e": "Eisen (E 170, kappa 49)"}
lv = {"r": (8700, 115e9), "g": (8500, 110e9), "e": (7800, 170e9)}
PHI0 = 1.5e-4  # Stahl-Musikdraht (Heptonstall 2015), fuer Messing und Eisen nicht belegt
for t in (29, 36, 43, 47, 48, 60, 72, 84, 89):
    d, w = draht(t)
    rho, E = lv[w]
    L = laenge(t)
    m = rho * math.pi * d * d / 4
    T = 4 * L * L * hz(t) ** 2 * m
    EI = E * math.pi * d ** 4 / 64
    de, fr = delta_fr(WERKSTOFF[th[w]], d)
    z = []
    for n in range(1, 400):
        k = n * math.pi / L
        om = math.sqrt((T * k * k + EI * k ** 4) / m)
        f = om / 2 / math.pi
        if f > 16000:
            break
        M = d / 4 * math.sqrt(2 * math.pi * f / 1.5e-5)
        luft = (d * 1e3 + 0.2) * 1.2 / rho * (2 * math.sqrt(2) * M + 1) / M ** 2
        x = EI * k * k / (T + EI * k * k)
        a = 0.5 * om * (luft + x * 1e-3)
        b = 0.5 * om * (luft + x * (PHI0 + eta_te(de, fr, f)))
        b2 = 0.5 * om * (luft + x * (PHI0 + eta_te(de, fr / 2, f)))
        z.append((n, f, a, b, b2))
    s = f"T{t} {w} d{d * 1e3:.3f} "
    for i, (n, f, a, b, b2) in enumerate(z):
        if n in (1, 5, 10, 20) or i == len(z) - 1:
            s += f"| n{n} {f:.0f}Hz T60 {6.908 / a:.2f}->{6.908 / b:.2f}s ({100 * (a / b - 1):+.0f}%, fr/2 {100 * (a / b2 - 1):+.0f}%)"
    print(s)
    if w == "e":
        k = math.pi / L

        def cent(EE, n):
            ei = EE * math.pi * d ** 4 / 64
            return 600 * math.log2((1 + ei * (n * k) ** 2 / T) / (1 + ei * k ** 2 / T))

        print("   E 170->190:", ", ".join(f"n{n} {cent(190e9, n) - cent(170e9, n):+.2f} Cent" for n in (5, 10, 20)))
