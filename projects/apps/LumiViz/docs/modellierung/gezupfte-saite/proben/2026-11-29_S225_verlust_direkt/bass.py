"""Die Eintraege der Tafel (zupf_umlauf.json) des Cembalos T29-T41 als Zeilen wie h_*.txt, Glied am Grundton gestimmt."""
import sys, json, re
D0 = sys.argv[1]; sys.argv = ["x", D0, "c", "3", "29"]
exec(open(D0 + "/wc.py", encoding="utf8").read().split("sch = sys.argv[3]")[0])
J = json.load(open("C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/projects/apps/LumiViz/tests/common/TestSupport/werte/zupf_umlauf.json", encoding="utf8"))
cent = {}
for z in open(sys.argv[1] + "/../tasks/bq5xf4bff.output", encoding="utf8", errors="replace"):
    m = re.match(r"harpsichord T(\d+): .*haelt ([\d.]+) Cent ([\d.]+) %", z)
    if m: cent[int(m[1])] = (float(m[2]), float(m[3]))
aus = open(D0 + "/c_b.txt", "w")
for e in J["instruments"]["harpsichord"]["loopFilterTable"]:
    t = e["key"]
    if t > 41: continue
    sa, la = [(a[0], b[0]) for a, b in [bz.eingaben("cembalo", t, 0.0)[:2]]][0]
    v = [(s["b1"], s["b2"], s["a1"], s["a2"]) for s in e["lossSections"]]; q = [(b["radius"], b["angle"]) for b in e["biquads"]]
    # Grundton: Re kL = pi
    f = np.linspace(20, 120, 400001); k, _ = orig(sa, la, 2 * np.pi * f.astype(complex)) if False else (None, None)
    lo, hi = 20.0, 120.0
    kk = lambda x: orig(sa, la, w)[0]
    k0 = orig(sa, la, w)[0].real * la; fw = np.abs(w.real) / 2 / np.pi
    f1 = float(np.interp(np.pi, k0[2:4000], fw[2:4000]))
    om = 2 * np.pi * f1 / FS
    def phase(N, d):
        tt = dict(g=e["lossGain"], v=np.array(v), q=np.array(q), ordnung=e["order"], D=d, N=N)
        return np.angle(antwort(tt, np.array([om]))[0])   # soll 0 (2 pi)
    # Verzug ohne Glied, dann N und D
    tt = dict(g=e["lossGain"], v=np.array(v), q=np.array(q), ordnung=1, D=1.0, N=0)
    x = np.linspace(1e-6, om, 20000); ph = -np.unwrap(np.angle(antwort(tt, x)))[-1] - om
    soll = 2 * np.pi - ph; lo_ = e["order"] - 0.5
    N = int(np.floor(soll / om - lo_)); d = soll / om - N
    for _ in range(20):
        p0 = phase(N, d); d += p0 / om
    aus.write(" ".join(map(str, [t, 1, cent[t][0], cent[t][1], e["order"], 0, repr(float(d)), N, repr(e["lossGain"]), len(v)] + [repr(x) for s in v for x in s] + [len(q)] + [repr(x) for s in q for x in s])) + "\n")
    print(t, f1, N, d, phase(N, d), len(q), flush=True)
