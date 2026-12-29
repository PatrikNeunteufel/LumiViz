"""S323: Tonhoehe des Tremolos am Kern (mit 2026-12-29_S323_tremolo.cpp) und an den Aufnahmen von VSCO 2 CE.

  python -X utf8 -B 2026-12-29_S323_tremolo.py <repo> <arbeitsordner mit tremolo.exe> <teil> [threads] [instrument 0-3]
    teil: ursache | abhilfe | pruefung (andere Tasten als abhilfe) | aufnahmen | klang (Pegel, Helligkeit, Schwankung der Aufnahmen gegen gehaltene Toene)

Tonhoehe: Autokorrelation (Parabel am Gipfel) in Fenstern von max(35 ms, 5 Perioden), Schritt 5 ms, nur Fenster ueber -20 dB;
je Ton der Median, dazu nach der Phase im Strich (Mitte / Wende). Kraft und Weg aus bow_path.json.
"""
import json, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import importlib
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parent))

repo, out, teil = Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3]
threads = sys.argv[4] if len(sys.argv) > 4 else "16"
nur = int(sys.argv[5]) if len(sys.argv) > 5 else None
FS = 48000
INS = ["violin", "viola", "cello", "double_bass"]
OPEN = [[55, 62, 69, 76], [48, 55, 62, 69], [36, 43, 50, 57], [28, 33, 38, 43]]
LIMIT = [3.0, 3.5, 4.0, 8.0]
RATE = [12.5, 10.0, 10.0, 10.0]
WERTE = repo / "projects/apps/LumiViz/tests/common/TestSupport/werte"


def tonhoehe(x, fs, hz):
    """Zeiten, Cent, Pegel je Fenster."""
    n = int(max(0.035, 5.0 / hz) * fs)
    lag0, lag1 = int(fs / hz * 0.92), int(np.ceil(fs / hz * 1.08)) + 1
    m = 1 << int(np.ceil(np.log2(2 * n)))
    starts = np.arange(0, len(x) - n - lag1 - 2, int(0.005 * fs))
    if not len(starts):
        return np.zeros(0), np.zeros(0), np.zeros(0)
    lags = np.arange(lag0 - 1, lag1 + 2)
    summe = lambda y: np.concatenate(([0.0], np.cumsum(y)))  # laufende Summen: ein Fenster ist eine Differenz
    c2 = summe(x * x)
    aa = c2[starts + n] - c2[starts]
    r = np.empty((len(starts), len(lags)))
    for i, l in enumerate(lags):  # normierte Kreuzkorrelation: kein Zug des Fensters auf kurze Verzoegerungen
        c = summe(x[:len(x) - l] * x[l:])
        r[:, i] = (c[starts + n] - c[starts]) / np.sqrt(np.maximum(aa * (c2[starts + l + n] - c2[starts + l]), 0) + 1e-30)
    k = 1 + np.argmax(r[:, 1:-1], axis=1)
    j = np.arange(len(starts))
    y0, y1, y2 = r[j, k - 1], r[j, k], r[j, k + 1]
    d = 0.5 * (y0 - y2) / np.where(np.abs(y0 - 2 * y1 + y2) < 1e-12, 1e9, y0 - 2 * y1 + y2)
    cent = 1200 * np.log2(fs / (lags[k] + d) / hz)
    return (starts + 0.5 * n) / fs, cent, 10 * np.log10(np.maximum(aa, 0) / n + 1e-20)


def fuer_korrelation(x, fs, hz):
    """Bandpass 0,5 f0 bis 12 f0 und auf 192 kHz (sonst ist die Verzoegerung hoher Toene zu grob)."""
    n = len(x)
    X, f = np.fft.rfft(x), np.fft.rfftfreq(n, 1 / fs)
    X[(f < 0.5 * hz) | (f > min(12 * hz, 0.45 * fs))] = 0
    up = 4 if hz > 250 else 1
    return np.fft.irfft(X, n * up) * up, fs * up


def ergebnis(x, fs, hz, rate=0.0, von=0.15):
    y, f2 = fuer_korrelation(x, fs, hz)
    t, c, l = tonhoehe(y, f2, hz)
    ok = (t > von) & (l > l.max() - 20)
    if not ok.any():
        return np.nan, np.nan, np.nan, np.nan, np.nan
    med = np.median(c[ok])
    q = np.percentile(c[ok], [10, 90])
    mitte = wende = np.nan
    if rate:
        ph = np.abs(np.sin(np.pi * rate * t))
        if (ok & (ph > 0.85)).any(): mitte = np.median(c[ok & (ph > 0.85)])
        if (ok & (ph < 0.5)).any(): wende = np.median(c[ok & (ph < 0.5)])
    return med, q[0], q[1], mitte, wende


def schwankung(p, fs):
    """10-90 % des Pegels in 20 ms zwischen 0,15 und 1,0 s, dB (p: Abtastwerte x Kanaele)."""
    n = int(0.02 * fs); q = (p[int(.15 * fs):int(1.0 * fs)] ** 2).mean(1); q = q[:len(q) // n * n].reshape(-1, n).mean(1)
    a, b = np.percentile(10 * np.log10(q + 1e-20), [10, 90]); return b - a


def schwerpunkt(p, fs):
    P = (np.abs(np.fft.rfft(p, axis=0)) ** 2).sum(1); f = np.fft.rfftfreq(len(p), 1 / fs); m = (f > 50) & (f < 16000)
    return (f[m] * P[m]).sum() / P[m].sum()


if teil == "klang":
    from scipy.io import wavfile
    mess = importlib.import_module("2026-12-28_S321_spielweisen")
    A = Path("E:/archive/LumiViz/samples/Klasse 3 - Bogen-Saite/VSCO-2-CE_Strings")
    def eine(p):
        m = re.search(r"_([A-G]#?-?\d)(?=_|\.)", p.name); v = re.search(r"_(v\d|[pmf]+)(?=_|\.)", p.name, re.I)
        fs, x = wavfile.read(p); x = x.astype(float) / (np.iinfo(x.dtype).max if x.dtype.kind == "i" else 1)
        x = x[:, None] if x.ndim == 1 else x; a = np.argmax(np.abs(x).max(1) > 0.05 * np.abs(x).max()); y = x[a:a + int(1.2 * fs)]
        return p.parent.parent.name, p.parent.name, m[1] if m else "?", v[1].lower() if v else "?", mess.lautheit(y, fs), schwerpunkt(y[int(.1 * fs):], fs), schwankung(y, fs)
    files = [p for p in A.rglob("*.wav") if re.search("trem|susv|sus|arco", p.parent.name, re.I)]
    with ThreadPoolExecutor(8) as ex: r = list(ex.map(eine, files))
    for g in sorted({z[0] for z in r}):
        for lage in sorted({z[3] for z in r if z[0] == g and "trem" in z[1].lower()}):
            tr = [z for z in r if z[0] == g and "trem" in z[1].lower() and z[3] == lage]
            d = []
            for z in tr:
                b = [y for y in r if y[0] == g and "trem" not in y[1].lower() and y[2] == z[2] and y[3] == lage]
                if b: d.append((z[4] - np.median([y[4] for y in b]), z[5] / np.median([y[5] for y in b])))
            d = np.array(d) if d else np.full((1, 2), np.nan)
            print(f"{g:16} {lage:4} {len(tr):2} Tremolo, {len(d):2} Paare: LU {np.median(d[:, 0]):+5.1f}  Schwerpunkt x{np.median(d[:, 1]):4.2f}  Schwankung Tremolo {np.median([z[6] for z in tr]):4.1f} dB, gehalten {np.median([z[6] for z in r if z[0] == g and z[1] != tr[0][1]]):4.1f} dB")
    sys.exit()

if teil == "aufnahmen":
    from scipy.io import wavfile
    A = Path("E:/archive/LumiViz/samples/Klasse 3 - Bogen-Saite/VSCO-2-CE_Strings")
    NAME = {n: i for i, n in enumerate(["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"])}

    def eine(p):
        m = re.search(r"_([A-G]#?)(-?\d)(?=_|\.)", p.name)
        if not m: return None
        fs, x = wavfile.read(p)
        x = x.astype(float); x = x.mean(1) if x.ndim > 1 else x
        best = None
        for okt in (1, 2, 0):  # die Namen zaehlen uneinheitlich: staerkste Oktave ueber die mittlere Korrelation
            key = NAME[m[1]] + 12 * (int(m[2]) + okt)
            hz = 440 * 2 ** ((key - 69) / 12)
            a = np.argmax(np.abs(x) > 0.05 * np.abs(x).max())
            y = x[a:a + int(1.6 * fs)]
            S = np.abs(np.fft.rfft(y * np.hanning(len(y)), 1 << 18)) ** 2; f = np.fft.rfftfreq(1 << 18, 1 / fs)
            g = [S[(f > n * hz * .97) & (f < n * hz * 1.03)].sum() for n in (1, 3, 5)]
            if best is None or sum(g) > best[0] * 1.5: best = (sum(g), key, hz, y)
        _, key, hz, y = best
        return p, key, *ergebnis(y, fs, hz)[:3]
    files = [p for p in A.rglob("*.wav") if re.search("trem|spic|susv|sus|arco", p.parent.name, re.I)]
    with ThreadPoolExecutor(12) as ex: r = [z for z in ex.map(eine, files) if z]
    gr = {}
    for p, key, med, lo, hi in r: gr.setdefault((p.parent.parent.name, p.parent.name), []).append((key, med, hi - lo, p.name))
    for k, v in sorted(gr.items()):
        a = np.array([z[1:3] for z in v])
        print(f"{k[0]:16}{k[1]:12} {len(v):3} Dateien  Median {np.nanmedian(a[:, 0]):+6.1f} Cent [10 % {np.nanpercentile(a[:, 0], 10):+6.1f}  90 % {np.nanpercentile(a[:, 0], 90):+6.1f}]  Breite 10-90 % im Ton {np.nanmedian(a[:, 1]):5.1f}")
    print("\nTremolo gegen andere Artikulation derselben Taste derselben Gruppe:")
    for g in sorted({k[0] for k in gr}):
        tr = {}; an = {}
        for (gg, art), v in gr.items():
            if gg == g:
                for key, med, *_ in v: (tr if "trem" in art.lower() else an).setdefault(key, []).append(med)
        d = [np.nanmedian(tr[k]) - np.nanmedian(an[k]) for k in tr if k in an]
        if d: print(f"  {g:16} {len(d):2} Tasten: Median {np.median(d):+6.1f}  [{min(d):+.1f} .. {max(d):+.1f}]")
    sys.exit()

daten = json.load(open(WERTE / "bow_path.json", encoding="utf-8"))["instruments"]
BODY = {i: repo / f"asset/loop/instrument_bodies/{n}.lvinstbody" for i, n in enumerate(["violin_stoppani", "viola", "cello"])}
for wurzel in (repo / "asset/loop/local", repo.parent / "samples", Path("E:/archive/LumiViz/samples")):
    for p in wurzel.rglob("double_bass.lvinstbody"):
        q = p.parent / "bow_path.json"
        if q.exists() and 3 not in BODY:
            BODY[3] = p; daten.update(json.load(open(q, encoding="utf-8"))["instruments"])
spieler = sorted(BODY) if nur is None else [nur]
modes = {i: json.load(open(BODY[i], encoding="utf-8"))["modes"] for i in spieler}


def weg(i, s, key, st):
    e = daten[INS[i]]["bowPath"][s]
    def bei(name):
        k = next(k for k in e if k.lower() == name.lower()); x, y = np.array(e[k]["points"], float).T
        return float(np.exp(np.interp(key, x, np.log(y))))
    n = {0.0: "Pp", 0.25: "P", 0.5: "Mf", 0.75: "F", 1.0: "Ff"}[st]
    laut = bei(next(k for k in e if k.lower().startswith("loudest")))
    d = bei("distance" + n)
    return d, d * 0.8 * (laut / 0.8) ** st, bei("force" + n)


for i in spieler:
    for s in range(4):
        np.savetxt(out / f"b{i}{s}.txt", [[m["f"], m["eta"], m["bridge"][min(s, len(m["bridge"]) - 1)]] for m in modes[i]])


def antwort(i, s, n):
    om = 2 * np.pi * np.fft.rfftfreq(n, 1 / FS); H = 0
    for m in modes[i]:
        w, p = 2 * np.pi * m["f"], m["bridge"][min(s, len(m["bridge"]) - 1)]
        if p: H = H + np.array([complex(*r) for r in m["radiation"]])[:, None] * p * (-om ** 2 / (w * w - om ** 2 + 1j * m["eta"] * w * om))
    return H


mess = importlib.import_module("2026-12-28_S321_spielweisen")
N = 1 << 17
with ThreadPoolExecutor(8) as ex:
    HH = dict(zip([(i, s) for i in spieler for s in range(4)], ex.map(lambda a: antwort(*a, N), [(i, s) for i in spieler for s in range(4)])))


def fahre(faelle, stufen, tasten=(3, 9, 16)):
    """faelle: name -> f(i, v, F) = (v, rate, F, floor, power, edge, torsion, drift) oder dazu ein Faktor auf den Abstand."""
    jobs, info = [], {}
    for i in spieler:
        for s in range(4):
            for dk in tasten:
                key = OPEN[i][s] + dk
                for st in stufen:
                    d, v, F = weg(i, s, key, st)
                    for name, fn in faelle.items():
                        w = fn(i, v, F); ort = d
                        if len(w) == 9: ort, w = d * w[8], w[:8]
                        id_ = f"t{len(jobs):05d}"; info[id_] = (name, i, s, key, st, w[1])
                        jobs.append(" ".join(map(str, [id_, i, s, key, 440 * 2 ** ((key - 69) / 12), ort, out / f"b{i}{s}.txt", 1.1, *w])))
    (out / "jobs.tsv").write_text("\n".join(jobs) + "\n", encoding="utf-8")
    subprocess.run([str(out / "tremolo.exe"), str(out / "jobs.tsv"), str(out), threads], check=True)
    def aus(id_):
        name, i, s, key, st, rate = info[id_]
        hz = 440 * 2 ** ((key - 69) / 12)
        x = np.fromfile(out / f"{id_}.f32", np.float32).astype(float)
        sl = np.fromfile(out / f"{id_}.slip", float)
        e = ergebnis(x - x.mean(), FS, hz, rate)
        p = np.fft.irfft(np.fft.rfft(x - x[0], N) * HH[(i, s)], N).T[: len(x)]
        ab = sl[sl > 0.15]; g = np.diff(ab) * hz
        eine = g[np.abs(g - 1) < 0.12].sum() / ((1.1 - 0.15) * hz)
        P = (np.abs(np.fft.rfft(p[int(.1 * FS):], axis=0)) ** 2).sum(1); f = np.fft.rfftfreq(len(p) - int(.1 * FS), 1 / FS); m = (f > 50) & (f < 16000)
        return (*e, mess.lautheit(p, FS), eine, (f[m] * P[m]).sum() / P[m].sum(), schwankung(p, FS))
    with ThreadPoolExecutor(12) as ex: w = dict(zip(info, ex.map(aus, info)))
    for id_ in info:
        (out / f"{id_}.f32").unlink(); (out / f"{id_}.slip").unlink()
    return {info[k][:5]: np.array(v) for k, v in w.items()}


def tafel(r, faelle, stufen, bezug=None):
    if nur in (None, 0): print("Median ueber Saiten und Tasten: Cent [10 % .. 90 % der Toene] | Anteil Toene ueber 10 Cent | Mitte / Wende des Strichs | LU gegen Bezug | Anteil Zeit mit einer Gleitphase je Periode | Schwerpunkt gegen Bezug | Schwankung dB")
    for i in spieler:
        for st in stufen:
            for name in faelle:
                a = np.array([v for k, v in r.items() if k[0] == name and k[1] == i and k[4] == st])
                b = np.array([r[(bezug, *k[1:])] for k in r if k[0] == name and k[1] == i and k[4] == st]) if bezug else a
                q = np.nanpercentile(a[:, 0], [10, 90])
                print(f"{INS[i]:12}{st:4}  {name:26} {np.nanmedian(a[:, 0]):+6.1f} [{q[0]:+6.1f} .. {q[1]:+6.1f}] | {np.mean(np.abs(a[:, 0]) > 10):4.2f} | {np.nanmedian(a[:, 3]):+6.1f} / {np.nanmedian(a[:, 4]):+6.1f} | {np.nanmedian(a[:, 5] - b[:, 5]):+5.1f} | {np.nanmedian(a[:, 6]):4.2f} | {np.nanmedian(a[:, 7] / b[:, 7]):4.2f} | {np.nanmedian(a[:, 8]):4.1f}")
        print()


if teil == "ursache":
    druck = lambda i, F, k: min(F * k, max(F, LIMIT[i]))
    F = {
        "arco F x1": lambda i, v, f: (v, 0, f, 1, 1, 1, 1, 0),
        "arco F x2": lambda i, v, f: (v, 0, druck(i, f, 2), 1, 1, 1, 1, 0),
        "arco v/4 F x2": lambda i, v, f: (v / 4, 0, druck(i, f, 2), 1, 1, 1, 1, 0),
        "trem heute (F x2)": lambda i, v, f: (v, RATE[i], druck(i, f, 2), 1, 1, 1, 1, 0),
        "trem F x1": lambda i, v, f: (v, RATE[i], f, 1, 1, 1, 1, 0),
        "trem F x0.5": lambda i, v, f: (v, RATE[i], f / 2, 1, 1, 1, 1, 0),
        "trem F x2 folgt v": lambda i, v, f: (v, RATE[i], druck(i, f, 2), 0, 1, 1, 1, 0),
        "trem F x2 Rechteck": lambda i, v, f: (v, RATE[i], druck(i, f, 2), 1, 1, 6, 1, 0),
        "trem F x2 halbe Rate": lambda i, v, f: (v, RATE[i] / 2, druck(i, f, 2), 1, 1, 1, 1, 0),
        "trem F x2 ohne Torsion": lambda i, v, f: (v, RATE[i], druck(i, f, 2), 1, 1, 1, 0, 0),
    }
    S = (0.5, 1.0)
    tafel(fahre(F, S), F, S, "trem heute (F x2)")

if teil == "abhilfe":
    druck = lambda i, F, k: min(F * k, max(F, LIMIT[i]))
    def t(kv=1.0, kf=1.0, boden=1.0, ort=1.0): return lambda i, v, f: (kv * v, RATE[i], druck(i, f, kf), boden, 1, 1, 1, 0, ort)
    F = {
        "arco": lambda i, v, f: (v, 0, f, 1, 1, 1, 1, 0),
        "heute: F x2": t(kf=2),
        "F x1.4": t(kf=1.4),
        "F x1": t(),
        "F x0.7": t(kf=0.7),
        "F x0.5": t(kf=0.5),
        "v x1.5 F x1": t(kv=1.5),
        "v x1.5 F x1.5": t(kv=1.5, kf=1.5),
        "v x2 F x1": t(kv=2.0),
        "F x1, halb mit v": t(boden=0.5),
        "F x1 Ort x1.5": t(ort=1.5),
    }
    S = (0.0, 0.5, 1.0)
    tafel(fahre(F, S), F, S, "arco")

if teil == "pruefung":
    druck = lambda i, F, k: min(F * k, max(F, LIMIT[i])) if k > 1 else F * k
    def t(kv=1.0, kf=1.0): return lambda i, v, f: (kv * v, RATE[i], druck(i, f, kf), 1, 1, 1, 1, 0)
    M = np.pi / 2
    F = {"arco": lambda i, v, f: (v, 0, f, 1, 1, 1, 1, 0), "heute: F x2": t(kf=2), "F x1": t(), "F x0.7": t(kf=0.7),
         "v x pi/2 F x1": t(M), "v x pi/2 F x0.8": t(M, 0.8), "v x2 F x1": t(2)}
    S = (0.0, 0.25, 0.5, 0.75, 1.0)
    r = fahre(F, S, (1, 6, 12, 15))
    print(f"{INS[nur]}: alle Staerken und Tasten zusammen")
    for name in F:
        a = np.array([v for k, v in r.items() if k[0] == name]); b = np.array([r[("arco", *k[1:])] for k in r if k[0] == name])
        c = np.abs(a[:, 0]); d = a[:, 5] - b[:, 5]
        print(f"  {name:16} Cent Median {np.nanmedian(a[:, 0]):+6.1f}  Betrag Median {np.nanmedian(c):5.1f}  90 % {np.nanpercentile(c, 90):5.1f}  ueber 10 Cent {np.mean(c > 10):4.2f}  ueber 20 {np.mean(c > 20):4.2f}"
              f" | LU gegen arco {np.median(d):+5.1f} [{np.percentile(d, 10):+5.1f} .. {np.percentile(d, 90):+5.1f}] | eine {np.median(a[:, 6]):4.2f} | Schwerpunkt x{np.median(a[:, 7] / b[:, 7]):4.2f} | Schwankung {np.median(a[:, 8]):4.1f} dB")
    if nur < 3:
        r = fahre(F, (0.5, 0.75), (3,)); s_ = 2
        print("  Ton der Hoerliste (Taste", OPEN[nur][s_] + 3, "), mf / f:", "; ".join(f"{n} {r[(n, nur, s_, OPEN[nur][s_] + 3, 0.5)][0]:+.1f} / {r[(n, nur, s_, OPEN[nur][s_] + 3, 0.75)][0]:+.1f}" for n in F))
