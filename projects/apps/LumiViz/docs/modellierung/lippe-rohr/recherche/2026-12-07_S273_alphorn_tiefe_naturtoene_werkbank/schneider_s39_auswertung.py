"""Schneider 1995 S. 39, Grafik 'Das Stimmen eines Alphornes': abgelesene Werte auswerten.
Ablesung: Ausschnitte bei 260 dpi (seiten/Schneider_1995_S39_Grafik_*_260dpi-039.png), Pixel-y der Marke bzw. der
Kurve auf der Spalte des Tons, Raster 10 % = 65 px, Null bei y = 460. Prozent = Prozent eines Halbtons = Cent
gegen die Nulllinie des Stimmgeraets (gleichstufig, Bezugston unbekannt).
Abgelesen in Pixel (y):"""
import statistics as st

NULL, PX_JE_10 = 460.0, 65.0
TOENE = ["Bass-c", "Bass-g", "c'", "e'", "g'", "c''", "d''", "e''", "g''"]
N = [2, 3, 4, 5, 6, 8, 9, 10, 12]
# Naturton gegen gleichstufig (auf C), Cent: 2,4,8 -> 0; 3,6,12 -> +2; 5,10 -> -14; 9 -> +4
NAT = {2: 0.0, 3: 1.96, 4: 0.0, 5: -13.69, 6: 1.96, 8: 0.0, 9: 3.91, 10: -13.69, 12: 1.96}
PIXEL = {
    "Alph. 1": [198, 243, 363, 465, 355, 333, 294, 355, 233],  # Quadrate
    "Alph. 2": [497, 420, 325, 357, 435, 410, 335, 430, 245],  # dicke Linie, endet oben (Dreiecke)
    "Alph. 3": [618, 527, 458, 590, 392, 370, 425, 388, 370],  # dicke Linie, endet bei +14 (Kreise)
    "Alph. 4": [300, 287, 420, 525, 560, 595, 585, 610, 690],  # Kreuze, gestrichelt
}

print("Ton:", " ".join(f"{t:>7}" for t in TOENE))
erg = {}
for name, px in PIXEL.items():
    gemessen = [(NULL - y) / PX_JE_10 * 10.0 for y in px]
    gegen_reihe = [g - NAT[n] for g, n in zip(gemessen, N)]
    oben = gegen_reihe[2:]  # Naturtoene 4..12
    med = st.median(oben)
    d2, d3 = gegen_reihe[0] - med, gegen_reihe[1] - med
    d2_c = gegen_reihe[0] - st.median([gegen_reihe[2], gegen_reihe[5]])  # nur gegen c' und c'' (Oktaven)
    erg[name] = (d2, d3, d2_c)
    print(f"{name} gemessen (Cent gegen Stimmgeraet):", " ".join(f"{v:7.1f}" for v in gemessen))
    print(f"{name} gegen Naturreihe:                ", " ".join(f"{v:7.1f}" for v in gegen_reihe))
    print(f"   Median 4-12: {med:6.1f}  Spannweite 4-12: {min(oben):6.1f} .. {max(oben):6.1f}")
    print(f"   Naturton 2 gegen Median 4-12: {d2:+6.1f} Cent;  gegen Mittel c'/c'': {d2_c:+6.1f};  "
          f"Naturton 3 gegen Median 4-12: {d3:+6.1f}")
d2s = [v[0] for v in erg.values()]
d3s = [v[1] for v in erg.values()]
print(f"\nNaturton 2: Mittel {st.mean(d2s):+.1f}, Median {st.median(d2s):+.1f}, Bereich {min(d2s):+.1f} .. {max(d2s):+.1f}")
print(f"Naturton 3: Mittel {st.mean(d3s):+.1f}, Median {st.median(d3s):+.1f}, Bereich {min(d3s):+.1f} .. {max(d3s):+.1f}")
