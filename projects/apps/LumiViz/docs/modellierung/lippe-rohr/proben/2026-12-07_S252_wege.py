# S252, 34m-6 Haltepunkt LR6: die Wege der Expression zum Blasdruck an den Kennlinien von Posaune und Trompete
# (Ausgabe von 2026-12-07_S252_kennlinie_schleife.cpp) gegen alle Zielgroessen.
#
# Wege (e = 0 pp, 0,5 mf, 1 ff; geometrisch dazwischen):
#   A   gemessene Blasdruecke: pp = gemessene Schwelle (Trompete: Doc u. a. 2023 Tab. I; Posaune: Gilbert u. a. 2018 Tenor),
#       ff = gemessener groesster Druck getrennter Noten (Trompete: Velut 2016 Abb. 12.3; Posaune: nichts gemessen —
#       uebertragen: das Verhaeltnis ff / pp der Trompete am selben Naturton)
#   C   Schwelle des Modells mal belegte Faktoren: pp 1,25, ff 3,4 (Median max / min bei Velut und bei Fletcher GC)
#   C0  der heutige Weg: 1,3 mal Schwelle … das Sechsfache, hoechstens 14 kPa
#   B   gleiche Lautheit: je Staerke derselbe K-bewertete Pegel an jeder Taste; ff = der kleinste Pegel, den jede Taste
#       bei 3,4 mal Schwelle erreicht, pp = der groesste Pegel, den jede Taste bei 1,25 mal Schwelle schon hat
# Aufruf: python 2026-12-07_S252_wege.py <kennlinie.tsv> [...]
import math
import sys
from collections import defaultdict

DOC = [(233.08, 1047), (349.23, 1788), (466.16, 2477), (587.33, 3158), (698.46, 4109)]  # Trompete, kleinster Druck
VELUT = [(233.08, 4600), (349.23, 6400), (466.16, 7300), (587.33, 10800), (698.46, 12700), (830.61, 13300)]  # groesster, getrennte Noten
GILBERT = [(57.0, 751), (116.5, 944), (173.8, 1372), (232.7, 1779), (293.9, 2333), (347.8, 2888), (414.7, 3916), (465.2, 5109)]
VERH = {1: 4.39, 2: 4.39, 3: 3.58, 4: 2.95, 5: 3.42, 6: 3.09}  # Velut / Doc je Naturton der Trompete
# Fletcher & Tarnopolsky 1999 Abb. 1, Spieler GC: Ton Hz, kleinster / groesster Druck kPa, dB(A) in 1 m dort
FLETCHER = [(174.6, 1.6, 5.5, 63, 100), (261.6, 2.0, 6.6, 74, 102), (349.2, 2.8, 6.8, 82, 103), (523.3, 3.3, 12.6, 81, 108),
            (698.5, 4.7, 19.8, 88, 112), (1046.5, 6.8, 23.4, 93, 112)]


def loglog(tab, f):
    """Zwischen den Stuetzstellen geradlinig in ln f / ln p, aussen mit der Steigung des Randstuecks."""
    i = 0
    while i + 2 < len(tab) and f > tab[i + 1][0]:
        i += 1
    (f0, p0), (f1, p1) = tab[i], tab[i + 1]
    return math.exp(math.log(p0) + (math.log(f / f0)) * math.log(p1 / p0) / math.log(f1 / f0))


def lies(pfade):
    je = defaultdict(list)
    for pfad in pfade:
        for z in open(pfad, encoding="ascii"):
            if z.startswith("#") or not z.strip():
                continue
            t = z.rstrip("\n").split("\t")
            je[(t[0], int(t[1]))].append(dict(ziel=float(t[2]), s=float(t[3]), mal=float(t[4]), p=float(t[5]), stand=t[6], fl=float(t[7]),
                                              la=float(t[10]), lk=float(t[11]), sp=float(t[12]), kmin=float(t[13]), hub=float(t[15]),
                                              halb=float(t[16]), stetig=float(t[19])))
    return je


def gueltig(kurve):
    """Punkte, an denen der Ton steht (Hub in den letzten 0,3 s auf 10 % wie 0,6 s davor)."""
    return [k for k in kurve if k["stand"] == "ok" and abs(k["stetig"] - 1.0) < 0.1 and k["hub"] > 0.5]


def bei(kurve, p):
    """Die Kennlinie bei Blasdruck p (geradlinig in ln p). None: unter dem ersten eingeschwungenen Punkt."""
    gut = gueltig(kurve)
    # hinter einem Sprung in ein anderes Schwingungsbild (Pegel faellt um mehr als 3 dB) endet die Kennlinie
    for i in range(1, len(gut)):
        if gut[i]["la"] < gut[i - 1]["la"] - 3.0:
            gut = gut[:i]
            break
    if not gut or p < gut[0]["p"] * 0.999:
        return None
    p = max(p, gut[0]["p"])
    if p >= gut[-1]["p"]:
        return dict(gut[-1], ende=p > gut[-1]["p"] * 1.001)
    for a, b in zip(gut, gut[1:]):
        if a["p"] <= p <= b["p"]:
            t = math.log(p / a["p"]) / math.log(b["p"] / a["p"])
            return {k: (a[k] + t * (b[k] - a[k]) if isinstance(a[k], float) else a[k]) for k in a} | dict(ende=False)


def druck_bei_pegel(kurve, lk):
    gut = gueltig(kurve)
    for a, b in zip(gut, gut[1:]):
        if a["lk"] <= lk <= b["lk"]:
            return a["p"] * (b["p"] / a["p"]) ** ((lk - a["lk"]) / (b["lk"] - a["lk"]))
    return None


je = lies(sys.argv[1:])
for instrument in sorted({k[0] for k in je}):
    toene = sorted(n for (i, n) in je if i == instrument)
    trompete = instrument.startswith("trompete")
    pp_tab = DOC if trompete else GILBERT
    print(f"\n######## {instrument}")
    print("  Schwelle S des Modells (Tal) gegen die gemessene Schwelle am selben Ton:")
    print("   " + "  ".join(f"n{n}: {je[(instrument, n)][0]['s'] / loglog(pp_tab, je[(instrument, n)][0]['ziel']):.2f}" for n in toene))

    def weg(name, n, e):
        k = je[(instrument, n)]
        s, f = k[0]["s"], k[0]["ziel"]
        if name == "A":
            pp = loglog(pp_tab, f)
            ff = loglog(VELUT, f) if trompete else pp * VERH.get(n, 3.09)
        elif name == "C":
            pp, ff = 1.25 * s, 3.4 * s
        elif name == "C0":
            pp = 1.3 * s
            ff = max(pp, min(14000.0, 6.0 * s))
        else:
            return None
        return pp * (ff / pp) ** e

    # B: gemeinsame Pegel
    lk_ff = min(x["lk"] for n in toene if (x := bei(je[(instrument, n)], 3.4 * je[(instrument, n)][0]["s"])))
    lk_pp = max((x["lk"] for n in toene if (x := bei(je[(instrument, n)], 1.25 * je[(instrument, n)][0]["s"]))), default=lk_ff)
    print(f"  B: gemeinsamer Pegel ff {lk_ff:.1f} dB(K), pp {lk_pp:.1f} dB(K) -> Dynamik {lk_ff - lk_pp:+.1f} dB")

    for name in ("A", "C", "C0", "B"):
        print(f"\n  == Weg {name}")
        print("    n  Ton Hz | Blasdruck kPa pp / mf / ff  (mal S)            | dB(A) in 1 m pp / mf / ff | Dynamik dB | halb s pp / mf / ff |"
              " Schwerpunkt Hz pp / ff | Kessel min kPa ff")
        spanne = {e: [] for e in (0.0, 0.5, 1.0)}
        spanne_k = {e: [] for e in (0.0, 0.5, 1.0)}
        stumm = 0
        for n in toene:
            k = je[(instrument, n)]
            s = k[0]["s"]
            werte = []
            for e in (0.0, 0.5, 1.0):
                if name == "B":
                    p = druck_bei_pegel(k, lk_pp + e * (lk_ff - lk_pp))
                else:
                    p = weg(name, n, e)
                werte.append((p, bei(k, p) if p else None))
            zeile = f"   {n:2d}  {k[0]['ziel']:6.1f} |"
            zeile += " " + " / ".join(f"{p / 1e3:5.2f}" if p else "  -  " for p, _ in werte)
            zeile += "  (" + " / ".join(f"{p / s:4.2f}" if p else " -  " for p, _ in werte) + ") |"
            for (p, x), e in zip(werte, (0.0, 0.5, 1.0)):
                if x:
                    spanne[e].append(x["la"])
                    spanne_k[e].append(x["lk"])
                else:
                    stumm += 1
            zeile += " " + " / ".join(f"{x['la']:5.1f}{'*' if x['ende'] else ' '}" if x else " stumm" for _, x in werte) + "  |"
            zeile += f"   {werte[2][1]['la'] - werte[0][1]['la']:5.1f}    |" if werte[0][1] and werte[2][1] else "     -      |"
            zeile += " " + " / ".join(f"{x['halb']:5.2f}" if x else "  -  " for _, x in werte) + "  |"
            zeile += f"   {werte[0][1]['sp']:5.0f} / {werte[2][1]['sp']:5.0f}     |" if werte[0][1] and werte[2][1] else "        -          |"
            zeile += f"   {werte[2][1]['kmin']:6.1f}" if werte[2][1] else "      -"
            print(zeile)
        print("    Pegel ueber den Umfang (groesster - kleinster), dB(A) / dB(K): " +
              ", ".join(f"{t} {max(spanne[e]) - min(spanne[e]):.1f} / {max(spanne_k[e]) - min(spanne_k[e]):.1f}" if spanne[e] else f"{t} -"
                        for e, t in ((0.0, "pp"), (0.5, "mf"), (1.0, "ff"))) + f"; stumme Stellen: {stumm} von {3 * len(toene)}"
              "   (* = ueber dem Ende der Kennlinie, Wert des letzten Punkts)")

    if trompete:
        print("\n  == Gegen aussen: Fletcher & Tarnopolsky 1999 Abb. 1 (Spieler GC), dB(A) in 1 m am kleinsten und groessten Druck;")
        print("     Modell: die Kennlinie des naechsten Naturtons bei demselben Druck")
        print("     Ton Hz  Naturton (Hz) | kleinster: kPa  gemessen  Modell  Diff | groesster: kPa  gemessen  Modell  Diff")
        for f, p0, p1, l0, l1 in FLETCHER:
            n = min(toene, key=lambda n: abs(math.log(je[(instrument, n)][0]["ziel"] / f)))
            k = je[(instrument, n)]
            a, b = bei(k, p0 * 1e3), bei(k, p1 * 1e3)
            t = lambda x, l: f"{x['la']:6.1f}{'*' if x['ende'] else ' '} {x['la'] - l:+5.1f}" if x else " stumm       "
            print(f"     {f:6.1f}   {n} ({k[0]['ziel']:.0f})    |    {p0:4.1f}       {l0:3d}    {t(a, l0)} |    {p1:4.1f}       {l1:3d}    {t(b, l1)}")
