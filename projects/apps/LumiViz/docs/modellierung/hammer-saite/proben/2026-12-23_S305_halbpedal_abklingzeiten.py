"""S305 (HP7 a): Abklingzeiten nach dem Loslassen je Daempferhoehe — Probe gegen Lehtonen, Askenfelt, Vaelimaeki 2009, Abb. 3.

    python 2026-12-23_S305_halbpedal_abklingzeiten.py <probe.exe> <taste> <stufe> <modell> <d0_mm> <k> <r> <exp> [schritte] [uf]

Je Schritt der Hoehe (0,08 mm, wie in der Messung) ein Lauf der Probe: 1 s gehalten, dann der Daempfer auf der Hoehe h ueber
der Stellung „ganz gedaempft“ (H = h − d0: der Filz ist in Ruhe um d0 zusammengedrueckt). Gemessen wie in der Arbeit als
Zeit fuer 60 dB aus einer Ausgleichsgeraden durch den Pegel: zweiter Abschnitt 0,02–0,18 s nach dem Loslassen (dort endet in
Abb. 2 die Bewegung des Daempfers), dritter ab 0,2 s bis 50 dB unter dem Pegel vor dem Loslassen, hoechstens 2,4 s.

Die Werte der Abbildung sind am Seitenbild (400 dpi) abgelesen, ± 0,15 s.
"""
import subprocess
import sys
import os
import numpy as np

# Lehtonen 2009, Abb. 3: Zeit fuer 60 dB in s je Schritt von 0,08 mm; (Wechselwirkung, danach)
MESSUNG = {
    55: ([0.32, 0.32, 0.38, 0.47, 0.56, 0.56, 0.68, 0.79, 0.85, 1.44, 1.12, 1.50, 1.97],
         [0.38, 0.38, 0.47, 0.62, 0.88, 1.06, 1.71, 2.94, 3.18, 5.76, 6.47, 8.76, 10.65], 8.0),
    43: ([0.75, 0.72, 0.60, 0.81, 0.84, 0.90, 0.90, 0.99, 1.17, 1.27, 1.42, 1.63, 1.81, 2.23, 2.68, 2.92],
         [0.69, 0.60, 0.57, 0.51, 0.54, 0.99, 1.14, 1.08, 1.75, 2.41, 3.46, 4.37, 6.02, 7.77, 9.94, 11.96], 7.8),
}


def abklingzeit(pegel, von, bis, boden=None):
    t = np.arange(len(pegel)) * 0.02 + 0.02
    m = (t >= von) & (t <= bis)
    if boden is not None:
        unter = np.where(m & (pegel < boden))[0]
        if unter.size:
            m &= t <= t[unter[0]]
    if m.sum() < 3:
        return float('nan')
    steigung = np.polyfit(t[m], pegel[m], 1)[0]
    return -60.0 / steigung if steigung < 0 else float('inf')


def laufe(probe, taste, stufe, modell, d0, k, r, exp, schritte, uf=8, dauer=3.5):
    zeilen = '\n'.join(f'{taste} {stufe} 1 {dauer} {modell} {s * 0.08 - d0:.4f} {k} {r} {exp} {uf}' for s in schritte) + '\n'
    umgebung = dict(os.environ, S305_FEIN='1')
    aus = subprocess.run([probe, 'lauf'], input=zeilen, capture_output=True, text=True, env=umgebung).stdout
    ergebnis = []
    for z in aus.splitlines():
        if z.startswith('  fein:'):
            p = np.array([float(x) for x in z.split()[1:]])
            ergebnis.append((abklingzeit(p, 0.02, 0.18), abklingzeit(p, 0.2, 2.4, boden=-50.0), p))
    return ergebnis


if __name__ == '__main__':
    probe, taste, stufe, modell = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
    d0, k, r, exp = float(sys.argv[5]), sys.argv[6], sys.argv[7], sys.argv[8]
    t2m, t3m, frei = MESSUNG.get(taste, ([], [], float('nan')))
    schritte = [int(x) for x in sys.argv[9].split(',')] if len(sys.argv) > 9 else list(range(len(t2m)))
    uf = int(sys.argv[10]) if len(sys.argv) > 10 else 8
    erg = laufe(probe, taste, stufe, modell, d0, k, r, exp, schritte, uf)
    print(f'Taste {taste}, Stufe {stufe}, {modell}, d0 {d0} mm, k {k}, r {r}, exp {exp}')
    print('| Schritt | h mm | T2 Messung | T2 Modell | T3 Messung | T3 Modell | Pegel +0,2 s dB | +1 s dB |')
    print('|---|---|---|---|---|---|---|---|')
    f2, f3 = [], []
    for s, (t2, t3, p) in zip(schritte, erg):
        m2 = t2m[s] if s < len(t2m) else float('nan')
        m3 = t3m[s] if s < len(t3m) else float('nan')
        print(f'| {s} | {s * 0.08:.2f} | {m2:.2f} | {t2:.2f} | {m3:.2f} | {t3:.2f} | {p[9]:.1f} | {p[49] if len(p) > 49 else float("nan"):.1f} |')
        if np.isfinite(t2) and np.isfinite(m2):
            f2.append(np.log(t2 / m2))
        if np.isfinite(t3) and np.isfinite(m3):
            f3.append(np.log(t3 / m3))
    if f2 and f3:
        print(f'Fehler (Faktor, quadratisches Mittel des Logarithmus): T2 {np.exp(np.sqrt(np.mean(np.square(f2)))):.2f}, T3 {np.exp(np.sqrt(np.mean(np.square(f3)))):.2f}')
