# S251, 34m-6 Punkt (7): Brassiness-Potential B = (1 / L_ecl) * Integral D0 / D(x) dx, L_ecl = c / (2 f1)
# (Logie 2012 Gl. 2.19 nach Gilbert 2007 / Myers 2007), aus den Bohrungen der Herleitung S250, und der Anteil, den der
# Zylinder der Schleife davon traegt. D0: kleinster Durchmesser der Bohrung hinter dem Mundstueck (Annahme zur Lesart).
# Zielgroesse: Tenorposaune 0,70 (Myers u. a. 2010 Abb. 5).
import math

C = 343.37  # m/s bei 20 Grad C


def kegel(l, r0, r1, d0):
    """Integral D0 / D ueber einen Kegel (Zylinder: r0 == r1)."""
    if abs(r1 - r0) < 1e-12:
        return l * d0 / (2 * r0)
    return l * d0 / 2 * math.log(r1 / r0) / (r1 - r0)


def bessel(l, r0, r1, eps, d0, n=400):
    d1 = l / ((r1 / r0) ** (1 / eps) - 1)
    s = 0.0
    for i in range(n):
        x = l * (i + 0.5) / n
        r = r1 * ((d1 + l - x) / d1) ** (-eps)
        s += l / n * d0 / (2 * r)
    return s


def zeige(name, f1, d0, teile, zylinder):
    lecl = C / (2 * f1)
    summe = sum(t[1] for t in teile)
    print(f"\n{name}: f1 {f1:.2f} Hz, L_ecl {lecl:.3f} m, D0 {d0 * 1e3:.1f} mm")
    for bez, wert in teile:
        print(f"   {bez:38s} {wert:6.3f} m   B-Anteil {wert / lecl:5.3f}")
    print(f"   B gesamt {summe / lecl:5.3f}; im Zylinder der Schleife {zylinder / lecl:5.3f}; Verhaeltnis {summe / zylinder:5.3f}")


# Posaune: Conn 88H nach Braden 2006 Tab. 5.1 und Abb. 5.3 (Mundrohr ab x = 7,897 cm), cm
profil = [(7.897, 0.6290), (9.945, 0.6000), (11.056, 0.6000), (11.823, 0.6072), (13.275, 0.6145), (14.215, 0.6218),
          (15.026, 0.6290), (17.075, 0.6325), (18.823, 0.6398), (20.105, 0.6470), (21.985, 0.6543), (24.204, 0.6580),
          (26.126, 0.6653)]
d0 = 2 * 0.6000e-2
mundrohr = sum(kegel((b[0] - a[0]) * 1e-2, a[1] * 1e-2, b[1] * 1e-2, d0) for a, b in zip(profil, profil[1:]))
for zug, f1, lage in ((0.0, 58.27, "1. Lage"), (1.06, 41.20, "7. Lage (Zug +1,06 m)")):
    zyl = kegel(1.39439 + zug, 0.00695, 0.00695, d0)
    teile = [("Mundrohr (Abb. 5.3)", mundrohr), ("Zug (Zylinder der Schleife)", zyl),
             ("Neck-pipe", kegel(0.26910, 0.00725, 0.00725, d0)),
             ("Stimmzug, Huelse, Kegel", kegel(0.21990, 0.00755, 0.00990, d0) + kegel(0.06732, 0.0099, 0.0099, d0)
              + kegel(0.05336, 0.01053, 0.01105, d0)),
             ("Schallstueck (vier Bessel-Stuecke)", bessel(0.15042, 0.01105, 0.01507, 1.260, d0)
              + bessel(0.15042, 0.01507, 0.02228, 0.894, d0) + bessel(0.09685, 0.02228, 0.04118, 0.494, d0)
              + bessel(0.05593, 0.04118, 0.10860, 1.110, d0))]
    zeige("Posaune Conn 88H, " + lage, f1, d0, teile, zyl)

# Trompete nach Soares u. a. 2025 Abb. 4 (Herleitung §1.2): Zylinder 0,84 m r 5 mm, Rest drei Kegel
d0 = 0.010
zyl = kegel(0.840, 0.005, 0.005, d0)
zeige("Trompete (Soares), offen", 116.54, d0,
      [("Zylinder der Schleife", zyl),
       ("Rest (drei Kegel)", kegel(0.350, 0.005, 0.015, d0) + kegel(0.040, 0.015, 0.020, d0) + kegel(0.040, 0.020, 0.060, d0))], zyl)

# Alphorn nach §4.1 (Faktor 1,0982): vier Kegel und Becher (Marcinno Abb. 3b), D0 am Eingang des ersten Kegels
s = 1.0982
d0 = 0.013
becher = [(0, 51.5), (100, 51.5), (200, 51.7), (276, 51.6), (303, 52.1), (330, 53.8), (358, 56.5), (389, 59.2), (424, 62.0),
          (465, 66.7), (508, 74.0), (560, 85.2), (590, 89.5)]
kegelteile = [(0.53992, 0.0065, 0.016), (0.84491, 0.016, 0.0285), (0.75484, 0.0285, 0.044), (0.44494, 0.044, 0.0515)]
teile = [(f"Kegel {i + 1}", kegel(l * s, a, b, d0)) for i, (l, a, b) in enumerate(kegelteile)]
teile.append(("Becher", sum(kegel((b[0] - a[0]) * 1e-3 * s, a[1] * 1e-3, b[1] * 1e-3, d0) for a, b in zip(becher, becher[1:]))))
zeige("Alphorn in Fis", 46.249, d0, teile, 1e-9)
