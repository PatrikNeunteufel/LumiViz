# S312 (36-3): den Cellokoerper der Quelle nachbilden. Mansour 2016 (Diss.), Abb. 2.13a (S. 49) zeigt die gemessene Stegadmittanz
# Y_XX (Streichrichtung) und die daran angepasste Kurve des Koerpermodells (67 Moden bis 2 kHz, 166 statistische bis 7 kHz); die
# Modenwerte selbst sind nicht tabelliert. Die Abbildung ist eine Vektorgrafik: die angepasste Kurve liegt als Linienzug mit 1813
# Punkten vor. Hier wird an ihren Betrag eine Summe von Moden angepasst:
#   Y(omega) = sum_k  i omega / ( M_k (omega_k^2 - omega^2 + i omega omega_k / Q_k) )
# Eingabe: SVG der Seite (pdftocairo -svg -f 65 -l 65 <Mansour_2016_...pdf> <seite.svg>); die Datei bleibt ausserhalb des Repos.
# Ausgabe: <ziel>.txt (je Zeile f_Hz, Q, Masse_kg) fuer "pruefstand ... koerper=<datei>", <ziel>_kurve.tsv (f, |Y| Quelle, |Y| Fit,
#          Re Y Fit), optional ein Bild.
# Achsen (aus den Achsenstrichen der Grafik): x 100 Hz bei 1673,75, eine Dekade 1687,34; y 0,001 m/(N s) bei 5471,76, eine Dekade 532,56.
# Aufruf: python 2026-12-26_S312_koerper_fit.py <seite.svg> <ziel> [<bild.png>]
import re
import sys

import numpy as np
from scipy.optimize import least_squares
from scipy.signal import find_peaks


def lies_kurve(svg):
    t = open(svg, encoding="utf-8").read()
    pfade = re.findall(r"<path([^>]*)/>", t)
    rot, gruen = [], []
    for p in pfade:
        d = re.search(r'\bd="([^"]*)"', p)
        if not d or "matrix(0.1, 0, 0, -0.1, 0, 792)" not in p:
            continue
        z = [float(v) for v in re.findall(r"-?\d+\.?\d*(?:e-?\d+)?", d.group(1))]
        xs, ys = np.array(z[0::2]), np.array(z[1::2])
        if len(xs) < 40 or ys.min() < 5400 or ys.max() > 7000:      # nur Teilbild (a)
            continue
        f = 100.0 * 10.0 ** ((xs - 1673.75) / 1687.34)
        y = 0.001 * 10.0 ** ((ys - 5471.76) / 532.56)
        if "rgb(100%, 0%, 0%)" in p:
            rot.append((f, y))
        elif "rgb(10.2" in p:
            gruen.append((f, y))
    fr = np.concatenate([a for a, _ in rot])
    yr = np.concatenate([b for _, b in rot])
    fg = np.concatenate([a for a, _ in gruen])
    yg = np.concatenate([b for _, b in gruen])
    return (fr, yr), (fg, yg)


def admittanz(f, par):
    w = 2 * np.pi * f[:, None]
    fk, q, m = par[0::3][None, :], par[1::3][None, :], par[2::3][None, :]
    wk = 2 * np.pi * fk
    return np.sum(1j * w / (m * (wk ** 2 - w ** 2 + 1j * w * wk / q)), axis=1)


def main():
    (f, y), (fg, yg) = lies_kurve(sys.argv[1])
    ordnung = np.argsort(f)
    f, y = f[ordnung], y[ordnung]
    # gleichmaessig im Logarithmus neu abtasten (die Kurve hat ungleiche Punktabstaende)
    fl = np.exp(np.linspace(np.log(f[0]), np.log(f[-1]), 1800))
    ly = np.interp(np.log(fl), np.log(f), np.log10(y))
    spitzen, _ = find_peaks(ly, prominence=0.035)
    print(f"Kurve der Quelle: {len(f)} Punkte, {f[0]:.1f} bis {f[-1]:.1f} Hz; {len(spitzen)} Spitzen")
    # Start: je Spitze eine Mode; dazu je eine Mode unter und ueber dem Band fuer die Auslaeufer
    start = []
    for i in spitzen:
        fk = fl[i]
        q = 45.0
        start += [fk, q, q / (10 ** ly[i] * 2 * np.pi * fk)]
    start += [80.0, 20.0, 20.0 / (0.02 * 2 * np.pi * 80.0)]
    start += [7600.0, 5.0, 5.0 / (0.004 * 2 * np.pi * 7600.0)]
    start = np.array(start)

    def packe(p):       # Parameter im Logarithmus
        return np.log(p)

    def entpacke(x):
        return np.exp(x)

    def rest(x):
        return np.log10(np.abs(admittanz(fl, entpacke(x)))) - ly

    x0 = packe(start)
    unten, oben = x0.copy(), x0.copy()
    unten[0::3] -= np.log(1.04); oben[0::3] += np.log(1.04)
    unten[1::3] = np.log(4.0); oben[1::3] = np.log(160.0)
    unten[2::3] -= np.log(30.0); oben[2::3] += np.log(30.0)
    unten[-6] = np.log(40.0); oben[-6] = np.log(89.0)
    unten[-3] = np.log(7100.0); oben[-3] = np.log(12000.0)
    erg = least_squares(rest, x0, bounds=(unten, oben), max_nfev=400, verbose=0)
    par = entpacke(erg.x)
    r = rest(erg.x)
    print(f"Anpassung: {len(par) // 3} Moden, Fehler im Betrag: Mittel {20 * np.sqrt(np.mean(r ** 2)):.2f} dB, groesster {20 * np.abs(r).max():.2f} dB")
    ziel = sys.argv[2]
    with open(ziel + ".txt", "w", encoding="utf-8") as aus:
        aus.write("# Koerper am Steg, Streichrichtung: Moden an den Betrag der angepassten Admittanz aus Mansour 2016 (Diss.), Abb. 2.13a\n")
        aus.write("# f_Hz  Q  Masse_kg\n")
        for k in np.argsort(par[0::3]):
            aus.write(f"{par[3 * k]:.3f} {par[3 * k + 1]:.3f} {par[3 * k + 2]:.6g}\n")
    yf = admittanz(fl, par)
    with open(ziel + "_kurve.tsv", "w", encoding="utf-8") as aus:
        aus.write("f_Hz\tbetrag_quelle\tbetrag_fit\treal_fit\n")
        for a, b, c in zip(fl, 10 ** ly, yf):
            aus.write(f"{a:.3f}\t{b:.6g}\t{abs(c):.6g}\t{c.real:.6g}\n")
    print("Re Y und |Y| an den Teiltoenen von 146,8 Hz (Fit; Quelle nur Betrag):")
    for n in range(1, 11):
        fn = np.array([146.8 * n])
        yy = admittanz(fn, par)[0]
        print(f"  n {n:2d}  {fn[0]:7.1f} Hz  Re Y {yy.real:.5f}  |Y| {abs(yy):.5f}  Quelle |Y| {10 ** np.interp(np.log(fn[0]), np.log(fl), ly):.5f} m/(N s)")
    if len(sys.argv) > 3:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        fig, ax = plt.subplots(figsize=(11, 4.5))
        ax.loglog(fg, yg, color="0.6", lw=0.8, label="Messung (Quelle)")
        ax.loglog(fl, 10 ** ly, "r", lw=0.9, label="Modell der Quelle")
        ax.loglog(fl, np.abs(yf), "k--", lw=0.8, label=f"eigene Anpassung, {len(par) // 3} Moden")
        ax.loglog(fl, np.maximum(yf.real, 1e-6), "b:", lw=0.8, label="Re Y der Anpassung")
        ax.set_xlim(90, 7000); ax.set_ylim(3e-4, 0.5)
        ax.set_xlabel("Hz"); ax.set_ylabel("|Y_XX| (m/(N s))"); ax.legend(fontsize=8); ax.grid(alpha=0.3, which="both")
        fig.tight_layout(); fig.savefig(sys.argv[3], dpi=85)


if __name__ == "__main__":
    main()
