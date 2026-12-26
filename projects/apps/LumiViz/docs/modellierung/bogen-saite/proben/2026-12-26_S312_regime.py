# S312 (36-3): Schwingungsform einer gestrichenen Saite aus der Stegkraft bestimmen. Dieselbe Auswertung fuer Modell und Messung.
#
# Verfahren nach Galluzzo 2003, Abschnitt 4.2.3 (dort beschrieben, hier nachgebaut, nicht der Code der Quelle):
#   1. Die Stegkraft der Helmholtz-Bewegung ist ein Saegezahn mit Hub dF = 2 Z0 v_b / beta und Periode T0.
#   2. Gleitende Mittelung ueber beta*T0 (eine Schelleng-Welle) nimmt die Welligkeit zwischen Bogen und Steg heraus.
#   3. Rueckspruenge ("Stufen") sind schnelle Abfaelle des geglaetteten Signals; gezaehlt werden Stufen je Periode und ihre Groesse.
#   4. S-Bewegung: schnelle Wiederanstiege im ungeglaetteten Signal in der Groesse des Hubs.
#   5. Periodizitaet aus der Autokorrelation.
#
# Klassen: H Helmholtz, S S-Bewegung, M Mehrfachgleiten (2 = doppelt), R raucous (nicht periodisch), A lange Periode (ALF),
#          K dauerndes Gleiten oder abgeklungen (Hub unter 15 % des Solls), U nicht einzuordnen.
import numpy as np


def autokorrelation(x, max_lag):
    x = x - x.mean()
    n = len(x)
    f = np.fft.rfft(x, 2 * n)
    r = np.fft.irfft(f * np.conj(f))[: max_lag + 1]
    c = np.concatenate(([0.0], np.cumsum(x * x)))
    k = np.arange(max_lag + 1)
    norm = np.sqrt(c[n - k] * (c[n] - c[k])) + 1e-30
    return r / norm


def gleitmittel(x, breite):
    breite = max(1, int(round(breite)))
    c = np.cumsum(np.insert(x, 0, 0.0))
    y = (c[breite:] - c[:-breite]) / breite
    return y, breite  # y[i] = Mittel x[i .. i+breite-1]


def stufen(fs_glatt, w, schwelle):
    """Abfaelle: d[i] = g[i+w] - g[i]; lokale Minima unter -schwelle, zusammengefasst, wenn naeher als w."""
    d = fs_glatt[w:] - fs_glatt[:-w]
    unten = np.concatenate(([False], d < -schwelle, [False]))
    kanten = np.diff(unten.astype(np.int8))
    anf = np.where(kanten == 1)[0]
    end = np.where(kanten == -1)[0]
    orte, groessen = [], []
    for i, j in zip(anf, end):
        k = i + int(np.argmin(d[i:j]))
        if orte and k - orte[-1] < w:
            if -d[k] > groessen[-1]:
                orte[-1], groessen[-1] = k, -d[k]
        else:
            orte.append(k)
            groessen.append(-d[k])
    return np.array(orte), np.array(groessen)


def klassifiziere(steg, fs, f0, beta, vb, z0, einzelheiten=False):
    x = np.asarray(steg, dtype=float)
    T0 = fs / f0
    dF = 2.0 * z0 * vb / beta                      # Soll-Hub
    perioden = len(x) / T0
    hub = np.percentile(x, 99.5) - np.percentile(x, 0.5)
    info = dict(hub=hub / dF)
    if hub < 0.15 * dF:
        info.update(klasse="K")
        return info if einzelheiten else "K"

    # Periodizitaet
    max_lag = int(min(len(x) // 3, 4.3 * T0))
    r = autokorrelation(x, max_lag)
    a, b = int(0.93 * T0), int(1.07 * T0)
    k1 = a + int(np.argmax(r[a : b + 1]))
    r1 = r[k1]
    # beste Periode ueberhaupt (ab 0,35 T0)
    lo = int(0.35 * T0)
    kb = lo + int(np.argmax(r[lo:]))
    rb = r[kb]
    info.update(r1=r1, periode=k1 / T0, rbest=rb, pbest=kb / T0)

    # Stufen im geglaetteten Signal
    w = max(2, int(round(beta * T0)))
    g, w = gleitmittel(x, w)
    orte, groessen = stufen(g, w, 0.12 * dF)
    je_periode = len(orte) / perioden
    info.update(stufen=je_periode, groesse=float(np.median(groessen) / dF) if len(groessen) else 0.0)
    if len(orte) > 3:
        ab = np.diff(orte) / T0
        info.update(abstand_cv=float(np.std(ab) / (np.mean(ab) + 1e-30)), abstand=float(np.median(ab)))
    else:
        info.update(abstand_cv=9.0, abstand=0.0)

    # schnelle Wiederanstiege (S-Bewegung): Anstieg ueber ein Viertel der Schelleng-Welle
    q = max(1, w // 3)
    gs, q = gleitmittel(x, q)
    auf = gs[q:] - gs[:-q]
    hoch = auf > 0.45 * dF
    kanten = np.count_nonzero(np.diff(hoch.astype(int)) == 1)
    info.update(anstiege=kanten / perioden)

    # Entscheidung
    periodisch1 = r1 > 0.90
    if periodisch1 and 0.85 <= je_periode <= 1.15 and info["abstand_cv"] < 0.08:
        if info["anstiege"] >= 0.5:
            klasse = "S"
        elif 0.6 <= info["hub"] <= 1.7:        # Hub statt Stufengroesse: ein runder Knick verteilt den Abfall ueber mehr als beta*T0
            klasse = "H"
        else:
            klasse = "U"
    elif periodisch1 and je_periode >= 1.5:
        klasse = "M"
    elif periodisch1 and je_periode < 0.85:
        klasse = "U"
    elif not periodisch1 and rb > 0.90 and kb / T0 > 1.4:
        klasse = "A"
    elif periodisch1:
        klasse = "U" if je_periode < 1.5 else "M"
    else:
        klasse = "R"
    info.update(klasse=klasse)
    return info if einzelheiten else klasse
