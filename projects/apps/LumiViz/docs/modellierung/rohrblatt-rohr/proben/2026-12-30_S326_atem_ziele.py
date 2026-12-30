"""S326 (37-7e): Zielwerte je Instrument und Staerke aus der Ausgabe von `atem aufnahmen` (Median ueber die Toene).
Ein Band des Geraeuschs zaehlt, wenn die Datei keinen brauchbaren Boden hat (Ton weniger als 25 dB darueber: die leiseste
Stelle liegt im Ton) oder das Band wenigstens 6 dB ueber dem Boden liegt; `-`, wenn weniger als ein Drittel der Toene zaehlt.
Aufruf: atem_ziele.py <atem_aufnahmen.tsv>"""
import collections, math, statistics as st, sys

BAND = ("125", "250", "500", "1k", "2k", "4k", "8k")


def lies(datei):
    d = collections.defaultdict(list)
    for z in open(datei, encoding="utf-8"):
        w = z.rstrip().split("\t")
        if len(w) < 26: continue
        x = [float("nan") if q.startswith(("nan", "-nan")) else float(q) for q in w[4:]]
        d[w[1], w[2].split("|")[0], w[0]].append((int(w[3]), x))
    return d


def ziele(datei):
    """(instrument, staerke, quelle) -> (cent[3], db[3], geraeusch[7] mit None)"""
    aus = {}
    for k, v in lies(datei).items():
        m = lambda i: st.median(x[i] for _, x in v)
        ger = []
        for b in range(7):
            q = [x[8 + b] for _, x in v if not x[1] >= 25 or x[15 + b] >= 6 or math.isnan(x[15 + b])]
            ger.append(st.median(q) if 3 * len(q) >= len(v) else None)
        aus[k] = ([m(i) for i in (2, 3, 4)], [m(i) for i in (5, 6, 7)], ger, len(v))
    return aus


if __name__ == "__main__":
    z = ziele(sys.argv[1])
    print("| Instrument | Staerke | Quelle | Toene | Cent 0-2 / 2-8 / 8-20 Hz | dB 0-2 / 2-8 / 8-20 Hz | " + " | ".join(BAND) + " |")
    print("|---" * 13 + "|")
    for (i, s, q), (c, d, g, n) in sorted(z.items(), key=lambda e: (e[0][0], ("pp", "vl2", "mf", "vl3", "ff").index(e[0][1]), e[0][2])):
        print(f"| {i} | {s} | {q} | {n} | " + " / ".join(f"{x:.1f}" for x in c) + " | " + " / ".join(f"{x:.2f}" for x in d) + " | " + " | ".join("-" if x is None else f"{x:.0f}" for x in g) + " |")
