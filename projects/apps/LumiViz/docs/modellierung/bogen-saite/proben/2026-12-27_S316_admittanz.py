# S316 (36-5): die Messungen der Stegadmittanz des Cellos gegeneinander.
#   1. Mansour 2016 Abb. 2.13a (S. 49), gruene Kurve = Messung, gegen die 55 Moden aus S312 (an die rote Modellkurve angepasst).
#   2. Mansour 2016 Abb. 2.20b (S. 61): Messung mit gedaempften und mit freien Saiten; Hoehe und Guete der Spitze.
#   3. Dieselben 55 Moden mit den vier freien Cellosaiten aus bow/Strings: erklaert das die Werte von Inacio u. a. 2004?
# Aufruf: python ..._admittanz.py <s65.svg> <s77.svg> <bild.png>
#   SVG: pdftocairo -svg -f 65 -l 65 <Mansour_2016_...pdf> s65.svg, ebenso Seite 77 (bleiben ausserhalb des Repos)
import importlib.util
import pathlib
import re
import sys

import numpy as np

HIER = pathlib.Path(__file__).parent
spec = importlib.util.spec_from_file_location("fit", HIER / "2026-12-26_S312_koerper_fit.py")
fit = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fit)

# Cellosaiten C G D A (Bericht S313 Paragraf 5): T, m, EI, etaF, etaB, etaA; Mensur 0,69 m
SAITEN = [(131.5, 16.14e-3, 6.20e-4, 12e-5, 0.047, 0.07), (135.5, 7.40e-3, 1.88e-4, 20e-5, 0.130, 0.04),
          (135.9, 3.31e-3, 2.48e-4, 23e-5, 0.125, 0.11), (171.0, 1.85e-3, 3.26e-4, 22e-5, 0.114, 0.12)]


def moden():
    d = np.loadtxt(HIER / "2026-12-26_S312_koerper_cello.txt")
    return d.reshape(-1)


def saiten_impedanz(f):
    """Vier frei schwingende statt gedaempfter Saiten am Steg (quer): Summe Z0 (coth(i k L + alpha L) - 1). Die gedaempften
    Saiten (je Z0) stecken schon in der Messung (Mansour S. 47 f.), deshalb das - 1."""
    w = 2 * np.pi * f
    z = np.zeros(len(f), complex)
    for T, m, EI, eF, eB, eA in SAITEN:
        k = np.sqrt((-T + np.sqrt(T * T + 4 * EI * m * w * w)) / (2 * EI))
        s = (T * (eF * w + eA) + EI * eB * k * k * w) / (2 * (T + EI * k * k))
        vg = (T * k + 2 * EI * k ** 3) / (m * w)
        z += np.sqrt(T * m) * (1 / np.tanh((s / vg + 1j * k) * 0.69) - 1)
    return z


def spitze(f, y, von, bis):
    m = (f >= von) & (f <= bis)
    f, y = f[m], y[m]
    i = int(np.argmax(y))
    h = y[i] / np.sqrt(2)
    a, b = i, i
    while a > 0 and y[a] > h: a -= 1
    while b < len(y) - 1 and y[b] > h: b += 1
    fa = np.interp(h, [y[a], y[a + 1]], [f[a], f[a + 1]])
    fb = np.interp(-h, [-y[b - 1], -y[b]], [f[b - 1], f[b]])
    return f[i], y[i], f[i] / (fb - fa)


def pfade(svg):
    for p in re.findall(r"<path([^>]*)/>", open(svg, encoding="utf-8").read()):
        d = re.search(r'\bd="([^"]*)"', p)
        if d:
            z = [float(v) for v in re.findall(r"-?\d+\.?\d*(?:e-?\d+)?", d.group(1))]
            farbe = re.search(r'stroke="([^"]*)"', p)
            yield (farbe.group(1) if farbe else ""), np.array(z[0::2]), np.array(z[1::2][: len(z[0::2])]), p


def main():
    (fr, yr), (fg, yg) = fit.lies_kurve(sys.argv[1])
    o = np.argsort(fg)
    fg, yg = fg[o], yg[o]
    par = moden()
    print("1. Fit S312 gegen die gemessene Kurve (gruen), |Y| in dB:")
    fl = np.exp(np.linspace(np.log(100), np.log(6900), 1800))
    d = 20 * np.log10(np.abs(fit.admittanz(fl, par)) / np.interp(fl, fg, yg))
    for a, b in [(100, 150), (150, 250), (250, 500), (500, 1000), (1000, 2000), (2000, 4000), (4000, 6900)]:
        m = (fl >= a) & (fl < b)
        print(f"   {a:5d}-{b:5d} Hz  Mittel {d[m].mean():+5.1f}  Streuung {d[m].std():4.1f}")
    print("   Spitze der Messung, gedaempfte Saiten:  %.1f Hz  %.3f s/kg  Q %.0f" % spitze(fg, yg, 180, 195))
    f = np.arange(150, 230, 0.02)
    y = fit.admittanz(f, par)
    print("   Spitze der 55 Moden:                    %.1f Hz  %.3f s/kg  Q %.0f" % spitze(f, abs(y), 180, 195))
    frei = 1 / (1 / y + saiten_impedanz(f))
    print("3. 55 Moden mit vier freien Saiten:        %.1f Hz  %.3f s/kg  Q %.0f" % spitze(f, abs(frei), 180, 195))
    print("   zweite Spitze:                          %.1f Hz  %.3f s/kg  Q %.0f" % spitze(f, abs(frei), 198, 206))
    print("2. Abb. 2.20b, gemessen (Achsen: x 180 bis 210 Hz bei 1817,1 bis 4421,7; y 0,002 bei 3958,4, eine Dekade 609):")
    teile = {"frei": [], "gedaempft": []}
    for farbe, x, yy, p in pfade(sys.argv[2]):
        if len(x) > 20 and x.min() > 1800 and yy.max() < 5300:
            name = "frei" if farbe.startswith("rgb(10.2") else "gedaempft" if farbe == "rgb(0%, 0%, 100%)" else ""
            if name:
                teile[name].append((x, yy))
    for name, z in teile.items():
        x, yy = np.concatenate([a for a, _ in z]), np.concatenate([b for _, b in z])
        o = np.argsort(x, kind="stable")
        fm = 180.0 * (210.0 / 180.0) ** ((x[o] - 1817.1) / (4421.7 - 1817.1))
        ym = 0.002 * 10.0 ** ((yy[o] - 3958.4) / 609.0)
        for a, b in [(181, 194), (197.5, 206)]:
            print(f"   {name:10s} %.1f Hz  %.3f s/kg  Q %.0f" % spitze(fm, ym, a, b))
    np.savez(sys.argv[3] + ".npz", f=f, y=y, frei=frei, fg=fg, yg=yg)


if __name__ == "__main__":
    main()
