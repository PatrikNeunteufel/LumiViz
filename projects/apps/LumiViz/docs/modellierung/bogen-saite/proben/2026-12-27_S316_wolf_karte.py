# S316 (36-5): die Ausgabe von 2026-12-27_S316_wolf.cpp auswerten: <beta> <vb> <Z0> <karte.tsv> ...
# Umgebung GRENZE_N: hoechste Kraft der Auswertung (Vorgabe 3,3; Kontrabass 8, S317)
# Ein Lauf haelt den Ton, wenn der Grundton der Stegkraft ueber 80 % des Sollwerts der Helmholtz-Bewegung liegt
# (Saegezahn mit Hub 2 Z0 vb / beta, Grundton Hub / pi) und seine Huelle um weniger als 10 % schwankt. Die Zahl der
# Gleitphasen taugt nicht: am starren Steg zaehlt sie eine kurze zweite Gleitphase im sauberen Ton mit.
#   kleinste Kraft: ab hier haelt der Ton (und bei der naechsten Kraft auch)
#   Schwebung:      Kraefte bis 3,2 N, bei denen der Grundton da ist (ueber 25 %) und um mehr als 30 % schwankt
#                   (darueber wird auch der starre Steg rau)
import csv
import math
import os
import sys

beta, vb, z0 = map(float, sys.argv[1:4])
soll = 2 * z0 * vb / beta / math.pi
for datei in sys.argv[4:]:
    z = list(csv.DictReader(open(datei, encoding="utf-8"), delimiter="\t"))
    print("\n== " + datei.replace("\\", "/").split("/")[-1] + f"   Soll {soll:.3f} N")
    kraft = sorted({float(r["force"]) for r in z if float(r["force"]) <= float(os.environ.get("GRENZE_N", 3.3))})
    tasten = sorted({float(r["key"]) for r in z})
    print("kleinste Kraft N, * = Schwebung bei einer Kraft bis 3,2 N (Hz der staerksten)")
    print(f"{'Koerper':20s}" + "".join(f"{440 * 2 ** ((k - 69) / 12):9.1f}" for k in tasten))
    for b in dict.fromkeys(r["body"] for r in z):
        w = {(float(r["key"]), float(r["force"])): r for r in z if r["body"] == b}
        s = f"{b:20s}"
        for k in tasten:
            haelt = [float(w[k, f]["level"]) > 0.8 * soll and float(w[k, f]["depth"]) < 0.1 for f in kraft]
            i = next((i for i in range(len(kraft)) if haelt[i] and (i + 1 == len(kraft) or haelt[i + 1])), None)
            schweb = [(float(w[k, f]["depth"]), float(w[k, f]["rate"])) for f in kraft
                      if float(w[k, f]["level"]) > 0.25 * soll and float(w[k, f]["depth"]) > 0.3]
            t = "nie" if i is None else f"{kraft[i]:g}"
            if schweb:
                t += f"*{max(schweb)[1]:.0f}"
            s += f"{t:>9s}"
        print(s)
