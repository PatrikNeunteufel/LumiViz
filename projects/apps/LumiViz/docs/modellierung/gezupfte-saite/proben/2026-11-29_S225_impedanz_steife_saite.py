"""S225, offene Frage aus ZT1 a - Impedanz und Quelle der steifen Saite am Steg (gelenkig: y'' = 0), x = EI k^2 / T, zalt = T k / w:
F = 2 Zr v+ - Z u, v- = u - v+, Zr = zalt (1 + x)^2 / (1 + 2 x), Z = Zr + i zalt x^1,5 sqrt(1 + x) / (1 + 2 x) (Nahfeld),
Quelle f / (2 zalt (1 + x)); die Kraft am starren Steg ist f (1 + x) / (1 + 2 x) = f v_ph / v_g. Teil 1 gegen das direkte
Randwertproblem, Teil 2 an den 17 Faellen. Arten: alt = Bezug vor ZI1 a (`steif="tk"`), schub = m w / k ueberall, genau, kern = festes z0 am Steg und
genaue Quelle, nur_steg = genaue Impedanz, Kraft am starren Steg wie heute; +Finger = Fingerbreite mit k statt w / c.

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript>
"""
import importlib.util, json, pathlib, sys
import numpy as np
P = pathlib.Path(__file__).parent
spec = importlib.util.spec_from_file_location("bz", P / "2026-11-26_S222_bezug_zupf.py")
bz = importlib.util.module_from_spec(spec); spec.loader.exec_module(bz)
ps = bz.ps

def x_von(sa, L, w):
    pT, pE, _ = bz.kausal_angepasst(sa, L)
    T, EI = sa["T"] * pT, sa["EI"] * pE
    k = bz.verlustfrei(T, sa["m"], EI, w)
    return EI * k * k / T

# ---- 1. Gegenprobe ohne Verlust: direktes Randwertproblem gegen die Streuform
def direkt(T, m, EI, L, xp, Yb, w):
    """F am Steg (x=0) je Kraft 1 bei xp; Steg: y = YF/(iw), y''=0; Sattel y=y''=0. 8 Unbekannte."""
    k = bz.verlustfrei(T, m, EI, w); kap = np.sqrt(k * k + T / EI)
    e = np.array([1j * k, -1j * k, -kap, kap])
    anker = np.array([0, 0, 0, 0])
    def zeile(x, o, a, b):  # o-te Ableitung, Fundamentalloesungen auf [a, b] beschraenkt
        off = np.array([a, a, a, b])
        return e ** o * np.exp(e * (x - off))
    A = np.zeros((8, 8), complex); r = np.zeros(8, complex)
    li = lambda x, o: np.concatenate([zeile(x, o, 0, xp), np.zeros(4)])
    re = lambda x, o: np.concatenate([np.zeros(4), zeile(x, o, xp, L)])
    F = T * li(0, 1) - EI * li(0, 3)
    A[0] = li(0, 0) - Yb / (1j * w) * F
    A[1] = li(0, 2)
    A[2] = re(L, 0); A[3] = re(L, 2)
    for o in range(3): A[4 + o] = li(xp, o) - re(xp, o)
    A[7] = (T * re(xp, 1) - EI * re(xp, 3)) - (T * li(xp, 1) - EI * li(xp, 3)); r[7] = -1
    d = np.max(np.abs(A), axis=1); s = np.max(np.abs(A / d[:, None]), axis=0)
    c = np.linalg.solve(A / d[:, None] / s, r / d) / s
    return F @ c

def streu(T, m, EI, L, xp, Yb, w, art):
    k = bz.verlustfrei(T, m, EI, w); x = EI * k * k / T; zalt = T * k / w
    if art == "alt": zr = z = zalt; g0 = 1 / (2 * zalt)
    elif art == "schub": zr = z = m * w / k; g0 = 1 / (2 * z)
    else:
        zr = zalt * (1 + x) ** 2 / (1 + 2 * x)
        z = zr + 1j * zalt * x ** 1.5 * np.sqrt(1 + x) / (1 + 2 * x)
        g0 = 1 / (2 * zalt * (1 + x))
        if art == "kern": z0 = np.sqrt(T * m); g0 = g0 * zr / z0; zr = z = z0
    g = g0 * (np.exp(-1j * k * xp) - np.exp(-1j * k * (2 * L - xp)))
    M = 2 * Yb * zr / (1 + Yb * z); E = np.exp(-2j * k * L)
    v = g / (1 + E * (M - 1))
    return 2 * zr * v - z * M * v

print("1. Direktes Randwertproblem (gelenkig, ohne Verlust) gegen die Streuform, Saite Cembalo 36, w - 2i; Fehler |F/F_direkt - 1|")
sa, Ls = bz.eingaben("cembalo", 36, 0.0)[0][0], bz.eingaben("cembalo", 36, 0.0)[1][0]
T, m, EI = sa["T"], sa["m"], sa["EI"]
xp = bz.eingaben("cembalo", 36, 0.0)[3]
rng = np.random.default_rng(1)
for yname, yf in (("starr", 0), ("Y = 0,05/z0", 0.05), ("Y = (0,3 + 0,2 i)/z0", 0.3 + 0.2j)):
    for lo, hi in ((50, 1000), (4000, 8000), (8000, 12000), (12000, 20000)):
        ws = 2 * np.pi * rng.uniform(lo, hi, 60) - 2j
        Yb = yf / np.sqrt(T * m)
        zeile = []
        for art in ("genau", "kern", "alt", "schub"):
            q = [streu(T, m, EI, Ls, xp, Yb, w, art) / direkt(T, m, EI, Ls, xp, Yb, w) for w in ws]
            zeile.append(f"{art} {np.max(np.abs(np.array(q) - 1)):.2e} ({20 * np.log10(np.median(np.abs(q))):+.2f} dB)")
        print(f"   {yname:22} {lo:5}-{hi:5} Hz: " + "  ".join(zeile))

# ---- 2. x je Fall
w = ps.frequenzen()
def stegkraft(saiten, laengen, xp, d, winkel, breite, tempo, stufe, Y, w, kipp, art, finger):
    S, n = len(saiten), len(w); a = np.radians(winkel)
    zr, z, E, g = (np.zeros((n, 2 * S), complex) for _ in range(4))
    for i, (sa, L) in enumerate(zip(saiten, laengen)):
        k, zalt = bz.wellen_kausal(sa, L, w); x = x_von(sa, L, w)
        gi = bz.quelle(sa, L, xp, d, breite, tempo, stufe, w, "impuls", kipp, steif="tk")
        if finger:
            kb = np.sqrt(x * sa["T"] / sa["EI"]) if sa["EI"] > 0 else w / np.sqrt(sa["T"] / sa["m"])
            gi = gi * np.exp((w * breite / np.sqrt(sa["T"] / sa["m"])) ** 2 - (kb * breite) ** 2)
        if art == "alt": r, q = zalt, zalt
        else:
            r = zalt * (1 + x) ** 2 / (1 + 2 * x)
            q = r + 1j * zalt * x ** 1.5 * np.sqrt(1 + x) / (1 + 2 * x)
            gi = gi / (1 + x)
            if art == "kern":  # zLang/zVerlustfrei: Faktor sqrt(1+x) auf zalt
                r2 = zalt * np.sqrt(1 + x); gi = gi * r / r2; r = q = r2
            if art == "nur_steg": gi = gi * (1 + 2 * x) / (1 + x)   # Impedanz genau, Kraft am starren Steg wie bisher
        zr[:, 2*i] = zr[:, 2*i+1] = r; z[:, 2*i] = z[:, 2*i+1] = q
        E[:, 2*i] = E[:, 2*i+1] = np.exp(-2j * k * L)
        g[:, 2*i], g[:, 2*i+1] = gi * np.cos(a), gi * np.sin(a)
    F = np.empty((n, 2 * S), complex); I = np.eye(2 * S)
    for b0 in range(0, n, 8192):
        b = slice(b0, b0 + 8192)
        M = np.linalg.solve(I[None] + Y[b] * z[b][:, None, :], 2 * Y[b] * zr[b][:, None, :])
        v = np.linalg.solve(I[None] + E[b][:, :, None] * (M - I[None]), g[b][:, :, None])[:, :, 0]
        F[b] = 2 * zr[b] * v - z[b] * (M @ v[:, :, None])[:, :, 0]
    return F

ARTEN = (("alt", False), ("genau", False), ("genau", True), ("kern", True), ("nur_steg", False))
print("\n2. Die 17 Faelle: x bei 4 / 8 / 16 kHz; je Art minus Bezug heute: Lautheit geglaettet LU, 1-2 s gegen 0-0,4 s dB, Kraft 20-20k / 4-8 / 8-12 / 12-20 kHz dB, groesster Cent, spaet dB der Teiltoene")
geladen = {}
for name, inst, taste, stufe in bz.faelle():
    if inst not in geladen:
        ko = bz.KOERPER[inst]
        geladen[inst] = (ps.lade_koerper(ko), json.loads((ps.KOERPER / f"{ko}.lvinstbody").read_text(encoding="utf-8")))
    kp, roh = geladen[inst]
    saiten, laengen, stt, xp, d, winkel, breite, tempo, neig = bz.eingaben(inst, taste, stufe)
    pkt = kp["tasten"].index(stt); dat = len(roh["modes"]); tan = ps.richtung_von(kp)
    nur = {"f": kp["f"][:dat], "eta": kp["eta"][:dat], "steg": kp["steg"][:dat], "G": kp["G"][:dat]}
    S = len(saiten); Y, _ = ps.koerper_matrix(nur, w, tan[:dat], [pkt] * S)
    _, phi2 = bz.daempfer(roh["statistical"], pkt); wn = 2 * np.pi * bz.DAEMPFER_MITTEN
    yd = (1j * w[:, None] / (wn[None] ** 2 - w[:, None] ** 2 + 1j * bz.DAEMPFER_ETA * wn[None] * w[:, None])) @ phi2
    for i in range(S):
        for j in range(S): Y[:, 2*i, 2*j] += yd
    _, Hz, _ = ps.koerper_kurven2(kp, pkt, w, tan); Hg = bz.glatte_abstrahlung(Hz, w)
    f0 = 440.0 * 2 ** ((taste - 69) / 12); v, e = ps.VORLAUF, ps.VORLAUF + 0.4
    xs = [float(np.real(x_von(saiten[0], laengen[0], np.array([2*np.pi*f + 0j]))[0])) for f in (4000., 8000., 16000.)]
    print(f"{name}: x = " + " / ".join(f"{q:.4f}" for q in xs) + f", Breite {breite*1000:.1f} mm", flush=True)
    ref = None
    for art, fi in ARTEN:
        Fz = stegkraft(saiten, laengen, xp, d, winkel, breite, tempo, neig, Y, w, bz.KIPP[inst], art, fi)[:, 0::2].sum(axis=1)
        kr = ps.zeit(Fz[:, None])[:, 0]; p = ps.zeit(Fz[:, None] * Hg); tt = bz.kd.teiltoene(kr, f0)
        o = [ps.momentary_max(p), ps.rms_db(p, 1, 2) - ps.rms_db(p, v, e), bz.band_db(kr, v, v + .4)] + [bz.band_db(kr, v, v + .4, lo, hi) for lo, hi in bz.OBEN]
        if ref is None: ref = (o, tt); continue
        n = min(len(tt), len(ref[1]))
        ct = max(abs(1200*np.log2(tt[i][0]/ref[1][i][0])) for i in range(n))
        sp = max([abs(tt[i][2]-ref[1][i][2]) for i in range(n) if ref[1][i][2] > ref[1][i][1]-60] or [0])
        print(f"   {art + (' +Finger' if fi else ''):16} " + "  ".join(f"{a-b:+.3f}" for a, b in zip(o, ref[0])) + f"  | {ct:.3f} Cent, {sp:.2f} dB", flush=True)
