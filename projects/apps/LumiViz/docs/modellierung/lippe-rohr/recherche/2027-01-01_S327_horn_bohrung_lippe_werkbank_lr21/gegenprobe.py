"""Gegenprobe: Eingangsimpedanz des Schmid-Horns Nr. 777 (F-Seite, V0, ohne Hand) aus der neu digitalisierten
Bohrung (Wachter 2008 Abb. 88) und dem Mundstueck Ebner (Abb. 52), gegen Wachter Tab. 85 (gemessen) und die Naturtonreihe.
Nur Standardbibliothek. Aufruf: python gegenprobe.py
Modell: Kegelstuempfe als Treppe kurzer Zylinder (<= 1 mm), Wandverluste nach Keefe 1. Ordnung (wie der LumiViz-Kern,
Rohr.cpp), Abstrahlung ungeflanscht nach Silva u. a. 2009 Tab. 1 (Levine-Schwinger-Naeherung)."""
import cmath
import math
import os

HIER = os.path.dirname(os.path.abspath(__file__))
TAB85 = [85.3, 131.8, 173.9, 220.4, 262.4, 305.6, 352.1, 397.5, 437.4, 482.8, 526.0, 572.5, 621.8, 661.8]  # n=2..15


def luft(t_c):
    T = 273.15 + t_c
    c = 331.45 * math.sqrt(T / 273.15)
    rho = 1.2041 * 293.15 / T
    eta = 1.8205e-5 * (T / 293.15) ** 0.7
    return rho, c, eta


# Mundstueck Ebner, Wachter Abb. 52 (S. 55), Laenge mm / Durchmesser mm, [woertlich] (in S202 am Bild geprueft)
MST = [(0, 17.5), (5, 14.77), (10, 12.77), (15, 10.3), (20, 8.4), (25, 6.23), (30, 5.2), (30.5, 4.75), (31.5, 4.65),
       (35.9, 4.7), (45.9, 4.73), (50.9, 4.73), (55.9, 5.04), (60.9, 5.5), (65.9, 5.8), (67.38, 6.3)]


def lies_profil():
    spalten = []
    for z in open(os.path.join(HIER, "wachter777_F_abb88_spalten.tsv"), encoding="utf-8"):
        if z.startswith("#") or z.startswith("spalte"):
            continue
        t = z.split("\t")
        spalten.append((float(t[1]), float(t[4])))
    becher = []
    for z in open(os.path.join(HIER, "wachter777_F_abb88_becher_zeilen.tsv"), encoding="utf-8"):
        if z.startswith("#") or z.startswith("zeile"):
            continue
        t = z.split("\t")
        becher.append((float(t[2]), float(t[3])))
    return spalten, becher


def profil(mst_aus_abb52=True, d_grenze=60.0):
    """Liefert Punkte (x m, r m) vom Mundstueckrand bis zum Becherrand."""
    spalten, becher = lies_profil()
    pts = []
    if mst_aus_abb52:
        pts += [(x / 1e3, d / 2e3) for x, d in MST]
        x_start = 0.0674 + 0.0035
    else:
        x_start = -1
    for x, d in spalten:
        if x >= x_start and d < d_grenze:
            pts.append((x, d / 2e3))
    x_letzt = pts[-1][0]
    bech = sorted((x, d / 2e3) for x, d in becher if d >= d_grenze and x > x_letzt)
    # monotone Huelle (zeilenweise Punkte koennen in x zurueckspringen)
    for x, r in bech:
        if x > pts[-1][0] + 1e-4 and r >= pts[-1][1]:
            pts.append((x, r))
    return pts


def silva_zr(ka):
    a1, a2, a3 = 0.800, 0.266, 0.0263
    b1, b2, b3, b4 = 0.0599, 0.238, -0.0153, 0.00150
    beta, eta = 0.5, 0.6133
    k2 = ka * ka
    R = (1 + a1 * k2) / (1 + (beta + a1) * k2 + a2 * k2 ** 2 + a3 * k2 ** 3)
    La = eta * (1 + b1 * k2) / (1 + b2 * k2 + b3 * k2 ** 2 + b4 * k2 ** 3)
    refl = -R * cmath.exp(-2j * ka * La)
    return (1 + refl) / (1 - refl)  # normiert auf Zc


def stufen(pts, schritt=1e-3):
    seg = []
    for (x0, r0), (x1, r1) in zip(pts, pts[1:]):
        L = x1 - x0
        if L <= 0:
            continue
        n = max(1, int(math.ceil(L / schritt)))
        for i in range(n):
            rm = r0 + (r1 - r0) * (i + 0.5) / n
            seg.append((L / n, rm))
    return seg


def zin(f, seg, r_end, t_c=20.0, gamma_g=1.4, pr=0.71):
    rho, c, eta = luft(t_c)
    w = 2 * math.pi * f
    k = w / c
    zc_e = rho * c / (math.pi * r_end ** 2)
    Z = zc_e * silva_zr(k * r_end)
    for L, r in reversed(seg):
        rv = r * math.sqrt(w * rho / eta)
        eps = (1 + (gamma_g - 1) / math.sqrt(pr)) / (math.sqrt(2) * rv)
        G = 1j * k * (1 + (1 - 1j) * eps)
        zc = rho * c / (math.pi * r * r)
        ch, sh = cmath.cosh(G * L), cmath.sinh(G * L)
        Z = (ch * Z + zc * sh) / (sh * Z / zc + ch)
    return Z


def spitzen(seg, r_end, fmax=760, df=0.5, t_c=20.0):
    fs, zs = [], []
    f = 20.0
    while f <= fmax:
        fs.append(f)
        zs.append(abs(zin(f, seg, r_end, t_c)))
        f += df
    out = []
    for i in range(1, len(fs) - 1):
        if zs[i] > zs[i - 1] and zs[i] >= zs[i + 1]:
            y0, y1, y2 = (math.log(zs[i - 1]), math.log(zs[i]), math.log(zs[i + 1]))
            d = (y0 - y2) / (2 * (y0 - 2 * y1 + y2))
            out.append((fs[i] + d * df, zs[i] / 1e6))
    return out


def cent(a, b):
    return 1200 * math.log2(a / b)


def bericht(name, pts, t_c=20.0):
    seg = stufen(pts)
    L = pts[-1][0]
    sp = spitzen(seg, pts[-1][1], t_c=t_c)
    # Zuordnung: naechste Spitze zu jedem Messwert
    zeilen = []
    for n, fm in zip(range(2, 16), TAB85):
        f, z = min(sp, key=lambda p: abs(p[0] - fm))
        zeilen.append((n, f, fm, cent(f, fm), cent(f, n * 43.654), z))
    mittel = sum(z[3] for z in zeilen) / len(zeilen)
    streu = math.sqrt(sum((z[3] - mittel) ** 2 for z in zeilen) / len(zeilen))
    print("\n=== %s: Laenge %.4f m, Becher-Ø %.1f mm, %d Stufen, %.1f °C" % (name, L, 2e3 * pts[-1][1], len(seg), t_c))
    print("erste Spitze (Pedal) %.2f Hz" % sp[0][0])
    print(" n   f_rech    f_Tab85   Cent_gg_Mess  Cent_gg_n*F1(440)  |Z| MOhm")
    for n, f, fm, cm, cn, z in zeilen:
        print("%2d  %7.2f   %7.1f   %+7.1f       %+7.1f            %6.1f" % (n, f, fm, cm, cn, z))
    print("Mittel %+.1f Cent, Streuung %.1f Cent" % (mittel, streu))
    return zeilen, mittel, streu


def kuerzen(pts, dL, x_ab=1.0):
    """Hauptrohr ab x_ab um dL kuerzen (Annahme: Stimmzug liegt im Hauptrohr)."""
    out = []
    for x, r in pts:
        if x <= x_ab:
            out.append((x, r))
        elif x >= x_ab + dL:
            out.append((x - dL, r))
    return out


class Tee:
    def __init__(self, pfad, alt):
        self.f, self.alt = open(pfad, "w", encoding="utf-8"), alt

    def write(self, s):
        self.f.write(s)
        self.alt.write(s)

    def flush(self):
        self.f.flush()
        self.alt.flush()


if __name__ == "__main__":
    import sys
    sys.stdout = Tee(os.path.join(HIER, "gegenprobe_ausgabe.txt"), sys.stdout)
    p = profil(True)
    open(os.path.join(HIER, "wachter777_F_profil_rechnung.tsv"), "w", encoding="utf-8").write(
        "# Profil der Gegenprobe: 0-67,38 mm Mundstueck Ebner (Wachter Abb. 52, woertlich), danach Abb. 88 (abgelesen; "
        "Spalten bis Ø 60 mm, darueber Becherzeilen)\nabstand_m\tdurchmesser_mm\n" +
        "".join("%.4f\t%.2f\n" % (x, 2e3 * r) for x, r in p))
    erg = {}
    erg["A"] = bericht("A: Mundstueck Abb. 52 + Abb. 88 (neu, natives Bild), 20 °C", p)
    erg["B"] = bericht("B: nur Abb. 88 (Mundstueck aus der Zeichnung), 20 °C", profil(False))
    erg["C"] = bericht("C: wie A, 26,85 °C (Luft des LumiViz-Kerns)", p, t_c=26.85)
    # Kuerzung, die das Mittel auf 0 bringt (Bisektion)
    lo, hi = 0.0, 0.3
    for _ in range(14):
        mid = (lo + hi) / 2
        seg = stufen(kuerzen(p, mid))
        sp = spitzen(seg, p[-1][1], fmax=700, df=1.0)
        m = sum(cent(min(sp, key=lambda q: abs(q[0] - fm))[0], fm) for fm in TAB85) / len(TAB85)
        if m < 0:
            lo = mid
        else:
            hi = mid
    print("\nKuerzung des Hauptrohrs ab 1,0 m fuer Mittel 0 Cent: %.3f m" % ((lo + hi) / 2))
    erg["D"] = bericht("D: wie A, Hauptrohr um %.3f m gekuerzt (Stimmzug-Annahme), 20 °C" % ((lo + hi) / 2), kuerzen(p, (lo + hi) / 2))
