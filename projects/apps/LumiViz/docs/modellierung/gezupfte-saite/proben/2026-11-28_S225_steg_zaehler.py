"""S225, Rest von ZT1 a — der Steg im Takt nimmt ueber 4 kHz zu wenig ab: Wege, die Stegmoden genauer zu diskretisieren.

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript> [<fall> ...]   (ohne Faelle: cembalo_84 cembalo_60 cembalo_36 gitarre_57)

Heute (Kern `zupf/Schleife`, Kandidat S200 `moden_diskret` „foh“): je Mode z[n] = p z[n-1] + B0 F[n] + B1 F[n-1], genau
fuer stueckweise lineare Kraft. Die lineare Interpolation daempft das Spektrum der Kraft um sinc²(ωT/2) (dazu Spiegel):
Re Y des Stegs liegt 8-12 / 12-16 / 16-20 kHz um -0,48 / -0,86 / -1,2 dB zu tief (`…_steg_diskret.txt`).

Verglichen (je mit der Quelle wie der Kern seit ZT1 a und dem Umlauf genau als FIR aus der KAUSALEN Wellenzahl des Bezugs,
VL7 a — so misst der Unterschied zum Bezug nur noch den Steg):
    foh        wie heute
    zaehler<L> je Mode L Zaehler B0 ... B_{L-1} (Pol fest, B0 traegt den Durchgriff), nach kleinsten Quadraten an die
               stetige Antwort der Mode auf 10 Hz - 20 kHz, je Frequenz mit 1 / (|H| + 0,05 Spitze) gewichtet
    vorfilter<K> foh mit einem gemeinsamen FIR der Laenge K auf der Kraft vor allen Moden (p0 Durchgriff), angepasst an
               die stetige Admittanz senkrecht des ganzen Stegs (wie zaehler gewichtet)
    foh2x      foh mit der ganzen Schleife bei 96 kHz (Quelle bandbegrenzt hochgetastet, Umlauf als FIR bei 96 kHz), die
               Kraft bandbegrenzt zurueck auf 48 kHz
Je Variante: Admittanz senkrecht je Band (Re, |Y|) und ihr kleinstes Re (passiv?), der Ton gegen den Bezug (Lautheit am
Hoerort, Teiltoene, Kraft je Band 0,02-0,42 s), Rechenaufwand (Multiplikationen je Takt, geschaetzt).
Schreibt nichts.
"""
import importlib.util
import json
import pathlib
import sys
import time

import numpy as np

ROOT = pathlib.Path.cwd()
P = ROOT / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("bezug", P / "2026-11-26_S222_bezug_zupf.py")
bz = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bz)
ps, kd = bz.ps, bz.kd

BAENDER = [(20, 1000), (1000, 2000), (2000, 4000), (4000, 8000), (8000, 12000), (12000, 16000), (16000, 20000)]
DT = 1.0 / ps.FS


def pole(f, eta, dt=DT):
    wn = 2 * np.pi * f
    beta = eta * wn
    wd = np.sqrt(np.maximum(1e-12, wn * wn - 0.25 * beta * beta))
    lam = -0.5 * beta + 1j * wd
    return lam, lam / (1j * wd), np.exp(lam * dt)


def stetig(lam, c, w):
    return 0.5 * (c[None, :] / (1j * w[:, None] - lam[None, :]) + np.conj(c)[None, :] / (1j * w[:, None] - np.conj(lam)[None, :]))


def diskret(pol, B, w, dt=DT):
    """B: Moden x L. H_d = ½[Σ B_k q^k / (1 - p q) + konj.], q = e^{-iωT}."""
    q = np.exp(-1j * w * dt)
    Q = q[:, None] ** np.arange(B.shape[1])[None, :]
    a = (Q @ B.T) / (1 - pol[None, :] * q[:, None])
    b = (Q @ np.conj(B).T) / (1 - np.conj(pol)[None, :] * q[:, None])
    return 0.5 * (a + b)


def foh(lam, c, pol, dt=DT):
    x = lam * dt
    B0 = c * (pol - 1 - x) / (lam * x)
    B1 = c * (pol * (x - 1) + 1) / (lam * x)
    return np.stack([B0, B1], axis=1)


FIT_HZ = np.arange(10.0, 20000.0, 10.0)


def zaehler(lam, c, pol, L):
    w = 2 * np.pi * FIT_HZ
    ziel = stetig(lam, c, w)
    q = np.exp(-1j * w * DT)
    B = np.zeros((len(pol), L), dtype=complex)
    for m in range(len(pol)):
        g1, g2 = 1 / (1 - pol[m] * q), 1 / (1 - np.conj(pol[m]) * q)
        spalten = []
        for k in range(L):
            spalten += [0.5 * q ** k * (g1 + g2), 0.5j * q ** k * (g1 - g2)]
        A = np.stack(spalten, axis=1)
        spitze = np.max(np.abs(ziel[:, m]))
        gew = 1.0 / (np.abs(ziel[:, m]) + 0.05 * spitze)
        x, *_ = np.linalg.lstsq(np.concatenate([A.real * gew[:, None], A.imag * gew[:, None]]),
                                np.concatenate([ziel[:, m].real * gew, ziel[:, m].imag * gew]), rcond=None)
        B[m] = x[0::2] + 1j * x[1::2]
    return B


def vorfilter(lam, c, pol, gewicht, K):
    """Ein FIR p (reell, Laenge K) auf der Kraft: Σ_m g_m H_foh,m(ω) P(ω) ≈ Σ_m g_m H_c,m(ω) (g_m = e_senkrecht²)."""
    w = 2 * np.pi * FIT_HZ
    hc = stetig(lam, c, w) @ gewicht
    hd = diskret(pol, foh(lam, c, pol), w) @ gewicht
    q = np.exp(-1j * w * DT)
    A = hd[:, None] * q[:, None] ** np.arange(K)[None, :]
    gew = 1.0 / (np.abs(hc) + 0.05 * np.max(np.abs(hc)))
    p, *_ = np.linalg.lstsq(np.concatenate([A.real * gew[:, None], A.imag * gew[:, None]]),
                            np.concatenate([hc.real * gew, hc.imag * gew]), rcond=None)
    return p


def schleife(g, h, z0, pol, B, e, p):
    """Wie `schleife` des Kandidaten, mit L Zaehlern je Mode und einem Vorfilter p auf der Kraft (p = [1]: keins)."""
    n, K = g.shape[0], h.shape[0] - 1
    L, J = B.shape[1], len(p)
    aus = np.zeros((n + K, 2))
    F = np.zeros((n, 2))
    z = np.zeros(pol.shape[0], dtype=complex)
    hr = h[:0:-1].copy()
    M = p[0] * np.einsum("n,na,nb->ab", B[:, 0].real, e, e)
    A = np.linalg.inv(np.eye(2) + z0 * M)
    zM = 2.0 * z0 * M
    eT = np.ascontiguousarray(e.T)
    fh = np.zeros((J, 2))        # Kraft F[n-1] ... F[n-J]
    xh = np.zeros((L, 2))        # Eingang der Moden x[n-1] ... x[n-L] (x = p * F)
    Bk = [np.ascontiguousarray(B[:, k]) for k in range(L)]
    for i in range(n):
        v = g[i] - hr @ aus[i:i + K]
        # x[n] ohne den Anteil von F[n]
        x_alt = p[1:] @ fh[:J - 1] if J > 1 else np.zeros(2)
        z = z * pol
        for k in range(1, L):
            z = z + Bk[k] * (e @ xh[k - 1])
        z_ohne = z + Bk[0] * (e @ x_alt)
        u = A @ (eT @ z_ohne.real + zM @ v)
        fv = z0 * (2.0 * v - u)
        x = x_alt + p[0] * fv
        z = z + Bk[0] * (e @ x)
        aus[K + i] = u - v
        F[i] = fv
        if J > 1:
            fh[1:] = fh[:-1]
            fh[0] = fv
        if L > 1:
            xh[1:] = xh[:-1]
            xh[0] = x
    return F


def umlauf_fir_kausal(sa, L, nh=16384, fs=ps.FS):
    """Wie `umlauf_fir` des Kandidaten, aber mit der kausalen Wellenzahl des Bezugs (VL7 a) auf der reellen Achse."""
    f = np.fft.rfftfreq(nh, 1 / fs)
    w = 2 * np.pi * np.maximum(f, 1e-3) + 0j
    k, _ = bz.wellen_kausal(sa, L, w)
    E = np.exp(-2j * k * L)
    E *= np.where(f < 20000, 1.0, 0.5 * (1 + np.cos(np.pi * np.clip((f - 20000) / 3500, 0, 1))))
    h = np.fft.irfft(E, nh)
    mitte = int(np.argmax(np.abs(h)))
    h[0] = 0.0
    return h[:min(nh // 2, mitte + 200) + 1].copy()


def zeit2(spektrum):
    """Wie `zeit` des Pruefstands, aber bei 96 kHz: das Spektrum auf der Geraden w - i s0 (bis 24 kHz) mit Nullen
    darueber, damit die Quelle mit ihrer Stufe bandbegrenzt und ohne Rand hochgetastet wird."""
    n = int(ps.DAUER * ps.FS)
    n2, fs2 = 2 * n, 2 * ps.FS
    w2 = 2 * np.pi * np.fft.rfftfreq(n2, 1 / fs2) - 1j * ps.S0
    sp = np.zeros((n2 // 2 + 1, spektrum.shape[1]), dtype=complex)
    sp[:spektrum.shape[0]] = spektrum
    x = np.fft.irfft(sp * np.exp(-1j * w2 * ps.VORLAUF)[:, None], n2, axis=0) * fs2
    x = x * np.exp(ps.S0 * np.arange(n2) / fs2)[:, None]
    return x[:n2 - int(0.25 * fs2)]


def bd(x, lo, hi, von, bis):
    s = x[int(von * ps.FS):int(bis * ps.FS)]
    S2 = np.abs(np.fft.rfft((s - s.mean()) * np.hanning(len(s)))) ** 2
    hz = np.fft.rfftfreq(len(s), 1 / ps.FS)
    return 10 * np.log10(S2[(hz >= lo) & (hz < hi)].sum() + 1e-300)


def fall(name, instrument, taste, stufe, w, varianten):
    saiten, laengen, stegtaste, xp, d, winkel, breite, tempo, neigung = bz.eingaben(instrument, taste, stufe)
    if len(saiten) != 1:
        print(f"{name}: Chor, ausgelassen")
        return
    koerper = bz.KOERPER[instrument]
    kp = ps.lade_koerper(koerper)
    roh = json.loads((ps.KOERPER / f"{koerper}.lvinstbody").read_text(encoding="utf-8"))
    punkt = kp["tasten"].index(stegtaste)
    datei = len(roh["modes"])
    tan = ps.richtung_von(kp)
    phi = kp["steg"][:datei, punkt]
    f, eta = kp["f"][:datei], kp["eta"][:datei]
    e = np.stack([phi, phi * tan[:datei]], axis=1)
    nur = {"f": f, "eta": eta, "steg": kp["steg"][:datei], "G": kp["G"][:datei]}
    Y, _ = ps.koerper_matrix(nur, w, tan[:datei], [punkt])
    _, phi2 = bz.daempfer(roh["statistical"], punkt)
    wn = 2 * np.pi * bz.DAEMPFER_MITTEN
    Y[:, 0, 0] += (1j * w[:, None] / (wn[None, :] ** 2 - w[:, None] ** 2 + 1j * bz.DAEMPFER_ETA * wn[None, :] * w[:, None])) @ phi2
    fa = np.concatenate([f, bz.DAEMPFER_MITTEN])
    etaa = np.concatenate([eta, np.full(len(bz.DAEMPFER_MITTEN), bz.DAEMPFER_ETA)])
    ea = np.concatenate([e, np.stack([np.sqrt(phi2), 0 * phi2], axis=1)])
    F = bz.stegkraft(saiten, laengen, xp, d, winkel, breite, tempo, neigung, Y, w, kipp=bz.KIPP[instrument])
    bezug = ps.zeit(F[:, 0:1])[:, 0]
    sa, L = saiten[0], laengen[0]
    T, m = sa["T"], sa["m"]
    g1 = bz.quelle(sa, L, xp, d, breite, tempo, neigung, w, kipp=bz.KIPP[instrument])
    a = np.radians(winkel)
    pT, pE, _ = bz.kausal_angepasst(sa, L)
    zvf = T * pT * bz.verlustfrei(T * pT, m, sa["EI"] * pE, w) / w
    gs = g1[:, None] * (zvf / np.sqrt(T * pT * m))[:, None] * np.array([np.cos(a), np.sin(a)])[None, :]
    g = ps.zeit(gs)
    h = umlauf_fir_kausal(sa, L)
    z0 = float(np.sqrt(T * m))
    _, Hz, _ = ps.koerper_kurven2(kp, punkt, w, tan)
    pb = ps.zeit(kd.spektrum_s0(bezug[:, None]) * Hz)
    f0 = 440.0 * 2 ** ((taste - 69) / 12)
    tb = kd.teiltoene(bezug, f0)
    v = ps.VORLAUF
    lam, c, pol = pole(fa, etaa)
    hzr = np.arange(20.0, 20000.0, 5.0)
    wr = 2 * np.pi * hzr
    yc = stetig(lam, c, wr) @ (ea[:, 0] ** 2)
    for verf in varianten:
        p = np.array([1.0])
        if verf == "foh2x":
            dt2 = DT / 2
            lam2, c2, pol2 = pole(fa, etaa, dt2)
            B2 = foh(lam2, c2, pol2, dt2)
            yd = diskret(pol2, B2, wr, dt2) @ (ea[:, 0] ** 2)
            n = g.shape[0]
            g2 = zeit2(gs)
            h2 = umlauf_fir_kausal(sa, L, 32768, 2 * ps.FS)
            t0 = time.time()
            F2 = schleife(np.ascontiguousarray(g2), h2, z0, pol2, B2, np.ascontiguousarray(ea), p)[:, 0]
            sek = time.time() - t0
            # zurueck auf 48 kHz polyphas (Kaiser-Fenster): eine FFT ueber das Stueck verbaende die statische Kraft am Ende
            # mit der Null am Anfang, ihr Nachschwingen trug die Lautheit (+5 ... +16 LU)
            import scipy.signal as sg
            Fz = sg.resample_poly(F2, 1, 2, window=("kaiser", 12.0))[:n]
            B = B2
            pol_n = pol2
        elif verf == "foh":
            B = foh(lam, c, pol)
        elif verf.startswith("zaehler"):
            B = zaehler(lam, c, pol, int(verf[7:]))
        else:
            B = foh(lam, c, pol)
            p = vorfilter(lam, c, pol, ea[:, 0] ** 2, int(verf[9:]))
        if verf != "foh2x":
            q = np.exp(-1j * wr * DT)
            P = (q[:, None] ** np.arange(len(p))[None, :]) @ p
            yd = (diskret(pol, B, wr) @ (ea[:, 0] ** 2)) * P
            pol_n = pol
        zeile = " ".join(f"{10 * np.log10(np.sum(yd[s].real.clip(1e-300)) / np.sum(yc[s].real)):+.2f}/"
                         f"{10 * np.log10(np.sum(np.abs(yd[s]) ** 2) / np.sum(np.abs(yc[s]) ** 2)):+.2f}"
                         for s in [(hzr >= lo) & (hzr < hi) for lo, hi in BAENDER])
        kleinstes = np.min(yd.real) / np.max(np.abs(yc))
        if verf != "foh2x":
            t0 = time.time()
            Fz = schleife(np.ascontiguousarray(g), h, z0, pol, B, np.ascontiguousarray(ea), p)[:, 0]
            sek = time.time() - t0
        pz = ps.zeit(kd.spektrum_s0(Fz[:, None]) * Hz)
        tz = kd.teiltoene(Fz, f0)
        cent = max(abs(1200 * np.log2(x[0] / y[0])) for x, y in zip(tz, tb))
        dfr = max(abs(x[1] - y[1]) for x, y in zip(tz, tb))
        abkl = max((abs(100 * ((x[1] - x[2]) / (y[1] - y[2]) - 1)) for x, y in zip(tz, tb) if y[2] > y[1] - 60), default=float("nan"))
        fr = " ".join(f"{bd(Fz, lo, hi, v, v + 0.4) - bd(bezug, lo, hi, v, v + 0.4):+.2f}" for lo, hi in BAENDER)
        mult = (len(pol_n) * (2 + 2 * B.shape[1]) + 2 * len(p)) * (2 if verf == "foh2x" else 1)
        print(f"{name} {verf:10s} Re/|Y| je Band (dB) {zeile} | kleinstes Re {kleinstes:+.1e} | Lautheit "
              f"{ps.momentary_max(pz) - ps.momentary_max(pb):+.4f} LU | Teiltoene {cent:.3f} Cent, frueh {dfr:.2f} dB, Abklingen {abkl:.1f} % | "
              f"Kraft 0,02-0,42 s je Band {fr} | rund {mult} kompl. Mult. je Takt, {sek:.0f} s", flush=True)


def main():
    namen = sys.argv[1:] or ["cembalo_84", "cembalo_60", "cembalo_36", "gitarre_57"]
    w = ps.frequenzen()
    alle = {x[0]: x for x in bz.faelle()}
    print("Baender: " + " ".join(f"{lo}-{hi}" for lo, hi in BAENDER))
    for name in namen:
        fall(*alle[name], w, ["foh", "foh2x", "zaehler2", "zaehler3", "zaehler4", "vorfilter3", "vorfilter5"])


if __name__ == "__main__":
    main()
