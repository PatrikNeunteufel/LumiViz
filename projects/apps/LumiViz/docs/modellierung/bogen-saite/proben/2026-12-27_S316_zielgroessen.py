# S316 (36-5): die Koerperoptionen des Cellos gegen zwei weitere Zielgroessen (Saitenwerte: Bericht S313 Paragraf 5).
#   A. Abklingen gezupfter Toene (BO7 a, Faktor 1,5): r_n = r_Saite + 2 Z0 Re Y(f_n) f_1 (Verlust je Umlauf am Steg) gegen
#      Percival 2013 Tab. 3.5 (drei Celli, leere Saiten, Teiltoene 1 bis 5 und 10) und gegen Iowa pizz. (Teiltoene je Ton).
#   B. Lautheit ueber den Umfang: Leistung in den Koerper bei gleicher Bogenfuehrung (Saegezahn, Hub 2 Z0 vb / beta),
#      K-bewertet, ohne Abstrahlung. Nur Vergleich der Optionen, keine Lautheit des Instruments.
import csv
import importlib.util
import pathlib

import numpy as np

HIER = pathlib.Path(__file__).parent
spec = importlib.util.spec_from_file_location("adm", HIER / "2026-12-27_S316_admittanz.py")
adm = importlib.util.module_from_spec(spec)
spec.loader.exec_module(adm)

LEER = dict(C=36, G=43, D=50, A=57)
SAITE = dict(zip("CGDA", adm.SAITEN))
PERCIVAL = {  # r1 r2 r3 r4 r5 r10 in 1/s, je Cello
    "A": [(2.5, 2.5, 4.7, 4.0, 6.8, 15.7), (1.6, 3.3, 2.8, 2.9, 3.1, 6.7), (1.7, 2.4, 3.5, 3.9, 3.9, 8.3)],
    "D": [(0.8, 1.8, 3.8, 4.1, 4.9, 17.8), (1.3, 2.9, 4.2, 5.0, 7.7, 17.6), (1.8, 1.5, 3.4, 2.4, 2.9, 10.2)],
    "G": [(0.3, 1.1, 1.5, 2.0, 1.3, 6.6), (0.6, 2.4, 1.2, 1.8, 2.6, 7.6), (0.5, 2.1, 1.4, 2.2, 2.8, 7.5)],
    "C": [(0.4, 2.2, 2.8, 2.7, 4.0, 15.3), (0.4, 1.3, 1.6, 2.7, 3.3, 16.2), (0.4, 1.4, 1.3, 2.1, 3.1, 11.3)]}


def aus_staerke(z):
    return np.array([w for f, q, y in z for w in (f, q, q / (y * 2 * np.pi * f))])


def koerper():
    m = adm.moden()
    halt, f3 = m.copy(), m.copy()
    halt[1::3] *= 0.74
    f3[0::3] *= 0.9235
    return {"starr": None, "a mansour": m, "a gehalten (Q x 0,74)": halt, "b mansour auf F3": f3,
            "c Vorlage IC (3 Moden)": aus_staerke([(104, 20, 0.02), (174.1, 13.4, 0.0525), (1000, 2, 0.03)]),
            "d nur Wolfmode Zhang": aus_staerke([(174.1, 13.4, 0.0525)]),
            "e nur Mode Inacio": aus_staerke([(196, 71, 0.16)])}


def leitwert(par, f):
    return np.zeros(len(f)) if par is None else adm.fit.admittanz(np.asarray(f, float), par).real


def raten(s, taste, n, par):
    T, m, EI, eF, eB, eA = SAITE[s]
    L = 0.69 * 2 ** (-(taste - LEER[s]) / 12)
    k = np.asarray(n) * np.pi / L
    w = np.sqrt((T * k ** 2 + EI * k ** 4) / m)
    r = (T * (eF * w + eA) + EI * eB * k ** 2 * w) / (2 * (T + EI * k ** 2))
    f = w / 2 / np.pi
    return r + 2 * np.sqrt(T * m) * leitwert(par, f) * (f[0] / n[0] if n[0] == 1 else np.sqrt(T / m) / 2 / L), f


def k_bewertung(f):
    """K-Bewertung nach BS.1770 als Betrag in dB: Hochpass 38 Hz, Anhebung 4 dB ab rund 1,5 kHz."""
    s = 1j * f
    hp = s ** 2 / (s ** 2 + s * 38.13 / 0.5 + 38.13 ** 2)
    f0, q, vh = 1681.97, 0.7072, 10 ** (4.0 / 20)
    hs = (vh * s ** 2 + np.sqrt(vh) * s * f0 / q + f0 ** 2) / (s ** 2 + s * f0 / q + f0 ** 2)
    return np.abs(hp * hs) ** 2


def main():
    n = np.array([1, 2, 3, 4, 5, 10])
    iowa = [r for r in csv.DictReader(open(HIER / "2026-12-26_S311_ziele_pizz.tsv", encoding="utf-8"), delimiter="\t")
            if r["quelle"] == "iowa" and r["instrument"] == "cello" and r["saite"] in LEER]
    print("A. Abklingrate Rechnung / Messung: geometrisches Mittel, Anteil innerhalb Faktor 1,5 und 2")
    print(f"{'':26s}{'Percival (Median der 3 Celli)':>34s}{'Iowa pizz':>24s}")
    for name, par in koerper().items():
        q = []
        for s in "CGDA":
            r, _ = raten(s, LEER[s], n, par)
            q += list(np.log(r / np.median(np.array(PERCIVAL[s]), axis=0)))
        p = []
        for t in iowa:
            nn = np.arange(1, 11)
            r, f = raten(t["saite"], int(t["midi"]), nn, par)
            for i in nn:
                try:
                    t60 = float(t[f"t_frueh{i}"])
                except (KeyError, ValueError):
                    continue
                if np.isfinite(t60) and t60 > 0 and float(t[f"h{i}"]) > -35:
                    p.append(np.log(r[i - 1] / (6.908 / t60)))
        q, p = np.array(q), np.array(p)
        a = lambda x: f"{np.exp(x.mean()):5.2f}  {100 * np.mean(abs(x) < np.log(1.5)):3.0f} %  {100 * np.mean(abs(x) < np.log(2)):3.0f} %"
        print(f"{name:26s}{a(q):>34s}{a(p):>24s}   ({len(q)}, {len(p)} Werte)")
    print("   Streuung der Messung selbst: Percival, jedes Cello gegen den Median der drei:")
    q = np.concatenate([np.log(np.array(PERCIVAL[s]) / np.median(np.array(PERCIVAL[s]), axis=0)).ravel() for s in "CGDA"])
    print(f"   innerhalb 1,5: {100 * np.mean(abs(q) < np.log(1.5)):.0f} %, innerhalb 2: {100 * np.mean(abs(q) < np.log(2)):.0f} %")
    print("B. Leistung in den Koerper, Tasten 36 bis 84, tiefste Lage: Spanne / groesster Sprung / mittlerer Sprung in LU")
    for name, par in koerper().items():
        if par is None:
            continue
        lu = []
        for t in range(36, 85):
            s = max((x for x in "CGDA" if LEER[x] <= t), key=lambda x: LEER[x])
            T, m, *_ = SAITE[s]
            f = 440 * 2 ** ((t - 69) / 12) * np.arange(1, 200)
            f = f[f < 7000]
            F = 1.0 / np.arange(1, len(f) + 1) * np.sqrt(T * m)
            lu.append(10 * np.log10(np.sum(F ** 2 * leitwert(par, f) * k_bewertung(f))))
        d = np.abs(np.diff(lu))
        print(f"{name:26s} {max(lu) - min(lu):5.1f} / {d.max():4.1f} / {d.mean():4.1f}")


if __name__ == "__main__":
    main()
