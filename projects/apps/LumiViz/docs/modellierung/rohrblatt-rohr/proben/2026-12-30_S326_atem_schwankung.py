"""S326 (37-7e): Form der langsamen Schwankung. Ein Ornstein-Uhlenbeck-Prozess mit der Ecke fc, dahinter ein Tiefpass erster
Ordnung mit der Ecke f2, gegen die gemessenen Baender 0-2 / 2-8 / 8-20 Hz aller Sammlungen (Fenster 2,2 s Iowa, 6 s sonst).
Fehler = Summe ln(Modell/Messung)^2. Aufruf: atem_schwankung.py <atem_aufnahmen.tsv>"""
import importlib.util, math, pathlib, sys
import numpy as np
spec = importlib.util.spec_from_file_location("z", pathlib.Path(__file__).with_name("2026-12-30_S326_atem_ziele.py"))
z = importlib.util.module_from_spec(spec); spec.loader.exec_module(z)

FENSTER = {"iowa": 2.2}
STAERKE = {"vl2": "mf", "vl3": "ff"}


def baender(fc, f2, T):
    """Effektivwerte der Baender eines Prozesses mit Varianz 1, Rechteckfenster der Laenge T, Mittel abgezogen."""
    t = np.arange(1024) * T / 1024
    a, b = 2 * math.pi * fc, 2 * math.pi * f2
    r = (b * np.exp(-a * t) - a * np.exp(-b * t)) / (b - a)  # Autokorrelation
    f = np.arange(1, int(20 * T) + 1) / T
    p = np.array([2 * (2 / T) * np.trapezoid((1 - t / T) * r * np.cos(2 * math.pi * x * t), t) for x in f])
    return [math.sqrt(max(1e-12, p[(f >= u) & (f < o)].sum())) for u, o in ((0, 2), (2, 8), (8, 20))]


def passe(q, B, fc):
    """(Fehler, fc, [Cent, dB]) mit der besten Groesse je Groessenart."""
    fehler, werte = 0.0, []
    for g in (0, 1):
        m = np.concatenate([np.log(v[g]) - B[fc, T] for T, v in q])
        fehler += float(((m - m.mean()) ** 2).sum())
        werte.append(math.exp(m.mean()))
    return fehler, fc, werte


if __name__ == "__main__":
    ziel = z.ziele(sys.argv[1])
    gruppen = sorted({(i, STAERKE.get(s, s)) for i, s, _ in ziel})
    ecken = [.1, .15, .2, .3, .4, .5, .7, 1, 1.5, 2, 3]
    for f2 in (2.01, 3.01, 4.01, 6.01, 10.01, 1000):
        B = {(fc, T): np.log(baender(fc, f2, T)) for fc in ecken for T in (2.2, 6.0)}
        ges = 0; text = []
        for i, s in gruppen:
            q = [(FENSTER.get(k[2], 6.0), v) for k, v in ziel.items() if k[0] == i and STAERKE.get(k[1], k[1]) == s]
            best = min((passe(q, B, fc) for fc in ecken), key=lambda x: x[0])
            ges += best[0]; text.append(f"  {i:9s}{s:3s} fc {best[1]:<4} Cent {best[2][0]:.2f} dB {best[2][1]:.2f}  Fehler {best[0]:.2f}")
        print(f"f2 {f2:.0f} Hz: Fehler {ges:.1f}")
        if f2 in (4.01, 6.01): print("\n".join(text))
