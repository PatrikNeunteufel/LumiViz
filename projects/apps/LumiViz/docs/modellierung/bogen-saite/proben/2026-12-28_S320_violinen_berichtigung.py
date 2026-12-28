"""S320 (BO25 a): Brauchen die drei Violinen dieselbe Berichtigung der Abstrahlung?

Der Sollverlauf je Band (Mitte der Sammlungen im ff minus gerechnete Stegkraft) haengt nicht am Koerper. Jeder Koerper wird an denselben
Teiltoenen beschrieben wie `violin_stoppani` in 2026-12-28_S319_abstrahlung_aus_stegkraft.py; der Unterschied ist, was ihm fehlt.
Zwei Bezuege: das Mittel der Baender 350 Hz bis 1,4 kHz (wie S319) und, zum Vergleich der Koerper, dasselbe ohne die Baender unter 350 Hz.

    python 2026-12-28_S320_violinen_berichtigung.py <voll_arco.tsv des Kerns> <double_bass.lvinstbody>
"""
import importlib.util
import math
import os
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("s", HERE / "2026-12-28_S319_abstrahlung_aus_stegkraft.py")
s = importlib.util.module_from_spec(spec)
sys.stdout, out = open(os.devnull, "w"), sys.stdout
spec.loader.exec_module(s)
sys.stdout = out
z, ref = s.z, s.REF["violin"]
have = {(c["saite"], c["midi"], c["staerke"]): c for c in z.core if c["instrument"] == "violin"}
notes = [n for n in z.rec if n["instrument"] == "violin" and n["staerke"] != "soft" and (n["saite"], n["midi"], n["staerke"]) in have]
target = np.array(s.result["violin"]["mean"])
print(f"{'Band ab Hz':30s}" + "".join(f"{x:6d}" for x in s.EDGES[:-1]))
print(f"{'Soll':30s}" + s.text(target))
missing = {}
for name in ("stoppani", "levaggi", "klimke"):
    body = z.Body(z.BODIES / f"violin_{name}.lvinstbody")
    rows = []
    for i, n in enumerate(notes):
        f = n["f0"] * np.arange(1, 31)
        c = have[n["saite"], n["midi"], n["staerke"]]
        t = 10 * np.log10(np.mean(10 ** (body.level(c["f0"] * np.arange(1, 31)) / 10), axis=1))
        core = c["h"]
        rows += [(i, f[k], t[k]) for k in range(30) if math.isfinite(n["h"][k]) and math.isfinite(core[k]) and s.EDGES[0] <= f[k] < s.EDGES[-1]]
    built = s.fit(rows, ref)
    missing[name] = target - built
    print(f"{name + ': Koerper':30s}" + s.text(built))
    print(f"{name + ': fehlt':30s}" + s.text(missing[name]))
high = s.EDGES[:-1] >= 350
for name in ("levaggi", "klimke"):
    d = (missing[name] - missing["stoppani"])[high]
    left = missing[name][high]
    print(f"{name}: Unterschied der Berichtigung zu stoppani ab 350 Hz: rms {np.sqrt(np.mean(d ** 2)):.1f} dB, groesster {np.abs(d).max():.1f} dB; "
          f"Rest je Band: ohne Berichtigung rms {np.sqrt(np.mean((left - left.mean()) ** 2)):.1f}, mit der von stoppani {np.sqrt(np.mean((d - d.mean()) ** 2)):.1f}")
