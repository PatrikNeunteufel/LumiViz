"""S228, 34k-7d-6 — der Lautenzug (GZ11 a: Daempfer R = 40 N s/m im Abstand a = 0,5 mm vom Sattel) im Takt der Schleife: ist er
stabil (Kipppunkt von GZ11 a und ZN1 a), wie genau trifft er den geschlossenen Sattel, und haelt er am heutigen Bezug die
Zielgroessen von GZ11 a.

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript>

Geschlossen (wie `sattel` S200): rho(w) = (z0 - zl) / (z0 + zl) e^(2 i k a), zl = R + z0 / (i tan k a). Das Stueck hinter dem
Filz ist kurz gegen jede Welle und damit eine Feder K = T / a; im Takt
  rho_d = F(z) * A(z) * z,   F = ((z0 - R) s - K) / ((z0 + R) s + K) bilinear in s (passiv fuer jedes R >= 0, K > 0),
  A * z das Vorziehen e^(2 i k a) um Delta = 2 a fs / c < 1 Takt: ein Allpass 1. Ordnung (Thiran) mit dem Verzug 1 - Delta, der
  Ring der Saite einen Takt kuerzer. |A| = 1, |F| <= 1: die Schleife bleibt so passiv wie ohne Lautenzug.
Zum Vergleich `konstant`: der Faktor (R - z0) / (R + z0) wie das Notenende (ZN1 a), ohne Feder und Verstimmung.

Alles geschlossen je Frequenz (lineare Frage, kein Zeitschritt). Die Quelle traegt rho an ihrer Spiegelung am Sattel.
Gemessen je Taste: Lautheit gegen ohne (mit und ohne Tastenstoss), frueher Abfall mal, Grundton in Cent; je Fassung gegen die
geschlossene die Lautheit geglaettet (GH1 a), Teiltoene Lage und Pegel. Ziele (GZ11 a, VCSL englisch *Lute* gegen *Normal*):
Lautheit Median -1,8 LU (Bass -0,4 ... C6 -4,9), Abfall 2,3 (je Oktave 1,9-3,2), Grundton Median +1,6, C6 +5,2 Cent.
"""
import importlib.util
import json
import pathlib

import numpy as np

ROOT = pathlib.Path.cwd()
P = ROOT / "projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben"
spec = importlib.util.spec_from_file_location("kopplung", P / "2026-11-30_S228_tastenstoss_kopplung.py")
ko = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ko)
bz, ps, kd = ko.bz, ko.ps, ko.kd

R, A = 40.0, 0.0005
FS2 = 96000.0
TASTEN = (29, 36, 48, 60, 72, 84, 89)


def rho_genau(sa, L, w, R=R, a=A):
    k, z0 = bz.wellen_kausal(sa, L, w)
    zl = R + z0 / (1j * np.tan(k * a))
    return (z0 - zl) / (z0 + zl) * np.exp(2j * k * a)


def rho_takt(sa, w, R=R, a=A):
    z0, K, c = np.sqrt(sa["T"] * sa["m"]), sa["T"] / a, np.sqrt(sa["T"] / sa["m"])
    d = 1.0 - 2 * a * FS2 / c
    g = (1 - d) / (1 + d)
    zi = np.exp(-1j * w / FS2)
    s = 2 * FS2 * (1 - zi) / (1 + zi)
    return ((z0 - R) * s - K) / ((z0 + R) * s + K) * (g + zi) / (1 + g * zi) / zi


def rho_konstant(sa, w):
    z0 = np.sqrt(sa["T"] * sa["m"])
    return np.full(len(w), -(R - z0) / (R + z0), dtype=complex)


def quelle(sa, L, xp, d, breite, w, rho):
    """`bz.quelle` (ohne Tempo) mit der Spiegelung rho statt -1 am Sattel."""
    k, z0 = bz.wellen_kausal(sa, L, w)
    z0 = z0 * (1 + bz.steife(sa, L, w))
    T, m = sa["T"], sa["m"]
    f = -(T * d * L / (xp * (L - xp))) / (1j * w) * np.exp(-(w * breite / np.sqrt(T / m)) ** 2) * bz.quellfilter(w, 0.0, 0.0)
    return f / (2 * z0) * (np.exp(-1j * k * xp) + rho * np.exp(-1j * k * (2 * L - xp)))


def kraft(taste, Y, w, rho, fz):
    """(Kraft der Saite aus dem Zupf, aus dem Stoss fz) senkrecht, der Sattel mit rho (None: starr)."""
    saiten, laengen, _, xp, d, winkel, breite, _, _ = bz.eingaben("cembalo", taste, 0.0)
    sa, L = saiten[0], laengen[0]
    rho = np.full(len(w), -1.0 + 0j) if rho is None else rho
    k, z0 = bz.wellen_kausal(sa, L, w)
    zr, z = bz.stegimpedanz(z0, bz.steife(sa, L, w))
    E = -rho * np.exp(-2j * k * L)
    gi = quelle(sa, L, xp, d, breite, w, rho)
    a = np.radians(winkel)
    g = np.stack([gi * np.cos(a), gi * np.sin(a)], axis=1)
    f = np.stack([fz, 0 * fz], axis=1)
    eins = np.eye(2)
    Q = eins[None] + Y * z[:, None, None]
    M = np.linalg.solve(Q, 2 * Y * zr[:, None, None])
    m = np.linalg.solve(Q, (Y @ f[:, :, None]))[:, :, 0]
    S = eins[None] + E[:, None, None] * (M - eins[None])

    def loese(rechts, dazu):
        v = np.linalg.solve(S, rechts[:, :, None])[:, :, 0]
        return (2 * zr[:, None] * v - z[:, None] * ((M @ v[:, :, None])[:, :, 0] + dazu))[:, 0]
    return loese(g, 0.0), loese(-E[:, None] * m, m)


def passiv():
    hz = np.concatenate([np.linspace(0.01, 100, 2000), np.linspace(100, 47999, 8000)])
    w = 2 * np.pi * hz + 0j
    groesste, deltas = 0.0, []
    for t in range(29, 90):
        sa = bz.eingaben("cembalo", t, 0.0)[0][0]
        groesste = max(groesste, np.abs(rho_takt(sa, w)).max())
        deltas.append(2 * A * FS2 / np.sqrt(sa["T"] / sa["m"]))
    print(f"Passivitaet, Tasten 29-89, 0,01 Hz - 48 kHz: groesster |rho_d| {groesste:.15f}; Vorziehen Delta {min(deltas):.3f} ... {max(deltas):.3f} Takte")


def main():
    passiv()
    w = ps.frequenzen()
    kp = ps.lade_koerper("harpsichord")
    roh = json.loads((ps.KOERPER / "harpsichord.lvinstbody").read_text(encoding="utf-8"))
    fz = ko.J * np.exp(-0.5 * (w * ko.SIGMA) ** 2)
    print("Taste | je Fassung: Lautheit gegen ohne LU (mit Stoss) | Abfall frueh mal (mit Stoss) | Grundton Cent || gegen die geschlossene: "
          "geglaettet LU, 1-2 s gegen 0-0,4 s dB, Teiltoene bis -60 dB: groesste Cent / Pegel frueh / spaet dB, Kraft 4-8 / 8-12 / 12-20 kHz dB")
    alle = {}
    for taste in TASTEN:
        saiten, laengen, *_ = bz.eingaben("cembalo", taste, 0.0)
        sa, L = saiten[0], laengen[0]
        Y, Hz = ko.stegadmittanz(kp, roh, kp["tasten"].index(taste), w)
        Hg = bz.glatte_abstrahlung(Hz, w)
        f0 = 440.0 * 2 ** ((taste - 69) / 12)
        fassungen = {"ohne": None, "genau": rho_genau(sa, L, w), "takt": rho_takt(sa, w), "konstant": rho_konstant(sa, w)}
        mess = {}
        for n, rho in fassungen.items():
            Fs, Fk = kraft(taste, Y, w, rho, fz)
            x = ps.zeit(Fs[:, None])[:, 0]
            p, ps_ = ps.zeit(Fs[:, None] * Hz), ps.zeit((Fs + Fk + fz)[:, None] * Hz)
            g = ps.zeit(Fs[:, None] * Hg)
            mess[n] = dict(l=ps.momentary_max(p), ls=ps.momentary_max(ps_), a=ps.abfall(p)[0], as_=ps.abfall(ps_)[0], g=ps.momentary_max(g),
                           ab=ps.rms_db(g, 1, 2) - ps.rms_db(g, ps.VORLAUF, ps.VORLAUF + 0.4), tt=kd.teiltoene(x, f0),
                           oben=[bz.band_db(x, ps.VORLAUF, ps.VORLAUF + 0.4, *o) for o in bz.OBEN])
        o, e = mess["ohne"], mess["genau"]
        for n in ("genau", "takt", "konstant"):
            q = mess[n]
            cent = 1200 * np.log2(q["tt"][0][0] / o["tt"][0][0])
            alle.setdefault(n, []).append((q["l"] - o["l"], q["ls"] - o["ls"], q["a"] / o["a"], q["as_"] / o["as_"], cent))
            zeile = f"{taste:3d} {n:8s} | {q['l'] - o['l']:+6.2f} ({q['ls'] - o['ls']:+6.2f}) | {q['a'] / o['a']:5.2f} ({q['as_'] / o['as_']:5.2f}) | {cent:+6.2f}"
            if n != "genau":
                st = max(t[1] for t in e["tt"])
                paare = [(x, y) for x, y in zip(q["tt"], e["tt"]) if y[1] > st - 60]
                zeile += (f" || {q['g'] - e['g']:+.4f} LU {q['ab'] - e['ab']:+.4f} dB | {max(abs(1200 * np.log2(x[0] / y[0])) for x, y in paare):.4f} Cent / "
                          f"{max(abs(x[1] - y[1]) for x, y in paare):.4f} / {max([abs(x[2] - y[2]) for x, y in paare if y[2] > y[1] - 60] or [0]):.4f} dB | "
                          + " ".join(f"{x - y:+.3f}" for x, y in zip(q["oben"], e["oben"])))
            print(zeile, flush=True)
    for n, z in alle.items():
        m = np.median(np.array(z), axis=0)
        print(f"Median {n:8s}: {m[0]:+.2f} ({m[1]:+.2f}) LU, Abfall mal {m[2]:.2f} ({m[3]:.2f}), {m[4]:+.2f} Cent")


if __name__ == "__main__":
    main()
