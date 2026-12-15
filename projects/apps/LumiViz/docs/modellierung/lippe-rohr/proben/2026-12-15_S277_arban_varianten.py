"""Schreibt Varianten des Arban-Loops (Fantaisie brillante) mit gestauchten Dynamiktafeln (Faktor auf alle dB-Werte der
Trompete je Taste und des Klaviers, der Akzent des Klaviers mit), je eine Datei nur Trompete und nur Klavier; Kanal
0 dB, damit die Mischung danach aus den getrennten WAVs gerechnet werden kann (wie S276 am Guilmant).

    python arban_varianten.py <ziel-ordner> <faktor,...>
"""
import sys
from pathlib import Path

LOOP = Path("C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/asset/loop")
sys.path.insert(0, str(LOOP))
import make_ganze_stuecke as m  # noqa: E402

ziel = Path(sys.argv[1])
ziel.mkdir(parents=True, exist_ok=True)
m.ARBAN_TROMPETE_DB = 0.0
# Lautstaerke 0,125 (-12 dB): bei 0,5 erreicht das Klavier allein 0 dBFS und der Limiter greift schon beim Rechnen —
# die Mischung aus getrennten WAVs gilt nur ohne ihn
m.ARBAN_LAUTSTAERKE = 0.125
for faktor in (float(f) for f in sys.argv[2].split(",")):
    m.ARBAN_DYNAMIK = faktor
    d = m.arban_demo()
    for name, an in (("trompete", "Trumpet"), ("klavier", "Piano")):
        for kanal in d["channels"]:
            kanal["enabled"] = kanal["name"] == an
        (ziel / f"f{faktor:.2f}_{name}.lvloop").write_text(m.als_text(d), encoding="utf-8", newline="\n")
print("geschrieben")
