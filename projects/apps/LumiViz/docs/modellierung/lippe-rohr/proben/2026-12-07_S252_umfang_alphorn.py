# S252, 34m-6 Haltepunkt Umfang: Auswertung von 2026-12-07_S252_umfang_alphorn.cpp (Alphorn, Lippe D, Naturtoene 1-22).
# Je Naturton und Staerke (pp 1,25 / mf 2,06 / ff 3,4 mal Schwelle): die Stelle der Lippenfrequenz, an der der Naturton
# eingeschwungen klingt und der Reihe am naechsten liegt; Breite des Bereichs, Pegel, Zeit bis zum halben Hub.
# Dazu der Median der Abweichung an 4-12 im mf (Streckung der Bohrung am Dauerzustand, LR10 a) und der Anstoss (LR16 a).
# Aufruf: python 2026-12-07_S252_umfang_alphorn.py <roh.tsv>
import math
import statistics
import sys
from collections import defaultdict

FIS = 440.0 * 2.0 ** ((30 - 69) / 12.0)
feld = defaultdict(list)
stoss = defaultdict(dict)
ort = {}
for z in open(sys.argv[1], encoding="ascii"):
    if z.startswith("#"):
        if not z.startswith("# F") and not z.startswith("# A"):
            print(z.rstrip())
        continue
    t = z.rstrip("\n").split("\t")
    if t[0] == "F":
        n, mal = int(t[1]), float(t[4])
        ort[n] = (float(t[2]), t[3])
        feld[(n, mal)].append(dict(fl=float(t[5]), wer=int(t[6]), cent=float(t[7]), la=float(t[8]), lk=float(t[9]), halb=float(t[10]),
                                   stetig=float(t[11]), kmin=float(t[12])))
    elif t[0] == "A":
        stoss[(int(t[1]), float(t[3]))][int(t[5])] = dict(wer=int(t[6]), cent=float(t[7]), halb=float(t[8]), stetig=float(t[9]))

MAL = (1.25, 2.06, 3.4)
NAME = {1.25: "pp", 2.06: "mf", 3.4: "ff"}
best = {}
print("\n== 1. Je Naturton und Staerke: beste Stelle (Cent gegen n * Fis1 | dB(A) | dB(K) | halb s | Kessel min kPa | Breite % | Mitte des Bereichs Cent)")
print("  n  Taste   S Pa  Pa/Hz Ort  |" + "".join(f" {NAME[m]} {m:4.2f} x S: Cent  dB(A) dB(K)  halb   Kessel Breite Mitte |" for m in MAL))
TASTEN = [30, 42, 49, 54, 58, 61, 64, 66, 68, 70, 72, 73, 74, 76, 77, 78, 79, 80, 81, 82, 83, 84]
for n in sorted(ort):
    s, wo = ort[n]
    aus = f" {n:2d}   {TASTEN[n - 1]:3d}  {s:6.0f}  {s / (n * FIS):5.1f} {wo:4s} |"
    for mal in MAL:
        p = sorted(feld.get((n, mal), []), key=lambda x: x["fl"])
        gut = [x for x in p if x["wer"] == n and abs(x["stetig"] - 1.0) < 0.03]
        if not p:
            aus += "            ueber 32 kPa                              |"
            continue
        if not gut:
            sonst = defaultdict(int)
            for x in p:
                sonst["-" if x["wer"] == 0 else str(x["wer"])] += 1
            aus += f"   klingt nicht ({', '.join(f'{k}: {v}' for k, v in sorted(sonst.items()))})".ljust(54)[:54] + "|"
            continue
        b = min(gut, key=lambda x: abs(x["cent"]))
        breite = 100.0 * math.log(gut[-1]["fl"] / gut[0]["fl"]) + 0.5
        mitte = statistics.median(x["cent"] for x in gut)
        best[(n, mal)] = dict(b, breite=breite, mitte=mitte)
        aus += f"       {b['cent']:+6.1f}{'!' if abs(b['cent']) > 10 else ' '} {b['la']:5.1f} {b['lk']:5.1f} {b['halb']:6.2f} {b['kmin']:7.1f}  {breite:4.1f} {mitte:+6.1f} |"
    print(aus)

print("\n== 2. Urteil je Naturton (+-10 Cent an der besten Stelle; sonst der Wert)")
for n in sorted(ort):
    teile = []
    for mal in MAL:
        b = best.get((n, mal))
        if not feld.get((n, mal)):
            teile.append(f"{NAME[mal]}: ueber 32 kPa")
        elif not b:
            teile.append(f"{NAME[mal]}: klingt nicht")
        elif abs(b["cent"]) <= 10.0:
            teile.append(f"{NAME[mal]}: ja")
        else:
            teile.append(f"{NAME[mal]}: {b['cent']:+.0f} Cent")
    print(f"  {n:2d}: " + ", ".join(teile))

print("\n== 3. Streckung am Dauerzustand (LR10 a): Naturtoene 4-12 im mf")
for was in ("cent", "mitte"):
    w = [best[(n, 2.06)][was] for n in range(4, 13) if (n, 2.06) in best]
    med = statistics.median(w)
    print(f"  {'beste Stelle' if was == 'cent' else 'Mitte des klingenden Bereichs'}: Median {med:+.1f} Cent ({', '.join(f'{x:+.0f}' for x in w)})"
          f" -> Laengen der Kegel mal {2.0 ** (med / 1200.0):.4f}")

print("\n== 4. Pegel ueber den Umfang (beste Stelle), groesster - kleinster")
for von, bis in ((1, 22), (3, 16), (4, 12)):
    for mal in MAL:
        la = [best[(n, mal)]["la"] for n in range(von, bis + 1) if (n, mal) in best]
        lk = [best[(n, mal)]["lk"] for n in range(von, bis + 1) if (n, mal) in best]
        if la:
            print(f"  Naturtoene {von}-{bis}, {NAME[mal]}: dB(A) {min(la):.1f} … {max(la):.1f} ({max(la) - min(la):.1f}); dB(K) {min(lk):.1f} … {max(lk):.1f} ({max(lk) - min(lk):.1f})")

print("\n== 5. Anstoss an der besten Stelle: halb s (klingender Naturton, wenn ein anderer; '-' = kein Ton, '~' = nicht eingeschwungen)")
print("     Arten: 20 ms | 1 ms | 1 ms + Ueberschwinger 1 (20 ms) | + 3 (20 ms) | + 3 (50 ms)")
for mal in (1.25, 2.06):
    print(f"  {NAME[mal]} ({mal} x S):")
    for n in sorted(ort):
        a = stoss.get((n, mal))
        if not a:
            continue
        teile = []
        for k in range(5):
            x = a[k]
            if x["wer"] == 0:
                teile.append("   -     ")
            else:
                marke = "~" if abs(x["stetig"] - 1.0) >= 0.03 else " "
                teile.append(f"{x['halb']:5.2f}{marke}" + (f"({x['wer']})" if x["wer"] != n else "   "))
        print(f"   {n:2d}: " + " | ".join(teile))
