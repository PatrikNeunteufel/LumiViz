# -*- coding: utf-8 -*-
"""S290 (34m-10g-2c): Auswertung des Messfalls LUMIVIZ_34M10G2C_MESSUNG gegen die Zielgroessen.

Aufruf:  python 2026-12-18_S290_blasdruck_auswertung.py <messfall.md> [<messfall.md> ...]

Liest je Datei die Tafel des Stimmers und die Kennlinien (dB(K), Cent) und rechnet:
  A  Dynamik pp -> ff je Paar von Faktoren (aus der Kennlinie dB(K), ff hoechstens am Deckel)
  B  Pegel ueber den Umfang im pp und ff gegen die TU-Aufnahmen (S276, K-bewertet, gehaltener Teil)
  C  ein ff, das dem gemessenen Verlauf folgt: welcher Blasdruck je Taste waere noetig
  D  Blasdruck im pp gegen Gilbert u. a. 2018 (Posaune) bzw. Doc u. a. 2023 (Trompete, Schwelle)
  E  die hoechsten Tasten gegen den Deckel
Die Lippe steht in der Kennlinie zwischen den gestimmten Staerken (unter pp und ueber ff die naechste): Pegel
belastbar, Cent nur ein Hinweis.
"""
import math
import os
import re
import sys

HIER = os.path.dirname(os.path.abspath(__file__))
DECKEL = 25000.0
TU = {"trombone": "2026-12-15_S276_tu_posaune_pegel.tsv", "trumpet": "2026-12-15_S276_tu_trompete_pegel.tsv"}
# Gilbert, Leblanc & Vergez 2018 Abb. 4, Tenor, piano (Recherche S249 §10): Taste -> Pa
GILBERT = {46: 944, 53: 1372, 58: 1779, 62: 2333, 65: 2888, 68: 3916, 70: 5109}
# Doc, Vergez & Hannebicq 2023 Tab. I, Schwelle, Register 2-6 (B-Trompete offen: B3, F4, B4, D5, F5): Taste -> Pa
DOC = {58: 1047, 65: 1788, 70: 2477, 74: 3158, 77: 4109}
CM = 98.0665  # Pa je cmH2O
# Fréour 2013 (Diss. McGill) Fig. 6.13, ein Spieler, Tenorposaune, Staerke ueber den Ton: Taste -> (Pm von, bis Pa; Ql von, bis l/s)
# (Recherche S281 §1.3; Ablesung ±2 cmH2O, ±0,02 l/s)
FREOUR_POSAUNE = {46: (8 * CM, 21 * CM, 0.12, 0.78), 53: (14 * CM, 26 * CM, 0.19, 0.78), 58: (18 * CM, 36 * CM, 0.15, 0.62),
                  62: (18 * CM, 37 * CM, 0.17, 0.61), 65: (24 * CM, 43 * CM, 0.14, 0.48), 70: (37 * CM, 65 * CM, 0.12, 0.49)}
# Fréour 2013 Fig. 6.12, bequeme Staerke: Taste -> (Pm Pa, Ql l/s)
FREOUR_BEQUEM = {46: (1320, 0.320), 53: (1910, 0.345), 58: (2450, 0.323), 62: (2990, 0.308), 65: (3480, 0.262), 70: (4610, 0.257), 74: (6030, 0.197)}
# Fréour, Caussé & Cossette 2010, B-Trompete, drei Spieler (Recherche S281 §1.1): Taste -> (Pm pp, ff Pa als Mittel der lesbaren Spieler;
# Q1 pp, ff l/s Mittel)
FREOUR_TROMPETE = {58: (1280, 2660, 0.134, 0.477), 74: (2850, 5925, 0.063, 0.297), 82: (5220, 8910, 0.028, 0.187)}


def zahl(t):
    t = t.strip().replace("*", "").replace("−", "-")
    if t in ("–", "·", "-", ""):
        return None
    try:
        return float(t)
    except ValueError:
        return None


def lies(pfad):
    """-> {instrument: {"kopf": {...}, "tasten": {note: {...}}, "mal": [...], "kenn": {titel: {note: [..]}}}}"""
    aus = {}
    name = None
    titel = None
    kopfzeile = ""
    with open(pfad, encoding="utf-8") as f:
        zeilen = f.read().splitlines()
    for z in zeilen:
        if z.startswith("Lippe nach"):
            kopfzeile = z
        if z.startswith("## "):
            name = z[3:].strip()
            aus[name] = {"tasten": {}, "mal": [], "kenn": {}, "kopf": kopfzeile}
            titel = None
            continue
        if name is None:
            continue
        if z.startswith("Kennlinie"):
            titel = z.split(" ")[1].rstrip(":")
            if titel == "kleinster":
                titel = "kessel"
            aus[name]["kenn"][titel] = {}
            continue
        if not z.startswith("|") or z.startswith("|---"):
            continue
        zellen = [c.strip() for c in z.strip().strip("|").split("|")]
        if zellen[0] == "Taste":
            if titel is not None and not aus[name]["mal"]:
                aus[name]["mal"] = [float(c) for c in zellen[2:-1]]
            continue
        note = int(zellen[0])
        if titel is None:
            def drei(t):
                return [zahl(x) for x in t.split("/")]
            aus[name]["tasten"][note] = {
                "hz": float(zellen[1]), "reg": int(zellen[2]), "S": zahl(zellen[3]) or 0.0, "ende": zahl(zellen[4]) or 0.0,
                "druck": drei(zellen[7]), "cent": drei(zellen[8]), "dba": drei(zellen[9]), "dbk": drei(zellen[10]),
                "dyn": zahl(zellen[11]), "lufs": zahl(zellen[13]),
            }
        else:
            aus[name]["kenn"][titel][note] = [zahl(c) for c in zellen[2:]]
    return aus


def pegel_bei(d, note, druck, titel="dB(K)"):
    """Kennlinie der Taste bei `druck` Pa, linear ueber ln P zwischen stehenden Punkten; None ausserhalb."""
    t = d["tasten"][note]
    werte = d["kenn"][titel][note]
    punkte = [(m * t["S"], w) for m, w in zip(d["mal"], werte[:-1]) if w is not None]
    if werte[-1] is not None:
        punkte.append((DECKEL, werte[-1]))
    punkte.sort()
    if not punkte or druck < punkte[0][0] * 0.999 or druck > punkte[-1][0] * 1.001:
        return None
    for (p0, w0), (p1, w1) in zip(punkte, punkte[1:]):
        if p0 <= druck <= p1:
            return w0 + (w1 - w0) * math.log(druck / p0) / math.log(p1 / p0)
    return punkte[0][1] if druck <= punkte[0][0] else punkte[-1][1]


def spanne(v):
    v = [x for x in v if x is not None]
    return (max(v) - min(v)) if v else float("nan")


def dreier(v):
    v = sorted(x for x in v if x is not None)
    if not v:
        return "–"
    return "%.1f … %.1f … %.1f" % (v[0], v[len(v) // 2], v[-1])


def tu(name):
    if name not in TU:
        return {}, {}
    pp, ff = {}, {}
    with open(os.path.join(HIER, TU[name]), encoding="utf-8") as f:
        for z in f.read().splitlines()[1:]:
            c = z.split("\t")
            if len(c) < 4:
                continue
            (pp if "_pp_" in c[0] else ff)[int(c[1])] = float(c[3])
    return pp, ff


def bericht(pfad):
    for name, d in lies(pfad).items():
        tasten = sorted(n for n, t in d["tasten"].items() if t["S"] > 0 and n in d["kenn"].get("dB(K)", {}))
        print("\n# %s — %s\n" % (name, os.path.basename(pfad)))
        print(d["kopf"][:200])
        # --- A
        print("\n## A. Dynamik pp → ff am Dauerton je Faktorpaar, dB(K) (kleinste … Median … größte; ff höchstens %d kPa)\n" % (DECKEL / 1000))
        ffs = [3.4, 4.5, 6.0, 8.0]
        print("| pp · S | Tasten ohne Ton im pp | pp über ±10 Cent | " + " | ".join("ff %.1f · S" % f for f in ffs) + " |")
        print("|---|---|---|" + "---|" * len(ffs))
        for pp in [1.02, 1.05, 1.1, 1.15, 1.25, 1.5]:
            ohne = [n for n in tasten if pegel_bei(d, n, pp * d["tasten"][n]["S"]) is None or pp * d["tasten"][n]["S"] > DECKEL]
            cent = []
            for n in tasten:
                if n in ohne:
                    continue
                c = pegel_bei(d, n, pp * d["tasten"][n]["S"], "Cent")
                if c is not None and abs(c) > 10:
                    cent.append(n)
            zeile = "| %.2f | %s | %s |" % (pp, (" ".join(map(str, ohne)) or "–"), (" ".join(map(str, cent)) or "–"))
            for ff in ffs:
                dyn = []
                for n in tasten:
                    if n in ohne:
                        continue
                    s = d["tasten"][n]["S"]
                    a = pegel_bei(d, n, pp * s)
                    b = pegel_bei(d, n, min(ff * s, DECKEL))
                    if a is not None and b is not None and min(ff * s, DECKEL) > pp * s:
                        dyn.append(b - a)
                zeile += " %s |" % dreier(dyn)
            print(zeile)
        # --- B
        tpp, tff = tu(name)
        print("\n## B. Pegel über den Umfang, dB(K) am Dauerton (Spanne über die tragenden Tasten)\n")
        print("| Blasdruck | Spanne Modell | Tasten | Spanne Messung TU (dieselben Tasten) | Modell − Messung, Spanne der Abweichung |")
        print("|---|---|---|---|---|")
        for titel, regel, mess in [("pp 1,02 · S", lambda s: 1.02 * s, tpp), ("pp 1,05 · S", lambda s: 1.05 * s, tpp),
                                   ("pp 1,25 · S", lambda s: 1.25 * s, tpp), ("ff 3,4 · S, höchstens Deckel", lambda s: min(3.4 * s, DECKEL), tff),
                                   ("ff 6 · S, höchstens Deckel", lambda s: min(6.0 * s, DECKEL), tff),
                                   ("ff 8 · S, höchstens Deckel", lambda s: min(8.0 * s, DECKEL), tff)]:
            mod = {n: pegel_bei(d, n, regel(d["tasten"][n]["S"])) for n in tasten}
            mod = {n: v for n, v in mod.items() if v is not None}
            gem = sorted(n for n in mod if n in mess)
            ab = [mod[n] - mess[n] for n in gem]
            print("| %s | %.1f | %d | %s | %s |" % (titel, spanne(mod.values()), len(mod), ("%.1f (%d)" % (spanne([mess[n] for n in gem]), len(gem))) if gem else "–",
                                                ("%.1f" % spanne(ab)) if gem else "–"))
        if tpp and tff:
            print("\nJe Taste (Modell bei 1,25 · S und 3,4 · S, Messung TU; beide um ihren Median über die gemeinsamen Tasten im ff verschoben):\n")
            print("| Taste | S Pa | Modell pp | Modell ff | Dyn. | TU pp | TU ff | Dyn. | ff Modell − TU |")
            print("|---|---|---|---|---|---|---|---|---|")
            gem = [n for n in tasten if n in tpp and n in tff]
            mff = {n: pegel_bei(d, n, min(3.4 * d["tasten"][n]["S"], DECKEL)) for n in gem}
            mpp = {n: pegel_bei(d, n, 1.25 * d["tasten"][n]["S"]) for n in gem}
            gem = [n for n in gem if mff[n] is not None and mpp[n] is not None]
            med = lambda v: sorted(v)[len(v) // 2]
            m0, t0 = med([mff[n] for n in gem]), med([tff[n] for n in gem])
            for n in gem:
                print("| %d | %.0f | %+.1f | %+.1f | %.1f | %+.1f | %+.1f | %.1f | %+.1f |" % (
                    n, d["tasten"][n]["S"], mpp[n] - m0, mff[n] - m0, mff[n] - mpp[n], tpp[n] - t0, tff[n] - t0, tff[n] - tpp[n], (mff[n] - m0) - (tff[n] - t0)))
            print("\n- Dynamik TU je Taste: %s dB; Modell (1,25 → 3,4): %s dB" % (dreier([tff[n] - tpp[n] for n in gem]), dreier([mff[n] - mpp[n] for n in gem])))
            # --- C
            print("\n## C. Ein ff, das dem gemessenen Verlauf folgt (Blasdruck je Taste zwischen 1,5 · S und min(8 · S, Deckel))\n")
            best = None
            for c10 in range(-400, 401):
                c = c10 / 10.0
                rest, fakt = [], {}
                for n in gem:
                    s = d["tasten"][n]["S"]
                    lo, hi = 1.5 * s, min(8.0 * s, DECKEL)
                    ziel = m0 + c + (tff[n] - t0)
                    # Blasdruck im erlaubten Bereich, dessen Pegel dem Ziel am naechsten liegt (Raster in ln P)
                    bw, bp = None, None
                    for k in range(0, 61):
                        p = lo * (hi / lo) ** (k / 60.0) if hi > lo else lo
                        w = pegel_bei(d, n, p)
                        if w is None:
                            continue
                        if bw is None or abs(w - ziel) < abs(bw - ziel):
                            bw, bp = w, p
                    if bw is None:
                        continue
                    rest.append(bw - ziel)
                    fakt[n] = (bp / s, bp, bw)
                groesst = max(abs(r) for r in rest)
                if best is None or groesst < best[0]:
                    best = (groesst, c, fakt, rest)
            groesst, c, fakt, rest = best
            print("Größter Rest gegen den gemessenen Verlauf %.1f dB (Spanne des Rests %.1f dB); nötiger Blasdruck im ff:\n" % (groesst, spanne(rest)))
            print("| Taste | S Pa | ff · S | ff kPa | Dynamik gegen pp 1,25 · S | gegen pp 1,05 · S | gemessen TU |")
            print("|---|---|---|---|---|---|---|")
            for n in gem:
                if n not in fakt:
                    continue
                s = d["tasten"][n]["S"]
                a, b = pegel_bei(d, n, 1.25 * s), pegel_bei(d, n, 1.05 * s)
                print("| %d | %.0f | %.2f | %.1f | %s | %s | %.1f |" % (n, s, fakt[n][0], fakt[n][1] / 1000, "%.1f" % (fakt[n][2] - a) if a is not None else "–",
                                                                 "%.1f" % (fakt[n][2] - b) if b is not None else "–", tff[n] - tpp[n]))
        # --- D
        ziel = GILBERT if name == "trombone" else DOC if name == "trumpet" else {}
        if ziel:
            print("\n## D. Blasdruck gegen die Messung (%s)\n" % ("Gilbert u. a. 2018, piano" if name == "trombone" else "Doc u. a. 2023, Schwelle"))
            print("| Taste | Messung Pa | S Pa | S / Messung | 1,05 · S | 1,25 · S | p (e = 0,25) bei pp 1,05 | bei pp 1,25 |")
            print("|---|---|---|---|---|---|---|---|")
            for n, m in sorted(ziel.items()):
                if n not in d["tasten"]:
                    continue
                s = d["tasten"][n]["S"]
                print("| %d | %d | %.0f | %.2f | %.2f | %.2f | %.2f | %.2f |" % (n, m, s, s / m, 1.05 * s / m, 1.25 * s / m,
                                                                           1.05 * (3.4 / 1.05) ** 0.25 * s / m, 1.25 * (3.4 / 1.25) ** 0.25 * s / m))
        # --- E
        print("\n## E. Die höchsten Tasten gegen den Deckel %d kPa\n" % (DECKEL / 1000))
        print("| Taste | Hz | S kPa | pp 1,05 · S kPa | pp 1,25 · S kPa | ff 3,4 · S kPa | Deckel / S | Ton am Deckel dB(K) | Cent | Dynamik bis zum Deckel ab 1,25 · S | ab 1,05 · S |")
        print("|---|---|---|---|---|---|---|---|---|---|---|")
        for n in tasten:
            t = d["tasten"][n]
            s = t["S"]
            if 3.4 * s < 0.6 * DECKEL:
                continue
            oben = min(3.4 * s, DECKEL)
            w = pegel_bei(d, n, oben)
            c = pegel_bei(d, n, oben, "Cent")
            a, b = pegel_bei(d, n, 1.25 * s), pegel_bei(d, n, 1.05 * s)
            print("| %d | %.1f | %.1f | %.1f | %.1f | %.1f | %.2f | %s | %s | %s | %s |" % (
                n, t["hz"], s / 1000, 1.05 * s / 1000, 1.25 * s / 1000, 3.4 * s / 1000, DECKEL / s, "%.1f" % w if w is not None else "–",
                "%+.0f" % c if c is not None else "–", "%.1f" % (w - a) if (w is not None and a is not None and oben > 1.25 * s) else "–",
                "%.1f" % (w - b) if (w is not None and b is not None and oben > 1.05 * s) else "–"))
        # --- F
        mess = FREOUR_POSAUNE if name == "trombone" else FREOUR_TROMPETE if name == "trumpet" else {}
        if mess and "Fluss" in d["kenn"]:
            print("\n## F. Gemessener Blasdruck und Fluss von der leisesten zur lautesten Stärke (%s) gegen das Modell\n" % (
                "Fréour 2013 Fig. 6.13, ein Spieler" if name == "trombone" else "Fréour u. a. 2010, Mittel aus drei Spielern"))
            print("| Taste | S Pa | Pm leise kPa | / S | Pm laut kPa | / S | laut / leise | Fluss gemessen leise … laut l/s | Modell bei Pm leise | bei Pm laut | Modell bei 1,25 · S | bei 3,4 · S |")
            print("|---|---|---|---|---|---|---|---|---|---|---|---|")
            fl = lambda n, p: pegel_bei(d, n, p, "Fluss")
            t3 = lambda x: "%.3f" % x if x is not None else "–"
            for n, (p0, p1, q0, q1) in sorted(mess.items()):
                if n not in d["tasten"] or d["tasten"][n]["S"] <= 0:
                    continue
                s = d["tasten"][n]["S"]
                print("| %d | %.0f | %.2f | %.2f | %.2f | %.2f | %.2f | %.3f … %.3f | %s | %s | %s | %s |" % (
                    n, s, p0 / 1000, p0 / s, p1 / 1000, p1 / s, p1 / p0, q0, q1, t3(fl(n, p0)), t3(fl(n, p1)), t3(fl(n, 1.25 * s)), t3(fl(n, min(3.4 * s, DECKEL)))))
            if name == "trombone":
                print("\nBequeme Stärke (Fréour 2013 Fig. 6.12) gegen das Modell:\n")
                print("| Taste | Pm kPa | / S | mf des Modells (2,06 · S) kPa | Fluss gemessen l/s | Modell bei Pm | Modell im mf |")
                print("|---|---|---|---|---|---|---|")
                for n, (p, q) in sorted(FREOUR_BEQUEM.items()):
                    if n not in d["tasten"] or d["tasten"][n]["S"] <= 0:
                        continue
                    s = d["tasten"][n]["S"]
                    print("| %d | %.2f | %.2f | %.2f | %.3f | %s | %s |" % (n, p / 1000, p / s, 2.06 * s / 1000, q, t3(fl(n, p)), t3(fl(n, 2.06 * s))))
        # --- G
        print("\n## G. Regeln des Blasdrucks gegen die Zielgrößen (aus der Kennlinie; ff höchstens %d kPa)\n" % (DECKEL / 1000))
        hz = {n: d["tasten"][n]["hz"] for n in tasten}
        fm = math.sqrt(min(hz.values()) * max(hz.values()))
        fallend = lambda n, k=-0.3: 3.4 * (hz[n] / fm) ** k
        regeln = [("1,25 · S / 3,4 · S (LR14 a)", lambda n: 1.25, lambda n: 3.4),
                  ("1,15 / 3,4", lambda n: 1.15, lambda n: 3.4),
                  ("1,10 / 3,4", lambda n: 1.10, lambda n: 3.4),
                  ("1,05 / 3,4", lambda n: 1.05, lambda n: 3.4),
                  ("1,25 / 4,5", lambda n: 1.25, lambda n: 4.5),
                  ("1,25 / 3,4 · (f / f_m)^−0,3", lambda n: 1.25, fallend),
                  ("1,10 / 3,4 · (f / f_m)^−0,3", lambda n: 1.10, fallend),
                  ("1,25 / 3,4 · (f / f_m)^−0,6", lambda n: 1.25, lambda n: fallend(n, -0.6))]
        print("f_m = %.0f Hz (geometrische Mitte des Umfangs)\n" % fm)
        print("| Regel pp / ff | Dynamik dB(K) | Umfang pp dB(K) | Umfang ff dB(K) | ff gegen TU (Spanne der Abweichung) | pp gegen TU | Dynamik gegen TU (Median der Differenz) | größter Blasdruck kPa | ff-Faktor von … bis | Tasten ohne pp |")
        print("|---|---|---|---|---|---|---|---|---|---|")
        for titel, fpp, fff in regeln:
            a, b, dyn, ohne, pmax, fak = {}, {}, {}, [], 0.0, []
            for n in tasten:
                s = d["tasten"][n]["S"]
                p0, p1 = fpp(n) * s, min(fff(n) * s, DECKEL)
                w0 = pegel_bei(d, n, p0) if p0 <= DECKEL else None
                w1 = pegel_bei(d, n, p1)
                if w0 is None or w1 is None or p1 <= p0:
                    ohne.append(n)
                    continue
                a[n], b[n], dyn[n] = w0, w1, w1 - w0
                pmax = max(pmax, p1)
                fak.append(p1 / s)
            gem = [n for n in a if n in tpp and n in tff]
            med = lambda v: sorted(v)[len(v) // 2] if v else float("nan")
            print("| %s | %s | %.1f | %.1f | %s | %s | %s | %.1f | %.2f … %.2f | %s |" % (
                titel, dreier(dyn.values()), spanne(a.values()), spanne(b.values()),
                ("%.1f" % spanne([b[n] - tff[n] for n in gem])) if gem else "–", ("%.1f" % spanne([a[n] - tpp[n] for n in gem])) if gem else "–",
                ("%+.1f" % med([dyn[n] - (tff[n] - tpp[n]) for n in gem])) if gem else "–", pmax / 1000, min(fak), max(fak), " ".join(map(str, ohne)) or "–"))
        # --- die Summen des Messfalls
        lufs = {n: d["tasten"][n]["lufs"] for n in tasten if d["tasten"][n]["lufs"] is not None and d["tasten"][n]["lufs"] > -150}
        if lufs:
            erste = min(d["tasten"])
            dritte = [v for n, v in lufs.items() if (n - erste) % 3 == 0]
            print("\n- Lautheit des Einzeltons bei Stufe −3 dB (Kette LP3 a am Kern): alle Tasten %.1f LU, jede dritte %.1f LU" % (spanne(lufs.values()), spanne(dritte)))


def kurz(pfade):
    """Eine Zeile je Datei und Instrument: die Zielgroessen nebeneinander (Blasdruck 1,25 · S / 3,4 · S, ff hoechstens am Deckel)."""
    print("| Datei | Instrument | ±10 Cent pp / mf / ff (von) | S / Messung | pp-Druck / Messung | laut: Druck Messung / S | Dynamik dB(K) | "
          "Umfang LU alle / jede dritte | Umfang ff dB(K) | ff gegen TU | Fluss ff Modell / Messung tief … hoch | Fluss pp Modell / Messung |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|")
    for pfad in pfade:
        for name, d in lies(pfad).items():
            alle = sorted(d["tasten"])
            tasten = [n for n in alle if d["tasten"][n]["S"] > 0 and n in d["kenn"].get("dB(K)", {})]
            traegt = [sum(1 for n in alle if d["tasten"][n]["cent"][k] is not None and abs(d["tasten"][n]["cent"][k]) <= 10) for k in range(3)]
            ziel = GILBERT if name == "trombone" else DOC if name == "trumpet" else {}
            v = [d["tasten"][n]["S"] / m for n, m in ziel.items() if n in tasten]
            sm = ("%.2f–%.2f" % (min(v), max(v))) if v else "–"
            pm = ("%.2f–%.2f" % (1.25 * min(v), 1.25 * max(v))) if v else "–"
            mess = FREOUR_POSAUNE if name == "trombone" else FREOUR_TROMPETE if name == "trumpet" else {}
            laut = [mess[n][1] / d["tasten"][n]["S"] for n in sorted(mess) if n in tasten]
            lt = ("%.2f … %.2f" % (laut[0], laut[-1])) if laut else "–"
            dyn = dreier([d["tasten"][n]["dyn"] for n in tasten])
            lufs = {n: d["tasten"][n]["lufs"] for n in tasten if d["tasten"][n]["lufs"] is not None and d["tasten"][n]["lufs"] > -150}
            dritte = [x for n, x in lufs.items() if (n - min(alle)) % 3 == 0]
            tpp, tff = tu(name)
            b = {n: pegel_bei(d, n, min(3.4 * d["tasten"][n]["S"], DECKEL)) for n in tasten}
            b = {n: x for n, x in b.items() if x is not None}
            gem = [n for n in b if n in tff]
            fl = lambda n, p: pegel_bei(d, n, p, "Fluss") if "Fluss" in d["kenn"] else None
            ff, pp = [], []
            for n in sorted(mess):
                if n not in tasten:
                    continue
                s = d["tasten"][n]["S"]
                x, y = fl(n, min(3.4 * s, DECKEL)), fl(n, 1.25 * s)
                ff.append("%.2f" % (x / mess[n][3]) if x is not None else "–")
                pp.append("%.2f" % (y / mess[n][2]) if y is not None else "–")
            print("| %s | %s | %d / %d / %d (%d) | %s | %s | %s | %s | %.1f / %.1f | %.1f | %s | %s | %s |" % (
                os.path.basename(pfad).replace("2026-12-18_S290_blasdruck_messfall_", "").replace(".md", ""), name, traegt[0], traegt[1], traegt[2], len(alle),
                sm, pm, lt, dyn, spanne(lufs.values()), spanne(dritte), spanne(b.values()),
                ("%.1f" % spanne([b[n] - tff[n] for n in gem])) if gem else "–", " ".join(ff) or "–", " ".join(pp) or "–"))


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    if len(sys.argv) > 1 and sys.argv[1] == "--kurz":
        kurz(sys.argv[2:])
    else:
        for p in sys.argv[1:]:
            bericht(p)
