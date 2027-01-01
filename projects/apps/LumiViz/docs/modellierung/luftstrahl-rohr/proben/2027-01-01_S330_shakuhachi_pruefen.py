"""S330 (38-5): the thresholds of the class on the tones of the shakuhachi.

Usage: python 2027-01-01_S330_shakuhachi_pruefen.py <output of `tones`> [...]   one line per file; with one file also the medians per register
"""
import statistics
import sys


def load(name):
    rows = []
    for line in open(name, encoding="utf-8").read().splitlines()[1:]:
        a, b, c = line.split("|")
        a, b, c = a.split(), b.split(), c.split()
        rows.append({"key": int(a[0]), "pa": float(a[1]), "wide": float(a[2]), "length": float(a[3]), "aim": float(a[4]), "mass": float(a[5]), "right": b[0] == "1", "own": int(b[1].split("/")[1]),
                     "cents": float(b[2]), "loud": float(b[3]), "centroid": float(b[4]), "attack": float(b[5]), "h": [float(x) for x in c]})
    return rows


def rank(rows, s):
    part = [r for i, r in enumerate(rows) if i % 5 == s and r["right"]]
    x, y = [r["key"] / 12 for r in part], [r["loud"] for r in part]
    mx, my = statistics.mean(x), statistics.mean(y)
    slope = sum((a - mx) * (b - my) for a, b in zip(x, y)) / sum((a - mx) ** 2 for a in x)
    e = [b - my - slope * (a - mx) for a, b in zip(x, y)]
    jumps = [abs(a - b) for a, b in zip(e, e[1:])]
    return slope, max(e) - min(e), max(jumps), statistics.mean(jumps), max(y) - min(y)


for name in sys.argv[1:]:
    rows = load(name)
    keys = len(rows) // 5
    both = [k for k in range(keys) if rows[5 * k]["right"] and rows[5 * k + 4]["right"]]
    print(f"{name.replace(chr(92), '/').split('/')[-1]}: in register {sum(r['right'] for r in rows)} of {len(rows)}; dynamic {statistics.median(rows[5 * k + 4]['loud'] - rows[5 * k]['loud'] for k in both):.1f} LU")
    for s, t in ((0, "pp"), (2, "mf"), (4, "ff")):
        part = [r for i, r in enumerate(rows) if i % 5 == s and r["right"]]
        print("   {}: slope {:+.1f} LU/oct, span {:.1f}, jump {:.1f} / {:.1f}, over all keys {:.1f}".format(t, *rank(rows, s)), end="")
        print(f"; attack median {statistics.median(r['attack'] for r in part):.0f} ms, within 150 ms {100 * sum(r['attack'] <= 150 for r in part) / len(part):.0f} %; "
              f"cents median {statistics.median(abs(r['cents']) for r in part):.0f}, worst {max((r['cents'] for r in part), key=abs):+.0f}")
    drift = [rows[5 * k + 4]["cents"] - rows[5 * k]["cents"] for k in both]
    mass = [rows[5 * k]["mass"] for k in range(keys)]
    print(f"   pitch pp to ff: median {statistics.median(drift):+.0f}, largest {max(drift, key=abs):+.0f} cents; mass at the mouth {min(mass):.0f} to {max(mass):.0f}, median {statistics.median(mass):.0f} mm")
    print("   ff to pp, median: pressure {:.2f}, opening {:.2f}".format(statistics.median(rows[5 * k + 4]["pa"] / rows[5 * k]["pa"] for k in both), statistics.median(rows[5 * k + 4]["wide"] / rows[5 * k]["wide"] for k in both)))
    if len(sys.argv) == 2:
        for own in (1, 2):
            for s, t in ((0, "pp"), (2, "mf"), (4, "ff")):
                part = [r for i, r in enumerate(rows) if i % 5 == s and r["right"] and r["own"] == own]
                print(f"   register {own} {t}: " + " ".join(f"{statistics.median(r['h'][h] for r in part):5.0f}" for h in range(8)) + f"   centroid {statistics.median(r['centroid'] for r in part):.2f}")
        for k in (62, 65):
            for s, t in ((0, "pp"), (2, "mf"), (4, "ff")):
                r = rows[5 * (k - 62) + s]
                print(f"   key {k} {t}: " + " ".join(f"{x:5.0f}" for x in r["h"]) + f"   centroid {r['centroid']:.2f}")
        for k in range(keys):
            r = rows[5 * k]
            print(f"   {r['key']} mass {r['mass']:.0f} mm, length {r['length']:.2f}, Pa {r['pa']:.0f} to {rows[5 * k + 4]['pa']:.0f}, opening {r['wide']:.1f} to {rows[5 * k + 4]['wide']:.1f} mm, cents {r['cents']:+.0f} to {rows[5 * k + 4]['cents']:+.0f}")
