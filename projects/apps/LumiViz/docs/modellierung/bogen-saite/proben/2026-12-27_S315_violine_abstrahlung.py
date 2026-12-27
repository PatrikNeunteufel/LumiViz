# S315 (36-5): Abstrahlung der Violine aus Bissinger 2008 (JASA 124(3), Fig. 2 oben: Mittel ueber 17 Violinen, Pa/N, rms ueber
# 266 Punkte in 1,2 m) auf die gefitteten CNSM-Moden, und die Lautheit ueber den Umfang als Schaetzung.
#   P/F(w, Ort) = Summe phi_j G_j(Ort) * (-w^2) / (w_j^2 - w^2 + 2 i s_j w);  G_j(Ort) mit gezogener Phase und Staerke, Betrag je Band
#   so gestellt, dass das Bandmittel von rms_Orte |P/F| auf Bissinger liegt.
# Die Achse von Fig. 2 ist unklar: die Beschriftung "0.2" passt nicht zu den Teilstrichen. Beide Lesarten werden gerechnet:
#   "striche"  322 Bildpunkte je Dekade aus 1.0 und 0.5 (die Teilstriche 0.4, 0.3, 0.2 passen dazu)
#   "zahl"     unter 0.5 zwischen den Beschriftungen 0.5 und 0.2 gelesen
# Energieprobe: abgestrahlte / zugefuehrte Leistung = R^2 4 pi r^2 / (rho c) / Re Y, darf 1 nicht ueberschreiten.
# Lautheit: Stegkraft als Saegezahn (Teiltoene 1/n) gleicher Hoehe an jeder Taste, K-gewichtet, im Leistungsmittel ueber 16 Orte und
# +-15 Cent. Ohne Rueckwirkung des Koerpers auf die Saite und ohne Bogenfuehrung: eine Schaetzung, nicht das Modell.
# Aufruf: python 2026-12-27_S315_violine_abstrahlung.py <cnsm_moden.json>
import json
import sys

import numpy as np

PUNKTE_Y = [865, 935, 940, 862, 855, 866, 838, 800, 768, 733, 765, 775, 812, 803, 804, 813]       # Linie "average", Ausschnitt 260 dpi
BAND = [None, (300, 499)] + [(c - 125, c + 125) for c in range(625, 4000, 250)]
R_STRICHE = np.array([10 ** (-(y - 683) / 322) for y in PUNKTE_Y])
R_ZAHL = np.array([r if y <= 780 else 0.5 * 10 ** (-(y - 780) / 210 * np.log10(2.5)) for r, y in zip(R_STRICHE, PUNKTE_Y)])
ORTE, SAMEN = 16, 6
FAKTOR = 4 * np.pi * 1.2 ** 2 / (1.2 * 343)
f = np.arange(150.0, 8000.0, 2.0)
w = 2 * np.pi * f


def kgewicht(f):
    """K-Gewichtung nach BS.1770 (Vorfilter und Hochpass) bei 48 kHz, Leistung."""
    z = np.exp(-2j * np.pi * f / 48000)
    h1 = (1.53512485958697 - 2.69169618940638 * z + 1.19839281085285 * z ** 2) / (1 - 1.69065929318241 * z + 0.73248077421585 * z ** 2)
    h2 = (1 - 2 * z + z ** 2) / (1 - 1.99004745483398 * z + 0.99007225036621 * z ** 2)
    return np.abs(h1 * h2) ** 2


def koerper(m, ziel, same):
    fj, s, phi = (np.array(m[k]) for k in ("f", "s", "phi"))
    B = -w[:, None] ** 2 / ((2 * np.pi * fj) ** 2 - w[:, None] ** 2 + 2j * s * w[:, None])
    a0 = fj[(fj > 240) & (fj < 300)][np.argmax((phi ** 2 / s)[(fj > 240) & (fj < 300)])]
    band = [(a0 - 10, a0 + 10)] + BAND[1:] + [(4000, 6000)]
    ziel = np.append(ziel, ziel[-1])                    # ueber 4 kHz fortgesetzt: Annahme
    rng = np.random.default_rng(same)
    G = (rng.normal(size=(ORTE, len(fj))) + 1j * rng.normal(size=(ORTE, len(fj)))) / np.sqrt(2)
    tief = fj < 660                                     # darunter strahlt eine Mode in alle Richtungen fast gleich (Monopol)
    G[:, tief] = np.exp(2j * np.pi * rng.uniform(size=tief.sum()))[None, :]
    mitten = np.array([np.mean(b) for b in band])
    zu = np.argmin(np.abs(fj[:, None] - mitten[None, :]), axis=1)
    zu[(fj > 300)] = np.argmin(np.abs(fj[fj > 300][:, None] - mitten[None, 1:]), axis=1) + 1
    zu[fj <= 300] = 0
    g = np.full(len(band), 0.05)
    for _ in range(40):
        P = (B * (phi * g[zu])[None, :]) @ G.T
        rms = np.sqrt(np.mean(np.abs(P) ** 2, axis=1))
        ist = np.array([rms[(f >= a) & (f <= b)].mean() for a, b in band])
        g *= np.clip(ziel / ist, 0.5, 2) ** 0.7
    ReY = np.sum((1j * w[:, None] / ((2 * np.pi * fj) ** 2 - w[:, None] ** 2 + 2j * s * w[:, None])).real * phi ** 2, axis=1)
    return np.mean(np.abs(P) ** 2, axis=1), ReY, np.max(np.abs(20 * np.log10(ist / ziel)))


def lautheit(P2):
    tasten = np.arange(55, 101)
    L = []
    for t in tasten:
        summe = 0.0
        for cent in np.linspace(-15, 15, 7):
            fn = 440 * 2 ** ((t - 69 + cent / 100) / 12) * np.arange(1, 60)
            fn = fn[fn < 6000]
            summe += np.sum(np.interp(fn, f, P2) * kgewicht(fn) / np.arange(1, len(fn) + 1) ** 2)
        L.append(10 * np.log10(summe / 7))
    L = np.array(L)
    d = np.concatenate([np.abs(L[k:] - L[:-k]) for k in range(1, 5)])
    return L, L.max() - L.min(), d.max(), np.median(d)


moden = json.load(open(sys.argv[1], encoding="utf-8"))
print("Bissinger Fig. 2, Pa/N:  striche", np.round(R_STRICHE, 2), "\n                         zahl   ", np.round(R_ZAHL, 2))
print("Schwelle BO2 (Violine mf/ff): Spanne 15 / groesster 12 / mittlerer 3 LU")
for name, m in moden.items():
    if name == "Gegenprobe":
        continue
    for lesart, ziel in (("striche", R_STRICHE), ("zahl", R_ZAHL)):
        werte, eta, kurven, rest = [], [], [], 0
        for same in range(SAMEN):
            P2, ReY, fehler = koerper(m, ziel, same)
            L, *k = lautheit(P2)
            werte.append(k)
            kurven.append(L)
            rest = max(rest, fehler)
            e = P2 * FAKTOR / ReY
            eta.append([np.sum((P2 * FAKTOR)[(f >= a) & (f < b)]) / np.sum(ReY[(f >= a) & (f < b)])
                        for a, b in ((250, 300), (300, 500), (500, 750), (750, 1500), (1500, 3000), (3000, 4000))]
                       + [np.max(e[(f > 250) & (f < 4000)])])
        W, L = np.array(werte), np.mean(kurven, axis=0)
        steig = np.polyfit(np.arange(len(L)) / 12, L, 1)[0]
        print(f"{name:12s} {lesart:7s} Spanne {W[:, 0].mean():4.1f} ({W[:, 0].min():.1f}-{W[:, 0].max():.1f}) groesster "
              f"{W[:, 1].mean():4.1f} ({W[:, 1].max():.1f}) mittlerer {W[:, 2].mean():.1f} LU, je Oktave {steig:+.1f} | "
              f"Leistung ab/zu 250/300/500/750/1500/3000 Hz: {' '.join(f'{x:.2f}' for x in np.mean(eta, axis=0)[:-1])}, "
              f"hoechster Punkt {np.mean(eta, axis=0)[-1]:.2f} | Bandfehler {rest:.1f} dB")
