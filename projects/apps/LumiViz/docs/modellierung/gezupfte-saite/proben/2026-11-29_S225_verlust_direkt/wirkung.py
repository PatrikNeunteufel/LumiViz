"""Wirkung des Verlustfilters am Ton: |E| im Bezug durch |H| ersetzt (Phase genau), heute und direkt angepasst."""
import os, json, pickle, importlib.util
import numpy as np
S = os.path.dirname(os.path.abspath(__file__))
sp = importlib.util.spec_from_file_location("gebunden2", os.path.join(S, "gebunden2.py")); gb = importlib.util.module_from_spec(sp); sp.loader.exec_module(gb)
sv = gb.sv; bz = sv.bz; ps = bz.ps
neu = {}
for e in pickle.load(open(os.path.join(S, "gebunden.pkl"), "rb")):
    if e[1] == "sos" and e[2] is None: neu[e[0]] = e[6]
for e in pickle.load(open(os.path.join(S, "gebunden2_0.3.pkl"), "rb")): neu[e[0]] = e[6]
alt, umax = {}, {}
for n, sa, L, b, a, fs, u in sv.eintraege():
    alt.setdefault(n, {})[u] = (b, a, fs); umax[n] = max(umax.get(n, 0), u)
def lnH(art, name, u, f):
    if art == "heute":
        d = alt[name]; us = sorted(d)
        if len(us) == 1: b, a, fs = d[us[0]]
        else:
            i = min(max(int(np.searchsorted(us, u, "right")) - 1, 0), len(us) - 2); t = (u - us[i]) / (us[i+1] - us[i])
            p, q = d[us[i]], d[us[i+1]]; N = max(len(p[0]), len(q[0])); pad = lambda x: np.pad(x, (0, N - len(x)))
            b, a, fs = (1-t) * pad(p[0]) + t * pad(q[0]), (1-t) * pad(p[1]) + t * pad(q[1]), p[2]
        return np.log(np.abs(sv.antwort(b, a, f, fs)))
    C = neu[name]; x = u / umax[name] if umax[name] else 0
    q = C if C.ndim == 1 else C @ np.array([1, x, x*x, x**3])
    return np.concatenate([gb.lnH("sos", q, np.exp(-2j*np.pi*fb/96000)) for fb in np.array_split(f, 40)])
w = ps.frequenzen(); fw = np.maximum(np.abs(w.real) / 2 / np.pi, 1.0)
orig = bz.wellen_kausal
aktiv = {}
def wellen(sa, L, w_):
    k, z0 = orig(sa, L, w_)
    s = aktiv.get((sa["T"], sa["m"], round(L, 9)))
    if s is not None: k = k + 1j * s / (2 * L)
    return k, z0
def ton(inst, taste, stufe, art, geladen={}):
    if inst not in geladen:
        ko = bz.KOERPER[inst]; geladen[inst] = (ps.lade_koerper(ko), json.loads((ps.KOERPER / f"{ko}.lvinstbody").read_text(encoding="utf-8")))
    kp, roh = geladen[inst]
    saiten, laengen, stt, xp, d, winkel, breite, tempo, neig = bz.eingaben(inst, taste, stufe)
    aktiv.clear()
    if art != "bezug":
        for i, (sa, L) in enumerate(zip(saiten, laengen)):
            if inst in ("harfe", "cembalo"): name, u = f"{inst} {taste}", 0.0
            elif inst == "gitarre":
                s = max(j for j, x in enumerate(ps.GITARRE) if x["taste"] <= taste); name, u = f"gitarre {s+1}.1", float(taste - ps.GITARRE[s]["taste"])
            else:
                ch = ps.choere(inst)[0]; c = max(j for j, (t, _) in enumerate(ch) if t <= taste); u = float(taste - ch[c][0])
                name = f"{inst} {c+1}.{i+1}"
                if name not in alt: name = f"{inst} {c+1}.1"
            lg = 2 * L * bz.WELLEN_OHNE_DISPERSION(sa, 2 * np.pi * fw.astype(complex))[0].imag
            aktiv[(sa["T"], sa["m"], round(L, 9))] = lnH(art, name, u, fw) - lg
            aktiv[(sa["T"], sa["m"], round(L, 9))] = -aktiv[(sa["T"], sa["m"], round(L, 9))] * -1.0
    pkt = kp["tasten"].index(stt); dat = len(roh["modes"]); tan = ps.richtung_von(kp)
    nur = {"f": kp["f"][:dat], "eta": kp["eta"][:dat], "steg": kp["steg"][:dat], "G": kp["G"][:dat]}
    S_ = len(saiten); Y, _ = ps.koerper_matrix(nur, w, tan[:dat], [pkt] * S_)
    _, phi2 = bz.daempfer(roh["statistical"], pkt); wn = 2 * np.pi * bz.DAEMPFER_MITTEN
    yd = (1j * w[:, None] / (wn[None] ** 2 - w[:, None] ** 2 + 1j * bz.DAEMPFER_ETA * wn[None] * w[:, None])) @ phi2
    for i in range(S_):
        for j in range(S_): Y[:, 2*i, 2*j] += yd
    bz.wellen_kausal = wellen
    F = bz.stegkraft(saiten, laengen, xp, d, winkel, breite, tempo, neig, Y, w, kipp=bz.KIPP[inst])[:, 0::2].sum(axis=1)
    bz.wellen_kausal = orig
    Hg = bz.glatte_abstrahlung(ps.koerper_kurven2(kp, pkt, w, tan)[1], w)
    kr = ps.zeit(F[:, None])[:, 0]; p = ps.zeit(F[:, None] * Hg)
    tt = bz.kd.teiltoene(kr, 440.0 * 2 ** ((taste - 69) / 12))
    v = ps.VORLAUF
    return ps.momentary_max(p), ps.rms_db(p, 1, 2) - ps.rms_db(p, v, v + .4), ps.rms_db(p, 2, 3) - ps.rms_db(p, v, v + .4), tt
liste = [(i, t, s) for _, i, t, s in bz.faelle()] + [("gitarre", 50, 0.0), ("laute", 43, 0.0), ("laute", 39, 0.0), ("harfe", 25, 0.0), ("harfe", 45, 0.0), ("harfe", 48, 0.0), ("cembalo", 29, 0.0)]
print("Ton gegen den Bezug (geglaettet): Lautheit LU, 1-2 s und 2-3 s gegen 0-0,4 s dB, groesster spaeter Pegel der Teiltoene 1-12 (bis 40 dB unter frueh) dB: heute -> direkt angepasst")
for inst, taste, st in liste:
    try:
        r = {a: ton(inst, taste, st, a) for a in ("bezug", "heute", "neu")}
    except Exception as x:
        print(inst, taste, "ausgelassen:", repr(x)); continue
    o = []
    for a in ("heute", "neu"):
        B, A = r["bezug"], r[a]
        sp_ = max([abs(x[2] - y[2]) for x, y in zip(A[3], B[3]) if y[2] > y[1] - 40] or [0])
        o.append(f"{A[0]-B[0]:+.3f} LU {A[1]-B[1]:+.3f} / {A[2]-B[2]:+.3f} dB, Teilton {sp_:.2f} dB")
    print(f"{inst} {taste} {st:+.0f}: {o[0]}  ->  {o[1]}", flush=True)
