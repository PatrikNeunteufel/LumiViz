# -*- coding: utf-8 -*-
"""S236, 34k-8d-4: glattes Gleiten ohne Buende — die Saite mit bewegtem Ende exakt gegen den Ring des Kerns.

Frage: Traegt der Ring des Kerns (34k-8c: ganzzahliger Verzug je 24 Takte; 34k-8d-3: beim Verlaengern ruht das neue Stueck,
`ruheInDieMitte`) die Aenderung des Pegels beim Gleiten schon selbst, oder braucht er den Faktor exp(m(t) - m(t - N))
(ZG8 a, Herleitung §10a: je Umlauf 1 / (1 + Δx))? In welche Richtung?

Bezug (unabhaengig vom Kern): die ideale Saite ohne Verlust mit festem Steg bei x = 0 und einem Ende, das sich bewegt,
x = L(t). Nach d'Alembert y = g(t - x/c) - g(t + x/c); das Ende verlangt g(t + L(t)/c) = g(t - L(t)/c) — g wird damit
genau fortgesetzt (Newton fuer t zu jedem τ = t + L(t)/c, g dort aus dem schon bekannten g interpoliert). Die Kraft am
Steg ist F = T y_x(0, t) = -2 T g'(t) / c. Ohne Verlust gibt es kein Abklingen: der Pegel nachher gegen vorher ist allein
das Gleiten.

Ring (wie der Kern, ohne Verlust und Dispersion): 96 kHz, Verzug N = round(2 L f_s / c) je 24 Takte neu, beim Verkuerzen
liest der Zeiger naeher (alte Takte fallen weg), beim Verlaengern `ruheInDieMitte` (die aelteren N/2 nach hinten, dazwischen
null); am Steg starr: v = -rueck. Drei Fassungen: ohne Faktor, Faktor in beide Richtungen, Faktor nur beim Verkuerzen.

Aufruf: python -X utf8 -B 2026-12-04_S236_slide_glatt.py [ausgabe.txt]

Befund S237 (GW4 a): `ring` schreibt v = −rueck in den Ring; am starren Steg gilt ring = rueck (der Umlauf traegt +1). Mit −1
schwingt dieses Abbild auf (k + ½) f_s / N. Die Zahlen im Band (Energie) gelten, die Zahlen je Teilton fuer den Ring nicht —
dafuer `2026-12-04_S237_slide_je_teilton.py`. Hier bewusst nicht geaendert: die Datei `.txt` daneben ist mit diesem Stand gerechnet.
"""
import sys
import numpy as np

FS_EXAKT = 960000.0   # Raster von g (zehnmal die Schleife)
FS = 96000.0          # Schleife
SCHRITT = 24          # Takte je Lage (kLageSchritt)
C = 2.0 * 0.6 * 146.83  # Oud D3 an 0,6 m: c = 2 L f
L0 = 0.6
VORHER = 0.25         # s vor dem Slide
NACHHER = 0.25        # s nach der Ankunft
MS_JE_HALBTON = 40.0


def laenge_von(halbtoene, dauer):
    """L(t): bis VORHER fest, dann linear in Cent ueber `dauer`, dann fest (wie Handweg ohne Buende)."""
    def L(t):
        w = np.clip((t - VORHER) / dauer, 0.0, 1.0)
        return L0 * np.exp2(-halbtoene * w / 12.0)
    return L


def anfang(n_tau, h):
    """g auf [-L0/c, L0/c): ein geglaetteter Zupf (Dreieck bei 0,16 m, ohne Schnelle) — bandbegrenzt (Gauss 0,5 ms)."""
    tau = (np.arange(n_tau) - n_tau // 2) * h
    x = np.abs(tau) * C
    xp = 0.16
    y = np.where(x < xp, x / xp, (L0 - x) / (L0 - xp))
    y = np.clip(y, 0.0, None)
    g = np.where(tau < 0, 0.5 * y, -0.5 * y)
    k = int(0.0005 * FS_EXAKT)
    ker = np.exp(-0.5 * (np.arange(-4 * k, 4 * k + 1) / k) ** 2)
    ker /= ker.sum()
    gp = np.concatenate([g, -g[::-1], g])  # periodisch fortgesetzt fuer die Glaettung an den Raendern
    return np.convolve(gp, ker, mode="same")[len(g):2 * len(g)]


def exakt(halbtoene, dauer, ende):
    L = laenge_von(halbtoene, dauer)
    h = 1.0 / FS_EXAKT
    n0 = int(round(2 * L0 / C / h))
    g = np.zeros(int((ende + 2 * L0 / C) / h) + 4)
    g[:n0] = anfang(n0, h)
    tau0 = -L0 / C  # g[i] gilt bei τ = tau0 + i h
    t = 0.0
    for i in range(n0, len(g)):
        tau = tau0 + i * h
        # t aus τ = t + L(t)/c (Newton; L aendert sich langsam gegen c)
        for _ in range(4):
            Lt = L(t)
            dL = (L(t + 1e-6) - L(t - 1e-6)) / 2e-6
            t -= (t + Lt / C - tau) / (1.0 + dL / C)
        tm = t - L(t) / C
        u = (tm - tau0) / h
        j = int(np.floor(u))
        f = u - j
        # kubisch (Lagrange) zwischen j-1 … j+2
        a, b, c_, d = g[j - 1], g[j], g[j + 1], g[j + 2]
        g[i] = (-f * (f - 1) * (f - 2) / 6 * a + (f + 1) * (f - 1) * (f - 2) / 2 * b - (f + 1) * f * (f - 2) / 2 * c_
                + (f + 1) * f * (f - 1) / 6 * d)
    # F am Steg ∝ -g'(t) fuer t ≥ 0, auf FS zurueck
    i0 = int(round(-tau0 / h))
    gt = g[i0:]
    F = -np.gradient(gt, h)
    m = int(FS_EXAKT / FS)
    n = int(ende * FS)
    return F[: n * m : m][:n]


def ring(halbtoene, dauer, ende, faktor, ruhe=True):
    """faktor: 'aus', 'beide', 'kuerzer'; ruhe falsch: beim Verlaengern liest der Ring alte Takte noch einmal (34k-8c)."""
    L = laenge_von(halbtoene, dauer)
    n = int(ende * FS)
    N0 = int(round(2 * L0 / C * FS))
    Nmax = int(round(2 * max(L0, L0 * np.exp2(-halbtoene / 12.0)) / C * FS)) + 4
    r = np.zeros(Nmax + 2)
    R = len(r)
    # die Anfangswelle: v⁺ am Steg ueber einen Umlauf aus dem exakten g (dieselbe Quelle)
    h = 1.0 / FS
    n0 = N0
    g0 = anfang(int(round(2 * L0 / C * FS_EXAKT)), 1.0 / FS_EXAKT)
    gs = g0[:: int(FS_EXAKT / FS)][:n0]
    v0 = -np.gradient(gs, h)
    stelle = 0
    for k in range(n0):
        r[stelle] = v0[k]
        stelle = (stelle + 1) % R
    verzug = N0
    lese = (stelle - verzug) % R
    aus = np.zeros(n)
    letzt = L0
    gl = 1.0

    def mass(t):
        if t <= VORHER:
            return 0.0
        return np.log(L0 / L(t))

    for t in range(n):
        if t % SCHRITT == 0:
            Lt = L(t / FS)
            neu = int(round(2 * Lt / C * FS))
            laenger = Lt > letzt + 1e-15
            alt = (stelle - lese) % R
            if ruhe and laenger and neu > alt:
                haelfte, mehr = alt // 2, neu - alt
                for i in range(haelfte):
                    r[(stelle - neu + i) % R] = r[(stelle - alt + i) % R]
                for i in range(mehr):
                    r[(stelle - neu + haelfte + i) % R] = 0.0
            lese = (stelle - neu) % R
            if faktor == "beide" or (faktor == "kuerzer" and Lt < letzt):
                gl = np.exp(mass(t / FS) - mass((t - neu) / FS))
            elif faktor == "kuerzer":
                gl = 1.0
            letzt = Lt
        rueck = r[lese] * gl
        v = -rueck
        aus[t] = v
        r[stelle] = v
        stelle = (stelle + 1) % R
        lese = (lese + 1) % R
    return aus


def band_db(x, von, bis):
    a, e = int(von * FS), int(bis * FS)
    s = x[a:e] - np.mean(x[a:e])
    w = np.hanning(len(s))
    S = np.fft.rfft(s * w)
    f = np.fft.rfftfreq(len(s), 1.0 / FS)
    S[(f < 20) | (f > 20000)] = 0
    s = np.fft.irfft(S, len(s))
    return 10 * np.log10(np.sum(s ** 2) / np.sum(w ** 2) + 1e-300)


def teilton_auf(x, f0, n, von, bis, auf):
    """Wie `teiltonAuf` im Test (GW3 a): Frequenz am Gipfel, Pegel in vier Stuecken, Gerade, ausgewertet bei `auf`."""
    a, e = int(von * FS), int(bis * FS)
    N = 1 << 18
    s = x[a:e] * np.hanning(e - a)
    X = np.abs(np.fft.rfft(s, N))
    f = np.fft.rfftfreq(N, 1.0 / FS)
    sel = np.where((f > f0 * (n - 0.3)) & (f < f0 * (n + 0.3)))[0]
    b = sel[np.argmax(X[sel])]
    y0, y1, y2 = np.log(X[b - 1:b + 2] + 1e-300)
    fn = (b + 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2)) * FS / N
    m = (e - a) // 4
    w = np.hanning(m)
    ts, ys = [], []
    for k in range(4):
        i = np.arange(a + k * m, a + (k + 1) * m)
        ys.append(20 * np.log10(np.abs(np.sum(x[i] * np.exp(-2j * np.pi * fn * i / FS) * w)) + 1e-300))
        ts.append((a + k * m + 0.5 * m) / FS)
    p = np.polyfit(ts, ys, 1)
    return np.polyval(p, auf)


def je_teilton(out):
    """GW3 a an der Probe: je Teilton nachher gegen vorher auf die Mitte, exakt und im Ring (ohne Ruhe, Faktor beide)."""
    print("", file=out)
    print("je Teilton (40 ms je Halbton, 0,24 s vor dem Beginn und nach der Ankunft, auf die Mitte; soll 20 lg(L0/L1))", file=out)
    f00 = C / (2 * L0)
    for ht in (1, 3, -1, -3):
        dauer = abs(ht) * MS_JE_HALBTON / 1000.0
        ende = VORHER + dauer + 0.3
        mitte = VORHER + dauer / 2
        F = exakt(ht, dauer, ende)
        R = ring(ht, dauer, ende, "beide", ruhe=False)
        R0 = ring(ht, dauer, ende, "aus", ruhe=False)
        f1 = f00 * np.exp2(ht / 12.0)
        zeilen = []
        for name, x in (("exakt", F), ("Ring", R), ("Ring ohne Faktor", R0)):
            d = [teilton_auf(x, f1, n, VORHER + dauer + 0.01, VORHER + dauer + 0.25, mitte) - teilton_auf(x, f00, n, VORHER - 0.25, VORHER - 0.01, mitte)
                 for n in range(1, 7)]
            zeilen.append(f"{name}: " + " ".join(f"{v:+.2f}" for v in d))
        print(f"{ht:+d} soll {20 * np.log10(np.exp2(ht / 12.0)):+.3f} | " + " | ".join(zeilen), file=out, flush=True)


def main():
    out = open(sys.argv[1], "w", encoding="utf-8") if len(sys.argv) > 1 else sys.stdout
    print("S236 glattes Gleiten: Pegel 0,05–0,25 s nach der Ankunft gegen 0,05–0,25 s vor dem Slide, ohne Verlust", file=out)
    print(f"c = {C:.2f} m/s, L0 = {L0} m, {MS_JE_HALBTON} ms je Halbton", file=out)
    print("halbtoene | soll 20 lg(L0/L1) | exakt | Ring ohne | Ring beide | Ring nur kuerzer | ohne Ruhe, beide | ohne Ruhe, ohne", file=out)
    for ht in (1, 3, 7, -1, -3, -7):
        dauer = abs(ht) * MS_JE_HALBTON / 1000.0
        ende = VORHER + dauer + NACHHER
        soll = 20 * np.log10(np.exp2(ht / 12.0))
        vor = (VORHER - 0.2, VORHER)
        nach = (VORHER + dauer + 0.05, ende)
        F = exakt(ht, dauer, ende)
        ex = band_db(F, *nach) - band_db(F, *vor)
        werte = []
        for fk in ("aus", "beide", "kuerzer"):
            x = ring(ht, dauer, ende, fk)
            werte.append(band_db(x, *nach) - band_db(x, *vor))
        for fk in ("beide", "aus"):
            x = ring(ht, dauer, ende, fk, ruhe=False)
            werte.append(band_db(x, *nach) - band_db(x, *vor))
        print(f"{ht:+d} | {soll:+.3f} | {ex:+.3f} | " + " | ".join(f"{w:+.3f}" for w in werte), file=out, flush=True)
    # Schnell (10 ms je Halbton) mit kurzen Fenstern wie der Fall am Kern: 45 ms vor dem Beginn, 5-50 ms nach der Ankunft
    je_teilton(out)
    print("", file=out)
    print("schnell: 10 ms je Halbton, Fenster [Beginn - 0,05, Beginn - 0,005] gegen [Ankunft + 0,005, Ankunft + 0,05] (Sollwert des Kernfalls)",
          file=out)
    print("halbtoene | soll 20 lg(L0/L1) | exakt", file=out)
    for ht in (1, 3, 7, -1, -3, -7):
        dauer = abs(ht) * 0.010
        ende = VORHER + dauer + 0.06
        F = exakt(ht, dauer, ende)
        ex = band_db(F, VORHER + dauer + 0.005, VORHER + dauer + 0.05) - band_db(F, VORHER - 0.05, VORHER - 0.005)
        print(f"{ht:+d} | {20 * np.log10(np.exp2(ht / 12.0)):+.3f} | {ex:+.3f}", file=out, flush=True)


if __name__ == "__main__":
    main()
