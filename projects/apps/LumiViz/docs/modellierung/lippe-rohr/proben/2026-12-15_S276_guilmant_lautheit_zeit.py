"""Short-term-Lautheit (3 s, Schritt 1 s, K-Bewertung) der gerechneten Guilmant-Fassungen; LRA nach EBU Tech 3342
(Short-term, absolut -70 LUFS, relativ -20 LU, 10.–95. Perzentil); Zuordnung Zeit -> Partiturtakt ueber die Tempo-Spur
des Loops. Dazu: wo endet das Signal (letzte Stelle ueber -60 dBFS)?

    python lautheit_zeit.py <wav-ordner> <loop.lvloop> <guilmant_morceau_op88.py>
"""
import importlib.util
import json
import sys
import wave
from pathlib import Path

import numpy as np
from scipy.signal import lfilter, resample_poly

ordner, loop_pfad, daten = Path(sys.argv[1]), sys.argv[2], sys.argv[3]
B1 = [1.53512485958697, -2.69169618940638, 1.19839281085285]
A1 = [1.0, -1.69065929318241, 0.73248077421585]
B2, A2 = [1.0, -2.0, 1.0], [1.0, -1.99004745483398, 0.99007225036621]

loop = json.load(open(loop_pfad, encoding="utf-8"))
spec = importlib.util.spec_from_file_location("g", daten)
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
anfang, ort = {}, 0.0
for t in sorted(g.TAKTE):
    anfang[t] = ort
    ort += g.TAKTE[t]["takte"] * 16
tempo, spb = loop["tempo"], loop["stepsPerBeat"]


def bpm_bei(s):
    for a, b in zip(tempo, tempo[1:]):
        if a["position"] <= s < b["position"]:
            return a["bpm"] + (b["bpm"] - a["bpm"]) * (s - a["position"]) / (b["position"] - a["position"])
    return tempo[-1]["bpm"] if s >= tempo[-1]["position"] else loop["bpm"]


schritte = np.arange(0, 2200, 0.25)
sek = np.concatenate([[0.0], np.cumsum([0.25 * 60 / (bpm_bei(s) * spb) for s in schritte[:-1]])])


def takt_bei(zeit):
    s = np.interp(zeit, sek, schritte)
    return max(t for t in anfang if anfang[t] <= s)


for wav in sorted(ordner.glob("*.wav")):
    with wave.open(str(wav)) as w:
        rate, kan, breite, n = w.getframerate(), w.getnchannels(), w.getsampwidth(), w.getnframes()
        roh = w.readframes(n)
    if breite == 4:
        x = np.frombuffer(roh, dtype="<f4").astype(float) if True else None
    else:
        x = np.frombuffer(roh, dtype="<i2").astype(float) / 32768
    x = x.reshape(-1, kan)
    if rate != 48000:
        x = resample_poly(x, 48000, rate, axis=0)
        rate = 48000
    y = lfilter(B2, A2, lfilter(B1, A1, x, axis=0), axis=0)
    p = (y ** 2).sum(axis=1)
    c = np.concatenate([[0.0], np.cumsum(p)])
    fenster, schritt = 3 * rate, rate
    st = np.array([-0.691 + 10 * np.log10(max((c[i + fenster] - c[i]) / fenster, 1e-20))
                   for i in range(0, len(p) - fenster, schritt)])
    mitte = np.arange(len(st)) + 1.5
    gueltig = st > -70
    rel = st[gueltig]
    integ = -0.691 + 10 * np.log10(np.mean(10 ** ((rel + 0.691) / 10)))
    rel = rel[rel > integ - 20]
    lra = np.percentile(rel, 95) - np.percentile(rel, 10)
    spitze = 20 * np.log10(np.abs(x).max())
    lautlos = np.where(np.abs(x).max(axis=1) > 10 ** (-60 / 20))[0]
    ende = lautlos[-1] / rate if len(lautlos) else 0
    print(f"== {wav.name}: Dauer {len(x) / rate:.1f} s, Signal bis {ende:.1f} s, Spitze {spitze:.1f} dBFS")
    print(f"   Short-term: Median {np.median(st[gueltig]):.1f}, 10 % {np.percentile(st[gueltig], 10):.1f}, "
          f"95 % {np.percentile(st[gueltig], 95):.1f}, hoechste {st.max():.1f}, niedrigste (> -70) "
          f"{st[gueltig].min():.1f} LUFS; LRA {lra:.1f} LU")
    folge = np.argsort(st)
    leise = [i for i in folge if gueltig[i]][:6]
    laut = list(folge[::-1][:6])
    print("   leiseste:", ", ".join(f"T{takt_bei(mitte[i])} {st[i]:.1f}" for i in leise))
    print("   lauteste:", ", ".join(f"T{takt_bei(mitte[i])} {st[i]:.1f}" for i in laut))
    # Verlauf in Abschnitten von 20 s
    zeilen = []
    for a in range(0, len(st), 20):
        teil = st[a:a + 20]
        zeilen.append(f"{a}s T{takt_bei(a + 1.5)}: {teil.max():.0f}/{np.median(teil):.0f}")
    print("   Verlauf (max/median je 20 s):", " | ".join(zeilen))
