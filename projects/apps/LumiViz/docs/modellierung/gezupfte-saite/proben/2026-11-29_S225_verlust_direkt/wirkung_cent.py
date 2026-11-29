"""Wirkung der Phase des Umlauf-Filters am Ton: im Bezug der Umlauf durch Verlust, Kette und Glied ersetzt (Betrag und Phase).
Aufruf: wirkung_cent.py <ordner mit h_*.txt, c_*.txt> <instrument h|c> <schwelle,...> <taste,...>"""
import sys, json, importlib.util
import numpy as np
from math import comb
P = "C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben/"
sys.path.insert(0, P)
sp = importlib.util.spec_from_file_location("bz", P + "2026-11-26_S222_bezug_zupf.py"); bz = importlib.util.module_from_spec(sp); sp.loader.exec_module(bz); ps = bz.ps
D, I = sys.argv[1], sys.argv[2]
w = ps.frequenzen()
inst = {"h": "harfe", "c": "cembalo"}[I]
FS = 96000.0
def liesTafel(c):
    t = {}
    for z in open(f"{D}/{I}_{c}.txt"):
        x = z.split()
        if x[1] == "OHNE": continue
        S = int(x[9]); v = list(map(float, x[10:10 + 4 * S])); M = int(x[10 + 4 * S]); q = list(map(float, x[11 + 4 * S:11 + 4 * S + 2 * M]))
        t[int(x[0])] = dict(cent=float(x[2]), ordnung=int(x[4]), D=float(x[6]), N=int(x[7]), g=float(x[8]), v=np.array(v).reshape(-1, 4), q=np.array(q).reshape(-1, 2))
    return t
def antwort(t, om):
    """H mit z^-N, om komplex (rad je Takt)"""
    e = np.exp(-1j * om); h = t["g"] * np.ones_like(e)
    for b1, b2, a1, a2 in t["v"]: h = h * (1 + b1 * e + b2 * e * e) / (1 + a1 * e + a2 * e * e)
    for r, th in t["q"]:
        c = r * np.cos(th); h = h * (r * r - 2 * c * e + e * e) / (1 - 2 * c * e + r * r * e * e)
    n, d = t["ordnung"], t["D"]
    a = [1.0]
    for k in range(1, n + 1):
        p = 1.0
        for m in range(n + 1): p *= (d - n + m) / (d - n + k + m)
        a.append((-1) ** k * comb(n, k) * p)
    za = sum(a[n - k] * e ** k for k in range(n + 1)); ne = sum(a[k] * e ** k for k in range(n + 1))
    return h * za / ne * e ** t["N"]
orig = bz.wellen_kausal
aktiv = {}
def wellen(sa, L, w_):
    k, z0 = orig(sa, L, w_)
    t = aktiv.get("t")
    if t is not None:
        f = np.abs(w_.real) / 2 / np.pi
        v = antwort(t, w_ / FS) / np.exp(-2j * k * L)
        dk = 1j * np.log(v) / (2 * L)
        k = np.where((f > 20) & (f < 23900), k + dk, k)
    return k, z0
kp = roh = None
def lade():
    global kp, roh
    ko = bz.KOERPER[inst]; kp = ps.lade_koerper(ko); roh = json.loads((ps.KOERPER / f"{ko}.lvinstbody").read_text(encoding="utf-8"))
lade()
def ton(taste, tafeln):
    saiten, laengen, stt, xp, d, winkel, breite, tempo, neig = bz.eingaben(inst, taste, 0.0)
    pkt = kp["tasten"].index(stt); dat = len(roh["modes"]); tan = ps.richtung_von(kp)
    nur = {"f": kp["f"][:dat], "eta": kp["eta"][:dat], "steg": kp["steg"][:dat], "G": kp["G"][:dat]}
    S_ = len(saiten); Y, _ = ps.koerper_matrix(nur, w, tan[:dat], [pkt] * S_)
    _, phi2 = bz.daempfer(roh["statistical"], pkt); wn = 2 * np.pi * bz.DAEMPFER_MITTEN
    yd = (1j * w[:, None] / (wn[None] ** 2 - w[:, None] ** 2 + 1j * bz.DAEMPFER_ETA * wn[None] * w[:, None])) @ phi2
    for i in range(S_):
        for j in range(S_): Y[:, 2 * i, 2 * j] += yd
    H = ps.koerper_kurven2(kp, pkt, w, tan)[1]; Hg = bz.glatte_abstrahlung(H, w)
    aus = []
    v0 = ps.VORLAUF
    bz.wellen_kausal = wellen
    for t in [None] + tafeln:
        if t is not None and taste not in t: aus.append(None); continue
        aktiv["t"] = t[taste] if t is not None else None
        F = bz.stegkraft(saiten, laengen, xp, d, winkel, breite, tempo, neig, Y, w, kipp=bz.KIPP[inst])[:, 0::2].sum(axis=1)
        o = []
        for h in (Hg, H):
            p = ps.zeit(F[:, None] * h); o += [ps.momentary_max(p), ps.rms_db(p, 1, 2) - ps.rms_db(p, v0, v0 + .4)]
        aus.append(o)
    bz.wellen_kausal = orig
    return aus
sch = sys.argv[3].split(",")
T = [liesTafel(c) for c in sch]
for taste in map(int, sys.argv[4].split(",")):
    r = ton(taste, T)
    print(inst, taste, " | ".join(f"{c}: {t[taste]['cent']:.2f} Cent M {len(t[taste]['q'])} glatt {x[0]-r[0][0]:+.4f} LU {x[1]-r[0][1]:+.3f} dB, genau {x[2]-r[0][2]:+.3f} LU {x[3]-r[0][3]:+.3f} dB"
                                  for c, t, x in zip(sch, T, r[1:]) if x), flush=True)
