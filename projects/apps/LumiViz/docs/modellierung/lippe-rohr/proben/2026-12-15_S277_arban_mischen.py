"""Arban, Fantaisie brillante (S277): mischt Trompete * 10^(g/20) + Klavier aus den getrennt gerechneten WAVs
(`f<faktor>_trompete.wav`, `f<faktor>_klavier.wav`) und misst je Verstaerkung g der Trompete: Abstand Trompete - Klavier
(Short-term 3 s, Schritt 1 s, K-Bewertung; nur Fenster, in denen die Trompete spielt), LRA nach EBU Tech 3342, integrierte
Lautheit, leise Fenster (10 %), Spitze des Gemischs. Mit `--verlauf` dazu je Kanal und fuer das Gemisch der
lautesten Verstaerkung den Verlauf, die lautesten / leisesten Stellen als notierter Takt (Zeit -> gespielter Takt ueber
die Tempo-Spur des Loops, gespielter -> notierter Takt ueber `FORM`). Umgestellt von den Guilmant-Proben aus S276.

    python arban_mischen.py <wav-ordner> <faktor> <g1,g2,...> <loop.lvloop> <arban_fantaisie_brillante.py> [--verlauf]
"""
import importlib.util
import json
import sys
import wave
from pathlib import Path

import numpy as np
from scipy.signal import lfilter

o, faktor = Path(sys.argv[1]), sys.argv[2]
gs = [float(v) for v in sys.argv[3].split(",")]
loop_pfad, daten = sys.argv[4], sys.argv[5]
verlauf = "--verlauf" in sys.argv
B1 = [1.53512485958697, -2.69169618940638, 1.19839281085285]
A1 = [1.0, -1.69065929318241, 0.73248077421585]
B2, A2 = [1.0, -2.0, 1.0], [1.0, -1.99004745483398, 0.99007225036621]

loop = json.load(open(loop_pfad, encoding="utf-8"))
spec = importlib.util.spec_from_file_location("a", daten)
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
anfang, ort = [], 0.0  # je gespieltem Takt: (Anfang in Schritten, notierter Takt)
for t in a.FORM:
    anfang.append((ort, t))
    ort += a.TAKTE[t]["takte"] * 16
tempo, spb = loop["tempo"], loop["stepsPerBeat"]


def bpm_bei(s):
    for x, y in zip(tempo, tempo[1:]):
        if x["position"] <= s < y["position"]:
            return x["bpm"] + (y["bpm"] - x["bpm"]) * (s - x["position"]) / (y["position"] - x["position"])
    return tempo[-1]["bpm"] if s >= tempo[-1]["position"] else loop["bpm"]


schritte = np.arange(0, ort + 64, 0.25)
sek = np.concatenate([[0.0], np.cumsum([0.25 * 60 / (bpm_bei(s) * spb) for s in schritte[:-1]])])


def takt_bei(zeit):
    s = np.interp(zeit, sek, schritte)
    i = max(i for i, (beg, _) in enumerate(anfang) if beg <= s)
    return f"{anfang[i][1]}({i + 1})"


def lies(name):
    with wave.open(str(o / name)) as w:
        rate, kan, breite, n = w.getframerate(), w.getnchannels(), w.getsampwidth(), w.getnframes()
        roh = w.readframes(n)
    x = np.frombuffer(roh, dtype="<f4").astype(float) if breite == 4 else np.frombuffer(roh, dtype="<i2") / 32768
    return rate, x.reshape(-1, kan)


def st(x, rate):
    y = lfilter(B2, A2, lfilter(B1, A1, x, axis=0), axis=0)
    c = np.concatenate([[0.0], np.cumsum((y ** 2).sum(axis=1))])
    f = 3 * rate
    return np.array([-0.691 + 10 * np.log10(max((c[i + f] - c[i]) / f, 1e-20)) for i in range(0, len(x) - f, rate)])


def lra(s):
    s = s[s > -70]
    integ = -0.691 + 10 * np.log10(np.mean(10 ** ((s + 0.691) / 10)))
    s = s[s > integ - 20]
    return np.percentile(s, 95) - np.percentile(s, 10), integ


def zeige(name, s, x, rate):
    g = s > -70
    l, integ = lra(s)
    still = np.where(np.abs(x).max(axis=1) > 10 ** (-60 / 20))[0]
    print(f"== {name}: Dauer {len(x) / rate:.1f} s, Signal bis {still[-1] / rate:.1f} s, Spitze "
          f"{20 * np.log10(np.abs(x).max()):.1f} dBFS; Short-term Median {np.median(s[g]):.1f}, 10 % "
          f"{np.percentile(s[g], 10):.1f}, 95 % {np.percentile(s[g], 95):.1f}, hoechste {s.max():.1f}; LRA {l:.1f} LU, "
          f"integriert {integ:.1f} LUFS")
    folge = np.argsort(s)
    mitte = np.arange(len(s)) + 1.5
    print("   leiseste:", ", ".join(f"T{takt_bei(mitte[i])} {s[i]:.1f}" for i in [i for i in folge if g[i]][:6]))
    print("   lauteste:", ", ".join(f"T{takt_bei(mitte[i])} {s[i]:.1f}" for i in folge[::-1][:6]))
    print("   Verlauf (max/median je 20 s):", " | ".join(
        f"{b}s T{takt_bei(b + 1.5)}: {s[b:b + 20].max():.0f}/{np.median(s[b:b + 20]):.0f}" for b in range(0, len(s), 20)))


rate, p = lies(f"f{faktor}_trompete.wav")
_, k = lies(f"f{faktor}_klavier.wav")
n = min(len(p), len(k))
p, k = p[:n], k[:n]
sp, sk = st(p, rate), st(k, rate)
if verlauf:
    zeige("Trompete", sp, p, rate)
    zeige("Klavier", sk, k, rate)
for g in gs:
    m = sp > -60
    d = sp[m] + g - sk[m]
    x = p * 10 ** (g / 20) + k
    s = st(x, rate)
    l, integ = lra(s)
    print(f"Tafeln x{faktor}, Trompete {g:+.0f} dB: Trompete - Klavier Median {np.median(d):+.1f} "
          f"(10 % {np.percentile(d, 10):+.1f}, 90 % {np.percentile(d, 90):+.1f}); LRA {l:.1f} LU; integriert "
          f"{integ:.1f} LUFS; leise Fenster (10 %) {np.percentile(s[s > -70], 10):.1f}; Spitze "
          f"{20 * np.log10(np.abs(x).max()):+.1f} dBFS")
if verlauf:
    g = gs[-1]
    zeige(f"Gemisch Trompete {g:+.0f} dB", st(p * 10 ** (g / 20) + k, rate), p * 10 ** (g / 20) + k, rate)
