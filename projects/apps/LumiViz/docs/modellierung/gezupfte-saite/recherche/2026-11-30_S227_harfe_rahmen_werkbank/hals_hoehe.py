"""Hals in der Seitenansicht der Zeichnung A.2 (Le Carrou 2006, PDF 158, 200 dpi PGM): Abstand der Unterkante zur
Oberkante senkrecht zur Kurve (kleinster Abstand Punkt-Punktmenge). Spalten 830..1000 px (zwischen Haken und Saeule),
Zeilen 380..800 px. Je Spalte die ersten drei dunklen Laeufe: Oberkante, zweite Linie, Unterkante.
Massstab: 1708 mm = 711 px (Bemassung links, y 422..1133) -> 2,402 mm/px.
"""
import math
import sys

sys.path.insert(0, __file__.rsplit("\\", 1)[0])
from ausschnitt import lies_pgm, laeufe  # noqa: E402

MM = 1708.0 / 711.0
b, h, px = lies_pgm(sys.argv[1])
ober, zweite, unter = [], [], []
for x in range(830, 1001, 2):
    r = [((a + e) / 2.0) for a, e in laeufe([px[y * b + x] for y in range(380, 800)])]
    r = [y + 380 for y in r]
    if len(r) >= 3:
        ober.append((x, r[0]))
        zweite.append((x, r[1]))
        unter.append((x, r[2]))


def abstand(p, menge):
    return min(math.hypot(p[0] - q[0], p[1] - q[1]) for q in menge)


print(" x   y_ober y_2. y_unter  Unterkante->Oberkante mm  ->2.Linie mm  Ober->2.Linie mm")
for i in range(0, len(unter), 5):
    p = unter[i]
    print(f"{p[0]:4d} {ober[i][1]:6.0f} {zweite[i][1]:5.0f} {p[1]:6.0f}   {abstand(p, ober) * MM:8.0f}"
          f"   {abstand(p, zweite) * MM:8.0f}   {abstand(ober[i], zweite) * MM:6.0f}")
