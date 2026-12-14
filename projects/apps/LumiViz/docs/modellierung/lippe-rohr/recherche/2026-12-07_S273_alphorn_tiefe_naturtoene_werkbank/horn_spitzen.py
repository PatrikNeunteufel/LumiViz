"""Gemessene Spitzen am Waldhorn gegen die Reihe der hoeheren Spitzen.
Watts 2009 Tab. 1 (S. 7, am Bild abgelesen): Conn 8D, Spitzen der Eingangsimpedanz, Raster 1 Hz.
Chen/Smith/Wolfe (SMAC) S. 2: Yamaha YHR-664, F-Seite 000, Resonanzen 2 und 3.
Bezug: f_ref = Median ueber n = 3..12 von f_n / n; Abweichung = 1200 log2(f_n / (n f_ref))."""
import math, statistics as st

def cent(a, b):
    return 1200 * math.log2(a / b)

SAETZE = {
    "Watts F ohne Hand": {2: 85.5, 3: 133.5, 4: 180.5, 5: 225.5, 6: 268.5, 7: 312.5, 8: 357.5, 9: 402.5,
                          10: 446.5, 11: 487.5, 12: 537.5},
    "Watts F mit Hand": {2: 85.5, 3: 132.5, 4: 178.5, 5: 222.5, 6: 264.5, 7: 307.5, 8: 351.5, 9: 395.5,
                         10: 439.5, 11: 481.5, 12: 528.5},
    "Watts B ohne Hand": {2: 121.5, 3: 184.5, 4: 244.5, 5: 302.5, 6: 364.5, 7: 425.5, 8: 480.5, 9: 545.5,
                          10: 603.5, 11: 675.5, 12: 739.5},
    "Watts B mit Hand": {2: 121.5, 3: 183.5, 4: 241.5, 5: 298.5, 6: 357.5, 7: 417.5, 8: 474.5, 9: 536.5,
                         10: 595.5, 11: 657.5, 12: 717.5},
}
for name, f in SAETZE.items():
    ref = st.median(f[n] / n for n in range(3, 13))
    dev = {n: cent(f[n], n * ref) for n in f}
    hoch = [dev[n] for n in range(3, 13)]
    print(f"{name}: f_ref {ref:.2f} Hz; Spitze 2 {dev[2]:+.0f} Cent, Spitze 3 {dev[3]:+.0f}, "
          f"4 {dev[4]:+.0f}; Spitzen 3-12 {min(hoch):+.0f} .. {max(hoch):+.0f}; "
          f"Raster 1 Hz an Spitze 2 = +-{cent(f[2] + 0.5, f[2]):.0f} Cent")
print(f"Chen u. a. F 000: Spitze 2 gegen Spitze 3 (3/2 erwartet): {cent(86.1 * 3, 131.9 * 2):+.0f} Cent")
