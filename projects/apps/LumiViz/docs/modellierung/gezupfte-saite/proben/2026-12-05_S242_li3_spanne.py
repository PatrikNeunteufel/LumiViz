"""S242: Lautheit ueber den Umfang von Laute und Oud je Option von LI3 (aus der Messung S232, je Taste verschoben um
20 log10(d_neu / 4 mm); das Modell ist linear, die Normierung des Ausgangs schiebt alle Tasten gleich)."""
import math, sys

def hz(t): return 440.0 * 2 ** ((t - 69) / 12)
def mono(dmm, f, L, w):
    rho = {"N": 1070.0, "F": 1800.0}[w]
    d = dmm / 1000
    return 4 * L * L * f * f * rho * math.pi * d * d / 4

X = 0.16
LAUTE = (0.625, [(38, mono(1.60, hz(38), 0.625, "F")), (41, mono(1.40, hz(41), 0.625, "F")), (43, mono(1.25, hz(43), 0.625, "F")),
                 (48, mono(0.91, hz(48), 0.625, "F")), (53, mono(0.900, hz(53), 0.625, "N")), (57, mono(0.725, hz(57), 0.625, "N")),
                 (62, mono(0.52, hz(62), 0.625, "N")), (67, mono(0.475, hz(67), 0.625, "N"))])
OUD = (0.60, [(36, 3.659 * 9.80665), (41, 2.86 * 9.80665), (45, 3.24 * 9.80665), (50, 4.034 * 9.80665),
              (55, mono(0.031 * 25.4, hz(55), 0.60, "N")), (60, mono(0.026 * 25.4, hz(60), 0.60, "N"))])
F_REF, E_REF = 2.20, 0.5 * 550.0 * 0.004 ** 2  # Gitarre bei 4 mm (Bericht 40 §5)

def k_von(inst, note):
    L, choere = inst
    leer, T = [c for c in choere if c[0] <= note][-1]
    Lg = L * 2 ** (-(note - leer) / 12)
    return T * Lg / (X * (Lg - X)), leer, T

def kennzahlen(werte):
    ts = sorted(werte)
    v = [werte[t] for t in ts]
    spanne = max(v) - min(v)
    spr = [abs(v[i + 1] - v[i]) for i in range(len(v) - 1)]
    gross = max(abs(v[j] - v[i]) for i in range(len(v)) for j in range(i + 1, min(i + 5, len(v))))
    lo, hi = ts[v.index(min(v))], ts[v.index(max(v))]
    return spanne, gross, sum(spr) / len(spr), lo, hi

for name, inst, datei in (("Laute", LAUTE, sys.argv[1]), ("Oud", OUD, sys.argv[2])):
    mess = {}
    for z in open(datei, encoding="utf-8"):
        f = z.split("\t")
        if f[0].strip().isdigit(): mess[int(f[0])] = float(f[1])
    print(f"\n{name}: {len(mess)} Tasten {min(mess)}–{max(mess)}")
    for was, d_von in (("gleiche Auslenkung 4 mm", lambda k: 0.004),
                       ("gleiche Energie je Saite", lambda k: math.sqrt(2 * E_REF / k)),
                       ("gleiche Kraft 2,2 N je Saite", lambda k: F_REF / k)):
        neu, ds = {}, []
        for t, l in mess.items():
            k, leer, T = k_von(inst, t)
            d = d_von(k)
            ds.append(d * 1000)
            neu[t] = l + 20 * math.log10(d / 0.004)
        sp, gr, mi, lo, hi = kennzahlen(neu)
        print(f"  {was:30s} d {min(ds):4.1f} … {max(ds):4.1f} mm | Spanne {sp:5.1f} LU (leiseste {lo}, lauteste {hi}), groesster Sprung bis 4 Halbtoene {gr:5.1f}, mittlerer {mi:4.1f}")
    print("  leere Saiten: " + ", ".join(f"{leer}: {T:.1f} N" for leer, T in inst[1]))
