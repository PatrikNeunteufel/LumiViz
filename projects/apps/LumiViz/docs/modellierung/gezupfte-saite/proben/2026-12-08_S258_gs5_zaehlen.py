"""GS-5 Vorfragen: Pedale, Flageoletts, Klingdauer an den Fauré-Daten zählen (S258, nur lesend)."""
import importlib.util
import sys
from collections import Counter, defaultdict

loop = sys.argv[1]
sys.path.insert(0, loop)
spec = importlib.util.spec_from_file_location("faure", loop + "/faure_impromptu_op86.py")
faure = importlib.util.module_from_spec(spec)
spec.loader.exec_module(faure)
T = faure.TAKTE

STAMM = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
IDX = "CDEFGAB"


def zerlege(name):
    b, rest, v = name[0], name[1:], 0
    while rest and rest[0] in "b#":
        v += -1 if rest[0] == "b" else 1
        rest = rest[1:]
    okt = int(rest)
    return b, v, 12 * (okt + 1) + STAMM[b] + v


# Noten mit Zeit (in Sechzehnteln ab Anfang), geschrieben, Flageolett
anfang, ort = {}, 0
for t in sorted(T):
    anfang[t] = ort
    ort += T[t].get("takte", 1) * 12
ENDE = ort
noten = []
for t in sorted(T):
    okt8 = T[t].get("8va", {})
    for feld in ("rh", "lh"):
        for e in T[t].get(feld, []):
            a, d, toene = e[:3]
            z = e[3] if len(e) > 3 else ""
            for ton in toene:
                b, v, m = zerlege(ton)
                hoch = 12 * (okt8.get(feld, 0) + (1 if "8" in z else 0))
                noten.append(dict(takt=t, ab=anfang[t] + a, dauer=d, buchst=b, vz=v, midi=m + hoch,
                                  flag="o" in z, name=ton))
print(f"Noten {len(noten)}, Ende {ENDE} Sechzehntel")

# --- Flageoletts
fl = [n for n in noten if n["flag"]]
print(f"\nFlageoletts: {len(fl)} Noten in {len({n['takt'] for n in fl})} Takten; Takte {sorted({n['takt'] for n in fl})}")
print("  geschriebene Lagen:", Counter(n["name"] for n in fl).most_common(12))

# --- Doppelte Vorzeichen
dv = [n for n in noten if abs(n["vz"]) > 1]
print(f"\nDoppelte Vorzeichen (auf der Harfe enharmonisch): {len(dv)}", Counter(n['name'] for n in dv))

# --- Diagramm aus der Schreibweise: je Saite (Buchstabe) die Stellung über der Zeit
ereignisse = sorted((n["ab"], n["buchst"], max(-1, min(1, n["vz"])), n["takt"]) for n in noten if abs(n["vz"]) <= 1)
stand = {}
wechsel = []
konflikt = []
jeStelle = defaultdict(dict)
for ab, b, v, t in ereignisse:
    if b in jeStelle[ab] and jeStelle[ab][b] != v:
        konflikt.append((t, ab, b, jeStelle[ab][b], v))
    jeStelle[ab][b] = v
    if stand.get(b) is not None and stand[b] != v:
        wechsel.append((t, b, stand[b], v))
    stand[b] = v
print(f"\nPedalwechsel aus der Schreibweise: {len(wechsel)} (in {len({w[0] for w in wechsel})} Takten)")
print(f"Gleichzeitige Konflikte (zwei Stellungen einer Saite am selben Anschlag): {len(konflikt)}", konflikt[:10])
gedruckt = [(t, s, p) for t in sorted(T) for s, p in T[t].get("ped", [])]
print(f"Gedruckte Pedalangaben: {len(gedruckt)} in {len({g[0] for g in gedruckt})} Takten")

# --- Kern: gespielteHarfensaite unter festem Diagramm; Saite der Schreibweise
NOTEMIN, NOTEMAX = 24, 103  # concert_harp Umfang (Annahme, nur fuer Rand)


def ist_stamm(m):
    return (m % 12) in STAMM.values()


def stamm_idx(m):
    return list(STAMM.values()).index(m % 12)


def kern_saite(m, p):
    for ped in (0, 1, -1):
        s = m - ped
        if ist_stamm(s) and p[stamm_idx(s)] == ped:
            return IDX[stamm_idx(s)], ped
    if ist_stamm(m):
        return IDX[stamm_idx(m)], 0
    return (IDX[stamm_idx(m - 1)], 1) if m > NOTEMIN else (IDX[stamm_idx(m + 1)], -1)


DIAGRAMME = {"alle natural (heute)": [0] * 7, "Des-Dur": [0, -1, -1, 0, -1, -1, -1]}
for name, p in DIAGRAMME.items():
    anders = [n for n in noten if abs(n["vz"]) <= 1 and kern_saite(n["midi"] - (12 if n["flag"] else 0), p) != (n["buchst"], n["vz"])]
    auf_fremd = [n for n in noten if abs(n["vz"]) <= 1 and kern_saite(n["midi"] - (12 if n["flag"] else 0), p)[0] != n["buchst"]]
    print(f"\nFestes Diagramm {name}: Saite/Stellung anders als gedruckt bei {len(anders)} von {len(noten)} Noten "
          f"({100 * len(anders) / len(noten):.0f} %); andere Saite (Buchstabe) bei {len(auf_fremd)}")
    print("  haeufigste:", Counter(n["name"][:-1] for n in anders).most_common(10))

# Diagramm je Note nach der Schreibweise; Mitschwingen: Saiten in Stellung, 0/5/7 Halbtoene
# (nur Zahl der Noten, deren mitschwingende Menge sich gegen Des-Dur fest aendert)

# --- Klingdauer: notiert gegen „bis die Saite wieder gezupft wird“ (Saite = Buchstabe + Oktave der Saite)
SECH = 60 / 76 / 4
notiert = sum(n["dauer"] for n in noten) * SECH
naechste = {}
klingen = []
for n in sorted(noten, key=lambda n: -n["ab"]):
    s = kern_saite(n["midi"] - (12 if n["flag"] else 0), [0] * 7)  # Saite als (Buchst, Stellung): Oktave aus midi
    key = (n["buchst"], (n["midi"] - (12 if n["flag"] else 0) - n["vz"]) // 12)
    bis = naechste.get(key, ENDE)
    klingen.append((bis - n["ab"], n))
    naechste[key] = n["ab"]
frei = sum(min(k, 10 / SECH) for k, _ in klingen) * SECH
kurz = sum(1 for n in noten if n["dauer"] <= 1)
print(f"\nKlingdauer (♩ = 76): notiert zusammen {notiert / 60:.1f} min Notenzeit, mittel {notiert / len(noten):.2f} s; "
      f"Noten ≤ 1 Sechzehntel: {kurz} ({100 * kurz / len(noten):.0f} %)")
print(f"  bis zum naechsten Zupf derselben Saite (hoechstens 10 s): zusammen {frei / 60:.1f} min, mittel {frei / len(noten):.2f} s")
for g in (0.5, 1, 2, 4):
    a = sum(1 for k, n in klingen if (k - n["dauer"]) * SECH > g)
    print(f"  laenger als notiert um > {g} s: {a} Noten")
print(f"Stueck: {ENDE * SECH / 60:.1f} min bei ♩ = 76 ohne Tempowechsel")
