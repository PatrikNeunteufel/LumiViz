"""S225, GH1 c - Cembalo 36 / 60 / 84 an 16 Hoerorten in 2,06 m (KQ36 a, Leistungsmittel): der Kern gegen den Bezug und der Bezug gegen
sich selbst, um -2 ... +2 Cent verstimmt. Pruefkoerper: `2026-11-19_S207_viele_orte_plan.py harpsichord <ordner>`, dann
InstrumentBodyTool <plan> --to 5000; die Kraft des Kerns: `LUMIVIZ_34K7D4_KRAFT=<ordner>` im Fall 34k-7d-4 Hoerort und Lautheit.

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript> <ordner des pruefkoerpers> <ordner der kraft>
"""
import importlib.util, pathlib, sys
import numpy as np
ROOT = pathlib.Path.cwd()
P = ROOT / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("l", P / "2026-11-28_S225_cembalo_lautheit.py")
cl = importlib.util.module_from_spec(spec); spec.loader.exec_module(cl)
bz, ps = cl.bz, cl.ps
KOERPER, KRAFT = (pathlib.Path(x) for x in sys.argv[1:3])
w = ps.frequenzen()
alt = ps.KOERPER
def verst(ins, taste, stufe, c):
    o = bz.eingaben
    def v(*a):
        t = list(o(*a)); t[1] = [L * 2 ** (-c / 1200) for L in t[1]]; return tuple(t)
    bz.eingaben = v
    try: return cl.bezugskraft(ins, taste, stufe, w)[0]
    finally: bz.eingaben = o
for name, ins, taste, stufe in bz.faelle():
    if ins != "cembalo": continue
    fb = verst(ins, taste, stufe, 0)
    ps.KOERPER = KOERPER
    kp = ps.lade_koerper("harpsichord")
    _, H, _ = ps.koerper_kurven2(kp, kp["tasten"].index(taste), w, ps.richtung_von(kp))
    ps.KOERPER = alt
    H = H[:, 1:]  # ohne den bisherigen Hoerort
    def mass(k):
        l, a = [], []
        for i in range(H.shape[1]):
            p = cl.druck(k, H[:, i:i + 1])
            e = lambda x, y: np.mean(p[int(x * ps.FS):int(y * ps.FS)] ** 2)
            l.append(10 ** (ps.momentary_max(p) / 10)); a.append((e(1, 2), e(ps.VORLAUF, ps.VORLAUF + .4)))
        a = np.mean(a, axis=0)
        return 10 * np.log10(np.mean(l)), 10 * np.log10(a[0] / a[1])
    lb, ab = mass(fb)
    fk = np.fromfile(KRAFT / f"{name}.f64"); n = min(len(fk), len(fb))
    l, a = mass(fk[:n])
    print(f"{name}: {H.shape[1]} Orte, Kern-Bezug Lautheit {l - lb:+.4f} LU, Abfall {a - ab:+.3f} dB", flush=True)
    for c in (-2, -1, 1, 2):
        l, a = mass(verst(ins, taste, stufe, c))
        print(f"    Bezug {c:+d} Cent: {l - lb:+.3f} LU, Abfall {a - ab:+.3f} dB", flush=True)
