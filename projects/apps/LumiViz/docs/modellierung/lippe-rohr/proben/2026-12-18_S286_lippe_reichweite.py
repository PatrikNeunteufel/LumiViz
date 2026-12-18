"""Probe 34m-10g (S286): Reichweite des Lippens je Taste aus der Ausgabe von lippe_kennlinie (kurz=1).

Aufruf: python 2026-12-18_S286_lippe_reichweite.py <ausgabe.txt> [<ausgabe2.txt> …]

Je Taste und Staerke: der Ton bei Versatz 0 (Cent zum Ziel), die Spitze der Bohrung unter bzw. am Ton, und wie weit der
Ton von 0 aus nach unten und nach oben reicht, bevor er abreisst (kein Ton, Kessel unter 40 dB) oder auf einen anderen
Naturton springt (Sprung ueber 60 Cent zwischen zwei Schritten) - statisch (jeder Versatz von Anfang an gespielt) und in
der Rampe. Dazu die Steigung um 0 (gespielte Cent je Cent Versatz, aus dem naechsten Schritt nach unten und oben).
"""
import re
import sys


def lies(datei):
    tasten = []
    akt = None
    for zeile in open(datei, encoding="utf-8", errors="replace"):
        m = re.match(r"## (\w+) Taste (\d+) \(([\d.]+) Hz\), e ([\d.]+):", zeile)
        if m:
            akt = {"inst": m.group(1), "note": int(m.group(2)), "e": float(m.group(4)), "spitzen": [], "stat": {}, "ramp": {}}
            tasten.append(akt)
            continue
        if akt is None:
            continue
        if zeile.startswith("Spitzen"):
            akt["spitzen"] = [float(x) for x in re.findall(r"([+-]\d+) /", zeile)]
            continue
        teile = zeile.split("|")
        if len(teile) < 3 or zeile.startswith("Versatz"):
            continue
        try:
            v = float(teile[0])
        except ValueError:
            continue
        for name, feld in (("stat", teile[-2]), ("ramp", teile[-1])):
            if "kein" in feld:
                continue
            w = feld.replace("~", " ").split()
            if len(w) >= 3 and float(w[2]) > 40.0:
                akt[name][v] = float(w[0])
    return tasten


def reichweite(werte, richtung):
    """Der letzte Ton von 0 aus in `richtung` (±1) ohne Abriss und ohne Sprung; None ohne Ton bei 0."""
    if 0.0 not in werte:
        return None
    versatz = sorted(werte, reverse=richtung < 0)
    versatz = [v for v in versatz if v * richtung >= 0]
    schritt = abs(versatz[1] - versatz[0]) if len(versatz) > 1 else 25.0
    letzter = werte[0.0]
    vor = 0.0
    for v in versatz[1:]:
        if abs(v - vor) > 1.5 * schritt or abs(werte[v] - letzter) > 60.0:
            break
        letzter = werte[v]
        vor = v
    return letzter, vor


def main():
    print("| Instrument | Taste | e | Ton bei 0 | Spitze darunter | statisch ab / auf (bei Versatz) | Rampe ab / auf (bei Versatz) | Steigung ab / auf |")
    print("|---|---|---|---|---|---|---|---|")
    for datei in sys.argv[1:]:
        for t in lies(datei):
            if 0.0 not in t["stat"]:
                print(f"| {t['inst']} | {t['note']} | {t['e']:.2f} | kein Ton | | | | |")
                continue
            ton0 = t["stat"][0.0]
            unter = [s for s in t["spitzen"] if s <= ton0 + 15.0]
            spitze = max(unter) if unter else float("nan")
            sa, su = reichweite(t["stat"], -1), reichweite(t["stat"], +1)
            ra, ru = reichweite(t["ramp"], -1), reichweite(t["ramp"], +1)
            vs = sorted(t["stat"])
            i = vs.index(0.0)
            stab = (ton0 - t["stat"][vs[i - 1]]) / (0.0 - vs[i - 1]) if i > 0 and vs[i - 1] in t["stat"] else float("nan")
            stauf = (t["stat"][vs[i + 1]] - ton0) / vs[i + 1] if i + 1 < len(vs) else float("nan")

            def f(r):
                return "-" if r is None else f"{r[0] - ton0:+.0f} ({r[1]:+.0f})"

            print(f"| {t['inst']} | {t['note']} | {t['e']:.2f} | {ton0:+.1f} | {spitze:+.0f} | {f(sa)} / {f(su)} | {f(ra)} / {f(ru)} | {stab:.2f} / {stauf:.2f} |")


main()
