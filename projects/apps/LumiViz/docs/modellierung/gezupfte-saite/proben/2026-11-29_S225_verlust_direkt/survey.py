import importlib.util, json, pathlib, sys
import numpy as np
P = pathlib.Path("C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben")
spec = importlib.util.spec_from_file_location("bz", P / "2026-11-26_S222_bezug_zupf.py")
bz = importlib.util.module_from_spec(spec); spec.loader.exec_module(bz); ps = bz.ps
d = json.load(open("C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/projects/apps/LumiViz/tests/common/TestSupport/werte/zupf_umlauf.json", encoding="utf-8"))["instruments"]
w_ = lambda l: np.array([x["value"] for x in l])
def antwort(b, a, f, fs):
    z = np.exp(-2j * np.pi * np.asarray(f) / fs)
    return np.polyval(b[::-1], z) / np.polyval(a[::-1], z)
def teile(sa, L):
    n = np.arange(1, 2000); q = n * np.pi / L
    f = np.sqrt((sa["T"] * q * q + sa["EI"] * q**4) / sa["m"]) / 2 / np.pi
    f = f[f <= 20000]
    k, _ = bz.WELLEN_OHNE_DISPERSION(sa, 2 * np.pi * f.astype(complex))
    lg = 2 * k.imag * L            # ln|E|
    q = np.sqrt((-sa["T"] + np.sqrt(sa["T"]**2 + 4*sa["EI"]*sa["m"]*(2*np.pi*f)**2)) / (2*sa["EI"])) if sa["EI"] > 0 else None
    k2 = np.sqrt(sa["m"]/sa["T"])*2*np.pi*f if q is None else q
    vg = (sa["T"]*k2 + 2*sa["EI"]*k2**3) / (sa["m"] * 2*np.pi*f)
    return f, lg, -lg * vg / (2 * L)
def eintraege():
    """(name, sa, Laenge, b, a, fs, u)"""
    for inst, kurz in (("classical_guitar","gitarre"),("lute","laute"),("oud","oud"),("concert_harp","harfe"),("harpsichord","cembalo")):
        for e in d[inst]["loopFilterTable"]:
            fs = e.get("rate", 48000)
            if e["key"] >= 0:
                try:
                    if kurz == "harfe": r = ps.harfe_taste(e["key"])
                    else: r = ps.cembalo_taste(e["key"])
                except Exception as x: continue
                if r is None: continue
                yield f"{kurz} {e['key']}", r[0], r[1], w_(e["loss"][0]["b"]), w_(e["loss"][0]["a"]), fs, 0.0
            else:
                if kurz == "gitarre": sa, M = dict(ps.GITARRE[e["course"]]), ps.MENSUR
                else:
                    ch, M, _ = ps.choere(kurz); sa = ch[e["course"]][1][e["string"]]
                for i, l in enumerate(e["loss"]):
                    u = l.get("position", l.get("at", i / 2))
                    yield f"{kurz} {e['course']+1}.{e['string']+1}", sa, M * 2 ** (-u / 12), w_(l["b"]), w_(l["a"]), fs, u
if __name__ == "__main__":
    print("keys loss:", list(d["lute"]["loopFilterTable"][1]["loss"][1]))
    from collections import OrderedDict
    G = OrderedDict()
    for n, sa, L, b, a, fs, u in eintraege():
        f, lg, sg = teile(sa, L)
        e = 100 * (np.log(np.abs(antwort(b, a, f, fs))) / lg - 1)
        z = sg <= 100
        if z.sum() == 0: z[0] = True
        G.setdefault(n, []).append((u, e[0], np.abs(e[z]).max(), int(np.argmax(np.abs(e) * z)) + 1, np.sqrt(np.mean(e[z]**2)), int(z.sum()), len(f), np.abs(e[:6][z[:6]]).max(), max(np.abs(np.log(np.abs(antwort(b,a,np.linspace(0,fs/2,4097),fs)))).max()*0, np.abs(antwort(b,a,np.linspace(0,fs/2,4097),fs)).max())))
    for n, l in G.items():
        x = max(l, key=lambda t: t[2]); y = l[0]
        print(f"{n:14} leer: T1 {y[1]:+6.2f} %  groesster {y[2]:5.1f} (n={y[3]}) rms {y[4]:4.1f}  zaehlend {y[5]}/{y[6]}  max|H| {y[8]:.6f} | schlechteste Lage {x[0]}: groesster {x[2]:5.1f} (n={x[3]}) rms {x[4]:4.1f} | T1 ueber alle {min(t[1] for t in l):+5.1f}..{max(t[1] for t in l):+5.1f}")
