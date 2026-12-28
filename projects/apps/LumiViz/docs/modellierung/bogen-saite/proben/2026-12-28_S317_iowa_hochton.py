"""S317, 36-5 (BO14 a): Abstrahlung je Band an den Iowa-Aufnahmen bis 16 kHz, die runde Ecke der Saite abgetrennt.

Aufruf: python -X utf8 -B <diese Datei> <Iowa_MIS_Strings2012_stereo2496> <cello|viola|violin|bass> [<ergebnis.json>]

Die Tabelle aus S311 reicht nur bis zum Teilton 30. Hier werden die Laeufe selbst zerlegt: Toene an der Huelle getrennt, Grundton am
Kamm, jeder Teilton bis 16 kHz, der 6 dB ueber dem Boden zwischen den Teiltoenen liegt; Leistungsmittel der zwei Kanaele.
Anpassung wie 2026-12-28_S317_cello_abstrahlung_ecke.py (Ecke null bis n = 4). Braucht Python 3.12 (Modul aifc).
"""
import importlib.util
import json
import pathlib
import re
import sys
import warnings
from concurrent.futures import ProcessPoolExecutor

import numpy as np

warnings.filterwarnings("ignore", category=DeprecationWarning)
import aifc  # noqa: E402

HERE = pathlib.Path(__file__).parent
spec = importlib.util.spec_from_file_location("e", HERE / "2026-12-28_S317_cello_abstrahlung_ecke.py")
e = importlib.util.module_from_spec(spec)
spec.loader.exec_module(e)
SETUP = {
    "cello": ([60, 90, 125, 180, 250, 350, 500, 700, 1000, 1400, 2000, 2800, 4000, 5600, 8000, 10000, 13000, 16000], slice(3, 9)),
    "bass": ([40, 60, 85, 120, 170, 240, 340, 480, 680, 1000, 1400, 2000, 2800, 4000, 5600, 8000, 10000, 13000, 16000], slice(3, 9)),
    "viola": ([125, 190, 300, 500, 750, 1000, 1500, 2000, 2500, 3000, 4000, 5000, 6000, 8000, 10000, 13000, 16000], slice(2, 6)),
    "violin": ([190, 300, 500, 750, 1000, 1500, 2000, 2500, 3000, 4000, 5000, 6000, 8000, 10000, 13000, 16000], slice(4, 8)),
}
TOP = 16000.0
STEP = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def midi(name):
    return 12 * (int(name[-1]) + 1) + STEP[name[0]] - (1 if "b" in name else 0)


def read(path):
    with aifc.open(str(path)) as a:
        rate, ch, width = a.getframerate(), a.getnchannels(), a.getsampwidth()
        raw = np.frombuffer(a.readframes(a.getnframes()), np.uint8).reshape(-1, width)
    if width == 3:
        v = (raw[:, 0].astype(np.int32) << 24 | raw[:, 1].astype(np.int32) << 16 | raw[:, 2].astype(np.int32) << 8) / 2.0 ** 31
    else:
        v = (raw[:, 0].astype(np.int32) << 24 | raw[:, 1].astype(np.int32) << 16) / 2.0 ** 31
    return rate, v.reshape(-1, ch)


def notes(path):
    rate, x = read(path)
    hop = rate // 50
    x = x[:len(x) // hop * hop]
    env = 10 * np.log10(np.mean(x[:len(x) // hop * hop].reshape(-1, hop * x.shape[1]) ** 2, axis=1) + 1e-14)
    loud = env > np.percentile(env, 95) - 25
    edges = np.flatnonzero(np.diff(np.concatenate([[0], loud.astype(int), [0]])))
    names = [midi(t) for t in re.findall(r"[A-G]b?\d", path.stem.removesuffix(".stereo").split(".")[-1])]
    lo, hi = names[0], names[-1]
    rows, seen = [], []
    for a, b in zip(edges[::2], edges[1::2]):
        if (b - a) < 60:
            continue
        mid, half = (a + b) // 2 * hop, min(int(0.35 * (b - a)) * hop, rate)
        y = x[mid - half:mid + half]
        n = len(y)
        p = np.mean(np.abs(np.fft.rfft(y * np.hanning(n)[:, None], axis=0)) ** 2, axis=1)
        df = rate / n
        trial = 440 * 2 ** ((np.arange(lo - 1.5, hi + 1.5, 0.02) - 69) / 12)
        comb = [np.mean([np.log(p[int(k * t / df) - 1:int(k * t / df) + 3].max() + 1e-30) - np.log(p[int((k + 0.5) * t / df) - 1:int((k + 0.5) * t / df) + 3].max() + 1e-30)
                         for k in range(1, 13) if (k + 0.6) * t < 0.45 * rate]) for t in trial]
        f0 = trial[int(np.argmax(comb))]
        key = 69 + 12 * np.log2(f0 / 440)
        seen.append(round(key, 1))
        for k in range(1, int(TOP / f0) + 1):
            c = k * f0
            if c < min(e.EDGES[0], 60):
                continue
            w = max(3 * df, min(0.012 * c, 0.3 * f0))
            i, j = int((c - w) / df), int((c + w) / df) + 2
            floor = np.median(p[max(int((c - 0.5 * f0) / df), 1):int((c + 0.5 * f0) / df) + 1]) * (j - i)
            if p[i:j].sum() > 4 * floor:
                rows.append((f"{path.name}:{a}", c, 10 * np.log10(p[i:j].sum()) + 20 * np.log10(k), key, k))
    return path.name, lo, hi, seen, rows


if __name__ == "__main__":
    root, inst = pathlib.Path(sys.argv[1]), sys.argv[2]
    edges, ref = SETUP[inst]
    e.EDGES, e.NB, e.REF = np.array(edges), len(edges) - 1, ref
    files = sorted(p for p in (root / inst.capitalize()).glob("*.aif") if ".arco." in p.name and re.search(r"\.(ff|mf)\.", p.name))
    out = {}
    with ProcessPoolExecutor(6) as pool:
        results = list(pool.map(notes, files))
    for name, lo, hi, seen, _ in results:
        print(f"{name:40s} erwartet {lo}-{hi} ({hi - lo + 1}), gefunden {len(seen)}: {seen[0] if seen else '-'} … {seen[-1] if seen else '-'}")
    print(f"\n{'Band ab Hz':20s}" + "".join(f"{x:6d}" for x in edges[:-1]))
    for dyn in ("ff", "mf"):
        rows = [r for name, *_, rs in results if f".{dyn}." in name for r in rs]
        band, corner, cut = e.fit(rows)
        err = e.bootstrap(rows, 20)
        count = np.histogram([r[1] for r in rows], edges)[0]
        e.a.line(f"{inst} {dyn}", band)
        e.a.line("  Fehler (Ziehung)", err)
        e.a.line("  Teiltoene", count, "6.0f")
        for n0 in (3, 6):
            e.a.line(f"  N0 = {n0}", e.fit(rows, n0)[0])
        print("  Ecke dB ab n:      " + "  ".join(f"{k + 1}: {v:.1f}" for k, v in zip(cut, corner) if np.isfinite(v)))
        out[dyn] = {"band": band.tolist(), "error": err.tolist(), "count": count.tolist()}
    if len(sys.argv) > 3:
        json.dump({"edges": edges, **out}, open(sys.argv[3], "w"), indent=1)
