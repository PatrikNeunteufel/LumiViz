"""S228, 34k-7d-6 — woher die Abweichung an den Punkten der mitschwingenden Saiten kommt (S227: „vermutet“; S228 im Fall
harfe_63_dim7, zwei Saiten im Einklang, bis 0,43 dB in 0-1 s und 0,91 dB in 1-3 s).

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript> [<fall>]     (Vorgabe harfe_63_dim7; Faelle wie `2026-11-30_S228_bezug_pedale.py`)

Dieselbe geschlossene Rechnung wie der Bezug, dreimal: `genau` (der Umlauf exp(-2 i k L): der Bezug), `filter` (der Umlauf durch
das Filter der Tafel `werte/zupf_umlauf.json` ersetzt: Kette, Verlust, Glied am Grundton gestimmt, 96 kHz) und `verstimmt` (der
Umlauf genau, jede Saite um +-0,15 Cent abwechselnd laenger / kuerzer). Trifft `filter` die Abweichung des Kerns, ist die Ursache
das Filter (Lage und Verlust), nicht die Schleife; `verstimmt` zeigt, wie stark die Punkte an der Lage haengen. Schreibt nichts.
"""
import importlib.util
import json
import pathlib
import sys

import numpy as np

ROOT = pathlib.Path.cwd()
P = ROOT / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("pedale", P / "2026-11-30_S228_bezug_pedale.py")
pe = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pe)
bm, dg, ps = pe.bm, pe.dg, pe.ps
bz, kd = bm.bz, bm.kd
TAFEL = {(e["key"], e["stringKey"]): e for e in bz.tafel("concert_harp")}
grundton, filter_umlauf = bz.grundton_kausal, bz.filter_umlauf     # S231: die Rechnung des Filters steht im Bezug S222


def rechne(name, w, art):
    koerper, saiten, G, xp, d, winkel, breite, tempo, taste = pe.fall(name)
    kp = ps.lade_koerper(koerper)
    roh = json.loads((ps.KOERPER / f"{koerper}.lvinstbody").read_text(encoding="utf-8"))
    tan = ps.richtung_von(kp)
    n0, S, D = len(roh["modes"]), len(saiten), 2 * len(saiten)
    punkte = [kp["tasten"].index(t) for _, _, t in saiten]
    phi = np.zeros((n0, D))
    phi[:, 0::2] = kp["steg"][:n0, punkte]
    phi[:, 1::2] = kp["steg"][:n0, punkte] * tan[:n0, None]
    phi = bm.begrenze(phi, kp, n0, punkte, G, name.split("_")[0])  # S254: wie der Kern (LS3-2-1 a)
    E, z, zr, g = (np.zeros((len(w), D), dtype=complex) for _ in range(4))
    for i, (sa, L, steg) in enumerate(saiten):
        Lx = L * 2 ** ((0.15 if i % 2 else -0.15) / 1200) if art == "verstimmt" else L
        k, z0 = bz.wellen_kausal(sa, L, w)
        zri, zi = bz.stegimpedanz(z0, bz.steife(sa, L, w))
        if art == "filter":
            klang = int(round(69 + 12 * np.log2(grundton(sa, L) / 440.0)))
            e = TAFEL.get((klang, steg)) if klang != steg else TAFEL[(klang, -1)]
            um = filter_umlauf(e, sa, L, w)
        else:
            um = np.exp(-2j * k * Lx)
        for q in (0, 1):
            z[:, 2 * i + q], zr[:, 2 * i + q], E[:, 2 * i + q] = zi, zri, um
        if i < G:
            gi = bz.quelle(sa, L, xp, d, breite, tempo, 0.0, w, kipp=0.0)
            a = np.radians(winkel)
            g[:, 2 * i], g[:, 2 * i + 1] = gi * np.cos(a), gi * np.sin(a)
    PP = (phi[:, :, None] * phi[:, None, :]).reshape(n0, D * D).astype(complex)
    daempfer = [bz.daempfer(roh["statistical"], p)[1] for p in punkte]
    F, eins = np.empty((len(w), S), dtype=complex), np.eye(D)
    for b0 in range(0, len(w), dg.BLOCK):
        b = slice(b0, b0 + dg.BLOCK)
        ws = w[b]
        Y = (dg.uebertragung(ws, kp["f"][:n0], kp["eta"][:n0], None) @ PP).reshape(-1, D, D)
        hd = dg.uebertragung(ws, bz.DAEMPFER_MITTEN, np.full(7, bz.DAEMPFER_ETA), None)
        for i in range(S):
            Y[:, 2 * i, 2 * i] += hd @ daempfer[i]
        M = np.linalg.solve(eins[None] + Y * z[b][:, None, :], 2 * Y * zr[b][:, None, :])
        v = np.linalg.solve(eins[None] + E[b][:, :, None] * (M - eins[None]), g[b][:, :, None])[:, :, 0]
        F[b] = (2 * zr[b] * v - z[b] * (M @ v[:, :, None])[:, :, 0])[:, 0::2]
    v = ps.VORLAUF
    aus = []
    for i in range(S):
        x = ps.zeit(F[:, i:i + 1])[:, 0]
        aus.append((saiten[i][2], bz.band_db(x, v, v + 1.0), bz.band_db(x, 1.0, 3.0)))
    return aus


def main():
    name = sys.argv[1] if len(sys.argv) > 1 else "harfe_63_dim7"
    w = ps.frequenzen()
    genau = rechne(name, w, "genau")
    print(f"{name}: je Stegpunkt der Pegel genau 0-1 / 1-3 s (dB) | filter minus genau | verstimmt (+-0,15 Cent) minus genau", flush=True)
    f, t = rechne(name, w, "filter"), rechne(name, w, "verstimmt")
    for a, b, c in zip(genau, f, t):
        print(f"{a[0]:4d}: {a[1]:7.2f} / {a[2]:7.2f} | {b[1] - a[1]:+.3f} / {b[2] - a[2]:+.3f} | {c[1] - a[1]:+.3f} / {c[2] - a[2]:+.3f}")


if __name__ == "__main__":
    main()
