"""S231, EK1 a — die Harfenfaelle des Bezugs Mitschwingen (S227, Pedale in der Mitte) durch die Rechnung aus
`2026-11-30_S228_pedale_einklang.py`: genau / mit dem Filter der Tafel / um +-0,15 Cent verstimmt. Befund: an harfe_72 liegen
die Punkte 36 und 84 spaet mit dem Filter +0,79 / -0,86 dB neben genau — der Kern traf dieselben Zahlen (+0,788 / -0,864).
Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript>; Ausgabe in `2026-12-02_S231_harfe_einklang.txt`."""
import importlib.util, pathlib
P = pathlib.Path.cwd() / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("einklang", P / "2026-11-30_S228_pedale_einklang.py")
ek = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ek)
pe = ek.pe
for name, taste in (("harfe_72", 72), ("harfe_48", 48), ("harfe_36", 36)):
    pe.FAELLE[name] = (taste, (0, 0, 0, 0, 0, 0, 0))
    sa_pe = [t for _, _, t in pe.fall(name)[1]]
    sa_dg = [t for _, _, t in ek.bm.dg.fall(name)[1]]
    print(name, "Stegpunkte gleich wie S227:", sa_pe == sa_dg, sa_pe)
    w = ek.ps.frequenzen()
    g, f, v = (ek.rechne(name, w, a) for a in ("genau", "filter", "verstimmt"))
    for a, b, c in zip(g, f, v):
        print(f"  {a[0]:4d}: {a[1]:7.2f} / {a[2]:7.2f} | filter {b[1] - a[1]:+.3f} / {b[2] - a[2]:+.3f} | verstimmt {c[1] - a[1]:+.3f} / {c[2] - a[2]:+.3f}", flush=True)
