# Die Tafel bogen_umlauf.json (Archiv E:/archive/LumiViz/entfernt/S314_36-4_umlauf_bogen) als schlichten Text fuer Proben ohne Qt: dump.py <json> <ziel.txt>
import json
import pathlib
import sys

d = json.loads(pathlib.Path(sys.argv[1]).read_text(encoding="utf-8"))
z = []


def reihe(x):
    return " ".join(repr(e["value"]) for e in x)


for ins, v in d["instruments"].items():
    for s, e in zip(v["strings"], v["loopFilterTable"]):
        z.append(" ".join([s["name"], *(repr(s[k]) for k in ("openKey", "scaleLength", "tension", "mass", "bendingStiffness", "lossInner",
                                                            "lossBending", "lossAir", "positions")),
                           str(e["degree"]), str(len(e["series"])), str(len(e["lossSeries"]))]))
        z += [reihe(b[k]) for b in e["series"] for k in ("radius", "angle")]
        z.append(reihe(e["lossGainSeries"]))
        z += [reihe(b[k]) for b in e["lossSeries"] for k in ("zeroP", "zeroQ", "poleP", "poleQ")]
pathlib.Path(sys.argv[2]).write_text("\n".join(z) + "\n", encoding="utf-8")
print(len(z), "Zeilen")
