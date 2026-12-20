"""Probe 34m-10h (S294): die Laeufe einer Runde nach der Art des Uebergangs zusammenfassen.

    python 2026-12-20_S294_bindung_arten.py <runde.md> [<runde.md> …] [--fassungen a,b,c]

Liest die Tabellen „| Paar | e | Fassung | …“ aus der Auswertung (`…_bindung_auswertung.py --md`) und gibt je Instrument,
Art des Uebergangs, Richtung und Fassung aus: Zahl der Laeufe, falscher Ton, Mulde (Median / tiefste), Abriss (mehr als
20 ms mehr als 20 dB unter dem leiseren Dauerton), „an“ (Median / groesste), Sprung (groesster).
Arten: Posaune *Lippe* (anderer Teilton, Zug fast gleich), *Zug* (derselbe Teilton), *beides*; Trompete *Lippe* (derselbe
Griff), *Ventil* (derselbe Teilton), *beides*; Alphorn *Nachbar* (benachbarte Naturtoene ab dem 3.), *Sprung* (wenigstens
ein Naturton dazwischen), *2. Naturton* (von ihm oder auf ihn).
"""
import sys, re, statistics

ARTEN = {
    "trombone": {
        "Lippe": "46>53 53>58 58>62 62>65 65>68 58>65 46>58 46>34",
        "Zug": "58>57 58>56 58>54 53>52 53>48 62>59 46>41",
        "beides": "58>60 57>62",
    },
    "trumpet": {
        "Lippe": "58>65 65>70 70>74 74>77 77>82 58>70 65>74",
        "Ventil": "70>68 70>69 72>74 60>62 63>65",
        "beides": "65>67",
    },
    "alphorn": {
        "2. Naturton": "42>49 42>54",
        "Nachbar": "49>54 54>58 58>61 61>64 64>66 66>68 68>70 70>72 72>73 73>74 76>77",
        "Sprung": "54>66 61>66 61>70 70>66 61>68 49>58",
    },
}


def art_von(inst, a, b):
    for art, paare in ARTEN[inst].items():
        for p in paare.split():
            x, y = p.split(">")
            if {int(x), int(y)} == {a, b}:
                return art
    return "sonst"


def main():
    dateien = [a for a in sys.argv[1:] if not a.startswith("--")]
    nur = None
    if "--fassungen" in sys.argv:
        nur = sys.argv[sys.argv.index("--fassungen") + 1].split(",")
        dateien = [d for d in dateien if d != sys.argv[sys.argv.index("--fassungen") + 1]]
    sys.stdout.reconfigure(encoding="utf-8")
    for datei in dateien:
        inst = None
        zeilen = {}
        reihen = []
        for z in open(datei, encoding="utf-8"):
            m = re.match(r"## (\w+)", z)
            if m:
                inst = m.group(1)
                continue
            t = [x.strip() for x in z.strip().strip("|").split("|")]
            if inst is None or len(t) < 12 or "→" not in t[0]:
                continue
            a, b = (int(x) for x in t[0].split("→"))
            f = t[2]
            if nur and f not in nur:
                continue
            falsch = t[-2].endswith("!")
            sprung = float(t[10]) if len(t) >= 13 else float("nan")
            schluessel = (inst, art_von(inst, a, b), "auf" if b > a else "ab", f)
            if schluessel not in zeilen:
                reihen.append(schluessel)
            zeilen.setdefault(schluessel, []).append(dict(mulde=float(t[3]), u20=float(t[5]), an=float(t[7]), falsch=falsch, sprung=sprung))
        print(f"\n### {datei.replace(chr(92), '/').split('/')[-1]}\n")
        print("| Instrument | Art | Richtung | Fassung | Läufe | falscher Ton | Mulde Median / tiefste dB | Abriss | an Median / größte ms | Sprung größter dB |")
        print("|---|---|---|---|---|---|---|---|---|---|")
        for k in sorted(reihen, key=lambda k: (["trombone", "trumpet", "alphorn"].index(k[0]), k[1], k[2])):
            rs = zeilen[k]
            gut = [r for r in rs if not r["falsch"]]
            if not gut:
                print(f"| {k[0]} | {k[1]} | {k[2]} | {k[3]} | {len(rs)} | {len(rs)} | – | – | – | – |")
                continue
            an = [r["an"] for r in gut if r["an"] == r["an"]]
            sp = [r["sprung"] for r in gut if r["sprung"] == r["sprung"]]
            print(f"| {k[0]} | {k[1]} | {k[2]} | {k[3]} | {len(rs)} | {len(rs) - len(gut)} | {statistics.median(r['mulde'] for r in gut):.1f} / "
                  f"{min(r['mulde'] for r in gut):.1f} | {sum(1 for r in gut if r['u20'] > 20)} | {statistics.median(an):.0f} / {max(an):.0f} | "
                  f"{(f'{max(sp):+.1f}') if sp else '–'} |")


if __name__ == "__main__":
    main()
