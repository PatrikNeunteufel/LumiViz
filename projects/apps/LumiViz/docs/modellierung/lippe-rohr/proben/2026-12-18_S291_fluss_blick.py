# -*- coding: utf-8 -*-
"""S291 (34m-10g-2e): die inneren Groessen der Lippe aus dem Messfall LUMIVIZ_34M10G2C_MESSUNG nebeneinander.

Aufruf:  python 2026-12-18_S291_fluss_blick.py [--mal 1.25,3.4] <messfall.md> [...]

Je Datei und Taste bei den gewaehlten Vielfachen der Schwelle: S, Fluss (und Fluss / Fréour an den gemessenen Toenen),
dB(K), Schwerpunkt, Anteil offen, groesster und mittlerer Spalt, groesster und kleinster Kesseldruck durch den Blasdruck,
Phase und Betrag von p1 / u1 am Grundton. Dazu je Datei die Summenzeilen des Messfalls aus <datei>.log.
"""
import os
import re
import sys

CM = 98.0665
# Fréour 2013 Fig. 6.13 (Posaune): Taste -> (Pm leise, laut Pa; Q leise, laut l/s); Fréour u. a. 2010 (Trompete, Mittel)
FREOUR = {"trombone": {46: (8 * CM, 21 * CM, 0.12, 0.78), 53: (14 * CM, 26 * CM, 0.19, 0.78), 58: (18 * CM, 36 * CM, 0.15, 0.62),
                       62: (18 * CM, 37 * CM, 0.17, 0.61), 65: (24 * CM, 43 * CM, 0.14, 0.48), 70: (37 * CM, 65 * CM, 0.12, 0.49)},
          "trumpet": {58: (1280, 2660, 0.134, 0.477), 74: (2850, 5925, 0.063, 0.297), 82: (5220, 8910, 0.028, 0.187)}}
SCHLUESSEL = [("dB(K)", "lk"), ("kleinster Kesseldruck", "kmin"), ("Fluss l/s", "q"), ("Schwerpunkt", "sp"), ("Anteil der Periode", "offen"),
              ("groesster Spalt", "hmax"), ("mittlerer Spalt", "hmit"), ("groesster Kesseldruck", "kmax"), ("Spitze des Flusses", "qmax"),
              ("Phase p1", "phase"), ("Betrag p1", "z")]


def zahl(t):
    t = t.strip().replace("−", "-")
    try:
        return float(t)
    except ValueError:
        return None


def lies(pfad):
    aus = {}
    name, titel, mal = None, None, []
    for z in open(pfad, encoding="utf-8").read().splitlines():
        if z.startswith("## "):
            name = z[3:].strip()
            aus[name] = {"mal": [], "s": {}}
            titel = None
            continue
        if name is None:
            continue
        if z.startswith("Kennlinie"):
            titel = None
            for text, k in SCHLUESSEL:
                if z.startswith("Kennlinie " + text):
                    titel = k
                    aus[name][k] = {}
            continue
        if not z.startswith("|") or z.startswith("|---") or titel is None:
            continue
        c = [x.strip() for x in z.strip().strip("|").split("|")]
        if c[0] == "Taste":
            aus[name]["mal"] = [float(x) for x in c[2:-1]]
            continue
        note = int(c[0])
        aus[name]["s"][note] = zahl(c[1])
        aus[name][titel][note] = [zahl(x) for x in c[2:]]
    return aus


GILBERT = {46: 944, 53: 1372, 58: 1779, 62: 2333, 65: 2888, 68: 3916, 70: 5109}
# Fréour 2013 Fig. 6.12, bequeme Staerke: Taste -> (Pm Pa, Ql l/s)
BEQUEM = {46: (1320, 0.320), 53: (1910, 0.345), 58: (2450, 0.323), 62: (2990, 0.308), 65: (3480, 0.262), 70: (4610, 0.257), 74: (6030, 0.197)}


def bei_druck(d, k, note, pa):
    """Die Groesse k der Kennlinie bei Blasdruck pa (linear ueber ln P; None ausserhalb oder ohne Ton)."""
    import math
    s = d["s"][note]
    reihe = d.get(k, {}).get(note)
    if not reihe:
        return None
    pkt = [(math.log(m * s), reihe[j]) for j, m in enumerate(d["mal"]) if reihe[j] is not None]
    x = math.log(pa)
    for (x0, y0), (x1, y1) in zip(pkt, pkt[1:]):
        if x0 <= x <= x1:
            return y0 + (y1 - y0) * (x - x0) / (x1 - x0)
    return None


def kurz(pfade):
    """Je Datei eine Zeile: Fluss am gemessenen Blasdruck gegen Fréour (leise / laut), S gegen Gilbert, Schwerpunkt."""
    print("| Fassung | Fluss / Fréour am gemessenen Druck, laut: 46 / 53 / 58 / 62 / 65 / 70 | leise | Fluss bei 3,4 · S / laut | "
          "Fluss / Fréour bequem 46 … 74 | B♭2 bei 1,4 kPa l/s (Boutin 0,14–0,25) | "
          "S / Gilbert 46 … 70 | Schwerp. ff 46 / 58 / 70 Hz | offen ff 46 | Phase 46 / 58 / 70 ° | Dynamik dB(K) | Umfang alle / 3. LU |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|")
    for pfad in pfade:
        daten = lies(pfad)
        dyn = umf = ""
        log = pfad + ".log"
        if os.path.exists(log):
            for z in open(log, encoding="utf-8", errors="replace").read().splitlines():
                m = re.search(r"dB\(K\) ([\d.,\-]+) … ([\d.,\-]+) … ([\d.,\-]+)", z)
                if z.startswith("- Dynamik am") and m:
                    dyn = "%s … %s … %s" % m.groups()
                m = re.search(r"0,5 s alle Tasten ([\d.]+) LU, jede dritte ([\d.]+)", z)
                if m:
                    umf = "%s / %s" % m.groups()
        for name, d in daten.items():
            fr = FREOUR.get(name, {})
            f = lambda x, fmt="%.2f": "–" if x is None else fmt % x
            laut, leise, fest = [], [], []
            for note in sorted(fr):
                if note not in d["s"]:
                    continue
                q1 = bei_druck(d, "q", note, fr[note][1])
                q0 = bei_druck(d, "q", note, fr[note][0])
                laut.append(f(None if q1 is None else q1 / fr[note][3]))
                leise.append(f(None if q0 is None else q0 / fr[note][2]))
                j = d["mal"].index(3.4)
                q = d["q"][note][j]
                fest.append(f(None if q is None else q / fr[note][3]))
            sg = [d["s"][n] / GILBERT[n] for n in sorted(GILBERT) if n in d["s"] and d["s"][n]]
            j = d["mal"].index(3.4)
            wert = lambda k, n: d.get(k, {}).get(n, [None] * 99)[j] if n in d["s"] else None
            name_kurz = os.path.basename(pfad).replace("2026-12-18_S291_fluss_messfall_", "").replace(".md", "")
            bq = []
            if name == "trombone":
                for note in sorted(BEQUEM):
                    if note in d["s"]:
                        q = bei_druck(d, "q", note, BEQUEM[note][0])
                        bq.append(f(None if q is None else q / BEQUEM[note][1]))
            boutin = f(bei_druck(d, "q", 46, 1400.0) if name == "trombone" and 46 in d["s"] else None, "%.3f")
            print("| %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s |" % (
                name_kurz, " / ".join(laut), " / ".join(leise), " / ".join(fest), " / ".join(bq), boutin,
                ("%.2f … %.2f" % (min(sg), max(sg))) if sg else "–",
                " / ".join(f(wert("sp", n), "%.0f") for n in (46, 58, 70)), f(wert("offen", 46)),
                " / ".join(f(wert("phase", n), "%+.0f") for n in (46, 58, 70)), dyn, umf))


def main():
    arg = sys.argv[1:]
    if arg and arg[0] == "--kurz":
        kurz(arg[1:])
        return
    mal = [1.25, 3.4]
    if arg and arg[0] == "--mal":
        mal = [float(x) for x in arg[1].split(",")]
        arg = arg[2:]
    for pfad in arg:
        daten = lies(pfad)
        print("\n### " + os.path.basename(pfad))
        log = pfad + ".log"
        if os.path.exists(log):
            for z in open(log, encoding="utf-8", errors="replace").read().splitlines():
                if z.startswith("- Dynamik am") or z.startswith("- Lautheit"):
                    print(z)
        for name, d in daten.items():
            print("\n| Taste | x S | P kPa | Fluss l/s | / Fréour | dB(K) | Schwerp. Hz | offen | Spalt max / Mittel mm | Kessel max / min durch P | Phase ° | Z MOhm | Spitze l/s |")
            print("|---|---|---|---|---|---|---|---|---|---|---|---|---|")
            for note in sorted(d["s"]):
                for m in mal:
                    if m not in d["mal"]:
                        continue
                    j = d["mal"].index(m)
                    w = {k: (d.get(k, {}).get(note) or [None] * (j + 1))[j] for _, k in SCHLUESSEL}
                    if w["q"] is None:
                        continue
                    p = m * d["s"][note]
                    fr = FREOUR.get(name, {}).get(note)
                    rel = ""
                    if fr:
                        # gegen "leise" bei den kleinen, gegen "laut" bei den grossen Vielfachen
                        rel = "%.2f" % (w["q"] / (fr[2] if m < 2.0 else fr[3]))
                    f = lambda x, fmt: "–" if x is None else fmt % x
                    print("| %d | %.2f | %.2f | %.3f | %s | %s | %s | %s | %s / %s | %s / %s | %s | %s | %s |" % (
                        note, m, p / 1000.0, w["q"], rel, f(w["lk"], "%.1f"), f(w["sp"], "%.0f"), f(w["offen"], "%.2f"), f(w["hmax"], "%.2f"),
                        f(w["hmit"], "%.2f"), f(w["kmax"], "%.2f"), f(None if w["kmin"] is None else w["kmin"] * 1000.0 / p, "%.2f"),
                        f(w["phase"], "%+.0f"), f(w["z"], "%.1f"), f(w["qmax"], "%.2f")))


if __name__ == "__main__":
    main()
