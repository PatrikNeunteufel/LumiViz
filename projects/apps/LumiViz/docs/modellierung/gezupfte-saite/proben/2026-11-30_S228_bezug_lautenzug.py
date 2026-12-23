"""S228, 34k-7d-6 — die Bezugsdatei des Pruefstands fuer den Lautenzug des Cembalos im Kern `pluckedString`.

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript> [<ausgabe>]
    Ohne Angabe schreibt es `projects/apps/LumiViz/tests/common/TestSupport/werte/zupf_lautenzug.txt`.

Geschlossen mit dem genauen Sattel (`rho_genau` in `2026-11-30_S228_lautenzug_takt.py`; R = 40 N s/m im Abstand 0,5 mm,
GZ11 a), ohne Tastenstoss. Je Fall: `kraft` Pegel im Band 20 Hz - 20 kHz in 0-0,1 / 0-1 / 1-3 s, `oben` 4-8 / 8-12 /
12-20 kHz in 0-0,4 s, `teilton` 1-12, `hoerortglatt` wie der Bezug S222, `gegen` Lautheit (LU) und frueher Abfall (mal)
gegen denselben Ton ohne Lautenzug am Hoerort, Grundton gegen ohne (Cent).
"""
import importlib.util
import json
import pathlib
import sys

import numpy as np

ROOT = pathlib.Path.cwd()
P = ROOT / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("takt", P / "2026-11-30_S228_lautenzug_takt.py")
lt = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lt)
bz, ps, kd, ko = lt.bz, lt.ps, lt.kd, lt.ko
zahl = bz.zahl
TASTEN = (36, 48, 60, 72, 84)


def main():
    ziel = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "projects/apps/LumiViz/tests/common/TestSupport/werte/zupf_lautenzug.txt"
    aus = ["# Bezug des Kerns pluckedString mit Lautenzug (34k-7d-6, S228) - nicht von Hand aendern",
           "# geschrieben von docs/modellierung/gezupfte-saite/proben/2026-11-30_S228_bezug_lautenzug.py (dort Rechnung und Spalten)",
           "# fall cembalo_<t> taste <t> widerstand <N s/m> abstand <m>",
           "# kraft <dB 0-0,1 s> <0-1 s> <1-3 s>   (20 Hz - 20 kHz)",
           "# oben <dB 0-0,4 s 4-8 kHz> <8-12> <12-20>",
           "# teilton <n> <Hz> <Pegel frueh dB> <Pegel spaet dB>",
           "# hoerortglatt <Momentary-Maximum LUFS> <Pegel 1-2 s gegen 0-0,4 s dB>",
           "# gegen <LU> <Abfall frueh mal> <Grundton Cent>   (am Hoerort gegen ohne Lautenzug)"]
    w = ps.frequenzen()
    kp = ps.lade_koerper("harpsichord")
    roh = json.loads((ps.KOERPER / "harpsichord.lvinstbody").read_text(encoding="utf-8"))
    v = ps.VORLAUF
    for taste in TASTEN:
        saiten, laengen, *_ = bz.eingaben("cembalo", taste, 0.0)
        Y, Hz = ko.stegadmittanz(kp, roh, kp["tasten"].index(taste), w)
        f0 = 440.0 * 2 ** ((taste - 69) / 12)
        F0, _ = lt.kraft(taste, Y, w, None, 0 * w)
        F, _ = lt.kraft(taste, Y, w, lt.rho_genau(saiten[0], laengen[0], w), 0 * w)
        x, g = ps.zeit(F[:, None])[:, 0], ps.zeit(F[:, None] * bz.glatte_abstrahlung(Hz, w))
        p, p0 = ps.zeit(F[:, None] * Hz), ps.zeit(F0[:, None] * Hz)
        tt, t0 = kd.teiltoene(x, f0), kd.teiltoene(ps.zeit(F0[:, None])[:, 0], f0)
        aus.append(f"fall cembalo_{taste} taste {taste} widerstand {zahl(lt.R)} abstand {zahl(lt.A)}")
        aus.append("kraft " + " ".join(zahl(bz.band_db(x, *f)) for f in ((v, v + 0.1), (v, v + 1.0), (1.0, 3.0))))
        aus.append("oben " + " ".join(zahl(bz.band_db(x, v, v + 0.4, *o)) for o in bz.OBEN))
        for n, t in enumerate(tt, 1):
            aus.append(f"teilton {n} " + " ".join(zahl(q) for q in t))
        aus.append(f"hoerortglatt {zahl(ps.momentary_max(g))} {zahl(ps.rms_db(g, 1, 2) - ps.rms_db(g, v, v + 0.4))}")
        aus.append(f"gegen {zahl(ps.momentary_max(p) - ps.momentary_max(p0))} {zahl(ps.abfall(p)[0] / ps.abfall(p0)[0])} "
                   f"{zahl(1200 * np.log2(tt[0][0] / t0[0][0]))}")
        print(aus[-1], flush=True)
    ziel.write_text("\n".join(aus) + "\n", encoding="utf-8", newline="\n")
    print(f"geschrieben: {ziel}")


if __name__ == "__main__":
    main()
