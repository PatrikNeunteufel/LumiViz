# S252, 34m-6 Haltepunkt LR6: das Kennfeld Blasdruck x Lippenfrequenz des Alphorns (Ausgabe von
# 2026-12-07_S252_kennlinie_alphorn.cpp mit `feld`) je Naturton und Blasdruck zusammenfassen:
#   - der Bereich der Lippenfrequenz (in % um den Ort), in dem der Naturton eingeschwungen klingt,
#   - der Bereich seines Tons gegen n * Fis1 dort, und ob +-10 Cent erreicht werden,
#   - Pegel und Zeit bis zum halben Hub an der Stelle, die der Reihe am naechsten liegt,
#   - was sonst klingt.
# Aufruf: python 2026-12-07_S252_feld.py <feld.tsv>
import math
import sys
from collections import defaultdict

feld = defaultdict(list)
for zeile in open(sys.argv[1], encoding="ascii"):
    if zeile.startswith("#") or not zeile.strip():
        continue
    t = zeile.rstrip("\n").split("\t")
    feld[(int(t[1]), float(t[3]))].append(
        dict(s=float(t[2]), fl=float(t[4]), wer=int(t[5]), cent=float(t[6]), la=float(t[7]), halb=float(t[8]), stetig=float(t[9]), kmin=float(t[10]))
    )

if len(sys.argv) > 2 and sys.argv[2] == "kurz":
    # je Naturton eine Zeile: Schwelle am Ort, und bei 1,25 / 2 / 4 mal Schwelle die Stelle, die der Reihe am naechsten liegt
    fis = 440.0 * 2.0 ** ((30 - 69) / 12.0)
    print("  n   S Pa  Pa/Hz | 1,25 x: Cent dB(A) halb s | 2 x: Cent dB(A) halb s | 4 x: Cent dB(A) halb s | +-10 Cent erreicht bei (mal)")
    for n in sorted({k[0] for k in feld}):
        s = feld[(n, 1.25)][0]["s"]
        aus = f" {n:2d} {s:6.0f}  {s / (n * fis):5.1f} |"
        ok = []
        for mal in sorted(m for (k, m) in feld if k == n):
            gut = [p for p in feld[(n, mal)] if p["wer"] == n and abs(p["stetig"] - 1.0) < 0.03]
            b = min(gut, key=lambda p: abs(p["cent"])) if gut else None
            if b and abs(b["cent"]) <= 10.0:
                ok.append(f"{mal:g}")
            if mal in (1.25, 2.0, 4.0):
                aus += f"   {b['cent']:+6.1f} {b['la']:6.1f} {b['halb']:6.2f}  |" if b else "        nirgends        |"
        print(aus + " " + " ".join(ok))
    sys.exit(0)

print("  n  mal   P Pa | klingt als n bei f_L (% um den Ort) | Ton Cent dort     | naechste Stelle: Cent  dB(A)  halb s  Kessel min kPa | sonst klingt")
for (n, mal), punkte in sorted(feld.items()):
    punkte.sort(key=lambda p: p["fl"])
    mitte = punkte[24]["fl"]  # der Ort (i = 0)
    gut = [p for p in punkte if p["wer"] == n and abs(p["stetig"] - 1.0) < 0.03]
    sonst = defaultdict(int)
    for p in punkte:
        if p["wer"] != n:
            sonst["kein Ton" if p["wer"] == 0 else str(p["wer"])] += 1
        elif abs(p["stetig"] - 1.0) >= 0.03:
            sonst["nicht eingeschwungen"] += 1
    kopf = f" {n:2d}  {mal:4.2f} {mal * punkte[0]['s']:6.0f} |"
    rest = ", ".join(f"{k}: {v}" for k, v in sorted(sonst.items()))
    if not gut:
        print(f"{kopf} nirgends                            |                   |                                                      | {rest}")
        continue
    proz = [100.0 * math.log(p["fl"] / mitte) for p in gut]
    cents = [p["cent"] for p in gut]
    b = min(gut, key=lambda p: abs(p["cent"]))
    marke = "  " if abs(b["cent"]) <= 10.0 else " !"
    print(
        f"{kopf}  {min(proz):+5.1f} … {max(proz):+5.1f}  ({len(gut):2d} von {len(punkte)})       | {min(cents):+6.1f} … {max(cents):+6.1f} |"
        f"        {b['cent']:+6.1f}{marke} {b['la']:6.1f}  {b['halb']:6.2f}     {b['kmin']:7.1f}       | {rest}"
    )
