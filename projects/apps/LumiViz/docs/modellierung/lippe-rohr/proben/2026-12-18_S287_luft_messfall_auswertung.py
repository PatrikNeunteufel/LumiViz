"""Probe 34m-10g-2a (S287): Auswertung des Messfalls LUMIVIZ_34M10G_MESSUNG je Lauf (Luft, Stimmzug, zweite Schwingung).

Aufruf: python 2026-12-18_S287_luft_messfall_auswertung.py [--tasten] <messfall.md> …

Je Datei und Instrument:
- Tasten auf ±10 Cent bei pp / mf / ff, so wie der Stimmer sie gestimmt hat;
- „erreichbar“: Tasten, deren Ziel im mf in der stetigen Reichweite der Linie *lip* liegt (Tafel „Der Ton im mf je
  Versatz“: von Versatz 0 aus ohne Luecke und ohne Sprung ueber 60 Cent; ein Wert innerhalb ±10 Cent oder ein
  Vorzeichenwechsel zwischen Nachbarn). Diese Zahl haengt nicht davon ab, ob der Stimmer die Stelle findet (34m-10g-2d).
- die Lage der Resonanz zum Ziel (Spalte „Spitze Cent“), der Pegel ueber die tragenden Tasten, die Schwelle.
Oktavfehler der Tonhoehenmessung werden wie in `2026-12-18_S286_lippe_messfall_reichweite.py` berichtigt.
"""
import re
import sys


def berichtige(w):
    w = list(w)
    for j, x in enumerate(w):
        if x is None:
            continue
        nachbarn = [w[k] for k in (j - 1, j + 1) if 0 <= k < len(w) and w[k] is not None and w[k] < 600.0]
        if nachbarn and abs(x - 1200.0 - sum(nachbarn) / len(nachbarn)) < 80.0:
            w[j] = x - 1200.0
    return w


def zahl(t):
    t = t.strip().rstrip("*")
    return None if t in ("–", "") else float(t)


def lies(datei):
    zeilen = open(datei, encoding="utf-8", errors="replace").read().splitlines()
    instrumente, name, i = [], None, 0
    while i < len(zeilen):
        z = zeilen[i]
        if z.startswith("## "):
            name = z[3:].strip()
            instrumente.append({"name": name, "tasten": {}, "versatz": [], "toene": {}})
        elif name and re.match(r"\| \d+ \| \d+ \| ", z):
            t = [x.strip() for x in z.strip("|").split("|")]
            cent = [zahl(x) for x in t[5].split("/")]
            pegel = [zahl(x) for x in t[6].split("/")]
            instrumente[-1]["tasten"][int(t[0])] = {
                "spitze": float(t[3]),
                "schwelle": zahl(t[4]),
                "cent": cent,
                "pegel": pegel,
            }
        elif name and z.startswith("| Taste | -400"):
            instrumente[-1]["versatz"] = [float(x) for x in z.strip("|").split("|")[1:]]
            i += 2
            while i < len(zeilen) and zeilen[i].startswith("|"):
                t = [x.strip() for x in zeilen[i].strip("|").split("|")]
                instrumente[-1]["toene"][int(t[0])] = berichtige([None if x == "–" else float(x) for x in t[1:]])
                i += 1
            continue
        i += 1
    return instrumente


def erreichbar(versatz, w):
    """(erreichbar, unten, oben): das Ziel in der stetigen Reichweite um Versatz 0; dazu ihre Enden in Cent zum Ziel."""
    if not versatz or w is None:
        return None, None, None
    null = versatz.index(0.0)
    if w[null] is None:
        return False, None, None
    werte = [w[null]]
    for schritt in (-1, 1):
        letzter, j = w[null], null + schritt
        while 0 <= j < len(w) and w[j] is not None and abs(w[j] - letzter) <= 60.0:
            werte.append(w[j])
            letzter = w[j]
            j += schritt
    lo, hi = min(werte), max(werte)
    return (lo <= 10.0 and hi >= -10.0), lo, hi


def main():
    args = sys.argv[1:]
    je_taste = "--tasten" in args
    for datei in [a for a in args if not a.startswith("--")]:
        kopf = [z for z in open(datei, encoding="utf-8", errors="replace").read().splitlines() if z.startswith(("Staerke a2", "Probe:", "Lippe:"))]
        print(f"\n### {datei}")
        for z in kopf:
            print("    " + z[:150])
        for ins in lies(datei):
            if not ins["tasten"]:
                continue
            n = len(ins["tasten"])
            traegt = [0, 0, 0]
            nicht = [[], [], []]
            pegel = [[], [], []]
            reich, nicht_reich = 0, []
            spitzen = []
            for note, t in ins["tasten"].items():
                spitzen.append(t["spitze"])
                for k in range(3):
                    c = t["cent"][k] if k < len(t["cent"]) else None
                    if c is not None and abs(c) <= 10.0:
                        traegt[k] += 1
                        if t["pegel"][k] is not None:
                            pegel[k].append(t["pegel"][k])
                    else:
                        nicht[k].append(note)
                ok, lo, hi = erreichbar(ins["versatz"], ins["toene"].get(note))
                if ok:
                    reich += 1
                else:
                    nicht_reich.append(f"{note}" + ("" if lo is None else f" ({lo:+.0f} … {hi:+.0f})"))
                if je_taste:
                    c = " / ".join("–" if x is None else f"{x:+.1f}" for x in t["cent"])
                    r = "kein Ton" if lo is None else f"{lo:+.0f} … {hi:+.0f}"
                    print(f"    {note:3d}  Spitze {t['spitze']:+5.0f}  S {t['schwelle'] or 0:6.0f} Pa  pp/mf/ff {c:28s}  Reichweite zum Ziel {r}")
            # S288: die Dynamik pp → ff je Taste (dB(A), nur Tasten mit allen drei Staerken auf ±10 Cent)
            dyn = sorted(
                t["pegel"][2] - t["pegel"][0]
                for t in ins["tasten"].values()
                if all(c is not None and abs(c) <= 10.0 for c in t["cent"]) and None not in t["pegel"]
            )
            if dyn:
                print(f"    Dynamik pp → ff: Median {dyn[len(dyn) // 2]:.1f} ({dyn[0]:.1f} … {dyn[-1]:.1f}) dB(A) ueber {len(dyn)} Tasten")
            spanne = [f"{max(p) - min(p):.1f}" if p else "–" for p in pegel]
            print(f"  {ins['name']}: ±10 Cent pp / mf / ff {traegt[0]} / {traegt[1]} / {traegt[2]} von {n}; "
                  f"Ziel in der Reichweite von lip (mf) {reich} von {n}")
            print(f"    nicht (mf): {nicht[1] or '–'}; nicht erreichbar: {nicht_reich or '–'}")
            s = sorted(spitzen)
            print(f"    Spitze zum Ziel: Median {s[len(s) // 2]:+.0f} ({s[0]:+.0f} … {s[-1]:+.0f}) Cent; Pegel ueber die tragenden pp / mf / ff {' / '.join(spanne)} dB(A)")


main()
