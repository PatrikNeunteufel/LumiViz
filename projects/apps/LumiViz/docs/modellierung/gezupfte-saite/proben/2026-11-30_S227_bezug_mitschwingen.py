"""S227, 34k-7d-5 — die Bezugsdatei des Pruefstands fuer das Mitschwingen im Kern `pluckedString`.

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript> [<ausgabe>]
    Ohne Angabe schreibt es `projects/apps/LumiViz/tests/common/TestSupport/werte/zupf_mitschwingen.txt`.

Dieselbe Physik wie `2026-11-26_S222_bezug_zupf.py` (Saiten kausal VL7 a, gelenkige steife Saite ZI1 a, Quelle mit VL2 a /
VL5 a, Moden der Datei und Daempfer GZ5-1 a), dazu die mitschwingenden Saiten an ihren Stegpunkten (GZ3 a, GZ8 a; Formeln
der Herleitung §6): Gitarre, Laute, Oud die uebrigen Saiten des Satzes leer, Harfe die Oktaven, Quinten und Quarten der
gespielten Saite (20 Saiten, Pedale in der Mitte). Der Daempfer sitzt je Stegpunkt fuer sich (DSP1 a). Alle Saiten
ungedaempft. Auswahl der Saiten: `fall` in `2026-11-30_S227_durchgriff_punkte.py`.

Je Fall: `fall`, je mitschwingender Saite `frei` (Stegtaste, Laenge, T, m), je Stegpunkt `punkt` mit dem Pegel der Kraft
senkrecht im Band 20 Hz - 20 kHz in 0-1 / 1-3 s und 4-8 / 8-12 / 12-20 kHz in 0-0,4 s (der erste ist der gespielte), die
Teiltoene 1-12 der Kraft am gespielten Punkt (`teilton`), die Lautheit und der Pegel 1-2 s gegen 0-0,4 s am Hoerort (alle
Punkte zusammen, `hoerort`) und mit geglaetteter Abstrahlung (`hoerortglatt`, GH1 a: je Stegpunkt und Hoerort ein eigener
Kanal mit |H| ueber 1/3 Oktave, die Leistungen summiert — zwischen den Punkten traegt die geglaettete Abstrahlung keine
Phase).

Seit S231 (EK1 a) an der Harfe dazu je Stegpunkt `punktfilter` wie `2026-11-30_S228_bezug_pedale.py`: dieselbe Rechnung mit
dem Filter der Tafel `werte/zupf_umlauf.json` (`2026-11-30_S228_pedale_einklang.py`, Pedale in der Mitte) — nach einer neuen
Tafel neu schreiben. Grund: mit den ueber den Zug gestimmten Saiten stehen Oktaven genau, und die +-0,15 Cent des Filters
bewegen ihre Punkte spaet um bis 0,86 dB (harfe_72, Punkte 36 und 84; `2026-12-02_S231_harfe_einklang.py` / `.txt`).

Seit S254 (LS3-2 a, LS3-2-1 a) koppeln die mitschwingenden Saiten wie im Kern nur an die Moden bis `GRENZE` des Instruments
(`begrenze`; nach LS3-2-3 a nur die Harfe, 2 kHz).
"""
import importlib.util
import json
import pathlib
import sys
import time

import numpy as np

ROOT = pathlib.Path.cwd()
P = ROOT / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("durchgriff", P / "2026-11-30_S227_durchgriff_punkte.py")
dg = importlib.util.module_from_spec(spec)
spec.loader.exec_module(dg)
bz, ps, kd = dg.bz, dg.ps, dg.kd
zahl = bz.zahl
FAELLE = ["gitarre_57", "laute_43", "oud_45", "harfe_36", "harfe_48", "harfe_72"]
# S254 (LS3-2 a, LS3-2-1 a): an Stegpunkten ohne gezupfte Saite koppeln nur die Moden bis zu dieser Grenze (Hz) — wie der Kern
# (`sympatheticModesUpTo` der Vorlagen); None = alle. Der Daempfer bleibt an jedem Punkt (wie im Kern).
GRENZE = {"gitarre": None, "laute": None, "oud": None, "harfe": 2000.0}  # LS3-2-3 a: nur die Harfe


def begrenze(phi, kp, n0, punkte, G, instrument):
    """phi (n0 x 2 S) an den Punkten ohne gezupfte Saite ueber der Grenze des Instruments null setzen (S254)."""
    grenze = GRENZE[instrument]
    if grenze is None:
        return phi
    gezupft = set(punkte[:G])
    ueber = np.asarray(kp["f"][:n0]) > grenze
    for i, p in enumerate(punkte):
        if p not in gezupft:
            phi[ueber, 2 * i] = 0.0
            phi[ueber, 2 * i + 1] = 0.0
    return phi


def rechne(name, w, aus):
    t0 = time.time()
    koerper, saiten, G, xp, d, winkel, breite, tempo, taste = dg.fall(name)
    instrument = name.split("_")[0]
    kp = ps.lade_koerper(koerper)
    roh = json.loads((ps.KOERPER / f"{koerper}.lvinstbody").read_text(encoding="utf-8"))
    tan = ps.richtung_von(kp)
    n0, S, D = len(roh["modes"]), len(saiten), 2 * len(saiten)
    stegtasten = [t for _, _, t in saiten]
    punkte = [kp["tasten"].index(t) for t in stegtasten]
    phi = np.zeros((n0, D))
    phi[:, 0::2] = kp["steg"][:n0, punkte]
    phi[:, 1::2] = kp["steg"][:n0, punkte] * tan[:n0, None]
    phi = begrenze(phi, kp, n0, punkte, G, instrument)
    maske = np.zeros((D, D, 7))
    je = {p: bz.daempfer(roh["statistical"], p)[1] for p in set(punkte)}
    for i in range(S):
        for j in range(S):
            if punkte[i] == punkte[j]:
                maske[2 * i, 2 * j] = je[punkte[i]]
    E, z, zr, g = (np.zeros((len(w), D), dtype=complex) for _ in range(4))
    a = np.radians(winkel)
    for i, (sa, L, _) in enumerate(saiten):
        k, z0 = bz.wellen_kausal(sa, L, w)
        zri, zi = bz.stegimpedanz(z0, bz.steife(sa, L, w))
        for q in (0, 1):
            z[:, 2 * i + q], zr[:, 2 * i + q], E[:, 2 * i + q] = zi, zri, np.exp(-2j * k * L)
        if i < G:
            gi = bz.quelle(sa, L, xp, d, breite, tempo, 0.0, w, kipp=bz.KIPP[instrument])
            g[:, 2 * i], g[:, 2 * i + 1] = gi * np.cos(a), gi * np.sin(a)
    PP = (phi[:, :, None] * phi[:, None, :]).reshape(n0, D * D).astype(complex)
    DP = maske.reshape(D * D, 7).T.astype(complex)
    F, eins = np.empty((len(w), S), dtype=complex), np.eye(D)
    for b0 in range(0, len(w), dg.BLOCK):
        b = slice(b0, b0 + dg.BLOCK)
        ws = w[b]
        Y = (dg.uebertragung(ws, kp["f"][:n0], kp["eta"][:n0], None) @ PP
             + dg.uebertragung(ws, bz.DAEMPFER_MITTEN, np.full(7, bz.DAEMPFER_ETA), None) @ DP).reshape(-1, D, D)
        M = np.linalg.solve(eins[None] + Y * z[b][:, None, :], 2 * Y * zr[b][:, None, :])
        v = np.linalg.solve(eins[None] + E[b][:, :, None] * (M - eins[None]), g[b][:, :, None])[:, :, 0]
        F[b] = (2 * zr[b] * v - z[b] * (M @ v[:, :, None])[:, :, 0])[:, 0::2]
    reihe = list(dict.fromkeys(punkte))
    je_punkt = [F[:, [i for i in range(S) if punkte[i] == p]].sum(axis=1) for p in reihe]
    v, en = ps.VORLAUF, ps.VORLAUF + 0.4
    aus.append(f"fall {name} {instrument} taste {taste} gezupft {G} frei {S - G} punkte {len(reihe)}")
    for sa, L, t in saiten[G:]:
        aus.append(f"frei stegpunkt {t} laenge {zahl(L)} T {zahl(sa['T'])} m {zahl(sa['m'])}")
    kraefte = []
    for p, Fp in zip(reihe, je_punkt):
        x = ps.zeit(Fp[:, None])[:, 0]
        kraefte.append(x)
        aus.append(f"punkt {kp['tasten'][p]} {zahl(bz.band_db(x, v, v + 1.0))} {zahl(bz.band_db(x, 1.0, 3.0))} "
                   + " ".join(zahl(bz.band_db(x, v, en, lo, hi)) for lo, hi in bz.OBEN))
    for n, (hz, frueh, spaet) in enumerate(kd.teiltoene(kraefte[0], 440.0 * 2 ** ((taste - 69) / 12)), 1):
        aus.append(f"teilton {n} {zahl(hz)} {zahl(frueh)} {zahl(spaet)}")
    druck, glatt = 0.0, []
    for p, Fp in zip(reihe, je_punkt):
        _, Hz, _ = ps.koerper_kurven2(kp, p, w, tan)
        druck = druck + Fp[:, None] * Hz
        glatt.append(ps.zeit(Fp[:, None] * bz.glatte_abstrahlung(Hz, w)))
    x, y = ps.zeit(druck), np.concatenate(glatt, axis=1)
    for was, q in (("hoerort", x), ("hoerortglatt", y)):
        aus.append(f"{was} {zahl(ps.momentary_max(q))} {zahl(ps.rms_db(q, 1, 2) - ps.rms_db(q, v, en))}")
    print(f"{name}: {G} gezupft, {S - G} frei, {len(reihe)} Punkte, Hoerort {ps.momentary_max(x):.2f} LUFS ({time.time() - t0:.0f} s)", flush=True)


def main():
    ziel = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "projects/apps/LumiViz/tests/common/TestSupport/werte/zupf_mitschwingen.txt"
    aus = ["# Bezug des Kerns pluckedString mit Mitschwingen (34k-7d-5, S227) - nicht von Hand aendern",
           "# geschrieben von docs/modellierung/gezupfte-saite/proben/2026-11-30_S227_bezug_mitschwingen.py (dort Rechnung und Spalten)",
           "# fall <name> <instrument> taste <t> gezupft <n> frei <n> punkte <n>",
           "# frei stegpunkt <taste> laenge <m> T <N> m <kg/m>",
           "# punkt <taste> <dB 20 Hz - 20 kHz 0-1 s> <1-3 s> <0-0,4 s 4-8 kHz> <8-12> <12-20>   (der erste der gespielte)",
           "# teilton <n> <Hz> <Pegel frueh dB> <Pegel spaet dB>   (Kraft am gespielten Punkt)",
           "# hoerort / hoerortglatt <Momentary-Maximum LUFS> <Pegel 1-2 s gegen 0-0,4 s dB>",
           "# punktfilter <taste> <dB 0-1 s> <1-3 s>   (nur Harfe: mit dem Filter der Tafel statt genau, S231)"]
    spec = importlib.util.spec_from_file_location("einklang", P / "2026-11-30_S228_pedale_einklang.py")
    ek = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(ek)
    w = ps.frequenzen()
    for name in FAELLE:
        rechne(name, w, aus)
        if name.startswith("harfe_"):
            ek.pe.FAELLE[name] = (int(name.split("_")[1]), (0, 0, 0, 0, 0, 0, 0))   # Pedale in der Mitte
            aus += [f"punktfilter {t} {zahl(a)} {zahl(b)}" for t, a, b in ek.rechne(name, w, "filter")]
    ziel.write_text("\n".join(aus) + "\n", encoding="utf-8", newline="\n")
    print(f"geschrieben: {ziel}")


if __name__ == "__main__":
    main()
