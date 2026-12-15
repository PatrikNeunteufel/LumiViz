"""Schreibt den Kuehreihen-Loop dreimal, je nur ein Kanal an (Alphorn, Gitarre, Klavier), alle Kanaele 0 dB,
Lautstaerke 0,125 (der Limiter greift dann nicht), damit die Mischung aus den getrennten WAVs gerechnet werden kann
(wie S276 / S277 am Guilmant und am Arban).

    python kuehreihen_varianten.py <ziel-ordner>
"""
import sys
from pathlib import Path

LOOP = Path("C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/asset/loop")
sys.path.insert(0, str(LOOP))
import make_ganze_stuecke as m  # noqa: E402

ziel = Path(sys.argv[1])
ziel.mkdir(parents=True, exist_ok=True)
m.KUEH_ALPHORN_DB = 0.0
m.KUEH_GITARRE_DB = 0.0
m.KUEH_LAUTSTAERKE = 0.125
d = m.kuehreihen_demo()
for name, an in (("alphorn", "Alphorn"), ("gitarre", "Guitar"), ("klavier", "Piano")):
    for kanal in d["channels"]:
        kanal["enabled"] = kanal["name"] == an
    (ziel / f"{name}.lvloop").write_text(m.als_text(d), encoding="utf-8", newline="\n")
print("geschrieben")
