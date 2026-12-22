"""S302 (31e-1, UF9 a): Moden des Koerpers und Noten eines Loops als Textdateien fuer 2026-12-21_S302_mitschwingen_probe.cpp.

Aufruf (Wurzel des Repos): python -X utf8 -I <diese Datei> <koerper.lvinstbody> <stueck.lvloop> <zielordner>
Das Tempo des Loops gilt fest (bpm); eine Tempo-Spur wird nicht gelesen.
"""
import json
import sys

koerper, stueck, ziel = sys.argv[1:4]
k = json.load(open(koerper, encoding="utf8"))
keys = k["bridgePoints"]
print("Felder je Mode:", {n: str(v)[:60] for n, v in k["modes"][0].items() if n != "bridge"})
with open(f"{ziel}/moden.txt", "w") as f:
    f.write(f"{len(k['modes'])} {len(keys)} {keys[0]}\n")
    for m in k["modes"]:
        fr = m.get("frequencyHz", m.get("frequency", m.get("f")))
        eta = m.get("lossFactor", m.get("eta"))
        f.write(f"{fr!r} {eta!r} " + " ".join(repr(x) for x in m["bridge"]) + " " +
                " ".join(f"{h[0]!r} {h[1]!r}" for h in m["radiation"]) + "\n")
l = json.load(open(stueck, encoding="utf8"))
p = l["patterns"][0]
ms = 60000.0 / l["bpm"] / l["stepsPerBeat"]
ende = p["bars"] * l["beatsPerBar"] * l["stepsPerBeat"]
fenster, offen = [], None
for t, w in [x[:2] for x in p["lanes"]["sustain"]]:
    if w >= 0.5 and offen is None:
        offen = t
    elif w < 0.5 and offen is not None:
        fenster.append((offen, t))
        offen = None
if offen is not None:
    fenster.append((offen, ende))
noten = sorted((n[0], n[0] + n[1], n[2], n[3]) for n in p["notes"])
with open(f"{ziel}/noten.txt", "w") as f:
    f.write(f"{len(noten)}\n")
    for a, e, h, v in noten:
        bis = e
        for x, y in fenster:  # wie Pedalplan: haelt eine Note, deren Ende bei gedruecktem Pedal liegt
            if x <= e < y:
                bis = y
        naechste = min((n[0] for n in noten if n[2] == h and n[0] > a), default=ende)
        bis = min(bis, naechste, ende)
        f.write("%.6f %.6f %.6f %d %.6f\n" % (a * ms, min(e, naechste) * ms, bis * ms, h, v))
with open(f"{ziel}/pedal.txt", "w") as f:
    f.write(f"{len(fenster)}\n")
    for x, y in fenster:
        f.write("%.6f %.6f\n" % (x * ms, y * ms))
print(len(noten), "Noten,", len(fenster), "Pedalfenster,", round(ende * ms / 1000, 1), "s bei festem Tempo; Pedal getreten",
      round(sum(y - x for x, y in fenster) / ende * 100, 1), "% der Zeit; Moden", len(k["modes"]))
