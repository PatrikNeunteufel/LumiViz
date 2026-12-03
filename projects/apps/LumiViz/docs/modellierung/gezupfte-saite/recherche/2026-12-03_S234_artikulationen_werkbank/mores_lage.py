"""Saitenlage am 12. Bund und Höhe über der Decke am Steg aus Mores 2021 (List of guitars measured),
abgelesen am Seitenbild seiten/Mores_2021_ListOfGuitarsPhysicalMeasures_S0001/S0002_110dpi.png.
Spalten (Kopf um eine Zeile gegen die Legende versetzt, siehe Bericht): action = Lage am 12. Bund
an der "lower e-string" (mm), HSaT = Höhe der Saite über der Decke am Steg (mm).
g24-g26 ausgelassen (Werte offenbar vertauscht: 6,5/2,3; 8,3/3; 8,3/3,3), g55 (5 bis 7) ausgelassen.
"""
import statistics as st

# (Nr, Baujahr, action_12, HSaT, Saiten)
D = [
    ("g08", 2018, 3.0, 10.5, "new nylon"), ("g09", 2018, 3.8, 11.6, "new nylon"),
    ("g10", 1999, 3.0, 9.25, "new nylon"), ("g11", 2018, 3.5, 10.6, "new nylon"),
    ("g13", 2018, 2.75, 8.2, "new nylon"), ("g14", 1984, 2.7, 7.8, "nylon"),
    ("g15", 2009, 2.5, 7.6, "nylon"), ("g16", 2018, 2.7, 8.1, "nylon"),
    ("g17", 2010, 2.6, 7.2, "nylon"), ("g18", 2018, 2.5, 8.5, "nylon"),
    ("g19", 2018, 2.5, 8.5, "nylon"), ("g20", 1964, 2.6, 8.0, "nylon"),
    ("g21", 2018, 2.2, 8.1, "Savarez Tomatito"), ("g22", 1989, 2.8, 8.4, "Luthier"),
    ("g23", 1981, 2.8, 8.5, "nylon"), ("g27", None, 3.2, 10.2, "used nylon"),
    ("g28", 2015, 2.5, 7.8, "used nylon"), ("g29", 2011, 2.4, 8.3, "used nylon"),
    ("g30", 1986, 3.3, 10.2, "used nylon"), ("g31", 1979, 2.7, 10.0, "used nylon"),
    ("g32", None, 4.0, 12.0, "used nylon"), ("g33", None, 3.0, 12.0, "used nylon"),
    ("g34", 1971, 3.8, 10.2, "used nylon"), ("g35", 1978, 3.6, 8.6, "used nylon"),
    ("g36", 2001, 4.3, 9.8, "used nylon"), ("g37", 1981, 2.5, 6.8, "used nylon"),
    ("g38", 1970, 3.0, 8.8, "used nylon"), ("g39", 1971, 3.8, 10.0, "used nylon"),
    ("g41", 1987, 2.8, 8.0, "nylon"), ("g42", 1989, 2.6, 7.1, "nylon"),
    ("g43", 1975, 3.1, 6.2, "nylon"), ("g44", 1989, 2.0, 6.3, "nylon"),
    ("g45", 2018, 2.7, 7.7, "nylon"), ("g46", 1874, 3.0, 7.3, "old nylon"),
    ("g47", 1859, 2.5, 9.3, "old nylon"), ("g48", 1953, 1.9, 9.8, "old nylon"),
    ("g49", 1913, 2.2, 8.3, "old nylon"), ("g50", 1924, 2.6, 9.8, "old nylon"),
    ("g51", 1862, 3.7, 9.6, "old nylon"), ("g52", 1889, 3.0, 10.0, "old nylon"),
    ("g53", 1837, 2.6, 13.0, "old nylon"), ("g54", 1806, 3.8, 13.0, "old nylon"),
    ("g56", 1805, 2.8, 7.6, "old nylon"), ("g57", None, 2.8, 11.0, "old nylon"),
    ("g58", 1825, 2.0, 6.0, "old nylon"), ("g61", 1804, 2.0, 8.6, "Delray"),
    ("g62", 1818, 2.3, 5.6, "Addario"), ("g63", 2018, 3.8, 9.5, "Savarez creation"),
    ("g64", 1867, 3.1, 9.5, "Hannabach Gold"), ("g65", 1883, 2.9, 8.9, "nylon"),
]


def q(werte, p):
    w = sorted(werte)
    k = (len(w) - 1) * p
    u = int(k)
    o = min(u + 1, len(w) - 1)
    return w[u] + (w[o] - w[u]) * (k - u)


for name, sel in [("alle", D), ("ab 1950", [d for d in D if d[1] and d[1] >= 1950])]:
    a = [d[2] for d in sel]
    h = [d[3] for d in sel]
    print(f"{name}: n={len(a)}")
    print(f"  Lage 12. Bund: Median {st.median(a):.2f} mm, P10 {q(a, .1):.2f}, P90 {q(a, .9):.2f}, "
          f"min {min(a)}, max {max(a)}")
    print(f"  Höhe am Steg:  Median {st.median(h):.2f} mm, P10 {q(h, .1):.2f}, P90 {q(h, .9):.2f}, "
          f"min {min(h)}, max {max(h)}")
