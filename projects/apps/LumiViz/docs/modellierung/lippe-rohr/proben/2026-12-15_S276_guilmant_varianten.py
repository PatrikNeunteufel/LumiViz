"""Schreibt Varianten des Guilmant-Loops mit gestauchten Dynamiktafeln (Faktor auf alle dB-Werte von Posaune und
Klavier, Akzent und Gabel mit), je eine Datei nur Posaune und nur Klavier.

    python varianten.py <ziel-ordner> <faktor,...>
"""
import json
import sys
from pathlib import Path

LOOP = Path("C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/asset/loop")
sys.path.insert(0, str(LOOP))
import ganzes_stueck  # noqa: E402
import make_ganze_stuecke as m  # noqa: E402

ziel = Path(sys.argv[1])
ziel.mkdir(parents=True, exist_ok=True)
alt_posaune = {k: dict(v) for k, v in m.STUFEN_POSAUNE.items()}
alt_klavier = dict(m.NOCTURNE_STUFEN)
alt_akzent = m.NOCTURNE_AKZENT_DB
satz_alt = ganzes_stueck.Satz.__init__

for faktor in (float(f) for f in sys.argv[2].split(",")):
    for k, v in alt_posaune.items():
        m.STUFEN_POSAUNE[k] = {z: db * faktor for z, db in v.items()}
    m.NOCTURNE_STUFEN.clear()
    m.NOCTURNE_STUFEN.update({z: db * faktor for z, db in alt_klavier.items()})
    m.NOCTURNE_AKZENT_DB = alt_akzent * faktor
    d = m.guilmant_demo()
    for name, an in (("posaune", "Trombone"), ("klavier", "Piano")):
        for kanal in d["channels"]:
            kanal["enabled"] = kanal["name"] == an
        d.setdefault("tempo", [])
        (ziel / f"f{faktor:.2f}_{name}.lvloop").write_text(m.als_text(d), encoding="utf-8", newline="\n")
print("geschrieben")
