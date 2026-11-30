"""S228, 34k-7d-6 — die Pedale der Harfe (PD1 a): was eine Pedalstellung im Rechenweg Note aendert, und was der Kern dafuer braucht.

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript> [enharmonisch] [filter] [auswahl] [eigen]   (ohne Angabe alle)

46 Saiten, je drei Stellungen (♭ leer, ♮, ♯; die Laenge je Halbton 2^(-1/12), Zug und Masse bleiben), die Oese je Saite
fest (der Stegpunkt der weissen Taste der Saite, KQ22 a).

enharmonisch  dieselbe Taste auf ihren zwei Saiten (etwa 61 als C♯ und als D♭): Lautheit und Nachklang, ohne Mitschwingen
filter        was ein fremder Eintrag der Tafel des Umlauf-Filters an einer Saite in ♭ / ♯ kostet, wenn er sonst genau waere:
              (n) der Nachbar: der Eintrag der Taste (die Saite darunter in ♮ oder ♯), am Grundton gestimmt;
              (e) der eigene in ♮, am Grundton gestimmt. Lage der Teiltoene 1-20 (Cent) und Verlust je Umlauf (%)
auswahl       welche Saiten mitschwingen, gegen alle 46 (GZ8 a: 2 LU, 3 dB): nach der Stufe gegen die gespielte Saite
              (0, 3, 4 modulo 7; heute), nach dem Klang (0, 5, 7 Halbtoene modulo 12), Stufe und Einklang, beide zusammen

Rechnung wie `2026-11-30_S227_bezug_mitschwingen.py` (Saiten kausal, Daempfer je Punkt), bis 8 kHz — dieselbe Grenze fuer jede
Auswahl. Schreibt nichts.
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
bz, ps, hm = dg.bz, dg.ps, dg.hm
STAMM = [0, 2, 4, 5, 7, 9, 11]
NAMEN = "CDEFGAH"
GRENZE = 8000.0


def klasse(nat):
    return STAMM.index(nat % 12)


DIAGRAMME = {   # C D E F G A H
    "C-Dur": (0, 0, 0, 0, 0, 0, 0),
    "Es-Dur": (0, 0, -1, 0, 0, -1, -1),
    "Ces-Dur": (-1, -1, -1, -1, -1, -1, -1),
    "Dim7 C D♯ E♭ F♯ G♭ A H♯": (0, 1, -1, 1, -1, 0, 1),
    "Ganzton C D E F♯ G♯ A♯ H♯": (0, 0, 0, 1, 1, 1, 1),
}


class Harfe:
    def __init__(self):
        self.w = ps.frequenzen()
        self.n = int(np.searchsorted(self.w.real / 2 / np.pi, GRENZE))
        self.wk = self.w[:self.n]
        self.kp = ps.lade_koerper("concert_harp")
        roh = json.loads((ps.KOERPER / "concert_harp.lvinstbody").read_text(encoding="utf-8"))
        self.tan = ps.richtung_von(self.kp)
        self.n0 = len(roh["modes"])
        self.alle = hm.saiten()               # (leere Taste, Werte, Laenge in ♮)
        self.nat = [t + 1 for t, _, _ in self.alle]
        self.punkt = [self.kp["tasten"].index(t) for t in self.nat]
        self.daempfer = [bz.daempfer(roh["statistical"], p)[1] for p in self.punkt]

    def laenge(self, j, pedal):
        return self.alle[j][2] * 2 ** (-pedal / 12)

    def saite(self, j, pedal):
        sa, L = self.alle[j][1], self.laenge(j, pedal)
        k, z0 = bz.wellen_kausal(sa, L, self.wk)
        zr, z = bz.stegimpedanz(z0, bz.steife(sa, L, self.wk))
        return zr, z, np.exp(-2j * k * L)

    def ton(self, s, pedale, welche):
        """(Lautheit, Nachklang) der Saite s; pedale je Saite, `welche` schwingen mit (ohne s)."""
        reihe = [s] + [j for j in welche if j != s]
        S, D = len(reihe), 2 * len(reihe)
        w = self.wk
        phi = np.zeros((self.n0, D))
        for i, j in enumerate(reihe):
            phi[:, 2 * i] = self.kp["steg"][:self.n0, self.punkt[j]]
            phi[:, 2 * i + 1] = phi[:, 2 * i] * self.tan[:self.n0]
        E, z, zr, g = (np.zeros((self.n, D), dtype=complex) for _ in range(4))
        for i, j in enumerate(reihe):
            a, b, e = self.saite(j, pedale[j])
            for q in (0, 1):
                zr[:, 2 * i + q], z[:, 2 * i + q], E[:, 2 * i + q] = a, b, e
        sa, L = self.alle[s][1], self.laenge(s, pedale[s])
        gi = bz.quelle(sa, L, 0.36 * L, 0.004, 0.0075, 2.0, 0.0, self.w, kipp=0.0)[:self.n]
        g[:, 0], g[:, 1] = gi * np.cos(np.radians(25.0)), gi * np.sin(np.radians(25.0))
        PP = (phi[:, :, None] * phi[:, None, :]).reshape(self.n0, D * D).astype(complex)
        F, eins = np.empty((self.n, S), dtype=complex), np.eye(D)
        block = 256
        for b0 in range(0, self.n, block):
            b = slice(b0, b0 + block)
            ws = w[b]
            Y = (dg.uebertragung(ws, self.kp["f"][:self.n0], self.kp["eta"][:self.n0], None) @ PP).reshape(-1, D, D)
            hd = dg.uebertragung(ws, bz.DAEMPFER_MITTEN, np.full(7, bz.DAEMPFER_ETA), None)
            for i, j in enumerate(reihe):
                Y[:, 2 * i, 2 * i] += hd @ self.daempfer[j]
            M = np.linalg.solve(eins[None] + Y * z[b][:, None, :], 2 * Y * zr[b][:, None, :])
            v = np.linalg.solve(eins[None] + E[b][:, :, None] * (M - eins[None]), g[b][:, :, None])[:, :, 0]
            F[b] = (2 * zr[b] * v - z[b] * (M @ v[:, :, None])[:, :, 0])[:, 0::2]
        p = np.zeros((len(self.w), self.kp["G"].shape[1]), dtype=complex)
        ph = self.kp["steg"][:, [self.punkt[j] for j in reihe]]
        for b0 in range(0, self.n, 4096):
            b = slice(b0, min(b0 + 4096, self.n))
            U = dg.uebertragung(w[b], self.kp["f"], self.kp["eta"], None)
            p[b] = (1j * w[b][:, None] * U * (F[b] @ ph.T)) @ self.kp["G"]
        x = ps.zeit(p)
        return ps.momentary_max(x), ps.rms_db(x, 1, 2) - ps.rms_db(x, ps.VORLAUF, ps.VORLAUF + 0.4)

    def finde(self, name, oktave_um):
        """Die Saite mit dem Stammton `name`, deren weisse Taste am naechsten an `oktave_um` liegt."""
        c = STAMM[NAMEN.index(name)]
        return min((j for j, n in enumerate(self.nat) if n % 12 == c), key=lambda j: abs(self.nat[j] - oktave_um))


def enharmonisch(h):
    print("enharmonisch, ohne Mitschwingen: Taste | Saite A (Lautheit LUFS / Nachklang dB) | Saite B | B minus A (LU / dB)")
    for taste, (a, pa), (b, pb) in [(37, ("C", 1), ("D", -1)), (47, ("H", 0), ("C", -1)), (48, ("C", 0), ("H", 1)), (59, ("H", 0), ("C", -1)),
                                    (60, ("C", 0), ("H", 1)), (61, ("C", 1), ("D", -1)), (64, ("E", 0), ("F", -1)), (65, ("F", 0), ("E", 1)),
                                    (66, ("F", 1), ("G", -1)), (70, ("A", 1), ("H", -1)), (78, ("F", 1), ("G", -1)), (85, ("C", 1), ("D", -1)),
                                    (90, ("F", 1), ("G", -1))]:
        erg = []
        for name, ped in ((a, pa), (b, pb)):
            j = h.finde(name, taste - ped)
            assert h.nat[j] + ped == taste
            pedale = [0] * len(h.nat)
            pedale[j] = ped
            erg.append(h.ton(j, pedale, []))
        z = "♭♮♯"
        print(f"{taste} | {a}{z[pa + 1]} {erg[0][0]:6.2f} / {erg[0][1]:6.2f} | {b}{z[pb + 1]} {erg[1][0]:6.2f} / {erg[1][1]:6.2f} | "
              f"{erg[1][0] - erg[0][0]:+.2f} / {erg[1][1] - erg[0][1]:+.2f}", flush=True)


def teiltonfrequenzen(sa, L, n=20):
    q = np.arange(1, n + 1) * np.pi / L
    return np.sqrt((sa["T"] * q ** 2 + sa["EI"] * q ** 4) / sa["m"]) / 2 / np.pi


def verlust(sa, L, hz):
    """-ln|E| je Umlauf."""
    k, _ = bz.wellen_kausal(sa, L, 2 * np.pi * hz + 0j)
    return -2 * k.imag * L


def filterkosten(h):
    print("filter: je Saite und Stellung, die kein Eintrag der Tafel ist: groesste Lage (Cent, Teiltoene 1-20 bis 8 kHz, Grundton gleich) / Verlust je Umlauf, "
          "Spanne (%) - Nachbar (n) und eigener in ♮ (e)")
    tabelle = {}
    for j, nat in enumerate(h.nat):       # Taste -> (Saite, Stellung) des heutigen Eintrags
        tabelle[nat] = (j, 0)
    for j, nat in enumerate(h.nat):
        tabelle.setdefault(nat + 1, (j, 1))
    tabelle.setdefault(h.nat[0] - 1, (0, -1))
    fehlt, alle = 0, {"n": [], "e": []}
    for j, nat in enumerate(h.nat):
        for ped in (-1, 1):
            if tabelle.get(nat + ped) == (j, ped):
                continue
            fehlt += 1
            sa, L = h.alle[j][1], h.laenge(j, ped)
            f = teiltonfrequenzen(sa, L)
            f = f[f < GRENZE]
            zeile = f"  Saite {nat:3d} {'♭' if ped < 0 else '♯'} (Taste {nat + ped:3d}): "
            for art in ("n", "e"):
                fremd = tabelle.get(nat + ped) if art == "n" else (j, 0)
                if fremd is None:
                    zeile += f"{art} - (kein Eintrag) | "
                    continue
                sf, Lf = h.alle[fremd[0]][1], h.laenge(*fremd)
                # das fremde Filter, am Grundton gestimmt (reine Laufzeit): Phase 2 k_f(w) L_f + w tau, tau aus f1
                kf = lambda hz: bz.wellen_kausal(sf, Lf, 2 * np.pi * np.atleast_1d(hz) + 0j)[0].real
                tau = (2 * np.pi - 2 * kf(f[0])[0] * Lf) / (2 * np.pi * f[0])
                ff = f.copy()
                for _ in range(6):        # Teilton n: Phase = 2 pi n, Newton mit d Phase / d f ~ 2 pi n / f
                    ph = 2 * kf(ff) * Lf + 2 * np.pi * ff * tau
                    ff = ff - (ph - 2 * np.pi * np.arange(1, len(f) + 1)) * ff / ph
                cent = 1200 * np.log2(ff / f)
                v = 100 * (verlust(sf, Lf, f) / verlust(sa, L, f) - 1)
                alle[art].append((np.abs(cent).max(), np.abs(v).max()))
                zeile += f"{art} {np.abs(cent).max():6.2f} Cent {v.min():+6.1f} ... {v.max():+6.1f} % | "
            print(zeile, flush=True)
    for art, z in alle.items():
        z = np.array(z)
        print(f"  {art}: groesste Lage {z[:, 0].max():.2f} Cent (Median {np.median(z[:, 0]):.2f}), groesster Fehler des Verlusts {z[:, 1].max():.1f} % "
              f"(Median {np.median(z[:, 1]):.1f}); ueber 3 Cent {int((z[:, 0] > 3).sum())} von {len(z)}")
    print(f"  Eintraege heute {len(tabelle)}, fehlend {fehlt}, voll {3 * len(h.nat)}")


def auswahl(h, eigen=False):
    faelle = [("C-Dur", "C", 48), ("C-Dur", "C", 72), ("Es-Dur", "E", 52), ("Es-Dur", "H", 59), ("Ces-Dur", "C", 60), ("Ces-Dur", "G", 67),
              ("Dim7 C D♯ E♭ F♯ G♭ A H♯", "D", 62), ("Dim7 C D♯ E♭ F♯ G♭ A H♯", "C", 72), ("Dim7 C D♯ E♭ F♯ G♭ A H♯", "G", 55),
              ("Ganzton C D E F♯ G♯ A♯ H♯", "C", 48), ("Ganzton C D E F♯ G♯ A♯ H♯", "F", 65)]
    if eigen:      # C-Dur, die gespielte Saite mit ihrem eigenen Pedal (heute: schwarze Tasten), dazu F und H (Tritonus)
        faelle = [("C-Dur", "F", 53), ("C-Dur", "H", 59), ("C-Dur", "C", 60, 1), ("C-Dur", "F", 53, 1), ("C-Dur", "D", 74, 1), ("C-Dur", "A", 45, 1)]
    print("auswahl: Diagramm, gespielte Saite | je Auswahl Zahl der Saiten, Lautheit (gegen alle LU), Nachklang (gegen alle dB)")
    groesste = {}
    for diagramm, name, um, *eigenes in faelle:
        t0 = time.time()
        ped = [DIAGRAMME[diagramm][klasse(n)] for n in h.nat]
        s = h.finde(name, um)
        if eigenes:
            ped[s] = eigenes[0]
        klang = [n + p for n, p in zip(h.nat, ped)]
        alle = range(len(h.nat))
        stufe = [j for j in alle if (j - s) % 7 in (0, 3, 4)]
        ton = [j for j in alle if (klang[j] - klang[s]) % 12 in (0, 5, 7)]
        eins = [j for j in alle if (klang[j] - klang[s]) % 12 == 0]
        wahlen = {"keine": [], "Stufe": stufe, "Klang": ton, "Stufe+Einklang": sorted(set(stufe) | set(eins)), "Stufe+Klang": sorted(set(stufe) | set(ton)),
                  "alle": list(alle)}
        merk, erg = {}, {}
        for n, l in wahlen.items():
            schluessel = tuple(sorted(set(l) | {s}))
            if schluessel not in merk:
                merk[schluessel] = h.ton(s, ped, l)
            erg[n] = merk[schluessel]
        a = erg["alle"]
        z = f"{diagramm}, {name} Taste {klang[s]} | "
        for n, l in wahlen.items():
            z += f"{n} {len(set(l) | {s})}: {erg[n][0]:.2f} ({erg[n][0] - a[0]:+.2f}) {erg[n][1]:.2f} ({erg[n][1] - a[1]:+.2f}) | "
            if n != "alle":
                groesste.setdefault(n, []).append((abs(erg[n][0] - a[0]), abs(erg[n][1] - a[1]), len(set(l) | {s})))
        print(z + f"{time.time() - t0:.0f} s", flush=True)
    for n, g in groesste.items():
        g = np.array(g)
        print(f"  {n:15s}: groesster Betrag {g[:, 0].max():.2f} LU / {g[:, 1].max():.1f} dB, Saiten {int(g[:, 2].min())}-{int(g[:, 2].max())}")


def main():
    h = Harfe()
    print(f"{len(h.alle)} Saiten, {h.n0} Moden der Datei, bis {GRENZE:.0f} Hz", flush=True)
    was = sys.argv[1:] or ["enharmonisch", "filter", "auswahl", "eigen"]
    for n, f in (("enharmonisch", enharmonisch), ("filter", filterkosten), ("auswahl", auswahl), ("eigen", lambda x: auswahl(x, True))):
        if n in was:
            f(h)


if __name__ == "__main__":
    main()
