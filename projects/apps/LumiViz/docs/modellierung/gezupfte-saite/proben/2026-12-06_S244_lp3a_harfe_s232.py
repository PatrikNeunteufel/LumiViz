# S244: Spanne der Lautheit der Harfe aus der Messung S232 (Pruefkoerper) - Mittel ueber 16 Orte gegen Ort 1, je Taste.
import sys

datei = sys.argv[1]
zeilen = []
for z in open(datei, encoding='utf-8'):
    t = z.strip().split('\t')
    if not t or not t[0].lstrip('-').isdigit():
        continue
    zeilen.append((int(t[0]), float(t[1]), float(t[2]), [float(x) for x in t[3:]]))


def spanne(werte, ab=0, bis=999, schritt=1, start=None):
    w = [(k, v) for k, v in werte if ab <= k <= bis and (start is None or (k - start) % schritt == 0)]
    lo = min(w, key=lambda x: x[1])
    hi = max(w, key=lambda x: x[1])
    return hi[1] - lo[1], lo, hi


mittel = [(k, m) for k, m, _, _ in zeilen]
ort1 = [(k, o) for k, _, o, _ in zeilen]
for name, w in (('Mittel 16 Orte', mittel), ('Ort 1', ort1)):
    for ab in (25, 38):
        s, lo, hi = spanne(w, ab)
        print(f'{name:15s} ab {ab}: {s:5.1f} LU  leisest {lo[1]:.1f} an {lo[0]}, lautest {hi[1]:.1f} an {hi[0]}')
    s, lo, hi = spanne(w, 25, schritt=3, start=25)
    print(f'{name:15s} Raster 25+3k: {s:5.1f} LU  leisest {lo[1]:.1f} an {lo[0]}, lautest {hi[1]:.1f} an {hi[0]}')
print()
print('Taste  Mittel  Ort1  Ort1-Mittel')
for k, m, o, _ in zeilen:
    print(f'{k:5d} {m:7.1f} {o:6.1f} {o - m:6.1f}')
