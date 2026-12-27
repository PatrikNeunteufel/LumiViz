"""S315, 36-5: Verlauf der Abstrahlung ueber die Frequenz an den schalltoten Aufnahmen TU-Note (Pruefung von BO12 a).

Aufruf: python -X utf8 -B <diese Datei> <TU-Note-Ordner> <CNSM-Ordner>

Idee: die Stegkraft der gestrichenen Saite ist ein Saegezahn, der n-te Teilton hat die Staerke 1/n. Pegel des Teiltons plus
20 lg n gibt den Verlauf von Druck je Kraft, bis auf eine Zahl je Ton. Zerlegt wird deshalb in "Zahl je Ton" + "Wert je
Band" (kleinste Quadrate). Die runde Ecke der wirklichen Saite nimmt oben etwas weg: der gemessene Verlauf ist oben eine
untere Schranke der Abstrahlung; das Bogengeraeusch wirkt dagegen. Eine andere Geige als die in CNSM und bei Bissinger.
Dazu der Leitwert Re Y der drei Violinen in denselben Baendern (Laufzeit 1,215 ms).
"""
import pathlib
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np
from scipy.io import wavfile

EDGES = np.array([300, 500, 750, 1000, 1500, 2000, 2500, 3000, 4000, 5000, 6000, 8000, 10000, 13000])
BISSINGER = [0.254, 0.249, 0.350, 0.353, 0.423, 0.622, 0.537, 0.443]
MIC = "BuK"


def tone(job):
    wav, seg, f0_list = job
    rate, x = wavfile.read(wav)
    marks = {line.split()[1]: float(line.split()[0]) for line in seg.read_text().splitlines() if line.strip()}
    a, b = marks.get("C", 0.5), marks.get("D", len(x) / rate)
    mid, half = 0.5 * (a + b), min(1.0, 0.4 * (b - a))
    y = x[int((mid - half) * rate):int((mid + half) * rate)].astype(float) / 32768
    spectrum = np.abs(np.fft.rfft(y * np.hanning(len(y)))) ** 2
    df = rate / len(y)
    # Grundton am Kamm der ersten Teiltoene, +-60 Cent um den Sollwert
    trial = f0_list * 2 ** (np.linspace(-60, 60, 121) / 1200)
    comb = [sum(np.log(spectrum[int(round(n * t / df)) - 1:int(round(n * t / df)) + 2].max() + 1e-20) for n in range(1, 9)) for t in trial]
    f0 = trial[int(np.argmax(comb))]
    row = []
    for lo, hi in zip(EDGES[:-1], EDGES[1:]):
        n = np.arange(max(1, int(np.ceil(lo / f0))), int(hi / f0) + 1)
        if len(n) == 0:
            row.append(np.nan)
            continue
        power = 0.0
        for k in n:
            width = min(0.012 * k * f0, 0.35 * f0)
            power += spectrum[int((k * f0 - width) / df):int((k * f0 + width) / df) + 1].sum()
        row.append(10 * np.log10(power / np.sum(1.0 / n ** 2)))
    return row


tu, cnsm = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
listing = [line.split() for line in (tu / "File_Lists" / "list_Single.txt").read_text().splitlines()[1:] if line.strip()]
wavs = {p.name: p for p in (tu / "WAV" / "SingleSounds").rglob("*.wav")}
segs = {p.name: p for p in (tu / "Segments" / "SingleSounds").rglob("*.txt")}
print("Band Hz      ", "".join(f"{int(lo):>7}" for lo in EDGES[:-1]))
ref = slice(3, 7)          # auf 1-3 kHz bezogen
b = 20 * np.log10(np.array(BISSINGER))
print("Bissinger dB ", "".join(f"{v:7.1f}" for v in b - b[ref].mean()))
for dyn in ("ff", "mf", "pp"):
    jobs = []
    for r in listing:
        name = r[0].replace("DPA", MIC)
        if r[5] == dyn and name + ".wav" in wavs:
            seg = segs.get(name + ".txt") or segs[r[0] + ".txt"]
            jobs.append((wavs[name + ".wav"], seg, float(r[6])))
    with ThreadPoolExecutor(6) as pool:
        L = np.array(list(pool.map(tone, jobs)))
    ok = np.isfinite(L)
    band = np.zeros(L.shape[1])
    for _ in range(200):
        gain = np.nanmean(L - band, axis=1)
        band = np.nanmean(L - gain[:, None], axis=0)
    spread = np.nanstd(L - gain[:, None] - band, axis=0)
    print(f"TU {dyn} n={len(jobs):3d}  ", "".join(f"{v:7.1f}" for v in band - band[ref].mean()))
    print("   Streuung  ", "".join(f"{v:7.1f}" for v in spread))
for violin in ("Stoppani", "Levaggi", "Klimke"):
    cur = []
    for p in sorted((cnsm / "admittances" / "Phase 2" / violin).glob("measurement_*.csv")):
        d = np.loadtxt(p, delimiter=",", skiprows=1)
        cur.append((d[:, 0], (d[:, 1] + 1j * d[:, 2]) * np.exp(2j * np.pi * d[:, 0] * 1.215e-3)))
    re, mag = [], []
    for lo, hi in zip(EDGES[:-1], EDGES[1:]):
        z = np.concatenate([y[(f >= lo) & (f < hi)] for f, y in cur])
        re.append(z.real.mean())
        mag.append(np.abs(z).mean())
    print(f"{violin:9s} ReY", "".join(f"{1000 * v:7.2f}" for v in re), " mS")
    print("          |Y|", "".join(f"{1000 * v:7.2f}" for v in mag))
    # groesste Abstrahlung, die mit diesem Leitwert moeglich ist (alles wird Schall), Pa/N in 1,2 m
    print("   Grenze Pa/N", "".join(f"{np.sqrt(max(v, 0) * 1.2 * 343 / (4 * np.pi * 1.44)):7.2f}" for v in re))
