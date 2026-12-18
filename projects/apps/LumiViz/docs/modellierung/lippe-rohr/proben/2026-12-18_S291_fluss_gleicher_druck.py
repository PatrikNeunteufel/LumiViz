# -*- coding: utf-8 -*-
"""S291 (34m-10g-2e): Pegel, Fluss und Schwerpunkt der Posaune bei gleichem, gemessenem Blasdruck (Fréour 2013 "laut").

Aufruf:  python 2026-12-18_S291_fluss_gleicher_druck.py <messfall.md> [...]

Je Datei und Taste (46, 53, 58, 62, 65, 70) aus der Kennlinie (linear ueber ln P) bei Fréours lautestem Blasdruck: dB(K),
Fluss / Messung, Schwerpunkt; dazu die Spanne des dB(K) ueber die sechs Tasten gegen die der TU-Aufnahmen im ff.
"""
import importlib.util
import os
import sys

HIER = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("blick", os.path.join(HIER, "2026-12-18_S291_fluss_blick.py"))
blick = importlib.util.module_from_spec(spec)
spec.loader.exec_module(blick)


def tu_ff():
    aus = {}
    for z in open(os.path.join(HIER, "2026-12-15_S276_tu_posaune_pegel.tsv"), encoding="utf-8").read().splitlines()[1:]:
        c = z.split("\t")
        if "_ff_" in c[0]:
            aus[int(c[1])] = float(c[3])
    return aus


def main():
    tu = tu_ff()
    fr = blick.FREOUR["trombone"]
    tasten = sorted(fr)
    print("| Fassung | dB(K) bei Fréours lautem Druck 46 / 53 / 58 / 62 / 65 / 70 | Modell − TU ff (um den Median verschoben) | Spanne | Fluss / Messung | Schwerpunkt Hz |")
    print("|---|---|---|---|---|---|")
    for pfad in sys.argv[1:]:
        d = blick.lies(pfad).get("trombone")
        if not d:
            continue
        lk = [blick.bei_druck(d, "lk", n, fr[n][1]) for n in tasten]
        q = [blick.bei_druck(d, "q", n, fr[n][1]) for n in tasten]
        sp = [blick.bei_druck(d, "sp", n, fr[n][1]) for n in tasten]
        f = lambda x, fmt: "–" if x is None else fmt % x
        ab = [None if a is None or n not in tu else a - tu[n] for a, n in zip(lk, tasten)]
        gut = sorted(x for x in ab if x is not None)
        med = gut[len(gut) // 2] if gut else 0.0
        name = os.path.basename(pfad).replace("2026-12-18_", "").replace("_messfall", "").replace(".md", "")
        print("| %s | %s | %s | %s | %s | %s |" % (
            name, " / ".join(f(x, "%.1f") for x in lk), " / ".join(f(None if x is None else x - med, "%+.1f") for x in ab),
            f(gut[-1] - gut[0] if gut else None, "%.1f"), " / ".join(f(None if x is None else x / fr[n][3], "%.2f") for x, n in zip(q, tasten)),
            " / ".join(f(x, "%.0f") for x in sp)))


if __name__ == "__main__":
    main()
