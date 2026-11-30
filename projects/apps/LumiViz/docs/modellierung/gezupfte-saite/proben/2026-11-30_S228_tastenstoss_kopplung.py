"""S228, 34k-7d-6 — der Tastenstoss des Cembalos (GZ10 a, KQ30 a, KQ75 a) am heutigen Bezug: wirkt er nur auf den Boden oder
auch auf die Saite, und welches Gesetz je Stufe.

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript>

Der Stoss ist eine Kraft f(t) senkrecht auf den Boden am Stegpunkt der Taste: Gauss 0,4 ms, Kraftstoss J = 3,8 mN s bei
ff. Die Saite, der Steg und der Ausgang wie `2026-11-26_S222_bezug_zupf.py` (VL7 a, ZI1 a, GZ5 a, GZ5-1 a).

  einfach    die Kraft kommt zur Stegkraft dazu, die Saite merkt nichts (so rechneten die Proben S200 und S220)
  gekoppelt  die Kraft bewegt den Steg, an dem die Saite haengt: u = Y (F + f), F = 2 z v+ - z u, also
             u = M v+ + m mit m = (1 + Y z)^-1 Y f, v+ (1 + E (M - 1)) = g - E m; der Boden traegt F + f

Gemessen je Taste: Lautheit am Hoerort (genau und mit geglaetteter Abstrahlung GH1 a, Momentary-Maximum), Anteil des
Stosses, Band 30-300 Hz in den ersten 0,2 s, der Ausklang 1-2 s gegen 0-0,4 s, die Teiltoene der Kraft der Saite.
Gesetz je Stufe: GZ10 a „10 dB weniger je Stufe“ (ff, mf, pp = 0, -9, -18 dB) heisst 10/9 dB je dB; die Probe S220 rechnete
0 / -9 / -18 dB. Beide gegen die Mediane aus Penttinen 2006 Abb. 6 (KQ75 a).
"""
import importlib.util
import json
import pathlib

import numpy as np
import scipy.signal as sig

ROOT = pathlib.Path.cwd()
P = ROOT / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("bezug", P / "2026-11-26_S222_bezug_zupf.py")
bz = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bz)
ps, kd = bz.ps, bz.kd

J = 0.0038
SIGMA = 0.0004
TASTEN = (36, 48, 60, 72, 84)
ZIEL = {"pp-ff": (1.25, 2.50, 2.00, 1.25, 1.25), "pp-mf": (1.00, 1.25, 2.00, 1.00, 0.50), "mf-ff": (0.50, 1.50, 1.50, 1.00, 0.25)}
TAB1 = {"pp-ff": 1.68, "pp-mf": 1.08, "mf-ff": 0.98}
STUFE = {"ff": 0.0, "mf": -9.0, "pp": -18.0}


def stegadmittanz(kp, roh, punkt, w):
    """Y der Moden der Datei mit ihrer Richtung und dem Daempfer (nur senkrecht), wie `bz.rechne`."""
    n0 = len(roh["modes"])
    tan = ps.richtung_von(kp)
    nur = {"f": kp["f"][:n0], "eta": kp["eta"][:n0], "steg": kp["steg"][:n0], "G": kp["G"][:n0]}
    Y, _ = ps.koerper_matrix(nur, w, tan[:n0], [punkt])
    _, phi2 = bz.daempfer(roh["statistical"], punkt)
    wn = 2 * np.pi * bz.DAEMPFER_MITTEN
    Y[:, 0, 0] += (1j * w[:, None] / (wn[None, :] ** 2 - w[:, None] ** 2 + 1j * bz.DAEMPFER_ETA * wn[None, :] * w[:, None])) @ phi2
    _, Hz, _ = ps.koerper_kurven2(kp, punkt, w, tan)
    return Y, Hz


def loese(taste, Y, w, fz):
    """(Kraft der Saite aus dem Zupf allein, Kraft der Saite aus dem Stoss fz allein; je senkrecht) — linear, also einzeln."""
    saiten, laengen, _, xp, d, winkel, breite, tempo, neigung = bz.eingaben("cembalo", taste, 0.0)
    sa, L = saiten[0], laengen[0]
    k, z0 = bz.wellen_kausal(sa, L, w)
    zr, z = bz.stegimpedanz(z0, bz.steife(sa, L, w))
    E = np.exp(-2j * k * L)
    gi = bz.quelle(sa, L, xp, d, breite, tempo, neigung, w, kipp=0.0)
    a = np.radians(winkel)
    g = np.stack([gi * np.cos(a), gi * np.sin(a)], axis=1)
    f = np.stack([fz, 0 * fz], axis=1)
    eins = np.eye(2)
    A = eins[None] + Y * z[:, None, None]
    M = np.linalg.solve(A, 2 * Y * zr[:, None, None])
    m = np.linalg.solve(A, (Y @ f[:, :, None]))[:, :, 0]
    S = eins[None] + E[:, None, None] * (M - eins[None])

    def kraft(rechts, dazu):
        v = np.linalg.solve(S, rechts[:, :, None])[:, :, 0]
        u = (M @ v[:, :, None])[:, :, 0] + dazu
        return (2 * zr[:, None] * v - z[:, None] * u)[:, 0]

    return kraft(g, 0.0), kraft(-E[:, None] * m, m)


def main():
    w = ps.frequenzen()
    kp = ps.lade_koerper("harpsichord")
    roh = json.loads((ps.KOERPER / "harpsichord.lvinstbody").read_text(encoding="utf-8"))
    fz = J * np.exp(-0.5 * (w * SIGMA) ** 2)
    sos = sig.butter(4, [30.0, 300.0], btype="bandpass", fs=ps.FS, output="sos")
    v = ps.VORLAUF
    daten = {}
    print("Taste | Lautheit ohne Stoss LUFS genau / glatt | + Stoss einfach / gekoppelt (LU, genau; glatt) | gekoppelt minus einfach (LU genau; glatt) | "
          "Band 30-300 Hz 0-0,2 s einfach / gekoppelt (dB gegen ohne) | 1-2 s gegen 0-0,4 s: ohne / einfach / gekoppelt (dB)")
    for taste in TASTEN:
        punkt = kp["tasten"].index(taste)
        Y, Hz = stegadmittanz(kp, roh, punkt, w)
        Fs, Fk = loese(taste, Y, w, fz)
        Hg = bz.glatte_abstrahlung(Hz, w)
        teile = {"saite": Fs, "stoss": fz, "rueck": Fk}
        p = {n: ps.zeit(x[:, None] * Hz) for n, x in teile.items()}
        pg = {n: ps.zeit(x[:, None] * Hg) for n, x in teile.items()}
        kz = {n: ps.zeit(x[:, None])[:, 0] for n, x in teile.items()}
        daten[taste] = (p, pg)
        l0, g0 = ps.momentary_max(p["saite"]), ps.momentary_max(pg["saite"])
        e, k = p["saite"] + p["stoss"], p["saite"] + p["stoss"] + p["rueck"]
        eg, kg = pg["saite"] + pg["stoss"], pg["saite"] + pg["stoss"] + pg["rueck"]

        def tief(x):
            y = sig.sosfilt(sos, x, axis=0)
            return 10 * np.log10(np.mean(y[int(v * ps.FS):int((v + 0.2) * ps.FS)] ** 2))

        def aus(x):
            return ps.rms_db(x, 1, 2) - ps.rms_db(x, v, v + 0.4)
        le, lk, ge, gk = (ps.momentary_max(x) for x in (e, k, eg, kg))
        print(f"{taste:3d} | {l0:7.2f} / {g0:7.2f} | {le - l0:+.3f} / {lk - l0:+.3f}; {ge - g0:+.3f} / {gk - g0:+.3f} | {lk - le:+.3f}; {gk - ge:+.3f} | "
              f"{tief(e) - tief(p['saite']):+.2f} / {tief(k) - tief(p['saite']):+.2f} | {aus(p['saite']):.2f} / {aus(e):.2f} / {aus(k):.2f}", flush=True)
        f0 = 440.0 * 2 ** ((taste - 69) / 12)
        a1, a2 = kd.teiltoene(kz["saite"], f0), kd.teiltoene(kz["saite"] + kz["rueck"], f0)
        print("      Teiltoene 1-12 der Kraft der Saite, gekoppelt minus ohne (frueh / spaet dB): "
              + "  ".join(f"{y[1] - x[1]:+.2f}/{y[2] - x[2]:+.2f}" for x, y in zip(a1, a2)), flush=True)
    for gesetz, je in (("10/9 dB je dB (GZ10 a: 10 dB je Stufe)", 10 / 9), ("1 dB je dB (Probe S220)", 1.0)):
        for art in ("einfach", "gekoppelt"):
            d, fehl, mittel = {}, [], []
            for paar, ziel in ZIEL.items():
                a, b = paar.split("-")

                def laut(t, stufe):
                    p = daten[t][0]
                    stoss = p["stoss"] + (p["rueck"] if art == "gekoppelt" else 0.0)
                    return ps.momentary_max(p["saite"] * 10 ** (STUFE[stufe] / 18 / 20) + stoss * 10 ** (je * STUFE[stufe] / 20))
                d[paar] = [laut(t, b) - laut(t, a) for t in TASTEN]
                fehl += [x - y for x, y in zip(d[paar], ziel)]
                mittel.append(np.mean(d[paar]) - TAB1[paar])
            print(f"{gesetz}, {art}: " + " | ".join(f"{k} " + " ".join(f"{x:4.2f}" for x in q) for k, q in d.items())
                  + f" | rms gegen die Mediane {np.sqrt(np.mean(np.square(fehl))):.3f} dB, gegen Tab. 1 {np.sqrt(np.mean(np.square(mittel))):.3f} dB", flush=True)


if __name__ == "__main__":
    main()
