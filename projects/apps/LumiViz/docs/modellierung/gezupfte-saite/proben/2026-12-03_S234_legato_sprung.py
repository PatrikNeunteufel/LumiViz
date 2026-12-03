"""S234, 34k-8a — der Sprung der Saitenlaenge beim Legato im Ring (ZG4 a): was die Saite tut und was der Ring aus 34k-8c tut.

Aufruf: python -X utf8 -B <dieses Skript>

Ideale Saite, starrer Steg, 96 kHz. Der Ring traegt je Alter a (Takte seit dem Steg) die Welle unterwegs: a < N/2 laeuft zum
Bund, a > N/2 zurueck. Vor dem Sprung der eingeschwungene Zupf (Rechteckwelle: Zupfort 16 cm).
  Kuerzer (Hammer-on, N1 -> N2): die Saite verliert das Stueck hinter dem neuen Bund — im Ring die MITTE (Alter N2/2 ... N2/2 + D);
    was schon zum Steg zuruecklaeuft, kommt zur selben Zeit an. Der Ring aus 8c liest N2 hinter dem Schreiben: er verliert die
    AELTESTEN D Takte (die dem Steg am naechsten sind) und behaelt, was hinter dem neuen Bund lief.
  Laenger (Pull-off, N1 -> N2): das neue Stueck ruht — in der Mitte D Takte null. Der Ring aus 8c liest weiter zurueck: D alte
    Takte noch einmal.
Gemessen: Teiltoene 1-12 des Tons nach dem Sprung (dB), ueber alle Phasen des Sprungs im Umlauf: Mittel (Leistung) und
Streuung, 8c gegen die Saite; dazu die Energie.
"""
import numpy as np

FS = 96000.0
MENSUR, ZUPF, C = 0.650, 0.16, 2 * 0.650 * 196.0      # G-Saite


def periode(n, tp):
    p = np.zeros(n)
    p[tp:n - tp] = -1.0
    return p


def teiltoene(ring):
    return np.abs(np.fft.rfft(ring))[1:13] / len(ring)


def fall(von, nach):
    l1, l2 = MENSUR * 2 ** (-von / 12), MENSUR * 2 ** (-nach / 12)
    n1, n2 = int(round(2 * l1 / C * FS)), int(round(2 * l2 / C * FS))
    n1 += n1 % 2
    n2 += n2 % 2
    tp = int(round(ZUPF / C * FS))
    p = periode(n1, tp)
    d = abs(n1 - n2)
    saite, ring = [], []
    for phase in range(n1):
        # Alter a -> der Wert, der vor a Takten den Steg verliess (periodisch)
        alt = np.roll(p, phase)[::-1]                 # alt[a], a = 0 ... n1 − 1
        if n2 < n1:
            s = np.concatenate([alt[:n2 // 2], alt[n2 // 2 + d:]])
            r = alt[:n2]
        else:
            s = np.concatenate([alt[:n1 // 2], np.zeros(d), alt[n1 // 2:]])
            r = np.concatenate([alt, alt[:d]])        # der Ring liest D Takte aus dem Umlauf davor
        saite.append(teiltoene(s))
        ring.append(teiltoene(r))
    saite, ring = np.array(saite), np.array(ring)
    ms, mr = np.sqrt(np.mean(saite ** 2, axis=0)), np.sqrt(np.mean(ring ** 2, axis=0))
    es, er = np.sum(saite ** 2, axis=1), np.sum(ring ** 2, axis=1)
    einzeln = 10 * np.log10((er + 1e-30) / (es + 1e-30))
    print(f"Bund {von} -> {nach} (N {n1} -> {n2}): Teiltoene 1-12, Ring 8c gegen Saite im Mittel dB: "
          + " ".join(f"{20 * np.log10(b / a):+.1f}" for a, b in zip(ms, mr))
          + f" | Energie 1-12 im Mittel {10 * np.log10(np.mean(er) / np.mean(es)):+.2f} dB, je Phase {einzeln.min():+.1f} ... {einzeln.max():+.1f} dB"
          + f" | Saite gegen vor dem Sprung {10 * np.log10(np.mean(es) / np.sum(teiltoene(p) ** 2)):+.2f} dB")


if __name__ == "__main__":
    for von, nach in ((5, 6), (5, 7), (5, 8), (0, 2), (7, 5), (6, 5), (8, 5), (2, 0)):
        fall(von, nach)
