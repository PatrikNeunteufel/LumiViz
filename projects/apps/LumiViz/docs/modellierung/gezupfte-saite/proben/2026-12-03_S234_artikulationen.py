"""S234, 34k-8a — Pruefstand der Artikulationen am Kern `pluckedString` (ZG1 a, ZG4 a): Up / Down, Palm mute, Flageolett,
Tapping, Hammer-on, Pull-off. Ohne App, geschlossen je Frequenz wie der Bezug S222.

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript> pruefen | richtung | daempfer | flageolett | linkehand

Die Saite vom Steg (x = 0) bis zum Ende (x = L, Sattel, Bund oder Finger) als Kette in (v, F): v die Schnelle, F die Kraft, die
das linke Stueck auf das rechte ausuebt, F = z (v_r − v_l) mit der nach rechts und der nach links laufenden Welle.
  Stueck der Laenge l:   [v; F] <- [[cos kl, −i sin kl / z], [−i z sin kl, cos kl]] [v; F]
  Punkt mit Impedanz Z_e und Kraft f von aussen:   F <- F − Z_e v + f
  Ende:   v(L) = v_ende (starr 0; beim Tippen die Schnelle, mit der der Finger die Saite auf den Bund setzt)
Am Steg ist v_r die Welle, die der Steg in die Saite schickt (u − v+), v_l die, die auf ihn zulaeuft (v+). Aus
[v; F](L) = A [v_r; v_l] + b folgt  v+ = −E (u − v+) + g  mit  E = A00 / A01,  g = (v_ende − b0) / A01 —
der Umlauf E und die Quelle g, wie `stegkraft` des Bezugs sie braucht. Ohne Punkte E = e^(−2 i k L) und fuer eine Kraft f bei
x_p g = f / (2 z) (e^(−i k x_p) − e^(−i k (2 L − x_p))): die Quelle des Bezugs (`pruefen`).

z ist hier z0 (1 + x) der steifen Saite (ZI1 a), wie in `quelle` des Bezugs.
"""
import importlib.util
import json
import pathlib
import sys

import numpy as np

ROOT = pathlib.Path.cwd()
P = ROOT / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("kopplung", P / "2026-11-30_S228_tastenstoss_kopplung.py")
ko = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ko)
bz, ps, kd = ko.bz, ko.ps, ko.kd


# ---------------------------------------------------------------- die Saite als Kette
def wellen(sa, L, w):
    """(k, z der Kette, Zr und Z am Steg) — wie der Bezug (VL7 a, ZI1 a)."""
    k, z0 = bz.wellen_kausal(sa, L, w)
    x = bz.steife(sa, L, w)
    zr, z = bz.stegimpedanz(z0, x)
    return k, z0 * (1 + x), zr, z


def kette(k, z, L, punkte=(), kraefte=(), v_ende=0.0, vorn=None):
    """(E, g) der Saite mit Punkten [(x, Z_e)] und Kraeften [(x, f)]; x vom Steg, Z_e und f Zahl oder Feld ueber w.
    `vorn` = (k_A, x_A): bis x_A laeuft die Welle mit k_A statt k (der Kandidat im Takt: ein Stueck reiner Verzug)."""
    stellen = sorted([(x, "p", q) for x, q in punkte] + [(x, "f", q) for x, q in kraefte], key=lambda s: s[0])
    eins = np.ones_like(k)
    a00, a01, a10, a11 = eins.copy(), eins.copy(), z * eins, -z * eins
    b0, b1 = 0 * eins, 0 * eins
    ort = 0.0

    def stueck(l, kk=None):
        nonlocal a00, a01, a10, a11, b0, b1
        kk = k if kk is None else kk
        c, s = np.cos(kk * l), np.sin(kk * l)
        a00, a10 = c * a00 - 1j * s / z * a10, -1j * z * s * a00 + c * a10
        a01, a11 = c * a01 - 1j * s / z * a11, -1j * z * s * a01 + c * a11
        b0, b1 = c * b0 - 1j * s / z * b1, -1j * z * s * b0 + c * b1

    for x, art, q in stellen:
        assert 0.0 <= x <= L, "Stelle ausserhalb der Saite"
        if vorn is not None and ort < vorn[1]:
            grenze = min(x, vorn[1])
            stueck(grenze - ort, vorn[0])
            ort = grenze
        stueck(x - ort)
        ort = x
        if art == "p":
            a10, a11, b1 = a10 - q * a00, a11 - q * a01, b1 - q * b0
        else:
            b1 = b1 + q
    if vorn is not None and ort < vorn[1]:
        stueck(vorn[1] - ort, vorn[0])
        ort = vorn[1]
    stueck(L - ort)
    return a00 / a01, (v_ende - b0) / a01


def flaeche(von, bis, widerstand, teile=None):
    """Ein Widerstand `widerstand` (N s/m, im Ganzen) gleich verteilt ueber von ... bis als Punkte je rund 1 mm."""
    teile = teile or max(1, int(round((bis - von) / 0.001)))
    return [(von + (i + 0.5) * (bis - von) / teile, widerstand / teile) for i in range(teile)]


def zupfkraft(sa, L, xp, d, breite, stufe, kipp, w):
    """Die Kraftstufe des Zupfs am Zupfpunkt, wie `quelle` des Bezugs: −F0 / (i w), Fingerbreite, Quellfilter."""
    T, m = sa["T"], sa["m"]
    return -(T * d * L / (xp * (L - xp))) / (1j * w) * np.exp(-(w * breite / np.sqrt(T / m)) ** 2) * bz.quellfilter(w, stufe, kipp)


def tippschnelle(h, tempo, w):
    """Das Ende der Saite geht in tau = h / tempo um h zur Decke hin (gleichfoermig): v(t) = −tempo fuer 0 < t < tau."""
    tau = h / tempo
    return -h * (1 - np.exp(-1j * w * tau)) / (1j * w * tau) * bz.quellfilter(w, 0.0, 0.0)


def stegkraft(zr, z, E, g, winkel, Y):
    """Die Kraft der Saite am Steg (Frequenz x 2: senkrecht, parallel), wie `stegkraft` des Bezugs fuer eine Saite."""
    a = np.radians(winkel)
    g2 = np.stack([g * np.cos(a), g * np.sin(a)], axis=1)
    eins = np.eye(2)
    M = np.linalg.solve(eins[None] + Y * z[:, None, None], 2 * Y * zr[:, None, None])
    v = np.linalg.solve(eins[None] + E[:, None, None] * (M - eins[None]), g2[:, :, None])[:, :, 0]
    return 2 * zr[:, None] * v - z[:, None] * (M @ v[:, :, None])[:, :, 0]


# ---------------------------------------------------------------- Instrument und Messung
class Gitarre:
    def __init__(self, instrument="gitarre"):
        self.instrument = instrument
        name = bz.KOERPER[instrument]
        self.kp = ps.lade_koerper(name)
        self.roh = json.loads((ps.KOERPER / f"{name}.lvinstbody").read_text(encoding="utf-8"))
        self.w = ps.frequenzen()
        self._y = {}

    def steg(self, stegtaste):
        if stegtaste not in self._y:
            self._y[stegtaste] = ko.stegadmittanz(self.kp, self.roh, self.kp["tasten"].index(stegtaste), self.w)
        return self._y[stegtaste]

    def note(self, taste, stufe=0.0):
        saiten, laengen, stegtaste, xp, d, winkel, breite, _, _ = bz.eingaben(self.instrument, taste, stufe)
        return saiten[0], laengen[0], stegtaste, xp, d, winkel, breite


def messe(Fz, Hz, f0, w):
    """Lautheit am Hoerort (LUFS), Energie des Drucks in 0,5 s (dB), Teiltoene der Kraft (Hz, frueh, spaet)."""
    x = ps.zeit(Fz[:, None])[:, 0]
    p = ps.zeit(Fz[:, None] * Hz)
    v = ps.VORLAUF
    e = 10 * np.log10(np.mean(p[int(v * ps.FS):int((v + 0.5) * ps.FS)] ** 2) + 1e-300)
    return {"lufs": ps.momentary_max(p), "e05": e, "tt": kd.teiltoene(x, f0), "abfall": ps.abfall(p)[0]}


def bei(w, hz):
    return int(np.argmin(np.abs(w.real - 2 * np.pi * hz)))


def hz_von(taste):
    return 440.0 * 2 ** ((taste - 69) / 12)


# ---------------------------------------------------------------- pruefen
def pruefen():
    gi = Gitarre()
    w = gi.w
    sa, L, stegtaste, xp, d, winkel, breite = gi.note(57)
    k, z, zr, zs = wellen(sa, L, w)
    E, g = kette(k, z, L, kraefte=[(xp, zupfkraft(sa, L, xp, d, breite, 0.0, 0.16, w))])
    gb = bz.quelle(sa, L, xp, d, breite, 0.0, 0.0, w)
    Eb = np.exp(-2j * k * L)
    print(f"ohne Punkte gegen den Bezug: E {np.max(np.abs(E / Eb - 1)[1:]):.2e}, g {np.max(np.abs(g - gb)[1:] / np.max(np.abs(gb))):.2e}")
    Y, Hz = gi.steg(stegtaste)
    F = stegkraft(zr, zs, E, g, winkel, Y)
    Fb = bz.stegkraft([sa], [L], xp, d, winkel, breite, 0.0, 0.0, Y, w)
    print(f"Stegkraft gegen den Bezug: {np.max(np.abs(F - Fb)) / np.max(np.abs(Fb)):.2e}")
    # ein Punktwiderstand: Reflexion −rho / (2 + rho), Durchgang 2 / (2 + rho) (Pakarinen 2005) -> der Umlauf geschlossen
    rho, xh = 0.3, 0.04
    E1, _ = kette(k, z, L, punkte=[(xh, rho * z)])
    r, t = -rho / (2 + rho), 2 / (2 + rho)
    hinten = -np.exp(-2j * k * (L - xh))
    Eg = -np.exp(-2j * k * xh) * (r + t * t * hinten / (1 - r * hinten))
    print(f"ein Punktwiderstand gegen die geschlossene Streuung: {np.max(np.abs(E1 / Eg - 1)[1:]):.2e}")
    # der Daempfer am Sattel im Abstand a (Lautenzug) gegen `sattelBei` / `rho_genau`
    R, a = 40.0, 0.0005
    E2, _ = kette(k, z, L, punkte=[(L - a, R)])
    zl = R + z / (1j * np.tan(k * a))
    Es = -((z - zl) / (z + zl) * np.exp(2j * k * a)) * np.exp(-2j * k * L)
    print(f"Daempfer vor dem Sattel gegen die geschlossene Reflexion: {np.max(np.abs(E2 / Es - 1)[1:]):.2e}")


# ---------------------------------------------------------------- Up / Down
def richtung():
    """Der Anschlag in der anderen Richtung quer zur Saite: die Komponente parallel zur Decke dreht ihr Vorzeichen, die
    senkrechte bleibt (Winkel +a gegen −a). Am starren Steg oder mit Moden nur senkrecht waere das gleich; die Richtung der
    Moden am Steg (KQ35-2 a, SR1 a) koppelt die zwei Polarisationen."""
    for instrument in ("gitarre", "laute", "oud"):
        gi = Gitarre(instrument)
        w = gi.w
        tasten = {"gitarre": (40, 45, 50, 52, 55, 57, 59, 62, 64, 69, 76), "laute": (38, 43, 48, 53, 57, 62, 65), "oud": (36, 41, 45, 50, 55, 60, 62)}[instrument]
        print(f"{instrument}: Taste | Lautheit +a LUFS | −a gegen +a LU | 0 Grad gegen +a LU | Teiltoene 1-12 frueh: groesster Unterschied dB (Teilton), "
              "Mittel des Betrags | spaet: groesster (Teilton) | Abfall frueh −a / +a")
        alle = []
        for taste in tasten:
            saiten, laengen, stegtaste, xp, d, winkel, breite, _, stufe = bz.eingaben(instrument, taste, 0.0)
            Y1, Hz = gi.steg(stegtaste)
            S = len(saiten)
            if S > 1:      # der Chor: beide Saiten am selben Punkt — die Admittanz als Block je Saite
                Y = np.zeros((len(w), 2 * S, 2 * S), dtype=complex)
                for i in range(S):
                    for j in range(S):
                        Y[:, 2 * i:2 * i + 2, 2 * j:2 * j + 2] = Y1
            else:
                Y = Y1
            erg = {}
            for name, a in (("plus", winkel), ("minus", -winkel), ("null", 0.0)):
                F = bz.stegkraft(saiten, laengen, xp, d, a, breite, 0.0, stufe, Y, w, kipp=bz.KIPP[instrument])
                erg[name] = messe(F[:, 0::2].sum(axis=1), Hz, hz_von(taste), w)
            p, m, n = erg["plus"], erg["minus"], erg["null"]
            df = [b[1] - a[1] for a, b in zip(p["tt"], m["tt"])]
            ds = [b[2] - a[2] for a, b in zip(p["tt"], m["tt"]) if a[2] > p["tt"][0][1] - 60]
            i1 = int(np.argmax(np.abs(df)))
            i2 = int(np.argmax(np.abs(ds))) if ds else 0
            alle.append((m["lufs"] - p["lufs"], np.mean(np.abs(df))))
            print(f"  {taste:3d} | {p['lufs']:7.2f} | {m['lufs'] - p['lufs']:+6.2f} | {n['lufs'] - p['lufs']:+6.2f} | {df[i1]:+6.2f} ({i1 + 1}), {np.mean(np.abs(df)):.2f} | "
                  f"{(ds[i2] if ds else 0):+6.2f} ({i2 + 1}) | {m['abfall'] / p['abfall']:.2f}", flush=True)
        z = np.array(alle)
        print(f"  {instrument}: Lautheit −a gegen +a Median {np.median(z[:, 0]):+.2f} LU, Spanne {z[:, 0].min():+.2f} ... {z[:, 0].max():+.2f}; "
              f"Teiltoene im Mittel {np.median(z[:, 1]):.2f} dB")


# ---------------------------------------------------------------- Palm mute
def zusatz_je_teilton(E, E0, w, f1, anzahl):
    """Der zusaetzliche Verlust je Umlauf am Teilton n in dB (aus |E / E0|) und als Abklingrate 1/s."""
    aus = []
    for i in teiltonstellen(E0, anzahl):
        db = -20 * np.log10(np.abs(E[i] / E0[i]))
        aus.append((db, f1 * db / 8.686))
    return aus


def teiltonstellen(E0, anzahl):
    """Die Stellen des Rasters, an denen die Saite am starren Steg ihre Teiltoene hat: die Phase des Umlaufs −2 pi n (die
    steife Saite liegt ueber n f1 — an n f1 gelesen laege der Knoten eines Teiltons scheinbar neben dem Finger)."""
    umlaeufe = -np.unwrap(np.angle(E0)) / (2 * np.pi)
    return [int(np.argmin(np.abs(umlaeufe - n))) for n in range(1, anzahl + 1)]


def daempfer():
    """Die Hand am Steg als Widerstand: an einem Punkt (S134: 40 mm, rho = Mute²) und als Flaeche. Gegen die Messung an
    IDMT-SMT-Guitar (S134 §1.2, E-Gitarren, L = 485 mm, 196 / 262 Hz; Zusatzrate aus T60: Grundton M2 2,4, M3 6,3, M4 14,2,
    M5 23,9 1/s; Teiltoene 4-8 M1 6,2, M2 16, M3 32, M4 / M5 >= 44 1/s) und Laurson u. a. 2001 Abb. 8 (klassische Gitarre,
    Pizzicato: Zusatz Teilton 1 / 2 / 3 rund 9 / 41 / 142 dB/s, am Seitenbild gelesen S234)."""
    gi = Gitarre()
    w = gi.w
    print("Zusatzrate (1/s) am starren Steg, Gitarre Saite 3 leer (G3, 196 Hz, 650 mm) —Teilton 1 | Mittel 4-8 | Verhaeltnis; je Umlauf dB Teilton 1 / 2 / 3 / 6 / 12")
    sa, L, stegtaste, xp, d, winkel, breite = gi.note(55)
    k, z, zr, zs = wellen(sa, L, w)
    z0 = float(np.sqrt(sa["T"] * sa["m"]))
    E0 = np.exp(-2j * k * L)
    f1 = hz_von(55)
    faelle = []
    for rho in (0.02, 0.05, 0.1, 0.2, 0.36, 0.6, 1.0):
        faelle.append((f"Punkt 40 mm rho {rho}", [(0.040, rho * z0)]))
    for rho in (0.1, 0.36, 1.0):
        faelle.append((f"Flaeche 20-60 mm rho {rho}", flaeche(0.020, 0.060, rho * z0)))
    for rho in (0.1, 0.36, 1.0, 3.0):
        faelle.append((f"Flaeche 0-30 mm rho {rho}", flaeche(0.0, 0.030, rho * z0)))
    for rho in (0.36, 1.0, 3.0):
        faelle.append((f"Flaeche 0-15 mm rho {rho}", flaeche(0.0, 0.015, rho * z0)))
    for name, punkte in faelle:
        E, _ = kette(k, z, L, punkte=punkte)
        zz = zusatz_je_teilton(E, E0, w, f1, 12)
        r1, r48 = zz[0][1], np.mean([q[1] for q in zz[3:8]])
        print(f"  {name:28s} | {r1:7.2f} | {r48:7.2f} | {r48 / r1:5.1f} | " + " / ".join(f"{zz[i][0]:.2f}" for i in (0, 1, 2, 5, 11))
              + f" | Verhaeltnis 1:2:3 = 1 : {zz[1][1] / zz[0][1]:.1f} : {zz[2][1] / zz[0][1]:.1f}")
    # die Naeherung "Verlust je Umlauf im Filter": exp(−2 rho sin²(k x)) gegen die genaue Streuung, am Ton mit Koerper
    print("Am Ton mit Koerper (Gitarre): Taste | Fall | Lautheit gegen normal LU | Energie 0,5 s dB | Grundton Cent | Naeherung 'Verlust im Umlauf' gegen genau: LU, Energie dB, Cent")
    for taste in (45, 55, 64, 69):
        sa, L, stegtaste, xp, d, winkel, breite = gi.note(taste)
        k, z, zr, zs = wellen(sa, L, w)
        z0 = float(np.sqrt(sa["T"] * sa["m"]))
        Y, Hz = gi.steg(stegtaste)
        f = zupfkraft(sa, L, xp, d, breite, 0.0, 0.16, w)
        E0, g0 = kette(k, z, L, kraefte=[(xp, f)])
        normal = messe(stegkraft(zr, zs, E0, g0, winkel, Y)[:, 0], Hz, hz_von(taste), w)
        for name, von, bis, rho in (("Punkt 40 mm 0,36", 0.040, 0.040, 0.36), ("Flaeche 20-60 mm 0,36", 0.020, 0.060, 0.36),
                                    ("Flaeche 20-60 mm 1,0", 0.020, 0.060, 1.0), ("Flaeche 0-30 mm 1,0", 0.0, 0.030, 1.0)):
            punkte = [(von, rho * z0)] if von == bis else flaeche(von, bis, rho * z0)
            E, g = kette(k, z, L, punkte=punkte, kraefte=[(xp, f)])
            q = messe(stegkraft(zr, zs, E, g, winkel, Y)[:, 0], Hz, hz_von(taste), w)
            # Naeherung: die Saite ohne Punkte, der Umlauf mal exp(−Summe rho_i sin²(k x_i)) (reell, ohne Laufzeit), die Quelle wie normal
            verlust = np.exp(-sum((r / z0) * np.sin(k.real * x) ** 2 for x, r in punkte) * 2)
            n = messe(stegkraft(zr, zs, E0 * verlust, g0, winkel, Y)[:, 0], Hz, hz_von(taste), w)
            cent = 1200 * np.log2(q["tt"][0][0] / normal["tt"][0][0])
            print(f"  {taste:3d} | {name:22s} | {q['lufs'] - normal['lufs']:+6.2f} | {q['e05'] - normal['e05']:+6.2f} | {cent:+6.2f} | "
                  f"{n['lufs'] - q['lufs']:+.2f}, {n['e05'] - q['e05']:+.2f}, {1200 * np.log2(n['tt'][0][0] / q['tt'][0][0]):+.2f}", flush=True)


# ---------------------------------------------------------------- Flageolett
def flageolett():
    """Der Finger leicht auf dem Knoten L / n der Saite: ein Widerstand rho = R / Z0 (Pakarinen 2005; S134: 0,3 aus 4-6 dB je
    Periode an E-Gitarren), als Punkt und ueber die Breite der Kuppe. Der Finger bleibt hier liegen (linear)."""
    gi = Gitarre()
    w = gi.w
    print("Gitarre, leere Saite, Zupf 16 cm: Saite n | Fall | Teiltoene ohne Knoten: dB je Umlauf (kleinster ... groesster der ersten 3 n) | mit Knoten: dB/s am 1., 3., 6. Teilton des Flageoletts "
          "| Energie 0,5 s gegen die leere Saite dB | Lautheit LU | Grundton gegen n f1 Cent")
    for taste in (40, 55, 64):
        sa, L, stegtaste, xp, d, winkel, breite = gi.note(taste)
        k, z, zr, zs = wellen(sa, L, w)
        z0 = float(np.sqrt(sa["T"] * sa["m"]))
        Y, Hz = gi.steg(stegtaste)
        f1 = hz_von(taste)
        f = zupfkraft(sa, L, xp, d, breite, 0.0, 0.16, w)
        E0, g0 = kette(k, z, L, kraefte=[(xp, f)])
        leer = messe(stegkraft(zr, zs, E0, g0, winkel, Y)[:, 0], Hz, f1, w)
        for n in (2, 3, 4, 5):
            for name, punkte in (("Punkt 0,3", [(L - L / n, 0.3 * z0)]), ("Kuppe 10 mm 0,3", flaeche(L - L / n - 0.005, L - L / n + 0.005, 0.3 * z0)),
                                 ("Kuppe 10 mm 1,0", flaeche(L - L / n - 0.005, L - L / n + 0.005, 1.0 * z0))):
                # der Finger liegt vom Sattel aus bei L / n: der beruehrte Bund (XII, VII, V, IV)
                E, g = kette(k, z, L, punkte=punkte, kraefte=[(xp, f)])
                zz = zusatz_je_teilton(E, E0, w, f1, 6 * n)
                ohne = [zz[i][0] for i in range(3 * n) if (i + 1) % n]
                mit = [zz[j * n - 1][0] * f1 for j in (1, 3, 6)]
                q = messe(stegkraft(zr, zs, E, g, winkel, Y)[:, 0], Hz, n * f1, w)
                print(f"  {taste:3d} n={n} | {name:16s} | {min(ohne):5.2f} ... {max(ohne):5.2f} | {mit[0]:6.2f} {mit[1]:6.2f} {mit[2]:6.2f} | "
                      f"{q['e05'] - leer['e05']:+6.2f} | {q['lufs'] - leer['lufs']:+6.2f} | {1200 * np.log2(q['tt'][0][0] / (n * f1)):+6.2f}", flush=True)


def bilder(xp, L, n):
    """Die Projektion einer Kraft bei x_p auf die Teiltoene, die bei L / n einen Knoten haben (die Vielfachen von n): das
    Mittel ueber die n Verschiebungen um 2 L / n der ungeraden, 2 L-periodischen Fortsetzung — n Kraefte ±1/n an den
    gespiegelten Orten. Die Moden der Saite mit festen Enden sind sin(j pi x / L), auch der steifen: das gilt genau."""
    aus = []
    for m in range(n):
        x = (xp + 2 * L * m / n) % (2 * L)
        aus.append((x, 1.0 / n) if x <= L else (2 * L - x, -1.0 / n))
    return aus


def projektion():
    """Flageolett ohne Punkt im Ring: (a) die Saite ohne Finger, gezupft mit den n Bildern der Kraft (nur die Teiltoene mit
    Knoten am Finger); (b) der Rest der Kraft an der Saite mit Finger am starren Steg, als Kraft auf den Steg dazu. Gegen die
    Saite mit Finger (Punkt, er bleibt liegen) und der ganzen Kraft am Koerper."""
    gi = Gitarre()
    w = gi.w
    v = ps.VORLAUF
    print("Gitarre: Saite n rho | genau: Lautheit LUFS, Energie 0,5 s dB | Projektion gegen genau: Lautheit LU, Energie 0-30 ms / 30-100 ms / 0,1-0,5 s / 1-2 s dB, "
          "Teiltoene des Flageoletts 1-6 frueh: groesster Unterschied dB | nur (a) gegen genau: Energie 0-30 ms / 30-100 ms dB")
    for taste in (40, 55, 64):
        sa, L, stegtaste, xp, d, winkel, breite = gi.note(taste)
        k, z, zr, zs = wellen(sa, L, w)
        z0 = float(np.sqrt(sa["T"] * sa["m"]))
        Y, Hz = gi.steg(stegtaste)
        f1 = hz_von(taste)
        f = zupfkraft(sa, L, xp, d, breite, 0.0, 0.16, w)
        a = np.radians(winkel)
        for n, rho in ((2, 0.3), (3, 0.3), (5, 0.3), (2, 0.1), (2, 1.0)):
            finger = [(L - L / n, rho * z0)]
            E, g = kette(k, z, L, punkte=finger, kraefte=[(xp, f)])
            genau = stegkraft(zr, zs, E, g, winkel, Y)[:, 0]
            bild = bilder(xp, L, n)
            E0, ga = kette(k, z, L, kraefte=[(x, s * f) for x, s in bild])
            teil_a = stegkraft(zr, zs, E0, ga, winkel, Y)[:, 0]
            _, gr = kette(k, z, L, punkte=finger, kraefte=[(xp, f)] + [(x, -s * f) for x, s in bild])
            teil_b = 2 * zr * gr / (1 - E) * np.cos(a)          # am starren Steg, senkrecht
            pg, pa, pp = (ps.zeit(q[:, None] * Hz) for q in (genau, teil_a, teil_a + teil_b))

            def e(p, von, bis):
                return 10 * np.log10(np.mean(p[int((v + von) * ps.FS):int((v + bis) * ps.FS)] ** 2) + 1e-300)
            tg = kd.teiltoene(ps.zeit(genau[:, None])[:, 0], n * f1, 6)
            tp = kd.teiltoene(ps.zeit((teil_a + teil_b)[:, None])[:, 0], n * f1, 6)
            dt = max(abs(x[1] - y[1]) for x, y in zip(tp, tg))
            print(f"  {taste:3d} n={n} rho {rho} | {ps.momentary_max(pg):7.2f}, {e(pg, 0, 0.5):7.2f} | {ps.momentary_max(pp) - ps.momentary_max(pg):+.2f}, "
                  + " / ".join(f"{e(pp, *q) - e(pg, *q):+.2f}" for q in ((0, 0.03), (0.03, 0.1), (0.1, 0.5), (1.0, 2.0)))
                  + f", {dt:.2f} | {e(pa, 0, 0.03) - e(pg, 0, 0.03):+.2f} / {e(pa, 0.03, 0.1) - e(pg, 0.03, 0.1):+.2f}", flush=True)


# ---------------------------------------------------------------- Tapping, Hammer-on, Pull-off
SATTEL = 0.0008    # Saite ueber der Bundebene am Sattel, m — ANNAHME bis Bericht 39
LAGE12 = 0.0035     # Saite ueber dem 12. Bund, m — ANNAHME bis Bericht 39 (klassische Gitarre 3-4 mm)


def hoehe_ueber_bund(mensur, bund, von=0):
    """Die Hoehe der Saite ueber dem Bund `bund`, wenn sie bei `von` gegriffen ist (0 = leer): eine Gerade vom Sattel
    (SATTEL) bzw. vom Bund `von` (0) zum Steg (2 LAGE12 − SATTEL ueber der Bundebene)."""
    steg = 2 * LAGE12 - SATTEL
    xv, xb = mensur * 2 ** (-von / 12), mensur * 2 ** (-bund / 12)      # vom Steg
    if von == 0:
        return steg + (SATTEL - steg) * xb / mensur
    return steg * (1 - xb / xv)


def linkehand():
    gi = Gitarre()
    w = gi.w
    M = ps.MENSUR
    print(f"Annahmen: Sattel {SATTEL * 1e3:.1f} mm, 12. Bund {LAGE12 * 1e3:.1f} mm; Hoehe der leeren Saite ueber Bund 1 / 5 / 12: "
          + " / ".join(f"{hoehe_ueber_bund(M, b) * 1e3:.2f}" for b in (1, 5, 12)) + " mm; gegriffen bei 5 ueber Bund 6 / 7 / 8: "
          + " / ".join(f"{hoehe_ueber_bund(M, b, 5) * 1e3:.2f}" for b in (6, 7, 8)) + " mm")
    print("Tapping auf die leere Saite und Hammer-on, senkrecht zur Decke: Taste (Saite, von -> Bund) | h mm | Tempo m/s | Lautheit gegen gezupft ff LU | Energie 0,5 s dB | "
          "Teiltoene 1 / 2 / 4 / 8 / 12 gegen gezupft dB | Formel T h v / c gegen Zupf dB")
    for leer, von, bund in ((40, 0, 5), (40, 0, 12), (55, 0, 5), (55, 0, 12), (64, 0, 5), (64, 0, 12), (55, 5, 6), (55, 5, 7), (55, 5, 8), (64, 5, 7), (40, 5, 7)):
        taste = leer + bund
        sa = dict(next(s for s in ps.GITARRE if s["taste"] == leer))
        L = M * 2 ** (-bund / 12)
        xp, d, winkel, breite = bz.ZUPFSTELLE, 0.004, 30.0, 0.0075
        k, z, zr, zs = wellen(sa, L, w)
        Y, Hz = gi.steg(leer)
        E0, g0 = kette(k, z, L, kraefte=[(xp, zupfkraft(sa, L, xp, d, breite, 0.0, 0.16, w))])
        zupf = messe(stegkraft(zr, zs, E0, g0, winkel, Y)[:, 0], Hz, hz_von(taste), w)
        h = hoehe_ueber_bund(M, bund, von)
        c = np.sqrt(sa["T"] / sa["m"])
        for tempo in (1.0, 3.0):
            _, g = kette(k, z, L, v_ende=tippschnelle(h, tempo, w))
            q = messe(stegkraft(zr, zs, E0, g, 0.0, Y)[:, 0], Hz, hz_von(taste), w)
            formel = 10 * np.log10((sa["T"] * h * tempo / c) / (sa["T"] * d * d * L / (2 * xp * (L - xp))))
            tt = " / ".join(f"{q['tt'][i][1] - zupf['tt'][i][1]:+.1f}" for i in (0, 1, 3, 7, 11) if i < len(q["tt"]) and i < len(zupf["tt"]))
            print(f"  {taste:3d} ({leer}, {von} -> {bund}) | {h * 1e3:5.2f} | {tempo:.0f} | {q['lufs'] - zupf['lufs']:+6.2f} | {q['e05'] - zupf['e05']:+6.2f} | {tt} | {formel:+6.2f}", flush=True)
    print("Pull-off: Zupf am alten Bund, 1 mm, quer zur Saite parallel zum Griffbrett (90 Grad) und schraeg (60 Grad): Taste (Saite, von -> Bund) | Ort vom neuen Ende | "
          "Winkel | Lautheit gegen gezupft ff LU | Energie 0,5 s dB | Teiltoene 1 / 2 / 4 / 8 / 12 dB")
    for leer, von, bund in ((55, 7, 5), (55, 6, 5), (55, 8, 5), (64, 7, 5), (40, 7, 5), (55, 2, 0)):
        taste = leer + bund
        sa = dict(next(s for s in ps.GITARRE if s["taste"] == leer))
        L = M * 2 ** (-bund / 12)
        xalt = M * 2 ** (-von / 12)
        xp, d, winkel, breite = bz.ZUPFSTELLE, 0.004, 30.0, 0.0075
        k, z, zr, zs = wellen(sa, L, w)
        Y, Hz = gi.steg(leer)
        E0, g0 = kette(k, z, L, kraefte=[(xp, zupfkraft(sa, L, xp, d, breite, 0.0, 0.16, w))])
        zupf = messe(stegkraft(zr, zs, E0, g0, winkel, Y)[:, 0], Hz, hz_von(taste), w)
        _, g = kette(k, z, L, kraefte=[(xalt, zupfkraft(sa, L, xalt, 0.001, breite, 0.0, 0.0, w))])
        for a in (90.0, 60.0):
            q = messe(stegkraft(zr, zs, E0, g, a, Y)[:, 0], Hz, hz_von(taste), w)
            tt = " / ".join(f"{q['tt'][i][1] - zupf['tt'][i][1]:+.1f}" for i in (0, 1, 3, 7, 11) if i < len(q["tt"]) and i < len(zupf["tt"]))
            print(f"  {taste:3d} ({leer}, {von} -> {bund}) | {1 - xalt / L:.3f} | {a:.0f} | {q['lufs'] - zupf['lufs']:+6.2f} | {q['e05'] - zupf['e05']:+6.2f} | {tt}", flush=True)


# ---------------------------------------------------------------- der Messfall des Legato (S136, S-L11 a)
# Bericht 39 (Werkbank, S234): Saitenlage der klassischen Gitarre am 12. Bund je Saite 1 ... 6 "medium" 2,9 / 3,2 / 3,3 / 3,5 /
# 3,6 / 3,7 mm (Lee 2024, Regel eines Gitarrenbauers; gemessen an 50 Gitarren Median 2,8 mm, 1,9-4,3, Mores 2021); die Saite
# liegt, am 2. Bund gegriffen, rund 0,2 mm ueber dem 1. Bund (Lee 2024) - der Sattel also 0,2 / 0,486 = 0,41 mm ueber der Bundebene.
LAGE12_JE_SAITE = {64: 0.0029, 59: 0.0032, 55: 0.0033, 50: 0.0035, 45: 0.0036, 40: 0.0037}
SATTEL_LEE = 0.00041


def hoehe(leer, bund, von):
    steg = 2 * LAGE12_JE_SAITE[leer] - SATTEL_LEE
    xv, xb = 2 ** (-von / 12), 2 ** (-bund / 12)
    return steg + (SATTEL_LEE - steg) * xb if von == 0 else steg * (1 - xb / xv)


def sprung():
    """Wie S136 an den Aufnahmen: der Pegel 0-40 ms nach dem Wechsel gegen den Pegel 10 ms davor. Hier am Hoerort: der alte
    Ton (gezupft bei `stufe`, 250 ms alt, auf der neuen Laenge weiter - Energie mal L2 / L1 beim Verkuerzen) und der Ton der
    linken Hand allein, als Leistungen addiert. Gemessen (Mitsou 2023, verzerrt, Untergrenze): Hammer-on Median +3,3 dB
    (P10 +0,6, P90 +7,2), Pull-off +2,7 dB (+0,9 ... +6,9)."""
    gi = Gitarre()
    w = gi.w
    M = ps.MENSUR
    v0 = ps.VORLAUF

    def rms(p, von, bis):
        return 10 * np.log10(np.mean(p[int((v0 + von) * ps.FS):int((v0 + bis) * ps.FS)] ** 2) + 1e-300)

    print("Hammer-on: Saite, von -> Bund | h mm | Stufe des Zupfs dB | Tempo 1 / 2 / 3 / 5 m/s: Sprung dB (Ton der Hand gegen den alten Ton dB)")
    zeilen = []
    for leer, von, bund in ((55, 5, 6), (55, 5, 7), (55, 5, 8), (64, 5, 7), (40, 5, 7), (59, 1, 3), (50, 7, 9), (55, 0, 2)):
        sa = dict(next(s for s in ps.GITARRE if s["taste"] == leer))
        Y, Hz = gi.steg(leer)
        h = hoehe(leer, bund, von)
        L1, L2 = M * 2 ** (-von / 12), M * 2 ** (-bund / 12)
        k1, z1, zr1, zs1 = wellen(sa, L1, w)
        k, z, zr, zs = wellen(sa, L2, w)
        E0 = np.exp(-2j * k * L2)
        for stufe in (0.0, -9.0):
            d = 0.004 * 10 ** (stufe / 20)
            E1, g1 = kette(k1, z1, L1, kraefte=[(bz.ZUPFSTELLE, zupfkraft(sa, L1, bz.ZUPFSTELLE, d, 0.0075, stufe, 0.16, w))])
            alt = rms(ps.zeit(stegkraft(zr1, zs1, E1, g1, 30.0, Y)[:, 0][:, None] * Hz), 0.24, 0.25) + 10 * np.log10(L2 / L1)
            aus = []
            for tempo in (1.0, 2.0, 3.0, 5.0):
                _, g = kette(k, z, L2, v_ende=tippschnelle(h, tempo, w))
                hand = rms(ps.zeit(stegkraft(zr, zs, E0, g, 0.0, Y)[:, 0][:, None] * Hz), 0.0, 0.04)
                aus.append((10 * np.log10(1 + 10 ** ((hand - alt) / 10)), hand - alt))
            zeilen.append([a[0] for a in aus])
            print(f"  {leer} {von} -> {bund} | {h * 1e3:.2f} | {stufe:+.0f} | " + " / ".join(f"{a:+.1f} ({b:+.1f})" for a, b in aus), flush=True)
    zz = np.array(zeilen)
    print("  Median des Sprungs je Tempo 1 / 2 / 3 / 5 m/s: " + " / ".join(f"{x:+.1f}" for x in np.median(zz, axis=0)) + " dB")
    print("Pull-off: Saite, von -> Bund | Stufe des Zupfs dB | Auslenkung 0,5 / 1 / 2 mm bei 60 Grad: Sprung dB (Ton der Hand gegen den alten Ton dB) | 1 mm bei 30 / 90 Grad")
    zeilen = []
    for leer, von, bund in ((55, 7, 5), (55, 6, 5), (55, 8, 5), (64, 7, 5), (40, 7, 5), (55, 2, 0)):
        sa = dict(next(s for s in ps.GITARRE if s["taste"] == leer))
        Y, Hz = gi.steg(leer)
        L1, L2 = M * 2 ** (-von / 12), M * 2 ** (-bund / 12)
        k1, z1, zr1, zs1 = wellen(sa, L1, w)
        k, z, zr, zs = wellen(sa, L2, w)
        E0 = np.exp(-2j * k * L2)
        for stufe in (0.0, -9.0):
            d = 0.004 * 10 ** (stufe / 20)
            E1, g1 = kette(k1, z1, L1, kraefte=[(bz.ZUPFSTELLE, zupfkraft(sa, L1, bz.ZUPFSTELLE, d, 0.0075, stufe, 0.16, w))])
            alt = rms(ps.zeit(stegkraft(zr1, zs1, E1, g1, 30.0, Y)[:, 0][:, None] * Hz), 0.24, 0.25)
            aus = []
            for dp, a in ((0.0005, 60.0), (0.001, 60.0), (0.002, 60.0), (0.001, 30.0), (0.001, 90.0)):
                _, g = kette(k, z, L2, kraefte=[(L1, zupfkraft(sa, L2, L1, dp, 0.0075, 0.0, 0.0, w))])
                hand = rms(ps.zeit(stegkraft(zr, zs, E0, g, a, Y)[:, 0][:, None] * Hz), 0.0, 0.04)
                aus.append((10 * np.log10(1 + 10 ** ((hand - alt) / 10)), hand - alt))
            zeilen.append([a[0] for a in aus])
            print(f"  {leer} {von} -> {bund} | {stufe:+.0f} | " + " / ".join(f"{a:+.1f} ({b:+.1f})" for a, b in aus[:3]) + " | "
                  + " / ".join(f"{a:+.1f} ({b:+.1f})" for a, b in aus[3:]), flush=True)
    zz = np.array(zeilen)
    print("  Median des Sprungs 0,5 / 1 / 2 mm (60 Grad), 1 mm 30 / 90 Grad: " + " / ".join(f"{x:+.1f}" for x in np.median(zz, axis=0)) + " dB")


# ---------------------------------------------------------------- der Punkt auf der Saite im Takt
FS2 = 96000.0       # kSchleifenRate


def im_takt(sa, L, k, orte):
    """Der Kandidat fuer den Kern: der Ring der Saite an den Punkten geteilt. Vom Steg bis zum letzten Punkt reiner Verzug
    (ganze Takte je Weg, ohne Dispersion und Verlust: k_A = w / c0), der Rest traegt das Umlauf-Filter der ganzen Saite —
    hier so, dass der Umlauf im Ganzen genau der der Saite bleibt. -> (Orte auf ganzen Takten, vorn, k fuer den Rest)."""
    c0 = np.sqrt(sa["T"] / sa["m"])
    gerundet = [max(1.0, np.round(x * FS2 / c0)) * c0 / FS2 for x in orte]
    xa = max(gerundet)
    return gerundet, c0, xa


def takt():
    gi = Gitarre()
    w = gi.w
    print("Flageolett, Punkt rho 0,3, der Finger bleibt liegen — genau gegen den Kandidaten im Takt: Saite n | Ort genau / im Takt mm | Teiltoene mit Knoten "
          "(1., 3., 6. des Flageoletts) Zusatz dB/s genau | im Takt | Energie 0,5 s im Takt gegen genau dB | Lautheit LU | Grundton Cent")
    for taste in (40, 55, 64):
        sa, L, stegtaste, xp, d, winkel, breite = gi.note(taste)
        k, z, zr, zs = wellen(sa, L, w)
        z0 = float(np.sqrt(sa["T"] * sa["m"]))
        Y, Hz = gi.steg(stegtaste)
        f1 = hz_von(taste)
        f = zupfkraft(sa, L, xp, d, breite, 0.0, 0.16, w)
        E0 = np.exp(-2j * k * L)
        for n in (2, 3, 5):
            x = L - L / n
            E, g = kette(k, z, L, punkte=[(x, 0.3 * z0)], kraefte=[(xp, f)])
            (xt,), c0, xa = im_takt(sa, L, k, [x])
            ka = w / c0
            kb = (k * L - ka * xa) / (L - xa)
            # im Kern kommt die Quelle genau (FFT, ZU1 a): hier die Kraft am Zupfpunkt, das Stueck davor mit k_A
            Et, gt = kette(kb, z, L, punkte=[(xt, 0.3 * z0)], kraefte=[(xp, f)], vorn=(ka, xa))
            zg, zt = zusatz_je_teilton(E, E0, w, f1, 6 * n), zusatz_je_teilton(Et, E0, w, f1, 6 * n)
            q = messe(stegkraft(zr, zs, E, g, winkel, Y)[:, 0], Hz, n * f1, w)
            t = messe(stegkraft(zr, zs, Et, gt, winkel, Y)[:, 0], Hz, n * f1, w)
            print(f"  {taste:3d} n={n} | {x * 1e3:6.1f} / {xt * 1e3:6.1f} | " + " ".join(f"{zg[j * n - 1][0] * f1:6.2f}" for j in (1, 3, 6)) + " | "
                  + " ".join(f"{zt[j * n - 1][0] * f1:6.2f}" for j in (1, 3, 6))
                  + f" | {t['e05'] - q['e05']:+.2f} | {t['lufs'] - q['lufs']:+.2f} | {1200 * np.log2(t['tt'][0][0] / q['tt'][0][0]):+.2f}", flush=True)
    print("Palm mute, Flaeche 20-60 mm — genau (40 Punkte) gegen den Kandidaten im Takt mit 3 Punkten bei 20 / 40 / 60 mm auf ganzen Takten: Taste | rho | "
          "Orte im Takt mm | Zusatzrate Teilton 1 / 2 / 4 / 8 genau 1/s | im Takt | Energie 0,5 s im Takt gegen genau dB | Lautheit LU | Grundton Cent")
    for taste in (40, 45, 55, 64, 69):
        sa, L, stegtaste, xp, d, winkel, breite = gi.note(taste)
        k, z, zr, zs = wellen(sa, L, w)
        z0 = float(np.sqrt(sa["T"] * sa["m"]))
        Y, Hz = gi.steg(stegtaste)
        f1 = hz_von(taste)
        f = zupfkraft(sa, L, xp, d, breite, 0.0, 0.16, w)
        E0 = np.exp(-2j * k * L)
        for rho in (0.36, 1.0):
            E, g = kette(k, z, L, punkte=flaeche(0.020, 0.060, rho * z0), kraefte=[(xp, f)])
            orte, c0, xa = im_takt(sa, L, k, [0.0267, 0.040, 0.0533])      # die Mitten dreier gleicher Teile
            ka = w / c0
            kb = (k * L - ka * xa) / (L - xa)
            Et, gt = kette(kb, z, L, punkte=[(x, rho * z0 / 3) for x in orte], kraefte=[(xp, f)], vorn=(ka, xa))
            zg, zt = zusatz_je_teilton(E, E0, w, f1, 8), zusatz_je_teilton(Et, E0, w, f1, 8)
            q = messe(stegkraft(zr, zs, E, g, winkel, Y)[:, 0], Hz, f1, w)
            t = messe(stegkraft(zr, zs, Et, gt, winkel, Y)[:, 0], Hz, f1, w)
            print(f"  {taste:3d} | {rho} | " + " ".join(f"{x * 1e3:.1f}" for x in orte) + " | " + " ".join(f"{zg[i][1]:6.1f}" for i in (0, 1, 3, 7)) + " | "
                  + " ".join(f"{zt[i][1]:6.1f}" for i in (0, 1, 3, 7))
                  + f" | {t['e05'] - q['e05']:+.2f} | {t['lufs'] - q['lufs']:+.2f} | {1200 * np.log2(t['tt'][0][0] / q['tt'][0][0]):+.2f}", flush=True)


if __name__ == "__main__":
    was = sys.argv[1] if len(sys.argv) > 1 else "pruefen"
    {"pruefen": pruefen, "richtung": richtung, "daempfer": daempfer, "flageolett": flageolett, "linkehand": linkehand, "takt": takt, "projektion": projektion, "sprung": sprung}[was]()
