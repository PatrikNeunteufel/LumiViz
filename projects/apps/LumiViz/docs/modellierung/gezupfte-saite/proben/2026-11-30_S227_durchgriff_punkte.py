"""S227, 34k-7d-5 — Probe: der Durchgriff des Stegs zwischen den Stegpunkten (Herleitung §12, "Durchgriff je Stegpunkt").

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript> [<fall> ...]
    Faelle: gitarre_57 laute_43 oud_45 harfe_36 harfe_48 harfe_60 harfe_72 harfe_96 (ohne Angabe alle)

Mehrere Saiten haengen an mehreren Stegpunkten eines Koerpers (GZ3 a, GZ8 a): die gespielte Saite (oder der Chor) und die
uebrigen leer (Harfe: Oktaven, Quinten, Quarten, 20 Saiten, Pedale in der Mitte). Der Steg im Takt ist linear und
zeitinvariant, seine Admittanz im Takt also geschlossen berechenbar (z = Moden "foh", H_d wie `2026-11-28_S225_steg_zaehler.py`).
Drei Fassungen derselben Rechnung (Formeln der Herleitung §6, Umlauf genau, dieselbe Quelle):

  stetig     die Moden stetig: der Bezug
  voll       im Takt mit vollem Durchgriff zwischen allen Punkten (ein Gleichungssystem 2P x 2P, vorab invertiert)
  je Punkt   im Takt, der Durchgriff B0 nur innerhalb eines Stegpunkts (GZ8 a, Probe S200): zwischen den Punkten fehlt
             im Takt der Anteil M_ij = Summe Re B0 e_i e_j, die Kraft des Nachbarn wirkt erst ueber den Zustand danach

je bei 48 und 96 kHz (SU1 a: der Kern rechnet bei 96). Der Daempfer ueber 5 kHz (GZ5-1 a) haengt je Stegpunkt fuer sich
(unabhaengige statistische Moden: der Mittelwert der Kopplung ist null), nur senkrecht.

Gemessen gegen "stetig": Lautheit (Momentary) und Nachklang (1-2 s gegen die ersten 0,4 s) am Hoerort (alle Moden samt
statistischem Teil), Summe der Stegkraft senkrecht im Band 20 Hz - 20 kHz 0-1 s / 1-3 s, in 4-8 / 8-12 / 12-20 kHz (0-0,4 s),
Lage der Teiltoene 1-12 (Cent). Dazu die Passivitaet: der kleinste Eigenwert des hermiteschen Teils von Y auf dem
Einheitskreis (0 Hz bis fs/2), bezogen auf den groessten Betrag der Diagonale - negativ heisst: die Fassung kann anwachsen.

Saite ohne VL7 a / ZI1 a (Wellenzahl und z = T k / w des Pruefstands) - fuer alle Fassungen gleich. Schreibt nichts.
"""
import importlib.util
import json
import pathlib
import sys
import time

import numpy as np

ROOT = pathlib.Path.cwd()
P = ROOT / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"


def lade(name, datei):
    spec = importlib.util.spec_from_file_location(name, P / datei)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


bz = lade("bezug", "2026-11-26_S222_bezug_zupf.py")
hm = lade("harfe", "2026-11-16_S200_harfe_mitschwingen.py")
ps, kd = bz.ps, bz.kd
BLOCK = 256


def fall(name):
    """(Koerper, Saiten [(Werte, Laenge, Stegtaste)], gespielte Indizes, x_p, d, Winkel, Breite, Tempo, Taste)."""
    instrument, taste = name.split("_")
    taste = int(taste)
    saiten, laengen, stegtaste, xp, d, winkel, breite, tempo, _ = bz.eingaben(instrument, taste, 0.0)
    gespielt = [(s, L, stegtaste) for s, L in zip(saiten, laengen)]
    rest = []
    if instrument == "gitarre":
        rest = [(dict(s), ps.MENSUR, s["taste"]) for s in ps.GITARRE if s["taste"] != stegtaste]
    elif instrument in ("laute", "oud"):
        ch, mensur, cent = ps.choere(instrument)
        for t, sai in ch:
            if t == stegtaste:
                continue
            gleich = len(sai) == 2 and abs(sai[0]["hz"] - sai[1]["hz"]) < 1e-9
            rest += [(s, mensur * 2 ** ((-0.5 if i == 0 else 0.5) * cent / 1200) if gleich else mensur, t) for i, s in enumerate(sai)]
    else:
        alle = hm.saiten()
        offen = [t for t, _, _ in alle]
        s = next(offen.index(taste - v) for v in (1, 2, 0) if taste - v in offen)
        rest = [(alle[j][1], alle[j][2], alle[j][0] + 1) for j in hm.auswahlen(s, len(alle))["O+Q"] if j != s]
    return bz.KOERPER[instrument], gespielt + rest, len(gespielt), xp, d, winkel, breite, tempo, taste


def takt_moden(f, eta, fs):
    dt = 1.0 / fs
    wn = 2 * np.pi * f
    beta = eta * wn
    wd = np.sqrt(np.maximum(1e-12, wn * wn - 0.25 * beta * beta))
    lam = -0.5 * beta + 1j * wd
    c = lam / (1j * wd)
    pol = np.exp(lam * dt)
    x = lam * dt
    return pol, c * (pol - 1 - x) / (lam * x), c * (pol * (x - 1) + 1) / (lam * x)


def uebertragung(w, f, eta, fs):
    """Frequenz x Moden: die Uebertragung je Mode stetig (fs None) oder im Takt."""
    if fs is None:
        wn = 2 * np.pi * f
        return 1j * w[:, None] / (wn[None, :] ** 2 - w[:, None] ** 2 + 1j * eta[None, :] * wn[None, :] * w[:, None])
    pol, B0, B1 = takt_moden(f, eta, fs)
    q = np.exp(-1j * w / fs)[:, None]
    return 0.5 * ((B0 + B1 * q) / (1 - pol * q) + (np.conj(B0) + np.conj(B1) * q) / (1 - np.conj(pol) * q))


def main():
    namen = sys.argv[1:] or ["gitarre_57", "laute_43", "oud_45", "harfe_36", "harfe_48", "harfe_60", "harfe_72", "harfe_96"]
    w = ps.frequenzen()
    for name in namen:
        t0 = time.time()
        koerper, saiten, G, xp, d, winkel, breite, tempo, taste = fall(name)
        kp = ps.lade_koerper(koerper)
        roh = json.loads((ps.KOERPER / f"{koerper}.lvinstbody").read_text(encoding="utf-8"))
        tan = ps.richtung_von(kp)
        n0 = len(roh["modes"])
        S, D = len(saiten), 2 * len(saiten)
        punkte = [kp["tasten"].index(t) for _, _, t in saiten]
        phi = np.zeros((len(kp["f"]), D))
        phi[:, 0::2] = kp["steg"][:, punkte]
        phi[:, 1::2] = kp["steg"][:, punkte] * tan[:, None]
        e = phi[:n0]
        gleicher = np.repeat(np.repeat(np.equal.outer(punkte, punkte), 2, 0), 2, 1)
        je_punkt = {p: bz.daempfer(roh["statistical"], p)[1] for p in set(punkte)}
        # der Daempfer als Block: gleicher Punkt, beide senkrecht
        maske = np.zeros((D, D, 7))
        for i in range(S):
            for j in range(S):
                if punkte[i] == punkte[j]:
                    maske[2 * i, 2 * j] = je_punkt[punkte[i]]
        E, z, g = (np.zeros((len(w), D), dtype=complex) for _ in range(3))
        a = np.radians(winkel)
        for i, (sa, L, _) in enumerate(saiten):
            k, z0 = ps.saite_wellen(sa, w)
            z[:, 2 * i] = z[:, 2 * i + 1] = z0
            E[:, 2 * i] = E[:, 2 * i + 1] = np.exp(-2j * k * L)
            if i < G:
                breit = np.exp(-(w * breite / np.sqrt(sa["T"] / sa["m"])) ** 2) * bz.quellfilter(w, 0.0, 0.0)
                fk = -(sa["T"] * d * L / (xp * (L - xp))) / (1j * w) * breit
                gi = fk / (2 * z0) * (np.exp(-1j * k * xp) - np.exp(-1j * k * (2 * L - xp)))
                if tempo:
                    q = -sa["m"] * (tempo / d) * breit
                    gi = gi + q / (2 * z0) * (bz.dreieck_integral(k, xp, L, d) - np.exp(-2j * k * L) * bz.dreieck_integral(-k, xp, L, d))
                g[:, 2 * i], g[:, 2 * i + 1] = gi * np.cos(a), gi * np.sin(a)
        PP = (e[:, :, None] * e[:, None, :]).reshape(n0, D * D).astype(complex)
        DP = maske.reshape(D * D, 7).T.astype(complex)
        senk = phi[:, 0::2]
        PG = (senk[:, :, None] * kp["G"][:, None, :]).reshape(len(phi), -1)
        O = kp["G"].shape[1]
        fassungen = {"stetig": (None, False)}
        for fs in (48000, 96000):
            fassungen[f"voll {fs // 1000}"] = (fs, False)
            fassungen[f"je Punkt {fs // 1000}"] = (fs, True)
        Moff = {}
        for fs in (48000, 96000):
            _, B0, _ = takt_moden(kp["f"][:n0], kp["eta"][:n0], fs)
            Moff[fs] = np.where(gleicher, 0.0, np.einsum("n,na,nb->ab", B0.real, e, e))
        F = {n: np.empty((len(w), D), dtype=complex) for n in fassungen}
        p = {n: np.empty((len(w), O), dtype=complex) for n in fassungen}
        eins = np.eye(D)
        wn = 2 * np.pi * kp["f"]
        for b0 in range(0, len(w), BLOCK):
            b = slice(b0, b0 + BLOCK)
            ws = w[b]
            nenner = 1.0 / (wn[None, :] ** 2 - ws[:, None] ** 2 + 1j * kp["eta"][None, :] * wn[None, :] * ws[:, None])
            H = ((-ws[:, None] ** 2 * nenner) @ PG).reshape(len(ws), S, O)
            Yje = {}
            for n, (fs, off) in fassungen.items():
                if fs not in Yje:
                    Yje[fs] = (uebertragung(ws, kp["f"][:n0], kp["eta"][:n0], fs) @ PP
                               + uebertragung(ws, bz.DAEMPFER_MITTEN, np.full(7, bz.DAEMPFER_ETA), fs) @ DP).reshape(-1, D, D)
                Y = Yje[fs] - Moff[fs] if off else Yje[fs]
                YZ = Y * z[b][:, None, :]
                M = np.linalg.solve(eins[None] + YZ, 2 * YZ)
                v = np.linalg.solve(eins[None] + E[b][:, :, None] * (M - eins[None]), g[b][:, :, None])[:, :, 0]
                F[n][b] = z[b] * (2 * v - (M @ v[:, :, None])[:, :, 0])
                p[n][b] = np.einsum("fa,fao->fo", F[n][b][:, 0::2], H)
        # Passivitaet auf dem Einheitskreis: je Punkt nur die unterschiedlichen Punkte (die Chorsaiten sind gleich)
        erste = [punkte.index(q) for q in dict.fromkeys(punkte)]
        idx = [x for i in erste for x in (2 * i, 2 * i + 1)]
        passiv = {}
        for fs in (48000, 96000):
            hz = np.unique(np.concatenate([np.geomspace(5, fs / 2, 1500), kp["f"][:n0]]))
            wr = 2 * np.pi * hz + 0j
            Y = (uebertragung(wr, kp["f"][:n0], kp["eta"][:n0], fs) @ PP
                 + uebertragung(wr, bz.DAEMPFER_MITTEN, np.full(7, bz.DAEMPFER_ETA), fs) @ DP).reshape(-1, D, D)
            for n, Yv in ((f"voll {fs // 1000}", Y), (f"je Punkt {fs // 1000}", Y - Moff[fs])):
                Yv = Yv[:, idx][:, :, idx]
                herm = 0.5 * (Yv + np.conj(np.swapaxes(Yv, 1, 2)))
                ew = np.linalg.eigvalsh(herm)
                j = int(np.argmin(ew[:, 0]))
                diag = np.abs(np.einsum("faa->fa", Yv)).max()
                passiv[n] = (ew[j, 0] / diag, hz[j], float(np.mean(ew[:, 0] < -1e-9 * diag)))
        v, en = ps.VORLAUF, ps.VORLAUF + 0.4

        def masse(n):
            kraft = ps.zeit(F[n][:, 0::2].sum(axis=1)[:, None])[:, 0]
            x = ps.zeit(p[n])
            return (ps.momentary_max(x), ps.rms_db(x, 1, 2) - ps.rms_db(x, v, en), bz.band_db(kraft, v, v + 1.0), bz.band_db(kraft, 1.0, 3.0),
                    *(bz.band_db(kraft, v, v + 0.4, lo, hi) for lo, hi in bz.OBEN), kd.teiltoene(kraft, 440.0 * 2 ** ((taste - 69) / 12)))
        bezug = masse("stetig")
        print(f"{name}: {S} Saiten an {len(set(punkte))} Punkten, {n0} Moden; Bezug {bezug[0]:.2f} LUFS, Nachklang {bezug[1]:.2f} dB "
              f"({time.time() - t0:.0f} s)")
        print("    Fassung        LU       Nachkl.  Kraft 0-1   1-3 s | 4-8  8-12  12-20 kHz | Teiltoene Cent | kleinster EW / |Y| bei Hz, Anteil < 0")
        for n in fassungen:
            if n == "stetig":
                continue
            m = masse(n)
            cent = [1200 * np.log2(x[0] / y[0]) for x, y in zip(m[7], bezug[7])]
            ew = passiv[n]
            print(f"    {n:12s} {m[0] - bezug[0]:+8.4f} {m[1] - bezug[1]:+8.4f}  {m[2] - bezug[2]:+8.4f} {m[3] - bezug[3]:+8.4f} | "
                  + " ".join(f"{m[q] - bezug[q]:+6.3f}" for q in (4, 5, 6)) + f" | {np.abs(cent).max():8.4f} | {ew[0]:+.2e} {ew[1]:8.0f} {ew[2]:.3f}", flush=True)


if __name__ == "__main__":
    main()
