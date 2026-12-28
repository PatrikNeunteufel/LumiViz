"""S317, 36-5: der gebaute Kontrabass: Modenliste fuer das Wolfton-Programm, Vorzeichen der Abstrahlung, Abklingen gegen Iowa pizz.

Aufruf: python -X utf8 -B <diese Datei> <double_bass.lvinstbody> <modenliste.txt>
"""
import importlib.util
import json
import pathlib
import sys

body, target = sys.argv[1:3]
spec = importlib.util.spec_from_file_location("optionen", pathlib.Path(__file__).with_name("2026-12-28_S317_bass_optionen.py"))
o = importlib.util.module_from_spec(spec)
sys.argv = ["", "."]
spec.loader.exec_module(o)
import numpy as np  # noqa: E402

k = json.load(open(body, encoding="utf-8"))
modes = [m for m in k["modes"] if m["f"] > 30]
t = np.array([[m["f"], 1 / m["eta"], 1 / m["bridge"][0] ** 2] for m in modes])
np.savetxt(target, t)
r = np.array([m["radiation"] for m in modes])                      # Mode x Hoerort x (Re, Im)
low = t[:, 0] < 340
print(f"{len(k['modes'])} Moden; unter 340 Hz reell: {bool(np.all(r[low, :, 1] == 0))}, an beiden Orten gleich: {bool(np.all(r[low, 0] == r[low, 1]))}")
print("Abklingen gegen Iowa pizz. (Rechnung / Messung):", o.decay((t[:, 0], np.pi * t[:, 0] / t[:, 1], 1 / np.sqrt(t[:, 2]))))
