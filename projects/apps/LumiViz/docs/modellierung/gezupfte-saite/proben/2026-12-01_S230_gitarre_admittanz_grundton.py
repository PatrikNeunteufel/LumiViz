"""S230, 34k-7f (GZ9 a) - Verstimmt der Koerper der Gitarre den Grundton so, wie die Messung an g34 es verlangt?

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript> <qualified_selected_impulses.mat> [<ausgabe.txt>]

GZ9 a laesst offen, ob die Verstimmung des Grundtons nahe A0 (98 Hz) und T1 (200 Hz) - im Modell rund 1,7-mal so gross
wie an der Iowa-Gitarre (Raimundo 118, eine andere) - aus dem Koerper stammt oder am Modell liegt. Geprueft an der
gemessenen Mobilitaet von g34 selbst (Mores 2021, sechs Paare Schlagort -> Aufnehmer am Steg): je Paar dieselbe Kurve aus
den Moden der Koerperdatei (Form je Mode an den sechs Saiten, Parabel durch die sechs Orte, an Schlagort und Aufnehmer
ausgewertet; auf der Geraden w - 3i wie das Fenster der Messung, ohne Restterme). Verglichen wird, was die Saite am
Grundton verstimmt: -1200 / ln 2 * Im(Z0 Y) / pi in Cent (R_b = (Z0 Y - 1) / (Z0 Y + 1), kleine Z0 Y), mit dem
Wellenwiderstand der Saite 5 (T 73,9 N, m 3,61 g/m), Mittel der sechs Paare; dazu Re Y (das Abklingen).
"""
import importlib.util
import json
import pathlib
import sys

import numpy as np
import scipy.io as sio

ROOT = pathlib.Path.cwd()
spec = importlib.util.spec_from_file_location("mg", ROOT / "asset/loop/instrument_bodies/make_gitarre.py")
mg = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mg)

roh = sio.loadmat(sys.argv[1])["qualified_selected_impulses"][mg.GITARRE - 1]
koerper = json.loads((ROOT / "asset/loop/instrument_bodies/classical_guitar.lvinstbody").read_text(encoding="utf-8"))
daten = {ort: roh[o * mg.FS:(o + 1) * mg.FS, :] for o, ort in enumerate(mg.ORTE)}
aus = [__doc__.splitlines()[0]]


def sage(z):
    print(z, flush=True)
    aus.append(z)


hz, H = mg.frfs(daten)
w = 2 * np.pi * hz
s0 = mg.FENSTER_S
wk = w - 1j * s0
mob = np.array([H[p] / (1j * wk) for p in mg.PAARE])

x = np.array(mg.X_SAITEN)
moden = koerper["modes"]
f = np.array([m["f"] for m in moden])
eta = np.array([m["eta"] for m in moden])
senk = np.array([np.array(m["bridge"]) * np.cos(np.radians(m.get("bridgeAngle", 0.0))) for m in moden])
A = np.stack([np.ones(6), x, x * x], axis=1)
q = np.linalg.lstsq(A, senk.T, rcond=None)[0].T
phi = lambda xx: q @ np.array([1.0, xx, xx * xx])
Z0 = np.sqrt(73.9 * 3.61e-3)
sel = (hz >= 75) & (hz <= 270)
modell = []
for ort, aufn in mg.PAARE:
    g = phi(mg.X_SCHLAG[ort]) * phi(mg.X_AUFN[aufn])
    wn = 2 * np.pi * f
    Y = np.zeros(sel.sum(), complex)
    for k in range(len(f)):
        Y += g[k] * 1j * wk[sel] / (wn[k] ** 2 - wk[sel] ** 2 + 1j * eta[k] * wn[k] * wk[sel])
    modell.append(Y)
modell = np.array(modell)
mess = mob[:, sel]
h = hz[sel]
cent = lambda Y: -1200 / np.log(2) * np.imag(Z0 * Y) / np.pi
cm, cs = cent(mess).mean(axis=0), cent(modell).mean(axis=0)
rm, rs = np.real(mess).mean(axis=0), np.real(modell).mean(axis=0)
sage("Hz     Verstimmung des Grundtons (Saite 5, Cent): gemessen  Modell | Re Y (1e-3 m/s/N): gemessen  Modell")
for hzz in list(range(80, 130, 4)) + list(range(140, 180, 10)) + list(range(180, 240, 4)) + [250, 260]:
    i = int(np.argmin(np.abs(h - hzz)))
    sage(f"{h[i]:5.0f} {cm[i]:20.1f} {cs[i]:8.1f} | {1e3 * rm[i]:10.2f} {1e3 * rs[i]:8.2f}")
for von, bis in ((85, 115), (180, 225)):
    b = (h >= von) & (h <= bis)
    sage(f"{von}-{bis} Hz: Spanne der Verstimmung gemessen {cm[b].min():.1f} ... {cm[b].max():.1f}, Modell {cs[b].min():.1f} ... {cs[b].max():.1f} Cent; "
         f"Verhaeltnis der Spannen {np.ptp(cs[b]) / np.ptp(cm[b]):.2f}; rms des Unterschieds {np.sqrt(np.mean((cs[b] - cm[b]) ** 2)):.1f} Cent")
if len(sys.argv) > 2:
    pathlib.Path(sys.argv[2]).write_text("\n".join(aus) + "\n", encoding="utf-8")
