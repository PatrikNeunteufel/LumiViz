"""S227, 34k-7d-5 — wie laut die mitschwingenden (leeren) Saiten je Note sind, gegen den ganzen Ton.

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript> [<fall> ...]      (Faelle wie `2026-11-30_S227_durchgriff_punkte.py`)

Derselbe stetige Bezug wie dort (Saite ohne VL7 a / ZI1 a, alle Saiten ungedaempft). Der Druck am Hoerort getrennt nach den
gezupften und den leeren Saiten (Kraft je Saite mal ihre Abstrahlung). Je Fenster von 0,1 s der Pegel beider gegen den
Pegel des ganzen Tons in den ersten 0,4 s; dazu das Abklingen der leeren Saiten (dB/s zwischen 0,5 und 3 s, gerade
Ausgleichslinie ueber den Pegel) und die Zeit bis -60 dB. Das ist die Frage zum Notenende: klingen sie weiter, wenn die
gezupfte Saite gedaempft wird (ZN1 a)? Naeherung: die Daempfung der gezupften Saite selbst ist nicht gerechnet - bis zum
Notenende ist die Aufteilung genau, danach fehlt die Energie, die zwischen den Saiten noch ueber den Steg wandert.

Schreibt nichts.
"""
import importlib.util
import json
import pathlib
import sys

import numpy as np

P = pathlib.Path.cwd() / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("durchgriff", P / "2026-11-30_S227_durchgriff_punkte.py")
dg = importlib.util.module_from_spec(spec)
spec.loader.exec_module(dg)
ps, bz = dg.ps, dg.bz


def rechne(name, w):
    koerper, saiten, G, xp, d, winkel, breite, tempo, taste = dg.fall(name)
    kp = ps.lade_koerper(koerper)
    roh = json.loads((ps.KOERPER / f"{koerper}.lvinstbody").read_text(encoding="utf-8"))
    tan = ps.richtung_von(kp)
    n0, S, D = len(roh["modes"]), len(saiten), 2 * len(saiten)
    punkte = [kp["tasten"].index(t) for _, _, t in saiten]
    phi = np.zeros((len(kp["f"]), D))
    phi[:, 0::2] = kp["steg"][:, punkte]
    phi[:, 1::2] = kp["steg"][:, punkte] * tan[:, None]
    e = phi[:n0]
    maske = np.zeros((D, D, 7))
    je = {p: bz.daempfer(roh["statistical"], p)[1] for p in set(punkte)}
    for i in range(S):
        for j in range(S):
            if punkte[i] == punkte[j]:
                maske[2 * i, 2 * j] = je[punkte[i]]
    E, z, g = (np.zeros((len(w), D), dtype=complex) for _ in range(3))
    a = np.radians(winkel)
    for i, (sa, L, _) in enumerate(saiten):
        k, z0 = ps.saite_wellen(sa, w)
        z[:, 2 * i] = z[:, 2 * i + 1] = z0
        E[:, 2 * i] = E[:, 2 * i + 1] = np.exp(-2j * k * L)
        if i < G:
            br = np.exp(-(w * breite / np.sqrt(sa["T"] / sa["m"])) ** 2) * bz.quellfilter(w, 0.0, 0.0)
            gi = -(sa["T"] * d * L / (xp * (L - xp))) / (1j * w) * br / (2 * z0) * (np.exp(-1j * k * xp) - np.exp(-1j * k * (2 * L - xp)))
            if tempo:
                q = -sa["m"] * (tempo / d) * br
                gi = gi + q / (2 * z0) * (bz.dreieck_integral(k, xp, L, d) - np.exp(-2j * k * L) * bz.dreieck_integral(-k, xp, L, d))
            g[:, 2 * i], g[:, 2 * i + 1] = gi * np.cos(a), gi * np.sin(a)
    PP = (e[:, :, None] * e[:, None, :]).reshape(n0, D * D).astype(complex)
    DP = maske.reshape(D * D, 7).T.astype(complex)
    PG = (phi[:, 0::2][:, :, None] * kp["G"][:, None, :]).reshape(len(phi), -1)
    O, wn, eins = kp["G"].shape[1], 2 * np.pi * kp["f"], np.eye(D)
    pg, pf = (np.empty((len(w), O), dtype=complex) for _ in range(2))
    for b0 in range(0, len(w), dg.BLOCK):
        b = slice(b0, b0 + dg.BLOCK)
        ws = w[b]
        nenner = 1.0 / (wn[None, :] ** 2 - ws[:, None] ** 2 + 1j * kp["eta"][None, :] * wn[None, :] * ws[:, None])
        H = ((-ws[:, None] ** 2 * nenner) @ PG).reshape(len(ws), S, O)
        Y = ((1j * ws[:, None] * nenner[:, :n0]) @ PP + dg.uebertragung(ws, bz.DAEMPFER_MITTEN, np.full(7, bz.DAEMPFER_ETA), None) @ DP).reshape(-1, D, D)
        YZ = Y * z[b][:, None, :]
        M = np.linalg.solve(eins[None] + YZ, 2 * YZ)
        v = np.linalg.solve(eins[None] + E[b][:, :, None] * (M - eins[None]), g[b][:, :, None])[:, :, 0]
        F = (z[b] * (2 * v - (M @ v[:, :, None])[:, :, 0]))[:, 0::2]
        pg[b] = np.einsum("fa,fao->fo", F[:, :G], H[:, :G])
        pf[b] = np.einsum("fa,fao->fo", F[:, G:], H[:, G:])
    return ps.zeit(pg), ps.zeit(pf), S - G


def main():
    w = ps.frequenzen()
    marken = [0.02, 0.1, 0.25, 0.5, 1.0, 2.0, 3.0]
    print("Pegel in 0,1 s ab t, dB gegen den ganzen Ton in 0-0,4 s: gezupfte / leere Saiten; t = " + "  ".join(f"{m:g}" for m in marken) + " s")
    for name in sys.argv[1:] or ["gitarre_57", "laute_43", "oud_45", "harfe_48", "harfe_72"]:
        pg, pf, frei = rechne(name, w)
        bezug = ps.rms_db(pg + pf, ps.VORLAUF, ps.VORLAUF + 0.4)
        je = lambda x: [ps.rms_db(x, m, m + 0.1) - bezug for m in marken]
        t = np.arange(0.5, 3.0, 0.1)
        db = np.array([ps.rms_db(pf, x, x + 0.1) - bezug for x in t])
        n, c = np.polyfit(t, db, 1)
        print(f"{name:11s} {frei:2d} leere: " + "  ".join(f"{a:+.0f}/{b:+.0f}" for a, b in zip(je(pg), je(pf)))
              + f" | leere Saiten {n:.1f} dB/s, -60 dB nach {(-60 - c) / n:.1f} s", flush=True)


if __name__ == "__main__":
    main()
