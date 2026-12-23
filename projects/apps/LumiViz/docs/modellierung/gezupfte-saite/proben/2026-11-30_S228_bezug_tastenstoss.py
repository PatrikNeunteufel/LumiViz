"""S228, 34k-7d-6 — die Bezugsdatei des Pruefstands fuer den Tastenstoss des Cembalos im Kern `pluckedString`.

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript> [<ausgabe>]
    Ohne Angabe schreibt es `projects/apps/LumiViz/tests/common/TestSupport/werte/zupf_tastenstoss.txt`.

Physik und Kopplung wie `2026-11-30_S228_tastenstoss_kopplung.py` (gekoppelt): die Kraft f(t) (Gauss 0,4 ms um das Loslassen,
3,8 mN s bei ff, 10/9 dB je dB Stufe; GZ10 a, KQ30 a) bewegt den Steg, an dem die Saite haengt; der Boden traegt F + f.
Die Saite je Stufe 1/18 dB je dB (GZ10 a).

Je Fall: `fall`; `kraft` der Pegel der ganzen Kraft (Saite + Stoss) im Band 20 Hz - 20 kHz in 0-0,1 / 0-1 / 1-3 s; `rueck`
dasselbe fuer die Kraft der Saite aus dem Stoss allein (0-0,1 / 0-1 s); `hoerort` und `hoerortglatt` wie der Bezug S222;
`tief` der Pegel 30-300 Hz in 0-0,2 s am Hoerort mit geglaetteter Abstrahlung (Hann, `band_db` je Hoerort, Leistungen gemittelt).
"""
import importlib.util
import json
import pathlib
import sys

import numpy as np

ROOT = pathlib.Path.cwd()
P = ROOT / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("kopplung", P / "2026-11-30_S228_tastenstoss_kopplung.py")
ko = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ko)
bz, ps = ko.bz, ko.ps
zahl = bz.zahl
FAELLE = [(36, 0.0), (48, 0.0), (60, 0.0), (60, -9.0), (60, -18.0), (72, 0.0), (84, 0.0)]


def main():
    ziel = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "projects/apps/LumiViz/tests/common/TestSupport/werte/zupf_tastenstoss.txt"
    aus = ["# Bezug des Kerns pluckedString mit Tastenstoss (34k-7d-6, S228) - nicht von Hand aendern",
           "# geschrieben von docs/modellierung/gezupfte-saite/proben/2026-11-30_S228_bezug_tastenstoss.py (dort Rechnung und Spalten)",
           "# fall <name> taste <t> stufe <dB> impuls <N s> breite <s>",
           "# kraft <dB 0-0,1 s> <0-1 s> <1-3 s>   (Saite + Stoss, 20 Hz - 20 kHz)",
           "# rueck <dB 0-0,1 s> <0-1 s>   (die Kraft der Saite aus dem Stoss allein)",
           "# hoerort / hoerortglatt <Momentary-Maximum LUFS> <Pegel 1-2 s gegen 0-0,4 s dB>",
           "# tief <dB 30-300 Hz 0-0,2 s, geglaettet>"]
    w = ps.frequenzen()
    kp = ps.lade_koerper("harpsichord")
    roh = json.loads((ps.KOERPER / "harpsichord.lvinstbody").read_text(encoding="utf-8"))
    v = ps.VORLAUF
    for taste in sorted({t for t, _ in FAELLE}):
        Y, Hz = ko.stegadmittanz(kp, roh, kp["tasten"].index(taste), w)
        fz = ko.J * np.exp(-0.5 * (w * ko.SIGMA) ** 2)
        Fs, Fk = ko.loese(taste, Y, w, fz)
        Hg = bz.glatte_abstrahlung(Hz, w)
        for t, stufe in FAELLE:
            if t != taste:
                continue
            a, b = 10 ** (stufe / 18 / 20), 10 ** (stufe * 10 / 9 / 20)
            F = a * Fs + b * (fz + Fk)
            x, r = ps.zeit(F[:, None])[:, 0], ps.zeit(b * Fk[:, None])[:, 0]
            p, pg = ps.zeit(F[:, None] * Hz), ps.zeit(F[:, None] * Hg)
            aus.append(f"fall cembalo_{t}_{abs(stufe):.0f} taste {t} stufe {zahl(stufe)} impuls {zahl(ko.J * b)} breite {zahl(ko.SIGMA)}")
            aus.append("kraft " + " ".join(zahl(bz.band_db(x, *f)) for f in ((v, v + 0.1), (v, v + 1.0), (1.0, 3.0))))
            aus.append("rueck " + " ".join(zahl(bz.band_db(r, *f)) for f in ((v, v + 0.1), (v, v + 1.0))))
            for was, q in (("hoerort", p), ("hoerortglatt", pg)):
                aus.append(f"{was} {zahl(ps.momentary_max(q))} {zahl(ps.rms_db(q, 1, 2) - ps.rms_db(q, v, v + 0.4))}")
            aus.append("tief " + zahl(10 * np.log10(np.mean([10 ** (bz.band_db(pg[:, h], v, v + 0.2, 30.0, 300.0) / 10) for h in range(pg.shape[1])]))))
            print("\n".join(aus[-6:]), flush=True)
    ziel.write_text("\n".join(aus) + "\n", encoding="utf-8", newline="\n")
    print(f"geschrieben: {ziel}")


if __name__ == "__main__":
    main()
