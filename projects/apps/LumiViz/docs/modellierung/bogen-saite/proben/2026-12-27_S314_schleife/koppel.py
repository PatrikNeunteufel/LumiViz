# Aufruf: koppel.py <tafel.txt>
# Eigenwerte eines Takts der Modensaite mit Koerper gegen die geschlossene Loesung; dazu Passivitaet (Betrag <= 1).
# Dasselbe Schema wie modal.inc: Steg stoesst die Saitenmoden mit der Aenderung der Stegschnelle.
import pathlib
import sys

import numpy as np

h = pathlib.Path(__file__).parent
FS = 96000.0
DT = 1 / FS


def saiten():
    z = pathlib.Path(sys.argv[1]).read_text().split("\n")
    r, i = {}, 0
    while i < len(z) and z[i]:
        k = z[i].split()
        L, T, m, EI, eF, eB, eA = map(float, k[2:9])
        nB, nV = int(k[11]), int(k[12])
        r[k[0]] = dict(L=L, T=T, m=m, EI=EI, eF=eF, eB=eB, eA=eA)
        i += 1 + 2 * nB + 1 + 4 * nV
    return r


def om_n(s, L, n):
    q = n * np.pi / L
    return np.sqrt((s["T"] * q**2 + s["EI"] * q**4) / s["m"])


def sigma(s, om, k):
    return (s["T"] * (s["eF"] * om + s["eA"]) + s["EI"] * s["eB"] * k**2 * om) / (2 * (s["T"] + s["EI"] * k**2))


def koerper(name):
    if name == "cello":
        p = h / "../2026-12-26_S312_koerper_cello.txt"
        return np.array([[float(x) for x in l.split()[:3]] for l in p.read_text(encoding="utf-8").split("\n") if l.strip() and l[0] != "#"])
    f, q, m = map(float, name.split(","))
    return np.array([[f, q, m]])


def takt(s, L, body):
    n = np.arange(1, 400)
    om = om_n(s, L, n)
    n = n[om < 2 * np.pi * 20000]
    om = om[: len(n)]
    kn = n * np.pi / L
    sg = sigma(s, om, kn)
    M = 0.5 * s["m"] * L
    wd = np.sqrt(om**2 - sg**2)
    lam = -sg + 1j * wd
    pol = np.exp(lam * DT)
    d = s["m"] * om**2 / kn / np.sqrt(M) / lam
    kick = s["m"] * L / (n * np.pi) / np.sqrt(M)
    N, B = len(n), len(body)
    w0 = 2 * np.pi * body[:, 0]
    sb = w0 / (2 * body[:, 1])
    wb = np.sqrt(w0**2 - sb**2)
    bp = np.exp((-sb + 1j * wb) * DT)
    gew = 1 + 1j * sb / wb
    lb = -sb + 1j * wb
    x = lb * DT
    cb = lb / (1j * wb) / body[:, 2]
    b0 = cb * (bp - 1 - x) / (lb * x)
    b1 = cb * (bp * (x - 1) + 1) / (lb * x)
    D = b0.real.sum()
    kick = kick * (pol - 1) / (lam * DT)      # Beschleunigung konstant im Takt
    kap = (d * kick).real.sum()
    c = s['T'] / L
    # Zustand: zR, zI (Saite), bR, bI (Koerper), FAlt, veAlt
    K = 2 * N + 2 * B + 3
    A = np.zeros((K, K))
    E = np.eye(K)
    zR, zI, bR, bI, fa, va, ya = E[:N], E[N:2 * N], E[2 * N:2 * N + B], E[2 * N + B:2 * N + 2 * B], E[-3], E[-2], E[-1]
    z = pol[:, None] * (zR + 1j * zI)
    F0 = (d[:, None] * z).real.sum(0)
    bz = bp[:, None] * (bR + 1j * bI) + b1[:, None] * fa
    v0 = bz.real.sum(0)
    # F = F0 - kap (ve - va) - c (ya + dt/2 (ve + va)), ve = v0 + D F
    F = (F0 + kap * va - c * (ya + 0.5 * DT * va) - (kap + 0.5 * DT * c) * v0) / (1 + (kap + 0.5 * DT * c) * D)
    ve = v0 + D * F
    y = ya + 0.5 * DT * (ve + va)
    bz = bz + b0[:, None] * F
    z = z - kick[:, None] * (ve - va)
    A[:N], A[N:2 * N], A[2 * N:2 * N + B], A[2 * N + B:2 * N + 2 * B], A[-3], A[-2], A[-1] = z.real, z.imag, bz.real, bz.imag, F, ve, y
    ev = np.linalg.eigvals(A)
    return ev, om, sg


def genau(s, L, body, start):
    """Nullstelle von Z_saite(w) + Z_koerper(w) in der komplexen Ebene (Zeitgang e^{iwt})"""
    def g(w):
        k2 = (-s["T"] + np.sqrt(s["T"]**2 + 4 * s["EI"] * s["m"] * w * w)) / (2 * s["EI"])
        k = np.sqrt(k2)
        wr = w.real
        sg = sigma(s, wr, k.real)
        vg = (s["T"] * k.real + 2 * s["EI"] * k.real**3) / (s["m"] * wr)
        kk = k - 1j * sg / vg
        Zs = (s["T"] * k + s["EI"] * k**3) / w * np.cos(kk * L) / (1j * np.sin(kk * L))
        w0 = 2 * np.pi * body[:, 0]
        Y = np.sum(1j * w / (body[:, 2] * (w0**2 - w * w + 1j * w * w0 / body[:, 1])))
        return 1.0 + Zs * Y
    w = start
    for _ in range(60):
        e = 1e-6 * abs(w)
        dw = g(w) / ((g(w + e) - g(w - e)) / (2 * e))
        w = w - dw
        if abs(dw) < 1e-9 * abs(w):
            break
    return w


sa = saiten()
print("Saite Lage Koerper | groesster Betrag | bis 5 kHz: groesster Fehler Cent (Zahl), Abklingrate % | 5-15 kHz Cent, %")
faelle = [("cello_G", 0, "cello"), ("cello_D", 0, "cello"), ("cello_D", 3, "174.6,40,0.12"), ("cello_A", 24, "cello"), ("cello_C", 0, "95,15,0.05"),
          ("violin_G", 0, "280,20,0.03"), ("violin_E", 0, "440,15,0.01"), ("violin_E", 29, "2500,8,0.002"), ("bass_E", 0, "60,10,0.3"), ("bass_G", 29, "600,8,0.05")]
for name, lage, kn in faelle:
    s = sa[name]
    L = s["L"] * 2 ** (-lage / 12)
    body = koerper(kn)
    ev, om, sg = takt(s, L, body)
    p = np.log(ev[(ev.imag > 1e-6)]) * FS          # lambda = -sigma + i w
    c1, r1, c2, r2, zahl = 0, 0, 0, 0, 0
    for l in p:
        w = l.imag - 1j * l.real
        w = l.imag + 1j * (-l.real)
        if w.real < 2 * np.pi * 30 or w.real > 2 * np.pi * 15000:
            continue
        g = genau(s, L, body, w)
        cent = 1200 * abs(np.log2(l.imag / g.real))
        rate = 100 * abs(-l.real / g.imag - 1)
        if cent > 100:
            print("   keine Zuordnung bei", l.imag / 2 / np.pi)
            continue
        zahl += 1
        if w.real < 2 * np.pi * 5000:
            c1, r1 = max(c1, cent), max(r1, rate)
        else:
            c2, r2 = max(c2, cent), max(r2, rate)
    print(f"{name:9} {lage:3} {kn:16} | {np.abs(ev[np.abs(ev - 1) > 1e-7]).max():.9f}, bei 1: {np.sum(np.abs(ev - 1) <= 1e-7)} | {c1:6.3f} ({zahl}) {r1:6.2f} % | {c2:6.3f} {r2:6.2f} %")
