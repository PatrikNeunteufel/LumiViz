"""S327 (38-1): the list of recordings for ../../rohrblatt-rohr/proben/2026-12-30_S325_ziele_messung.cpp, and a check of the note names.

    python 2027-01-01_S327_ziele_liste.py <folder "Klasse 9 - Luftstrahl-Rohr"> <folder TinySOL/Winds/Flute> <list.tsv>

Columns: source, instrument, technique, dynamic, variant (n without, v with vibrato, - not stated), file, from, to (MIDI, sounding).
from == to: one note per file, otherwise a chromatic run. Single notes: the name is compared with the measured pitch (autocorrelation) and
a constant shift of whole octaves per folder is taken into the list; anything else is reported.
"""
import collections
import re
import sys
from pathlib import Path

import numpy as np
from scipy.io import wavfile

W, TINY, OUT = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
STEP = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def midi(name):
    m = re.fullmatch(r"([A-G])([#b]?)(-?\d)", name)
    return 12 * (int(m[3]) + 1) + STEP[m[1]] + {"#": 1, "b": -1, "": 0}[m[2]]


def pitch(p):
    fs, x = wavfile.read(p)
    x = x.astype(float)
    x = x if x.ndim == 1 else x[:, int(np.argmax((x ** 2).sum(0)))]
    n = 1 << 15
    c = int(np.argmax(np.convolve(x ** 2, np.ones(4096), "same")[::64])) * 64
    a = max(0, min(len(x) - n, c - n // 2))
    s = x[a:a + n] - x[a:a + n].mean()
    r = np.fft.irfft(np.abs(np.fft.rfft(s * np.hanning(len(s)), 2 * n)) ** 2)[:n]
    r /= np.fft.irfft(np.abs(np.fft.rfft(np.hanning(len(s)), 2 * n)) ** 2)[:n] * r[0] + 1e-9 * r[0]
    lo, hi = int(fs / 3200), min(int(fs / 30), n // 2)
    peaks = [i for i in range(lo, hi) if r[i] > r[i - 1] and r[i] >= r[i + 1]]
    top = max(r[i] for i in peaks)
    i = next(i for i in peaks if r[i] > 0.93 * top)
    d = 0.5 * (r[i - 1] - r[i + 1]) / (r[i - 1] - 2 * r[i] + r[i + 1])
    return 69 + 12 * np.log2(fs / (i + d) / 440)


rows = []
for folder, inst in (("Flute", "flute"), ("AltoFlute", "altoflute")):
    for d in sorted((W / "Iowa_MIS_Flutes_pre2012" / folder).glob("*.aiff")):
        t = d.stem.split(".")
        notes = re.findall(r"[A-G][b#]?\d", t[-1])
        rows.append(["iowa", inst, "arco", next(x for x in t if x in ("pp", "mf", "ff")), "v" if "vib" in t else "n" if "nonvib" in t else "-", d, midi(notes[0]), midi(notes[-1])])
single = []
for d in sorted(TINY.rglob("Fl-ord-*.wav")):
    t = d.stem.split("-")
    single.append(["tinysol", "flute", "arco", t[3], "-", d, midi(t[2])])
V = W / "VCSL_AltoRecorder_Organ"
for sub, inst, var in (("Baroque Alto Recorder/Sustain", "recorder", "n"), ("Baroque Alto Recorder/SusVib", "recorder", "v"), ("Renaissance Organ/8ft", "organ8", "-"),
                       ("Pipe Organ/Quiet", "organq", "-")):
    for d in sorted((V / sub).glob("*.wav")):
        single.append(["vcsl", inst, "arco", "x", var, d, midi(re.search(r"_([A-G]#?\d)_", d.stem + "_")[1])])
KEY = {"Ro": 62, "RoKari": 62, "Tsu": 65, "TsuChuMeri": 64, "TsuNoMeri": 63, "HaChuMeri": 71, "HaNoMeri": 70}
for d in sorted((W / "UNSW_Shakuhachi_RileyLee").glob("*.wav")):
    if d.stem in KEY:
        single.append(["unsw", "shakuhachi", "arco", "x", "-", d, KEY[d.stem]])
shift = collections.defaultdict(list)
for s in single:
    s.append(pitch(s[5]))
    shift[(s[0], s[1], s[4])].append(s[7] - s[6])
for k, v in shift.items():
    v = np.array(v)
    o = 12 * round(float(np.median(v)) / 12)
    print(k, len(v), "notes, names shifted by", o, "semitones; rest median %.2f, from %.2f to %.2f" % (np.median(v - o), (v - o).min(), (v - o).max()))
    for s in single:
        if (s[0], s[1], s[4]) == k:
            n = round(s[7]) if s[1] == "shakuhachi" else s[6] + o
            if abs(s[7] - n) > 0.6:
                print("   check:", s[5].name, "name %d, measured %.2f" % (s[6], s[7]))
            rows.append(s[:6] + [n, n])
OUT.write_text("\n".join("\t".join(str(x) for x in r) for r in rows) + "\n", encoding="utf-8")
print(len(rows), "files:", dict(collections.Counter((r[0], r[1]) for r in rows)))
