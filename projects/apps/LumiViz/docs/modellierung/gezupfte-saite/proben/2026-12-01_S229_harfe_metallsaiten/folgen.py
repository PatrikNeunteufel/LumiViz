"""Folgen: Lautheit, Nachklang (bis -60 dB der langsamsten Grundtoene) an Harfe mit Mitschwingen; heute gegen Kandidat."""
import importlib.util, math, os, pathlib, sys
import numpy as np
os.chdir(pathlib.Path(__file__).resolve().parents[8])
P = pathlib.Path.cwd() / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
sys.argv = sys.argv[:1]
s = importlib.util.spec_from_file_location("frei", P / "2026-11-30_S227_freie_saiten.py")
fr = importlib.util.module_from_spec(s)
s.loader.exec_module(fr)
ps, dg = fr.ps, fr.dg
alt = ps.saite_wellen
w = ps.frequenzen()
print("dt", 1 / (len(w) and 48000), "Fenster s:", len(w), flush=True)
KAND = {"heute": (5e-5, 1.1, 2e-2), "eta_A 0,2; 2,5e-5; 1,2e-2": (2.5e-5, 0.2, 1.2e-2), "frei 0,4; 0; 1,2e-2": (0.0, 0.4, 1.2e-2)}
for name in ("harfe_36", "harfe_40", "harfe_48", "harfe_72"):
    for k, v in KAND.items():
        f0 = dg.fall
        def fall(n, _f=f0):
            koerper, saiten, *rest = _f(n)
            neu = []
            for sa, L, t in saiten:
                if v is not None and "etaA" in sa:
                    sa = dict(sa, etaF=v[0], etaA=v[1], etaB=v[2])
                neu.append((sa, L, t))
            return (koerper, neu, *rest)
        dg.fall = fall
        try:
            pg, pf, n = fr.rechne(name, w)
        finally:
            dg.fall = f0
        p = pg + pf
        laut = [ps.momentary_max(p)]
        bez = ps.rms_db(p, ps.VORLAUF, ps.VORLAUF + 0.4)
        print(f"{name} {k:24s} frei {n:2d}  Lautheit {np.mean(laut):7.2f}  0-0,4 s {bez:7.2f} dB; gegen Anfang 1-2 s {ps.rms_db(p, 1, 2) - bez:+.1f}, 2-3 s {ps.rms_db(p, 2, 3) - bez:+.1f}; "
              f"freie Saiten 0,5 s {ps.rms_db(pf, .5, .6) - bez:+.1f}, 3 s {ps.rms_db(pf, 3, 3.1) - bez:+.1f}", flush=True)
