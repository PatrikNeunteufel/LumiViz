"""S235, 34k-8d — die Bezugsdatei des Pruefstands fuer die Artikulationen im Kern `pluckedString` (Teilplan 34k-8d,
Konzept §6; Herleitung §10a).

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript> [<ausgabe>]
    Ohne Angabe schreibt es `projects/apps/LumiViz/tests/common/TestSupport/werte/zupf_artikulationen.txt`.

Je Artikulation ein Teil; jeder Schritt von 34k-8d fuegt seinen dazu, die Datei wird immer ganz geschrieben.

**Palm mute** (8d-1, ZG7 a): genau das Modell des Kerns, geschlossen je Frequenz — vom Steg bis zum letzten Punkt reiner Verzug
auf ganzen Takten der Schleife (96 kHz, c0 = sqrt(T / m)), an jedem Punkt die Streuung eines Widerstands (Reflexion
r = −rho / (2 + rho), Durchgang t = 2 / (2 + rho), rho je Punkt ein Drittel von Mute²), dahinter der Umlauf der Saite um zweimal
den Abstand des letzten Punkts verkuerzt und die Quelle der Saite um diesen Abstand frueher. Von hinten nach vorn: mit
v_zurueck = Gamma v_hin + S hinter einem Punkt ist vor ihm Gamma' = r + t² Gamma / (1 − r Gamma), S' = t S / (1 − r Gamma), ueber
ein Stueck reinen Verzugs der Laenge tau Gamma e^(−2 i w tau), S e^(−i w tau); am Steg E = −Gamma, g = S (wie `stegkraft` des
Pruefstands S234). Ohne Widerstand ist das der Bezug S222.
Je Fall: `kraft`, `oben`, `teilton`, `hoerortglatt` wie der Bezug des Lautenzugs (S228), `gegen` Lautheit (LU), frueher Abfall
(mal) und Grundton (Cent) gegen denselben Ton ohne Hand am Hoerort, `flaeche` Lautheit (LU) und Grundton (Cent) der drei Punkte
gegen die genaue Flaeche (40 Punkte in der Kette, Pruefstand S234 `takt`).

**Up / Down** (8d-5, S238, ZG6 a, UD1 a): Up mit gespiegeltem Winkel und der Stufe um *Up level* versetzt, mit Koerper, der Chor
als Block (`richtung`, siehe dort); `gegen` vergleicht mit Down bei Stufe 0.
"""
import importlib.util
import json
import pathlib
import sys

import numpy as np

ROOT = pathlib.Path.cwd()
P = ROOT / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("artikulationen", P / "2026-12-03_S234_artikulationen.py")
pa = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pa)
bz, ps, kd, ko = pa.bz, pa.ps, pa.kd, pa.ko
zahl = bz.zahl
FS2 = 96000.0                 # kSchleifenRate

# 8d-1: die Vorgaben des Kerns (ZupfSpiel: palmMute, palmMuteFrom, palmMuteTo)
MUTE, VON, BIS = 0.6, 0.020, 0.060
PALM_TASTEN = (40, 45, 55, 64, 69)


def palm_punkte(sa, mute=MUTE, von=VON, bis=BIS):
    """Wie `palmMutePunkte` des Kerns: [(Takte, rho)], drei Mitten gleicher Teile, gleiche Takte zusammen."""
    c0 = np.sqrt(sa["T"] / sa["m"])
    punkte = []
    for i in range(3):
        x = von + (i + 0.5) * (bis - von) / 3
        takte = int(max(1.0, np.round(x * FS2 / c0)))
        if punkte and punkte[-1][0] == takte:
            punkte[-1] = (takte, punkte[-1][1] + mute * mute / 3)
        else:
            punkte.append((takte, mute * mute / 3))
    return punkte


def mit_punkten(E, g, w, punkte):
    """(E, g) am Steg mit Punkten im Ring wie die Schleife des Kerns (siehe Kopf)."""
    if not punkte:
        return E, g
    tau = [t / FS2 for t, _ in punkte]
    gam = -E * np.exp(2j * w * tau[-1])
    s = g * np.exp(1j * w * tau[-1])
    for j in range(len(punkte) - 1, -1, -1):
        rho = punkte[j][1]
        r, t = -rho / (2 + rho), 2 / (2 + rho)
        nenner = 1 - r * gam
        gam, s = r + t * t * gam / nenner, t * s / nenner
        stueck = tau[j] - (tau[j - 1] if j > 0 else 0.0)
        gam, s = gam * np.exp(-2j * w * stueck), s * np.exp(-1j * w * stueck)
    return -gam, s


def palmmute(aus):
    gi = pa.Gitarre()
    w = gi.w
    v = ps.VORLAUF
    aus += ["# --- Palm mute (8d-1, ZG7 a): Gitarre, Note ohne Saite (die hoechste, deren leere Taste nicht darueber liegt)",
            "# fall palmmute_gitarre_<t> taste <t> mute <Mute> von <m> bis <m>",
            "# punkte <Takte> <rho> ...",
            "# kraft / oben / teilton / hoerortglatt wie Lautenzug; gegen <LU> <Abfall frueh mal> <Grundton Cent> gegen ohne Hand;",
            "# flaeche <LU> <Cent>: drei Punkte gegen die genaue Flaeche"]
    for taste in PALM_TASTEN:
        sa, L, stegtaste, xp, d, winkel, breite = gi.note(taste)
        Y, Hz = gi.steg(stegtaste)
        f0 = pa.hz_von(taste)
        k, z, zr, zs = pa.wellen(sa, L, w)
        E0 = np.exp(-2j * k * L)
        g0 = bz.quelle(sa, L, xp, d, breite, 0.0, 0.0, w)
        punkte = palm_punkte(sa)
        E, g = mit_punkten(E0, g0, w, punkte)
        F = pa.stegkraft(zr, zs, E, g, winkel, Y)[:, 0]
        F0 = pa.stegkraft(zr, zs, E0, g0, winkel, Y)[:, 0]
        # die genaue Flaeche (Pruefstand S234): 40 Punkte in der Kette
        z0 = float(np.sqrt(sa["T"] * sa["m"]))
        Eg, gg = pa.kette(k, z, L, punkte=pa.flaeche(VON, BIS, MUTE * MUTE * z0),
                          kraefte=[(xp, pa.zupfkraft(sa, L, xp, d, breite, 0.0, 0.16, w))])
        Fg = pa.stegkraft(zr, zs, Eg, gg, winkel, Y)[:, 0]
        x, gl = ps.zeit(F[:, None])[:, 0], ps.zeit(F[:, None] * bz.glatte_abstrahlung(Hz, w))
        p, p0, pg = ps.zeit(F[:, None] * Hz), ps.zeit(F0[:, None] * Hz), ps.zeit(Fg[:, None] * Hz)
        tt, t0 = kd.teiltoene(x, f0), kd.teiltoene(ps.zeit(F0[:, None])[:, 0], f0)
        tg = kd.teiltoene(ps.zeit(Fg[:, None])[:, 0], f0)
        aus.append(f"fall palmmute_gitarre_{taste} taste {taste} mute {zahl(MUTE)} von {zahl(VON)} bis {zahl(BIS)}")
        aus.append("punkte " + " ".join(f"{t} {zahl(r)}" for t, r in punkte))
        aus.append("kraft " + " ".join(zahl(bz.band_db(x, *f)) for f in ((v, v + 0.1), (v, v + 1.0), (1.0, 3.0))))
        aus.append("oben " + " ".join(zahl(bz.band_db(x, v, v + 0.4, *o)) for o in bz.OBEN))
        for n, t in enumerate(tt, 1):
            aus.append(f"teilton {n} " + " ".join(zahl(q) for q in t))
        aus.append(f"hoerortglatt {zahl(ps.momentary_max(gl))} {zahl(ps.rms_db(gl, 1, 2) - ps.rms_db(gl, v, v + 0.4))}")
        aus.append(f"gegen {zahl(ps.momentary_max(p) - ps.momentary_max(p0))} {zahl(ps.abfall(p)[0] / ps.abfall(p0)[0])} "
                   f"{zahl(1200 * np.log2(tt[0][0] / t0[0][0]))}")
        aus.append(f"flaeche {zahl(ps.momentary_max(p) - ps.momentary_max(pg))} {zahl(1200 * np.log2(tt[0][0] / tg[0][0]))}")
        print(aus[-3], "|", aus[-2], "|", aus[-1], flush=True)


# 8d-2: die Vorgaben des Kerns (ZupfSpiel: harmonicTouch, harmonicPadWidth)
TOUCH, KUPPE = 0.3, 0.010
HOCHPASS = 10.0              # kRestHochpassHz: der Rest ohne seinen Gleichanteil (2. Ordnung)
FLAGEOLETT = ((40, 2), (40, 3), (40, 5), (55, 2), (55, 3), (55, 5), (64, 2), (64, 3), (64, 5))


def flageolett(aus):
    """Flageolett (8d-2, ZG5 a): das Modell des Kerns — die Saite ohne Finger mit den n Bildern der Zupfkraft (Kuppe als
    Gauss-Tiefpass wie die Fingerbreite), dazu der Rest (Zupfkraft weniger Bilder) an der Saite mit Finger (rho = Touch bei
    L − L / n), beides mit dem Koerper (`stegkraft`), senkrecht summiert; der Rest mit dem Hochpass des Kerns (2. Ordnung,
    10 Hz: ohne ihn bliebe sein Gleichanteil stehen, und der Kern schneidet ihn nach 0,2 s ab). Dazu `genau`: die Saite mit Finger und der ganzen
    Kraft ohne Kuppe (Lautheit LU, Energie 0-30 ms / 30-100 ms / 0,1-0,5 s dB des Modells dagegen), `leer`: Energie 0,5 s und
    Lautheit des Modells gegen die leere Saite (S134 an E-Gitarren gemessen −8,6 ... −13,2 dB)."""
    gi = pa.Gitarre()
    w = gi.w
    v = ps.VORLAUF
    aus += ["# --- Flageolett (8d-2, ZG5 a): Gitarre, gegriffen die leere Saite (Taste der Note: gegriffen + round(12 lb n))",
            "# fall flageolett_gitarre_<gegriffen>_<n> taste <klingend> gegriffen <t> teilton <n> touch <rho> kuppe <m>",
            "# kraft / oben / teilton (am Grundton n f1) / hoerortglatt wie Lautenzug;",
            "# genau <LU> <dB 0-30 ms> <30-100 ms> <0,1-0,5 s>: das Modell gegen die Saite mit Finger ohne Kuppe; leer <dB 0,5 s> <LU>"]

    def e(p, von, bis):
        return 10 * np.log10(np.mean(p[int((v + von) * ps.FS):int((v + bis) * ps.FS)] ** 2) + 1e-300)

    for gegriffen, n in FLAGEOLETT:
        sa, L, stegtaste, xp, d, winkel, breite = gi.note(gegriffen)
        Y, Hz = gi.steg(stegtaste)
        k, z, zr, zs = pa.wellen(sa, L, w)
        z0 = float(np.sqrt(sa["T"] * sa["m"]))
        f1 = pa.hz_von(gegriffen)
        f = pa.zupfkraft(sa, L, xp, d, breite, 0.0, 0.16, w)
        tief = np.exp(-(w * KUPPE / np.sqrt(sa["T"] / sa["m"])) ** 2)
        bild = pa.bilder(xp, L, n)
        finger = [(L - L / n, TOUCH * z0)]
        E0, ga = pa.kette(k, z, L, kraefte=[(x, s * f * tief) for x, s in bild])
        Ef, gr = pa.kette(k, z, L, punkte=finger, kraefte=[(xp, f)] + [(x, -s * f) for x, s in bild])
        hp = (1j * w) ** 2 / (1j * w + 2 * np.pi * HOCHPASS) ** 2     # wie der Kern: der Gleichanteil des Rests (kRestHochpassHz)
        F = pa.stegkraft(zr, zs, E0, ga, winkel, Y)[:, 0] + pa.stegkraft(zr, zs, Ef, gr, winkel, Y)[:, 0] * hp
        Eg, gg = pa.kette(k, z, L, punkte=finger, kraefte=[(xp, f)])
        Fg = pa.stegkraft(zr, zs, Eg, gg, winkel, Y)[:, 0]
        E1, g1 = pa.kette(k, z, L, kraefte=[(xp, f)])
        F1 = pa.stegkraft(zr, zs, E1, g1, winkel, Y)[:, 0]
        x, gl = ps.zeit(F[:, None])[:, 0], ps.zeit(F[:, None] * bz.glatte_abstrahlung(Hz, w))
        p, pg, p1 = ps.zeit(F[:, None] * Hz), ps.zeit(Fg[:, None] * Hz), ps.zeit(F1[:, None] * Hz)
        tt = kd.teiltoene(x, n * f1)
        klingend = gegriffen + int(round(12 * np.log2(n)))
        aus.append(f"fall flageolett_gitarre_{gegriffen}_{n} taste {klingend} gegriffen {gegriffen} teilton {n} touch {zahl(TOUCH)} kuppe {zahl(KUPPE)}")
        aus.append("kraft " + " ".join(zahl(bz.band_db(x, *q)) for q in ((v, v + 0.1), (v, v + 1.0), (1.0, 3.0))))
        aus.append("oben " + " ".join(zahl(bz.band_db(x, v, v + 0.4, *o)) for o in bz.OBEN))
        for i, t in enumerate(tt, 1):
            aus.append(f"teilton {i} " + " ".join(zahl(q) for q in t))
        aus.append(f"hoerortglatt {zahl(ps.momentary_max(gl))} {zahl(ps.rms_db(gl, 1, 2) - ps.rms_db(gl, v, v + 0.4))}")
        aus.append(f"genau {zahl(ps.momentary_max(p) - ps.momentary_max(pg))} "
                   + " ".join(zahl(e(p, *q) - e(pg, *q)) for q in ((0, 0.03), (0.03, 0.1), (0.1, 0.5))))
        aus.append(f"leer {zahl(e(p, 0, 0.5) - e(p1, 0, 0.5))} {zahl(ps.momentary_max(p) - ps.momentary_max(p1))}")
        print(aus[-2], "|", aus[-1], flush=True)


# 8d-3: die Vorgaben des Kerns (tapSpeed, pullOffDepth, pullOffAngle; die Saitenlage der Gitarre wie `hoehe` des Pruefstands S234)
TAP, PULL_TIEFE, PULL_WINKEL = 2.6, 0.0017, 60.0    # ZG11 a, LI4 a (S239): das Tempo am Kern an der Stegkraft angepasst
TAPPING = ((40, 5), (40, 12), (55, 5), (55, 12), (64, 5), (64, 12))
PULLOFF = ((40, 7, 5), (55, 7, 5), (64, 7, 5))


def linkehand(aus):
    """Linke Hand (8d-3, ZG8 a): `tapping_gitarre_<leer>_<bund>` — die leere Saite am Bund angeschlagen: das Saitenende geht in
    h / v um die Hoehe h der leeren Saite ueber dem Bund zur Decke hin (`hoehe` S234: Sattel 0,41 mm, am 12. Bund je Saite nach Lee
    2024), die Schnelle laeuft als g = v_Ende e^(−i k L) zum Steg, senkrecht, mit Koerper. `pulloff_gitarre_<leer>_<von>_<bund>` —
    die Quelle des Pull-off allein: ein Zupf am alten Bund (1,7 mm unter 60 Grad, Fingerbreite, ohne Neigung) auf der neuen Laenge."""
    gi = pa.Gitarre()
    w = gi.w
    v = ps.VORLAUF
    M = ps.MENSUR
    aus += ["# --- linke Hand (8d-3, ZG8 a): Gitarre",
            "# fall tapping_gitarre_<leer>_<bund> taste <t> saite <chor> hoehe <m> tempo <m/s>",
            "# fall pulloff_gitarre_<leer>_<von>_<bund> taste <t> saite <chor> von <bund> tiefe <m> winkel <Grad>",
            "# kraft / oben / teilton / hoerortglatt wie Lautenzug"]
    chor = {40: 0, 45: 1, 50: 2, 55: 3, 59: 4, 64: 5}

    def schreibe(name, kopf, F, f0, Hz):
        x, gl = ps.zeit(F[:, None])[:, 0], ps.zeit(F[:, None] * bz.glatte_abstrahlung(Hz, w))
        aus.append(f"fall {name} " + kopf)
        aus.append("kraft " + " ".join(zahl(bz.band_db(x, *q)) for q in ((v, v + 0.1), (v, v + 1.0), (1.0, 3.0))))
        aus.append("oben " + " ".join(zahl(bz.band_db(x, v, v + 0.4, *o)) for o in bz.OBEN))
        for i, t in enumerate(kd.teiltoene(x, f0), 1):
            aus.append(f"teilton {i} " + " ".join(zahl(q) for q in t))
        aus.append(f"hoerortglatt {zahl(ps.momentary_max(gl))} {zahl(ps.rms_db(gl, 1, 2) - ps.rms_db(gl, v, v + 0.4))}")
        print(aus[-1], flush=True)

    for leer, bund in TAPPING:
        sa = dict(next(s for s in ps.GITARRE if s["taste"] == leer))
        L = M * 2 ** (-bund / 12)
        Y, Hz = gi.steg(leer)
        k, z, zr, zs = pa.wellen(sa, L, w)
        h = pa.hoehe(leer, bund, 0)
        _, g = pa.kette(k, z, L, v_ende=pa.tippschnelle(h, TAP, w))
        F = pa.stegkraft(zr, zs, np.exp(-2j * k * L), g, 0.0, Y)[:, 0]
        schreibe(f"tapping_gitarre_{leer}_{bund}", f"taste {leer + bund} saite {chor[leer]} hoehe {zahl(h)} tempo {zahl(TAP)}", F,
                 pa.hz_von(leer + bund), Hz)
    for leer, von, bund in PULLOFF:
        sa = dict(next(s for s in ps.GITARRE if s["taste"] == leer))
        L1, L2 = M * 2 ** (-von / 12), M * 2 ** (-bund / 12)
        Y, Hz = gi.steg(leer)
        k, z, zr, zs = pa.wellen(sa, L2, w)
        _, g = pa.kette(k, z, L2, kraefte=[(L1, pa.zupfkraft(sa, L2, L1, PULL_TIEFE, 0.0075, 0.0, 0.0, w))])
        F = pa.stegkraft(zr, zs, np.exp(-2j * k * L2), g, PULL_WINKEL, Y)[:, 0]
        schreibe(f"pulloff_gitarre_{leer}_{von}_{bund}", f"taste {leer + bund} saite {chor[leer]} von {von} tiefe {zahl(PULL_TIEFE)} winkel {zahl(PULL_WINKEL)}",
                 F, pa.hz_von(leer + bund), Hz)


# 8d-5: Up / Down (ZG6 a, UD1 a) — (Instrument, Taste, Up level dB); die Tasten mit grossem Unterschied je Teilton (S234 `richtung`)
RICHTUNG = (("gitarre", 40, 0.0), ("gitarre", 45, 0.0), ("gitarre", 55, 0.0), ("gitarre", 57, 0.0), ("gitarre", 57, -6.0),
            ("gitarre", 64, 0.0), ("laute", 53, 0.0), ("oud", 50, 0.0))


def richtung(aus):
    """Up / Down (8d-5, ZG6 a): Up spiegelt den Winkel des Zupfs (die Komponente parallel zur Decke dreht ihr Vorzeichen), *Up
    level* versetzt die Stufe wie eine leisere (Auslenkung und Neigung, GZ6 a). Mit Koerper (die Richtung der Moden am Steg koppelt
    die zwei Polarisationen), ohne mitschwingende Saiten, der Chor als Block wie `richtung` des Pruefstands S234. `gegen`: am Hoerort
    die Lautheit Up gegen Down bei Stufe 0 (LU) und der Teilton mit dem groessten fruehen Unterschied (bis 40 dB unter dem
    staerksten): Nummer, dB."""
    aus += ["# --- Up / Down (8d-5, ZG6 a): Gitarre, Laute, Oud; die Note an der hoechsten Saite, deren leere Taste nicht darueber liegt",
            "# fall up_<instrument>_<taste>[_<dB>] taste <t> uplevel <dB> winkel <Grad des Down>",
            "# kraft / oben / teilton / hoerortglatt wie Lautenzug; gegen <LU> <Teilton> <dB frueh>: Up gegen Down bei Stufe 0"]
    gis = {}
    for instrument, taste, auf in RICHTUNG:
        gi = gis.setdefault(instrument, pa.Gitarre(instrument))
        w = gi.w
        v = ps.VORLAUF
        saiten, laengen, stegtaste, xp, d, winkel, breite, _, _ = bz.eingaben(instrument, taste, 0.0)
        saiten_u, laengen_u, _, _, d_u, _, _, _, stufe_u = bz.eingaben(instrument, taste, auf)
        Y1, Hz = gi.steg(stegtaste)
        S = len(saiten)
        if S > 1:
            Y = np.zeros((len(w), 2 * S, 2 * S), dtype=complex)
            for i in range(S):
                for j in range(S):
                    Y[:, 2 * i:2 * i + 2, 2 * j:2 * j + 2] = Y1
        else:
            Y = Y1
        kipp = bz.KIPP[instrument]
        Fu = bz.stegkraft(saiten_u, laengen_u, xp, d_u, -winkel, breite, 0.0, stufe_u, Y, w, kipp=kipp)[:, 0::2].sum(axis=1)
        Fd = bz.stegkraft(saiten, laengen, xp, d, winkel, breite, 0.0, 0.0, Y, w, kipp=kipp)[:, 0::2].sum(axis=1)
        f0 = pa.hz_von(taste)
        x, gl = ps.zeit(Fu[:, None])[:, 0], ps.zeit(Fu[:, None] * bz.glatte_abstrahlung(Hz, w))
        xd = ps.zeit(Fd[:, None])[:, 0]
        pu, pd = ps.zeit(Fu[:, None] * Hz), ps.zeit(Fd[:, None] * Hz)
        tu, td = kd.teiltoene(x, f0), kd.teiltoene(xd, f0)
        staerkster = max(t[1] for t in td)
        n = max((i for i in range(len(tu)) if td[i][1] >= staerkster - 40.0), key=lambda i: abs(tu[i][1] - td[i][1]))
        name = f"up_{instrument}_{taste}" + (f"_{int(round(-auf))}" if auf != 0.0 else "")
        aus.append(f"fall {name} taste {taste} uplevel {zahl(auf)} winkel {zahl(winkel)}")
        aus.append("kraft " + " ".join(zahl(bz.band_db(x, *q)) for q in ((v, v + 0.1), (v, v + 1.0), (1.0, 3.0))))
        aus.append("oben " + " ".join(zahl(bz.band_db(x, v, v + 0.4, *o)) for o in bz.OBEN))
        for i, t in enumerate(tu, 1):
            aus.append(f"teilton {i} " + " ".join(zahl(q) for q in t))
        aus.append(f"hoerortglatt {zahl(ps.momentary_max(gl))} {zahl(ps.rms_db(gl, 1, 2) - ps.rms_db(gl, v, v + 0.4))}")
        aus.append(f"gegen {zahl(ps.momentary_max(pu) - ps.momentary_max(pd))} {n + 1} {zahl(tu[n][1] - td[n][1])}")
        print(aus[-5 - len(tu)], "|", aus[-1], flush=True)


def pruefen():
    """Ohne Widerstand gleich dem Bezug; ein Punkt gegen die geschlossene Streuung des Pruefstands S234."""
    gi = pa.Gitarre()
    w = gi.w
    sa, L, *_ = gi.note(57)
    k, z, zr, zs = pa.wellen(sa, L, w)
    E0 = np.exp(-2j * k * L)
    g0 = np.ones_like(E0)
    E, g = mit_punkten(E0, g0, w, [(5, 0.0), (9, 0.0)])
    print(f"ohne Widerstand: E {np.max(np.abs(E / E0 - 1)):.2e}, g {np.max(np.abs(g / g0 - 1)):.2e}")
    tau = 7 / FS2
    rho = 0.3
    E1, _ = mit_punkten(E0, g0, w, [(7, rho)])
    r, t = -rho / (2 + rho), 2 / (2 + rho)
    hinten = -E0 * np.exp(2j * w * tau)
    Eg = -np.exp(-2j * w * tau) * (r + t * t * hinten / (1 - r * hinten))
    print(f"ein Punkt gegen die geschlossene Streuung: {np.max(np.abs(E1 / Eg - 1)):.2e}")


def main():
    if len(sys.argv) > 1 and sys.argv[1] == "pruefen":
        pruefen()
        return
    ziel = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "projects/apps/LumiViz/tests/common/TestSupport/werte/zupf_artikulationen.txt"
    aus = ["# Bezug des Kerns pluckedString mit Artikulationen (34k-8d, S235) - nicht von Hand aendern",
           "# geschrieben von docs/modellierung/gezupfte-saite/proben/2026-12-03_S235_bezug_artikulationen.py (dort Rechnung und Spalten)",
           "# kraft <dB 0-0,1 s> <0-1 s> <1-3 s> (20 Hz - 20 kHz) | oben <dB 0-0,4 s 4-8 kHz> <8-12> <12-20>",
           "# teilton <n> <Hz> <Pegel frueh dB> <Pegel spaet dB> | hoerortglatt <Momentary-Maximum LUFS> <Pegel 1-2 s gegen 0-0,4 s dB>"]
    palmmute(aus)
    flageolett(aus)
    linkehand(aus)
    richtung(aus)
    ziel.write_text("\n".join(aus) + "\n", encoding="utf-8", newline="\n")
    print(f"geschrieben: {ziel}")


if __name__ == "__main__":
    main()
