"""S271 Tonbeginn: Auswertung von `tonbeginn.exe zeiten` (TSV) je Instrument, Lage, Staerke und Option.

Aufruf: python 2026-12-13_S271_tonbeginn_auswertung.py <zeiten.tsv> [<sigma.tsv>] [<rohr.tsv>]
Gruppen: Posaune 1. Lage (Zusatzlaenge < 10 cm), Posaune 7. Lage (Zusatz > 0,8 · groesste), Posaune uebrige, Trompete,
Alphorn. Zeiten in ms: Median [kleinster … groesster]; -1 (nie) zaehlt als unendlich.
"""
import csv
import math
import statistics
import sys

STAERKE = {0.0: "pp", 0.5: "mf", 1.0: "ff"}
OPTIONEN = ["A0", "A1", "A2", "A3", "A3h", "A3z", "A3b"]
PP_OPTIONEN = ["A0", "A3", "A1@1.5", "A3@1.5", "A1@1.75", "A3@1.75"]


def lies(pfad):
    with open(pfad, encoding="utf-8") as f:
        return list(csv.DictReader(f, delimiter="\t"))


def gruppe(z, zugmax):
    if z["instr"] == "trombone":
        zug = float(z["zug"])
        if zug < 0.10:
            return "Posaune 1. Lage"
        if zug > 0.8 * zugmax:
            return "Posaune 7. Lage"
        return "Posaune übrige"
    return {"trumpet": "Trompete", "alphorn": "Alphorn"}[z["instr"]]


def ms(x):
    x = float(x)
    return math.inf if x < 0 else 1e3 * x


def spanne(werte):
    if not werte:
        return "–"
    m = statistics.median(werte)
    f = lambda v: "nie" if math.isinf(v) else f"{v:.0f}"
    return f"{f(m)} [{f(min(werte))} … {f(max(werte))}]"


def main():
    zeilen = lies(sys.argv[1])
    zugmax = max(float(z["zug"]) for z in zeilen if z["instr"] == "trombone")
    gruppen = ["Posaune 1. Lage", "Posaune 7. Lage", "Posaune übrige", "Trompete", "Alphorn"]
    print(f"# Zusatzlaenge der Posaune hoechstens {zugmax:.3f} m\n")
    for groesse, titel in [("halbK", "halber Hub im Kessel (Fenster zwei Perioden)"),
                           ("halbMess", "halber Hub wie BlechMessung (Fenster >= 25 ms)"),
                           ("t95K", "erstmals 95 % im Kessel (wie Velut)"),
                           ("stehtK", "Kessel steht auf ±5 %"),
                           ("steht10K", "Kessel steht auf ±10 %"),
                           ("halbS", "halber Hub im Schall"),
                           ("t95S", "erstmals 95 % im Schall"),
                           ("stehtS", "Schall steht auf ±5 %"),
                           ("steht10S", "Schall steht auf ±10 %")]:
        print(f"## {titel}, ms: Median [kleinster … groesster]\n")
        print("| Gruppe | Stärke | " + " | ".join(OPTIONEN) + " |")
        print("|---|---|" + "---|" * len(OPTIONEN))
        for g in gruppen:
            for e, st in STAERKE.items():
                zellen = []
                for o in OPTIONEN:
                    w = [ms(z[groesse]) for z in zeilen
                         if gruppe(z, zugmax) == g and float(z["e"]) == e and z["opt"] == o]
                    zellen.append(spanne(w))
                print(f"| {g} | {st} | " + " | ".join(zellen) + " |")
        print()
    # Zielgroessen: Anteil der Tasten, die stehen bis 70 ms (Luce & Clark 50 ± 20, Stevenson <= 50)
    print("## Anteil Tasten mit Schall steht <= 70 ms / halber Hub im Schall <= 7 Perioden (Posaune) bzw. <= 20 ms (Trompete)\n")
    print("| Gruppe | Stärke | " + " | ".join(OPTIONEN) + " |")
    print("|---|---|" + "---|" * len(OPTIONEN))
    for g in gruppen:
        for e, st in STAERKE.items():
            zellen = []
            for o in OPTIONEN:
                w = [z for z in zeilen if gruppe(z, zugmax) == g and float(z["e"]) == e and z["opt"] == o]
                a = sum(1 for z in w if 0 <= float(z["stehtS"]) <= 0.07)
                if g.startswith("Posaune"):
                    b = sum(1 for z in w if 0 <= float(z["halbS"]) <= 7.0 / float(z["hz"]))
                elif g == "Trompete":
                    b = sum(1 for z in w if 0 <= float(z["halbS"]) <= 0.02)
                else:
                    b = sum(1 for z in w if 0 <= float(z["halbS"]) <= 0.07)
                zellen.append(f"{a} / {b} von {len(w)}")
            print(f"| {g} | {st} | " + " | ".join(zellen) + " |")
    print()
    # pp-Faktor: Zeiten und Pegel gegen A0 pp
    print("## Pianissimo bei 1,25 / 1,5 / 1,75 · S: halber Hub im Schall | Schall steht ±10 % (ms) | Pegel gegen A0 pp (dB)\n")
    print("| Gruppe | " + " | ".join(PP_OPTIONEN) + " |")
    print("|---|" + "---|" * len(PP_OPTIONEN))
    for g in gruppen:
        zellen = []
        for o in PP_OPTIONEN:
            w = [z for z in zeilen if gruppe(z, zugmax) == g and float(z["e"]) == 0.0 and z["opt"] == o]
            h = spanne([ms(z["halbS"]) for z in w])
            s = spanne([ms(z["steht10S"]) for z in w])
            d = [float(z["dDb"]) for z in w]
            zellen.append(f"{h} \\| {s} \\| {statistics.median(d):+.1f} [{min(d):+.1f} … {max(d):+.1f}]")
        print(f"| {g} | " + " | ".join(zellen) + " |")
    print()
    # Dauerzustand gegen A0
    print("## Dauerzustand gegen A0: Ton (Cent) und Pegel (dB), groesste Abweichung; Taste steht nicht; Ton > 10 Cent vom Ziel\n")
    print("| Gruppe | Option | max |ΔCent| | max |ΔdB| | Fälle Δ > 1 Cent oder > 0,1 dB | steht nicht | |Cent| > 10 |")
    print("|---|---|---|---|---|---|---|")
    for g in gruppen:
        for o in OPTIONEN:
            w = [z for z in zeilen if gruppe(z, zugmax) == g and z["opt"] == o]
            dc = max(abs(float(z["dCent"])) for z in w)
            dd = max(abs(float(z["dDb"])) for z in w)
            anders = [f'{z["note"]}/{STAERKE[float(z["e"])]} ({float(z["dCent"]):+.0f} c, {float(z["dDb"]):+.1f} dB)'
                      for z in w if abs(float(z["dCent"])) > 1 or abs(float(z["dDb"])) > 0.1]
            nicht = sum(1 for z in w if z["steht"] == "0")
            aus = sum(1 for z in w if abs(float(z["cent"])) > 10)
            print(f"| {g} | {o} | {dc:.1f} | {dd:.2f} | {len(anders)}: {', '.join(anders[:8])}{' …' if len(anders) > 8 else ''} | {nicht} | {aus} |")
    print()
    if len(sys.argv) > 2:
        sig = lies(sys.argv[2])
        print("## Lineare Wachstumsrate σ (1/s) je Gruppe: Median [kleinste … groesste]; dazu 1/σ in ms\n")
        spalten = ["sigma_1.1", "sigma_1.25", "sigma_1.5", "sigma_2.06", "sigma_3.4"]
        print("| Gruppe | " + " | ".join(s.replace("sigma_", "") + " · S" for s in spalten) + " |")
        print("|---|" + "---|" * len(spalten))
        zug = {(z["instr"], z["note"]): z for z in zeilen}
        for g in gruppen:
            zellen = []
            for s in spalten:
                w = [float(z[s]) for z in sig if (z["instr"], z["note"]) in zug and gruppe(zug[(z["instr"], z["note"])], zugmax) == g
                     and not math.isnan(float(z[s]))]
                zellen.append(f"{statistics.median(w):.1f} [{min(w):.1f} … {max(w):.1f}]" if w else "–")
            print(f"| {g} | " + " | ".join(zellen) + " |")
        print()
    if len(sys.argv) > 3:
        rohr = lies(sys.argv[3])
        print("## Fuellzeit der Spitze tau = Q/(π f) je Gruppe: Median [kleinste … groesste]\n")
        print("| Gruppe | Q | tau ms | tau in Perioden | ln2·tau ms |")
        print("|---|---|---|---|---|")
        zug = {(z["instr"], z["note"]): z for z in zeilen}
        for g in gruppen:
            w = [z for z in rohr if (z["instr"], z["note"]) in zug and gruppe(zug[(z["instr"], z["note"])], zugmax) == g]
            q = [float(z["Q"]) for z in w]
            t = [float(z["tau_ms"]) for z in w]
            p = [float(z["perioden_tau"]) for z in w]
            h = [math.log(2) * x for x in t]
            f = lambda v: f"{statistics.median(v):.1f} [{min(v):.1f} … {max(v):.1f}]"
            print(f"| {g} | {f(q)} | {f(t)} | {f(p)} | {f(h)} |")
        if len(sys.argv) > 2:
            print("\n## σ · τ je Gruppe (Wachstumsrate mal Fuellzeit der Spitze): Median [kleinste … groesste]\n")
            spalten = ["sigma_1.25", "sigma_2.06", "sigma_3.4"]
            print("| Gruppe | " + " | ".join(s.replace("sigma_", "") + " · S" for s in spalten) + " |")
            print("|---|" + "---|" * len(spalten))
            tau = {(z["instr"], z["note"]): float(z["tau_ms"]) / 1e3 for z in rohr}
            for g in gruppen:
                zellen = []
                for s in spalten:
                    w = [float(z[s]) * tau[(z["instr"], z["note"])] for z in sig
                         if (z["instr"], z["note"]) in zug and gruppe(zug[(z["instr"], z["note"])], zugmax) == g
                         and not math.isnan(float(z[s]))]
                    zellen.append(f"{statistics.median(w):.2f} [{min(w):.2f} … {max(w):.2f}]" if w else "–")
                print(f"| {g} | " + " | ".join(zellen) + " |")


if __name__ == "__main__":
    main()
