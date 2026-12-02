"""S231: wie stark haengt Teilton 11 von laute_39 im Bezug S222 an Zehntel-Cent und an der Zupfstelle? Vom Projekt-Root."""
import importlib.util, json, pathlib
P = pathlib.Path.cwd() / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("bezug", P / "2026-11-26_S222_bezug_zupf.py")
bz = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bz)
ps = bz.ps
koerper = bz.KOERPER["laute"]
kp = ps.lade_koerper(koerper)
roh = json.loads((ps.KOERPER / f"{koerper}.lvinstbody").read_text(encoding="utf-8"))
w = ps.frequenzen()
original = bz.eingaben


def variante(cent=0.0, dx=0.0):
    def e(instrument, taste, stufe):
        r = list(original(instrument, taste, stufe))
        r[1] = [L * 2 ** ((cent if i % 2 else -cent) / 1200) for i, L in enumerate(r[1])]
        r[3] += dx
        return tuple(r)
    return e


for titel, cent, dx in (("genau", 0.0, 0.0), ("+-0,15 Cent", 0.15, 0.0), ("-+0,15 Cent", -0.15, 0.0),
                        ("Zupfstelle +1 mm", 0.0, 0.001), ("Zupfstelle -1 mm", 0.0, -0.001)):
    bz.eingaben = variante(cent, dx)
    aus = []
    bz.rechne("laute_39", "laute", 39, 0.0, kp, roh, w, aus)
    tt = {int(z.split()[1]): z.split()[2:] for z in aus if z.startswith("teilton")}
    st = max(float(v[1]) for v in tt.values())
    print(f"{titel:18s}: Teilton 11 {float(tt[11][0]):8.2f} Hz {float(tt[11][1]) - st:7.2f} dB | Teilton 10 {float(tt[10][1]) - st:7.2f} dB | 12 {float(tt[12][1]) - st:7.2f} dB", flush=True)
