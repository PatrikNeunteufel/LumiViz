"""Diagramm ueber der Zeit: Start Des-Dur, gedruckte Wechsel gelten, sonst der noetige Wechsel nach der Schreibweise am
Anfang der Note (S258)."""
import importlib.util
import re
import sys
from collections import Counter

loop = sys.argv[1]
spec = importlib.util.spec_from_file_location("faure", loop + "/faure_impromptu_op86.py")
faure = importlib.util.module_from_spec(spec)
spec.loader.exec_module(faure)
T = faure.TAKTE
SILBE = {"Do": "C", "Ré": "D", "Mi": "E", "Fa": "F", "Sol": "G", "La": "A", "Si": "B"}
ZEICHEN = {"♭": -1, "♮": 0, "♯": 1}
STAMM = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}

anfang, ort = {}, 0
for t in sorted(T):
    anfang[t] = ort
    ort += T[t].get("takte", 1) * 12
ereignisse = []  # (stelle, art 0 = Pedal / 1 = Note, daten)
for t in sorted(T):
    letzte = None
    for s, text in T[t].get("ped", []):
        teile = re.findall(r"(Do|Ré|Mi|Fa|Sol|La|Si)([♭♮♯])", text)
        if not teile and text.strip() == "♮" and letzte:
            teile = [(letzte, "♮")]
        for silbe, z in teile:
            ereignisse.append((anfang[t] + s, 0, (SILBE[silbe], ZEICHEN[z], t, text)))
            letzte = silbe
    for feld in ("rh", "lh"):
        for e in T[t].get(feld, []):
            z = e[3] if len(e) > 3 else ""
            for ton in e[2]:
                b, rest, v = ton[0], ton[1:], 0
                while rest and rest[0] in "b#":
                    v += -1 if rest[0] == "b" else 1
                    rest = rest[1:]
                ereignisse.append((anfang[t] + e[0], 1, (b, v, t, ton, "o" in z)))
ereignisse.sort(key=lambda x: (x[0], x[1]))

diagramm = {"C": 0, "D": -1, "E": -1, "F": 0, "G": -1, "A": -1, "B": -1}  # Des-Dur
dazu, dazuTakte, gedruckt = [], set(), 0
saiteAnders = 0
for stelle, art, d in ereignisse:
    if art == 0:
        diagramm[d[0]] = d[1]
        gedruckt += 1
        continue
    b, v, t, ton, flag = d
    klasse = (STAMM[b] + v) % 12
    saiten = [x for x in STAMM if (STAMM[x] + diagramm[x]) % 12 == klasse]
    if saiten:
        if b not in saiten or diagramm[b] != v:
            saiteAnders += 1
        continue
    # nicht spielbar: der noetige Wechsel nach der Schreibweise (doppelte Vorzeichen: Bbb -> A♮, Cbb -> Bb)
    if abs(v) > 1:
        b2 = [x for x in STAMM if (STAMM[x] - klasse) % 12 == 0]
        if b2:
            b, v = b2[0], 0
        else:
            b, v = [(x, s) for x in STAMM for s in (1, -1) if (STAMM[x] + s) % 12 == klasse][0]
    diagramm[b] = v
    dazu.append((t, ton, f"{b}{'♭♮♯'[v + 1]}"))
    dazuTakte.add(t)
print(f"gedruckte Einzelwechsel angewandt: {gedruckt}")
print(f"ergaenzte Wechsel (nach der Schreibweise): {len(dazu)} in {len(dazuTakte)} Takten")
print("  je Pedal:", Counter(x[2] for x in dazu).most_common())
print("  erste:", dazu[:25])
print(f"Noten, die nach dem Druck auf einer anderen Saite als geschrieben klingen (enharmonisch): {saiteAnders}")
