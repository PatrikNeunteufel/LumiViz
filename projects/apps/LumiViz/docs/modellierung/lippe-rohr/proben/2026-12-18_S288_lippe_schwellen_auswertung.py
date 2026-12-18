"""Probe 34m-10g-2b (S288): die Berichte des Messfalls LUMIVIZ_34M10G2B_SAETZE je Satz in einer Zeile.

Aufruf: python 2026-12-18_S288_lippe_schwellen_auswertung.py [--pa] <bericht.md> …

Je Satz und Instrument: S / Messung je Naturton, geometrisches Mittel und Streuung (Faktor), die Spanne von µ und
Ruhespalt ueber die Naturtoene; mit --pa statt des Verhaeltnisses die Schwelle in Pa (Alphorn: immer Pa, nichts gemessen).
„–“ = bei keiner Lippenfrequenz liegt der Ton an der Schwelle auf dem gespielten Ton (ein anderes Register spricht zuerst an).
"""
import math
import sys


def main():
    args = sys.argv[1:]
    pa = "--pa" in args
    for datei in [a for a in args if not a.startswith("--")]:
        print(f"\n### {datei}")
        satz, zeilen = None, []

        def aus():
            if not satz or not zeilen:
                return
            werte, mu, h, text = [], [], [], []
            for t in zeilen:
                if t[7] == "kein Ort":
                    text.append("   –  ")
                    continue
                s = float(t[7])
                mu.append(float(t[4]))
                h.append(float(t[6]))
                if t[8] != "–" and not pa:
                    v = s / float(t[8])
                    werte.append(v)
                    text.append(f"{v:5.2f} ")
                else:
                    text.append(f"{s:5.0f} ")
            schluss = ""
            if werte:
                m = sum(math.log(v) for v in werte) / len(werte)
                sd = math.sqrt(sum((math.log(v) - m) ** 2 for v in werte) / len(werte))
                schluss = f" | Mittel {math.exp(m):.2f} Streuung {math.exp(sd):.2f} min {min(werte):.2f} max {max(werte):.2f}"
            spanne = f" | µ {mu[0]:.1f}…{mu[-1]:.1f} H {h[0]:.2f}…{h[-1]:.2f} mm" if mu else ""
            print(f"  {satz:34s} {''.join(text)}{schluss}{spanne}")

        for z in open(datei, encoding="utf-8", errors="replace").read().splitlines():
            if z.startswith("## "):
                aus()
                satz, zeilen = z[3:].strip(), []
            elif z.startswith("| ") and z[2].isdigit():
                zeilen.append([x.strip() for x in z.strip("|").split("|")])
        aus()


main()
