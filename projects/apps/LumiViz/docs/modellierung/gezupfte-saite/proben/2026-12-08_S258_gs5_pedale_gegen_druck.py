"""Gedruckte Pedalwechsel gegen die Stellung aus der Schreibweise (naechste Note derselben Saite) — S258."""
import importlib.util
import re
import sys

loop = sys.argv[1]
spec = importlib.util.spec_from_file_location("faure", loop + "/faure_impromptu_op86.py")
faure = importlib.util.module_from_spec(spec)
spec.loader.exec_module(faure)
T = faure.TAKTE
SILBE = {"Do": "C", "Ré": "D", "Mi": "E", "Fa": "F", "Sol": "G", "La": "A", "Si": "B"}
ZEICHEN = {"♭": -1, "♮": 0, "♯": 1}

anfang, ort = {}, 0
for t in sorted(T):
    anfang[t] = ort
    ort += T[t].get("takte", 1) * 12
jeSaite = {}
for t in sorted(T):
    for feld in ("rh", "lh"):
        for e in T[t].get(feld, []):
            for ton in e[2]:
                b, rest, v = ton[0], ton[1:], 0
                while rest and rest[0] in "b#":
                    v += -1 if rest[0] == "b" else 1
                    rest = rest[1:]
                if abs(v) <= 1:
                    jeSaite.setdefault(b, []).append((anfang[t] + e[0], v, t))
for b in jeSaite:
    jeSaite[b].sort()

gut, schlecht, unklar = 0, [], []
for t in sorted(T):
    for s, text in T[t].get("ped", []):
        stelle = anfang[t] + s
        teile = re.findall(r"(Do|Ré|Mi|Fa|Sol|La|Si)([♭♮♯])", text)
        if not teile:
            unklar.append((t, text))
            continue
        for silbe, z in teile:
            b, v = SILBE[silbe], ZEICHEN[z]
            folge = [x for x in jeSaite.get(b, []) if x[0] >= stelle - 1e-9]
            if not folge:
                unklar.append((t, text, "keine Note danach"))
            elif folge[0][1] == v:
                gut += 1
            else:
                schlecht.append((t, text, b, v, "naechste Note", folge[0]))
print(f"gedruckte Einzelwechsel bestaetigt: {gut}; widersprechen: {len(schlecht)}; unklar: {len(unklar)}")
for x in schlecht:
    print("  W", x)
for x in unklar:
    print("  U", x)
