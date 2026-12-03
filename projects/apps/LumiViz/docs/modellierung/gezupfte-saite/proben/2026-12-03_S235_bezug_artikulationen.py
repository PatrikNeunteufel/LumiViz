"""S235, 34k-8d — die Bezugsdatei des Pruefstands fuer die Artikulationen im Kern `pluckedString` (Teilplan 34k-8d,
Konzept §6; Herleitung §10a).

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript> [<ausgabe>]
    Ohne Angabe schreibt es `projects/apps/LumiViz/tests/unit/UnitTests/werte/zupf_artikulationen.txt`.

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
    ziel = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "projects/apps/LumiViz/tests/unit/UnitTests/werte/zupf_artikulationen.txt"
    aus = ["# Bezug des Kerns pluckedString mit Artikulationen (34k-8d, S235) - nicht von Hand aendern",
           "# geschrieben von docs/modellierung/gezupfte-saite/proben/2026-12-03_S235_bezug_artikulationen.py (dort Rechnung und Spalten)",
           "# kraft <dB 0-0,1 s> <0-1 s> <1-3 s> (20 Hz - 20 kHz) | oben <dB 0-0,4 s 4-8 kHz> <8-12> <12-20>",
           "# teilton <n> <Hz> <Pegel frueh dB> <Pegel spaet dB> | hoerortglatt <Momentary-Maximum LUFS> <Pegel 1-2 s gegen 0-0,4 s dB>"]
    palmmute(aus)
    ziel.write_text("\n".join(aus) + "\n", encoding="utf-8", newline="\n")
    print(f"geschrieben: {ziel}")


if __name__ == "__main__":
    main()
