"""S317, 36-5 (BO13 a): laesst sich die Abstrahlung des Cellos je Band an Aufnahmen stellen?

Aufruf: python -X utf8 -B <diese Datei> <Ordner aus tu_cello_export.m> [<kurven.json>]

Ansatz wie S315: die Stegkraft ist ein Saegezahn, F_n = A / n. Pegel des Teiltons + 20 lg n = "Zahl je Ton" + "Wert je Band".
Den Betrag (Pa/N) legt das nicht fest: A haengt an Bogentempo und Bogenstelle, F_n(rms) = Z v / (beta pi n sqrt 2).
Quellen: TU Berlin (32 Mikrofone, schalltot, pp / ff), Iowa (schalltot, eine Stelle, pp / mf / ff, je Saite), TinySOL (Raum).
Iowa und TinySOL aus der Messung S311 (h1 bis h30).
Gegenprobe des Verfahrens: dieselbe Rechnung an halben Datensaetzen (tiefe / hohe Toene).
"""
import csv
import json
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).parent
EDGES = np.array([60, 90, 125, 180, 250, 350, 500, 700, 1000, 1400, 2000, 2800, 4000, 5600, 8000])
NB = len(EDGES) - 1
REF = slice(3, 9)            # 180 Hz bis 1,4 kHz
RHOC, S1 = 412.0, 54.63
TOP = 8000.0               # hoechste Frequenz der Teiltoene
TENSION = {36: (131.5, 0.016140879793992688), 43: (135.5, 0.0074086500969809494), 50: (135.9, 0.0033099206614443932)}


def split(rows):
    """rows: Liste (Ton, f, Pegel + 20 lg n). Robust: Median je Band, Median je Ton im Wechsel."""
    tone = np.array([r[0] for r in rows])
    f = np.array([r[1] for r in rows])
    v = np.array([r[2] for r in rows])
    b = np.digitize(f, EDGES) - 1
    ok = (b >= 0) & (b < NB)
    tone, v, b = tone[ok], v[ok], b[ok]
    ids, t = np.unique(tone, return_inverse=True)
    band, gain = np.zeros(NB), np.zeros(len(ids))
    for _ in range(300):
        gain = np.array([np.mean((v - band[b])[t == i]) for i in range(len(ids))])
        band = np.array([np.mean((v - gain[t])[b == i]) if np.any(b == i) else np.nan for i in range(NB)])
        band = np.where(np.isfinite(band), band, 0.0)
    count = np.array([np.sum(b == i) for i in range(NB)])
    band[count < 4] = np.nan
    spread = np.array([np.std((v - gain[t] - band[b])[b == i]) if count[i] > 3 else np.nan for i in range(NB)])
    shift = np.nanmean(band[REF])
    return band - shift, gain + shift, ids, spread, count


def tu(folder):
    out = {"pp": [], "ff": []}
    df = 44100 / 32768
    for r in csv.DictReader(open(folder / "verzeichnis.tsv", encoding="utf-8"), delimiter="\t"):
        p = np.fromfile(folder / r["datei"], np.float32).astype(float)
        f0s = float(r["stimmton"]) * 2 ** ((int(r["midi"]) - 69) / 12)
        trial = f0s * 2 ** (np.linspace(-60, 60, 121) / 1200)
        comb = [sum(np.log(p[int(round(n * t / df)) - 1:int(round(n * t / df)) + 2].max() + 1e-30) for n in range(1, 9)) for t in trial]
        f0 = trial[int(np.argmax(comb))]
        for n in range(1, int(TOP / f0) + 1):
            c = n * f0
            w = max(3 * df, min(0.012 * c, 0.3 * f0))
            e = p[int((c - w) / df):int((c + w) / df) + 2].sum()
            lo, hi = int((c - 0.5 * f0) / df), int((c + 0.5 * f0) / df) + 1
            floor = np.median(p[max(lo, 1):hi]) * (2 * w / df + 2)
            if e > 4 * floor:
                out[r["staerke"]].append((r["datei"], c, 10 * np.log10(e) + 20 * np.log10(n), int(r["midi"]), n))
    return out


def tsv(source):
    out = {}
    for r in csv.DictReader(open(HERE / "2026-12-26_S311_ziele_arco.tsv", encoding="utf-8"), delimiter="\t"):
        if r["quelle"] != source or r["instrument"] != "cello":
            continue
        for n in range(1, 31):
            try:
                h, f0 = float(r[f"h{n}"]), float(r["f0"])
            except (ValueError, KeyError):
                continue
            if np.isfinite(h) and h > -60 and n * f0 < 8000:
                out.setdefault(r["staerke"], []).append((r["datei"] + r["midi"], n * f0, h + 20 * np.log10(n), int(r["midi"]), n))
    return out


def body():
    m = np.loadtxt(HERE / "2026-12-26_S312_koerper_cello.txt")
    f = np.geomspace(60, 8000, 20000)
    w, w0 = 2 * np.pi * f[:, None], 2 * np.pi * m[:, 0]
    y = (1j * w / (m[:, 2] * (w0 ** 2 - w ** 2 + 1j * w * w0 / m[:, 1]))).sum(1).real
    return f, y


def line(name, v, fmt="6.1f"):
    print(f"{name:20s}" + "".join(f"{x:{fmt}}" if np.isfinite(x) else "     -" for x in v))


if __name__ == "__main__":
    folder = pathlib.Path(sys.argv[1])
    print(f"{'Band ab Hz':20s}" + "".join(f"{e:6d}" for e in EDGES[:-1]))
    sets = {"tu": tu(folder), "iowa": tsv("iowa"), "tinysol": tsv("tinysol")}
    curves = {}
    for src, data in sets.items():
        for dyn, rows in sorted(data.items()):
            band, gain, ids, spread, count = split(rows)
            curves[f"{src} {dyn}"] = band.tolist()
            line(f"{src} {dyn} ({len(ids)})", band)
            line("  Streuung", spread)
            line("  Teiltoene", count, "6.0f")
            mid = np.median([r[3] for r in rows])
            low, high = split([r for r in rows if r[3] <= mid])[0], split([r for r in rows if r[3] > mid])[0]
            d = low - high
            line("  tief minus hoch", d - np.nanmean(d[REF]))
    ref = np.array(curves["tu ff"])
    print()
    for k, v in curves.items():
        d = np.array(v) - ref
        print(f"{k:12s} gegen tu ff: rms {np.sqrt(np.nanmean(d ** 2)):.1f} dB, 90 Hz bis 4 kHz {np.sqrt(np.nanmean(d[1:12] ** 2)):.1f} dB")

    # Betrag: Anteil der zugefuehrten Leistung, der Schall wird, wenn v/beta gleich ... ist (Saite C / G / D nach Lage der Taste)
    f, y = body()
    print("\nabgestrahlt / zugefuehrt je Band am Koerper Mansour, fuer v/beta = 1 m/s; mit (v/beta)^2 teilen")
    for dyn in ("pp", "ff"):
        rows = [r for r in sets["tu"][dyn] if r[3] < 57]
        num, den = np.zeros(NB), np.zeros(NB)
        for _, c, lev, midi, n in rows:
            b = np.digitize(c, EDGES) - 1
            if not 0 <= b < NB:
                continue
            T, mu = TENSION[max(s for s in TENSION if s <= midi)]
            power = 10 ** (lev / 10) / n ** 2 * S1 / RHOC
            force2 = T * mu / (2 * np.pi ** 2 * n ** 2)
            g = (f >= EDGES[b]) & (f < EDGES[b + 1])
            num[b] += power
            den[b] += force2 * y[g].mean()
        ratio = num / np.where(den > 0, den, np.nan)
        line(f"tu {dyn}", ratio, "6.1f")
        for vb in ((1, 2, 4) if dyn == "pp" else (4, 6, 8, 12)):
            line(f"  v/beta {vb} m/s, %", 100 * ratio / vb ** 2, "6.0f")
    if len(sys.argv) > 2:
        json.dump({"edges": EDGES.tolist(), "curves": curves}, open(sys.argv[2], "w"), indent=1)
