"""S225, ZT1 a — der Ueberschuss der Stegkraft ueber rund 4 kHz im Zeitschritt: liegt er an der Diskretisierung der Stegmoden?

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript> [<fall> ...]   (ohne Faelle: cembalo_36 cembalo_84 gitarre_57)

Der Kandidat S200 (`2026-11-16_S200_zeitbereich_kandidat.py`, `moden_diskret`) und der Kern (`zupf/Schleife`) rechnen
jede Mode des Stegs „genau fuer stueckweise lineare Kraft“ (foh). Eine stueckweise lineare Kraft ist die lineare
Interpolation der Abtastwerte — ihr Spektrum ist das der bandbegrenzten Kraft mal sinc²(ωT/2) (plus Spiegel). Der Steg
nimmt der Saite bei hohen Frequenzen darum weniger ab, als er soll.

(1) Die Admittanz des Stegs senkrecht (alle Moden der Datei und der Daempfer) im Zeitschritt gegen die stetige, je Band:
    Re und Betrag in dB — foh und die Varianten unten.
(2) Der Ton im Zeitschritt wie `gegen_zeitschritt` des Bezugs (Umlauf genau als FIR, Quelle genau) je Variante gegen den
    Bezug: Lautheit am Hoerort, Teiltoene, Pegel der Kraft je Band 0,02-0,42 s und 1-3 s.

Varianten der Zaehler B0, B1 je Mode (der Pol bleibt exp(λT), der Durchgriff B0 bleibt — er macht den Steg in einem
Schritt loesbar):
    foh        wie heute
    angepasst  B0, B1 je Mode nach kleinsten Quadraten an die stetige Antwort der Mode auf 0 ... 20 kHz (relativ zur
               Spitze der Mode gewichtet)
Schreibt nichts.
"""
import importlib.util
import json
import pathlib
import sys

import numpy as np

ROOT = pathlib.Path.cwd()
P = ROOT / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("bezug", P / "2026-11-26_S222_bezug_zupf.py")
bz = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bz)
ps, kd = bz.ps, bz.kd

BAENDER = [(20, 1000), (1000, 2000), (2000, 4000), (4000, 8000), (8000, 12000), (12000, 16000), (16000, 20000)]


def stetig(lam, c, w):
    """Die stetige Antwort einer Mode (Geschwindigkeit je Kraft): h(t) = Re c e^{λt}."""
    return 0.5 * (c[None, :] / (1j * w[:, None] - lam[None, :]) + np.conj(c)[None, :] / (1j * w[:, None] - np.conj(lam)[None, :]))


def diskret(pol, B0, B1, w):
    """Die Antwort des Zeitschritts z[n] = pol z[n-1] + B1 f[n-1] + B0 f[n], u = Re z, je Mode (B0, B1 tragen den Takt:
    vergleichbar mit `stetig`)."""
    q = np.exp(-1j * w / ps.FS)[:, None]
    return 0.5 * ((B0[None, :] + B1[None, :] * q) / (1 - pol[None, :] * q)
                  + (np.conj(B0)[None, :] + np.conj(B1)[None, :] * q) / (1 - np.conj(pol)[None, :] * q))


def moden(f, eta, verfahren, ab=0):
    """Pol und Zaehler je Mode. `angepasst`: B0, B1 je Mode nach kleinsten Quadraten an die stetige Antwort, gewichtet
    mit dem Kehrwert der Spitze; `relativ`: gewichtet je Frequenz mit 1 / (|H| + 0,05 Spitze); `daempfer`: wie
    `relativ`, aber nur die Moden ab `ab` (der Daempfer), die der Datei bleiben foh."""
    dt = 1.0 / ps.FS
    wn = 2 * np.pi * f
    beta = eta * wn
    wd = np.sqrt(np.maximum(1e-12, wn * wn - 0.25 * beta * beta))
    lam = -0.5 * beta + 1j * wd
    c = lam / (1j * wd)
    pol, B0, B1 = kd.moden_diskret(f, eta, np.ones((len(f), 2)), "foh")
    if verfahren in ("angepasst", "relativ", "daempfer"):
        hz = np.arange(10.0, 20000.0, 10.0)
        w = 2 * np.pi * hz
        ziel = stetig(lam, c, w)
        q = np.exp(-1j * w * dt)
        for m in range(ab if verfahren == "daempfer" else 0, len(f)):
            p = pol[m]
            # H_d = ½[(B0 + B1 q)/(1 - p q) + (B0* + B1* q)/(1 - p* q)], linear in Re/Im von B0, B1
            g1, g2 = 1 / (1 - p * q), 1 / (1 - np.conj(p) * q)
            spalten = [0.5 * (g1 + g2), 0.5j * (g1 - g2), 0.5 * q * (g1 + g2), 0.5j * q * (g1 - g2)]
            A = np.stack(spalten, axis=1)
            spitze = np.max(np.abs(ziel[:, m]))
            gew = np.full(len(hz), 1.0 / spitze) if verfahren == "angepasst" else 1.0 / (np.abs(ziel[:, m]) + 0.05 * spitze)
            AA = np.concatenate([A.real * gew[:, None], A.imag * gew[:, None]])
            bb = np.concatenate([ziel[:, m].real * gew, ziel[:, m].imag * gew])
            x, *_ = np.linalg.lstsq(AA, bb, rcond=None)
            B0[m] = x[0] + 1j * x[1]
            B1[m] = x[2] + 1j * x[3]
    return lam, c, pol, B0, B1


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
    g = ps.zeit(g1[:, None] * np.array([np.cos(a), np.sin(a)])[None, :])
    h, _ = kd.umlauf_fir(sa, L)
    z0 = float(np.sqrt(T * m))
    _, Hz, _ = ps.koerper_kurven2(kp, punkt, w, tan)
    pb = ps.zeit(kd.spektrum_s0(bezug[:, None]) * Hz)
    f0 = 440.0 * 2 ** ((taste - 69) / 12)
    tb = kd.teiltoene(bezug, f0)
    v = ps.VORLAUF
    # (1) die Admittanz senkrecht je Band
    hzr = np.arange(20.0, 20000.0, 5.0)
    wr = 2 * np.pi * hzr
    for verf in varianten:
        lam, c, pol, B0, B1 = moden(fa, etaa, verf, datei)
        yc = stetig(lam, c, wr) @ (ea[:, 0] ** 2)
        yd = diskret(pol, B0, B1, wr) @ (ea[:, 0] ** 2)
        zeile = []
        for lo, hi in BAENDER:
            s = (hzr >= lo) & (hzr < hi)
            zeile.append(f"{lo // 1000}-{hi // 1000}k Re {10 * np.log10(np.sum(yd[s].real.clip(1e-300)) / np.sum(yc[s].real)):+.2f}"
                         f" |Y| {10 * np.log10(np.sum(np.abs(yd[s]) ** 2) / np.sum(np.abs(yc[s]) ** 2)):+.2f}")
        neg = np.min(yd.real / np.max(np.abs(yc)))
        print(f"{name} {verf:9s} Admittanz senkrecht Zeitschritt gegen stetig (dB): " + " | ".join(zeile) + f" | kleinstes Re/Spitze {neg:+.2e}", flush=True)
    # die Impedanz: die Quelle des Bezugs rechnet mit z(w) = T k / w (`wellen_kausal`), die Schleife mit z0 = sqrt(T m)
    _, zk = bz.wellen_kausal(sa, L, w)
    hzw = w.real / (2 * np.pi)
    print(f"{name} z0 / |z(w)| je Band (dB): " + " ".join(
        f"{20 * np.log10(np.mean(z0 / np.abs(zk[(hzw >= lo) & (hzw < hi)]))):+.2f}" for lo, hi in BAENDER), flush=True)
    # die Quelle wie der Kern seit ZT1 a: ohne den Anteil der Steife an z(w) — mal (T' k_vf / w) / sqrt(T' m)
    pT, pE, _ = bz.kausal_angepasst(sa, L)
    zvf = T * pT * bz.verlustfrei(T * pT, m, sa["EI"] * pE, w) / w
    g_steif = ps.zeit(g1[:, None] * (zvf / np.sqrt(T * pT * m))[:, None] * np.array([np.cos(a), np.sin(a)])[None, :])
    # (2) der Ton
    for verf in ["foh"] + [x + "+steif" for x in varianten]:
        g_lauf = g_steif if verf.endswith("+steif") else g
        lam, c, pol, B0, B1 = moden(fa, etaa, verf.replace("+steif", ""), datei)
        M = np.einsum("n,na,nb->ab", B0.real, ea, ea)
        Fz = kd.schleife(np.ascontiguousarray(g_lauf), h, z0, pol, B0, B1, np.ascontiguousarray(ea), M)[:, 0]
        pz = ps.zeit(kd.spektrum_s0(Fz[:, None]) * Hz)
        tz = kd.teiltoene(Fz, f0)
        cent = max(abs(1200 * np.log2(x[0] / y[0])) for x, y in zip(tz, tb))
        dfr = max(abs(x[1] - y[1]) for x, y in zip(tz, tb))
        dsp = max((abs(x[2] - y[2]) for x, y in zip(tz, tb) if y[2] > y[1] - 60), default=float("nan"))

        def bd(x, lo, hi, von, bis):
            s = x[int(von * ps.FS):int(bis * ps.FS)]
            S2 = np.abs(np.fft.rfft(s * np.hanning(len(s)))) ** 2
            hz = np.fft.rfftfreq(len(s), 1 / ps.FS)
            return 10 * np.log10(S2[(hz >= lo) & (hz < hi)].sum() + 1e-300)

        fr = " ".join(f"{bd(Fz, lo, hi, v, v + 0.4) - bd(bezug, lo, hi, v, v + 0.4):+.2f}" for lo, hi in BAENDER)
        sp = " ".join(f"{bd(Fz, lo, hi, 1, 3) - bd(bezug, lo, hi, 1, 3):+.2f}" for lo, hi in BAENDER)
        print(f"{name} {verf:9s} Lautheit {ps.momentary_max(pz) - ps.momentary_max(pb):+.4f} LU | Teiltoene {cent:.3f} Cent, frueh {dfr:.2f}, spaet {dsp:.2f} dB"
              f" | Kraft je Band 0,02-0,42 s: {fr} | 1-3 s: {sp} dB", flush=True)


def main():
    namen = sys.argv[1:] or ["cembalo_36", "cembalo_84", "gitarre_57"]
    w = ps.frequenzen()
    alle = {x[0]: x for x in bz.faelle()}
    print("Baender: " + " ".join(f"{lo}-{hi}" for lo, hi in BAENDER))
    for name in namen:
        fall(*alle[name], w, ["foh", "angepasst", "relativ", "daempfer"])


if __name__ == "__main__":
    main()
