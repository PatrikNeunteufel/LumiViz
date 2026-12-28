"""BO33 a: sound of sul tasto and sul ponticello in Zenodo 17207713 against ordinario legato of the same player and string.

python -I -X utf8 2026-12-28_S321_cello_klang.py <folder with Participant*.zip> <out.tsv>

Microphone at 45 cm (channel 2). The clapperboard gives the time between sound and motion capture: the moment its markers stop
closing against the loudest click near it; the difference is printed. A frame (0.25 s) belongs to the string whose period fits best
(autocorrelation, open strings C2 G2 D3 A3). Values are medians over the frames of the string.
"""
import csv, io, sys, zipfile
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfiltfilt

STRINGS = {"A": 220.0, "D": 146.83, "G": 98.0, "C": 65.41}
BANDS = [("h1", None), ("h2-4", None), ("0.5-1k", (500, 1000)), ("1-2k", (1000, 2000)), ("2-4k", (2000, 4000)), ("4-8k", (4000, 8000))]
EX = {"1": "molto sul tasto", "2": "sul tasto", "3": "ordinario legato", "4": "ordinario detache", "5": "sul pont", "6": "extreme sul pont"}


def number(s):
    s = s.strip().replace(",", ".")
    return float(s) if s and s.lower() != "nan" else np.nan


def clap(z, fs, x):
    """Time of the clap in the motion capture and in the sound."""
    name = next(n for n in z.namelist() if n.endswith(".csv"))
    with z.open(name) as f:
        col = {}
        for line in f:
            c = line.decode("utf-8-sig").rstrip("\r\n").split(",")
            if len(c) > 2 and c[1] == "Name":
                for i, m in enumerate(c[2:]):
                    col.setdefault(m.split(":")[-1], []).append(i + 2)
            if c[0] == "Frame":
                break
        rows = []
        for i, line in enumerate(f):
            if i > 240 * 40:
                break
            c = line.decode().rstrip("\r\n").split(",")
            rows.append([number(c[1])] + [number(c[k]) for k in col["High"][:3] + col["Low"][:3]])
    r = np.array(rows)
    d = np.linalg.norm(r[:, 1:4] - r[:, 4:7], axis=1)
    v = np.gradient(d, r[:, 0])
    fast = np.nanargmin(v)
    end = fast + int(np.nanargmin(d[fast:fast + 40]))
    e = np.abs(np.diff(x[: int(40 * fs)]))
    return r[end, 0], np.argmax(e) / fs


def player(args):
    folder, n = args
    z = zipfile.ZipFile(folder / f"Participant{n}.zip")
    wav = next(m for m in z.namelist() if m.endswith(".wav"))
    fs, x = wavfile.read(io.BytesIO(z.read(wav)))
    x = x[:, 1].astype(float) / np.iinfo(x.dtype).max if x.dtype.kind == "i" else x[:, 1].astype(float)
    tm, ts = clap(z, fs, x)
    x = sosfiltfilt(butter(4, 40, "high", fs=fs, output="sos"), x)
    rows = list(csv.reader(io.open(folder / "BeginningsDurationsR3.csv", encoding="utf-8-sig"), delimiter=";"))
    b, d = rows[0].index(f"P{n}_R3_Begin_s"), rows[0].index(f"P{n}_R3_Duration_s")
    size, hop = int(0.25 * fs), int(0.125 * fs)
    window = np.hanning(size)
    f = np.fft.rfftfreq(2 * size, 1 / fs)
    out = {}
    for r in rows[1:]:
        if r[1] not in EX or number(r[b]) != number(r[b]):
            continue
        frames = {s: [] for s in STRINGS}
        for a in range(int(number(r[b]) * fs), int((number(r[b]) + number(r[d])) * fs) - size, hop):
            p = np.abs(np.fft.rfft(x[a:a + size] * window, 2 * size)) ** 2 / size ** 2
            ac = np.fft.irfft(p)
            best = {}
            for s, hz in STRINGS.items():
                lo, hi = int(fs / hz / 1.03), int(fs / hz * 1.03) + 1
                best[s] = ac[lo:hi].max() / ac[0]
            top = max(best.values())
            if top < 0.6:
                continue
            s = max((k for k in best if best[k] > 0.93 * top), key=lambda k: STRINGS[k])  # the shortest period that fits
            hz = STRINGS[s]
            def band(lo, hi):
                return p[(f >= lo) & (f < hi)].sum() + 1e-20
            # loudness: weight K roughly as +4 dB over 1.7 kHz
            loud = 10 * np.log10(band(40, 1500) + 10 ** 0.4 * band(1500, 16000))
            v = [band(0.7 * hz, 1.4 * hz), band(1.6 * hz, 4.4 * hz)] + [band(*q) for _, q in BANDS[2:]]
            frames[s].append([loud] + [10 * np.log10(k) for k in v])
        for s, fr in frames.items():
            if len(fr) >= 12:
                fr = np.array(fr)
                fr = fr[fr[:, 0] > np.percentile(fr[:, 0], 90) - 15]
                out[(r[1], s)] = np.median(fr, axis=0).tolist() + [len(fr)]
    return n, tm, ts, out


def main():
    folder = Path(sys.argv[1])
    here = [n for n in range(1, 7) if (folder / f"Participant{n}.zip").exists()]
    with ProcessPoolExecutor(max_workers=3) as pool:
        results = list(pool.map(player, [(folder, n) for n in here]))
    names = ["loudness"] + [b for b, _ in BANDS]
    with open(sys.argv[2], "w", encoding="utf-8", newline="\n") as t:
        t.write("player\texercise\tstring\t" + "\t".join(names) + "\tframes\n")
        for n, tm, ts, out in results:
            print(f"P{n}: clap at {tm:.2f} s in the motion capture, {ts:.2f} s in the sound")
            for (e, s), v in out.items():
                t.write(f"{n}\t{EX[e]}\t{s}\t" + "\t".join(f"{k:.2f}" for k in v) + "\n")
    print("against ordinario legato, median over players and strings (10-90 %), dB")
    for e in "12456":
        d = np.array([np.array(v[:7]) - np.array(out[("3", s)][:7]) for _, _, _, out in results for (k, s), v in out.items() if k == e and ("3", s) in out])
        print(f"  {EX[e]:18} n {len(d):2}  " + "  ".join(f"{m} {np.median(d[:, i]):5.1f} ({np.percentile(d[:, i], 10):.1f} to {np.percentile(d[:, i], 90):.1f})" for i, m in enumerate(names)))
        for s in STRINGS:
            q = np.array([np.array(out[(e, s)][:7]) - np.array(out[("3", s)][:7]) for _, _, _, out in results if (e, s) in out and ("3", s) in out])
            if len(q):
                print(f"      {s}: n {len(q)}  " + "  ".join(f"{np.median(q[:, i]):5.1f}" for i in range(7)))


if __name__ == "__main__":
    main()
