"""36-8a (S321): Spielweisen an Aufnahmen gemessen.

  python -X utf8 -B 2026-12-28_S321_spielweisen.py <Ordner VSCO-2-CE_Strings> <ausgabe.tsv>

1. Tremolo (VSCO, nur Solo): Striche je Sekunde und Tiefe aus der Huellkurve.
2. Spiccato (VSCO): Anstieg, Dauer bis -10 / -20 dB nach der Spitze.
3. Lautheit je Spielweise gegen gestrichen in derselben Sammlung (K-Bewertung, Maximum ueber 0,4 s) - nur ein Hinweis,
   VSCO nennt keine Aussteuerung.
4. Zupfstelle (Iowa): Teiltoene gezupft minus gestrichen an derselben Taste und Saite, der Koerper faellt heraus;
   Modell: |sin(n pi d / L)| mal Tiefpass exp(-n/n0), L = klingende Laenge.
Vorher prueft `gegenprobe` die Messung der Rate und der Zupfstelle an erzeugten Werten.
"""
import csv, glob, os, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfiltfilt, bilinear, lfilter

HIER = os.path.dirname(os.path.abspath(__file__))


def lies(pfad):
    fs, x = wavfile.read(pfad)
    x = x.astype(float) / (32768.0 if x.dtype == np.int16 else 2147483648.0)
    return fs, x if x.ndim > 1 else x[:, None]


def huelle(x, fs, von, bis, tief):
    s = butter(4, [von, min(bis, 0.45 * fs)], "band", fs=fs, output="sos")
    p = np.sum(sosfiltfilt(s, x, axis=0) ** 2, axis=1)
    schritt = fs // 500
    p = p[: len(p) // schritt * schritt].reshape(-1, schritt).mean(axis=1)
    return np.maximum(sosfiltfilt(butter(2, tief, fs=500, output="sos"), p), 1e-14)


def rate(env):
    """Rate (Hz) der staerksten Wiederholung 4 bis 22 Hz, Hoehe der Autokorrelation, Tiefe in dB."""
    l = 10 * np.log10(env)
    kern = l > np.max(l) - 15
    a, b = np.argmax(kern), len(kern) - np.argmax(kern[::-1])
    l = l[a + 100 : b - 100]
    if len(l) < 500:
        return np.nan, np.nan, np.nan
    l = sosfiltfilt(butter(2, 3.0, "high", fs=500, output="sos"), l)
    ak = np.correlate(l, l, "full")[len(l) - 1 :] / np.arange(len(l), 0, -1)
    ak /= ak[0]
    lo, hi = int(500 / 22), int(500 / 4)
    spitzen = [i for i in range(lo, hi) if ak[i] > ak[i - 1] and ak[i] >= ak[i + 1]]
    if not spitzen:
        return np.nan, np.nan, np.nan
    best = max(ak[i] for i in spitzen)
    i = next(i for i in spitzen if ak[i] > 0.8 * best)
    return 500 / i, ak[i], np.percentile(l, 90) - np.percentile(l, 10)


def lautheit(x, fs):
    def bq(f0, g, q, art):
        k = np.tan(np.pi * f0 / fs)
        if art == "shelf":
            vh = 10 ** (g / 20); vb = vh ** 0.4996667741545416; a0 = 1 + k / q + k * k
            return ([(vh + vb * k / q + k * k) / a0, 2 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0],
                    [1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0])
        a0 = 1 + k / q + k * k
        return [1, -2, 1], [1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0]
    for p in ((1681.974450955533, 3.999843853973347, 0.7071752369554196, "shelf"), (38.13547087602444, 0, 0.5003270373238773, "hp")):
        b, a = bq(*p); x = lfilter(b, a, x, axis=0)
    n = int(0.4 * fs)
    c = np.concatenate([[0], np.cumsum(np.sum(x * x, axis=1))])
    m = (c[n:] - c[:-n]).max() / n if len(c) > n else c[-1] / n
    return -0.691 + 10 * np.log10(max(m, 1e-14))


def stoss(x, fs):
    e = 10 * np.log10(huelle(x, fs, 80, 8000, 60))
    i = int(np.argmax(e)); s = e[i]
    vor = np.nonzero(e[:i] < s - 20)[0]
    an = (i - vor[-1]) * 2 if len(vor) else np.nan
    t = lambda d: (lambda w: (w[0] * 2 if len(w) else np.nan))(np.nonzero(e[i:] < s - d)[0])
    return an, t(10), t(20)


def ein(pfad):
    fs, x = lies(pfad)
    w = pfad.replace("\\", "/").split("/")
    teil, art, datei = w[-3], w[-2].lower(), w[-1]
    st = "leise" if ("_v1" in datei or "_p_" in datei or "_p." in datei) else "laut"
    r = rate(huelle(x, fs, 200, 8000, 40)) if "trem" in art else (np.nan,) * 3
    s = stoss(x, fs) if "spic" in art or "pizz" in art else (np.nan,) * 3
    return [teil, art, st, datei, *r, *s, lautheit(x, fs)]


LAENGE = {"violin": (0.327, {"G": 55, "D": 62, "A": 69, "E": 76}), "viola": (0.375, {"C": 48, "G": 55, "D": 62, "A": 69}),
          "cello": (0.690, {"C": 36, "G": 43, "D": 50, "A": 57}), "bass": (1.06, {"E": 28, "A": 33, "D": 38, "G": 43})}
N = np.arange(1, 13)


def fit(d_n, laengen):
    """d_n: Toene x 12 (dB, nan erlaubt). Gibt Abstand (m) und mittleren Restfehler (dB)."""
    best = (1e9, np.nan, np.nan)
    kurve = []
    for d in np.arange(0.01, 0.62 * laengen.max(), 0.0025):
        kamm = 20 * np.log10(np.maximum(np.abs(np.sin(np.pi * N[None] * d / laengen[:, None])), 0.1))
        gut = (np.inf, 0)
        for steil in np.arange(-1.0, 5.01, 0.5):
            r = d_n - kamm + steil * (N[None] - 1)
            r = r - np.nanmedian(r, axis=1, keepdims=True)
            f = np.nanmean(np.minimum(np.abs(r), 15))
            gut = min(gut, (f, steil))
        kurve.append((d, gut[0]))
        best = min(best, (gut[0], d, gut[1]))
    k = np.array(kurve)
    nah = k[k[:, 1] < best[0] * 1.03, 0]
    return best[1], best[0], best[2], nah.min(), nah.max(), k[:, 1].max()


def zupfstelle():
    def lade(n):
        aus = {}
        for z in csv.DictReader(open(os.path.join(HIER, n), encoding="utf-8"), delimiter="\t"):
            if z["quelle"] != "iowa":
                continue
            h = np.array([float(z[f"h{i}"]) if z.get(f"h{i}") not in (None, "", "nan") else np.nan for i in N])
            aus[(z["instrument"], z["staerke"], z["saite"], int(z["midi"]))] = h
        return aus
    p, a = lade("2026-12-26_S311_ziele_pizz.tsv"), lade("2026-12-26_S311_ziele_arco.tsv")
    print("\n4. Zupfstelle (Abstand vom Steg, cm): bester Wert [Bereich bis 3 % schlechter], Rest gegen schlechtester Rest (dB)")
    for ins, (l0, saiten) in LAENGE.items():
        for st in ("mf", "ff"):
            reihen, ls = [], []
            for (i, s, sa, m), h in p.items():
                if i == ins and s == st and (i, s, sa, m) in a and sa in saiten and 0 <= m - saiten[sa] <= 12:
                    d = h - a[(i, s, sa, m)]
                    if np.isfinite(d).sum() >= 7:
                        reihen.append(d); ls.append(l0 * 2 ** (-(m - saiten[sa]) / 12))
            if len(reihen) < 8:
                print(f"  {ins} {st}: nur {len(reihen)} Toene"); continue
            d, f, steil, u, o, sch = fit(np.array(reihen), np.array(ls))
            print(f"  {ins:7} {st}: {100*d:5.1f} [{100*u:.1f} .. {100*o:.1f}]  Anteil leere Saite {d/l0:.2f}  Abfall {steil:.1f} dB je Teilton  Rest {f:.1f} / {sch:.1f}  ({len(reihen)} Toene)")


def gegenprobe():
    rng = np.random.default_rng(1); fs = 44100; t = np.arange(4 * fs) / fs
    for soll in (7.0, 11.0, 15.0):
        x = sum(np.sin(2 * np.pi * 220 * n * t) / n for n in range(1, 20)) * (0.35 + 0.65 * np.abs(np.sin(np.pi * soll * t)))
        x = np.concatenate([np.zeros(9000), x, np.zeros(9000)]) + 1e-3 * rng.standard_normal(len(t) + 18000)
        print(f"Gegenprobe Rate {soll:.0f} Hz: gemessen {rate(huelle(x[:, None], fs, 200, 8000, 40))[0]:.1f}")
    ls = 0.69 * 2 ** (-np.arange(13) / 12)
    for soll in (0.10, 0.20):
        d = 20 * np.log10(np.maximum(np.abs(np.sin(np.pi * N[None] * soll / ls[:, None])), 0.03)) - 2 * (N - 1) + rng.normal(0, 5, (13, 12))
        print(f"Gegenprobe Zupfstelle {100*soll:.0f} cm mit 5 dB Streuung: {100*fit(d, ls)[0]:.1f} cm")


if __name__ == "__main__":
    gegenprobe()
    dateien = sorted(glob.glob(os.path.join(sys.argv[1], "*", "*", "*.wav")))
    with ThreadPoolExecutor(8) as ex:
        z = list(ex.map(ein, dateien))
    with open(sys.argv[2], "w", encoding="utf-8", newline="\n") as f:
        f.write("teil\tart\tstaerke\tdatei\trate_hz\tak\ttiefe_db\tanstieg_ms\tbis10_ms\tbis20_ms\tlufs_max\n")
        for r in z:
            f.write("\t".join(f"{v:.2f}" if isinstance(v, float) else str(v) for v in r) + "\n")
    gruppen = {}
    for r in z:
        gruppen.setdefault((r[0], r[1], r[2]), []).append(r)
    q = lambda v: "-" if not np.isfinite(v).any() else "%.1f [%.1f .. %.1f]" % tuple(np.nanpercentile(v, [50, 10, 90]))
    print("\nMedian [10. .. 90. Perzentil]")
    for (teil, art, st), rs in gruppen.items():
        s = np.array([r[4:] for r in rs], float)
        if "trem" in art:
            ok = s[:, 1] > 0.3
            print(f"  {teil:16}{art:9}{st:6} n={len(rs):2} deutlich {ok.sum():2}  Striche/s {q(s[ok,0])}  Tiefe dB {q(s[ok,2])}  LUFS {q(s[:,6])}")
        elif "spic" in art or "pizz" in art:
            print(f"  {teil:16}{art:9}{st:6} n={len(rs):2}  Anstieg {q(s[:,3])}  -10 dB {q(s[:,4])}  -20 dB {q(s[:,5])} ms  LUFS {q(s[:,6])}")
        else:
            print(f"  {teil:16}{art:9}{st:6} n={len(rs):2}  LUFS {q(s[:,6])}")
    zupfstelle()
