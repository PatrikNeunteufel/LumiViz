"""Gegenprobe zu Bericht 54 (S302): Schlagzeiten des Nocturnes cis-Moll in drei Aufnahmen, unabhaengig von den Skripten
der Werkbank. Aufruf: python 2026-12-21_S302_gegenprobe_nocturne.py <repo> <aufnahme.wav, 11025 Hz mono> [cents] [falsch]

Verfahren: Halbtonspektrum (Fenster 186 ms, Schritt 20 ms), je Achtel der Noten (Benicke, `asset/loop/nocturne_cis_moll.py`)
der Einsatz der neuen Toene am Anfang und der Klang bis zum naechsten Achtel; gesucht ist die beste Folge von
Achteldauern (Viterbi ueber Zeit und Dauer), der Wechsel der Dauer kostet und ist gedeckelt. Anders als eine DTW kann die
Folge Takte nicht auf Zehntelsekunden zusammendruecken. Ausgabe je Takt: Beginn, Dauer, Viertel je Minute, Einsatz-z.
"""
import sys, wave
import numpy as np

repo, datei = sys.argv[1], sys.argv[2]
cents = float(sys.argv[3]) if len(sys.argv) > 3 else 0.0
FALSCH = int(sys.argv[4]) if len(sys.argv) > 4 else 0  # Kontrolle: T. 33-43 um so viele Halbtoene falsch
sys.dont_write_bytecode = True
sys.path.insert(0, repo + "/asset/loop")
from nocturne_cis_moll import TAKTE

TON = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
def midi(n):
    return TON[n[0]] + n.count("#") - n.count("b") + 12 * (int(n[-1]) + 1)

w = wave.open(datei); sr = w.getframerate()
x = np.frombuffer(w.readframes(w.getnframes()), np.int16) / 32768.0
hop, N = int(sr * 0.02), 2048
win = np.hanning(N)
F = 1 + (len(x)) // hop
xp = np.pad(x, (N // 2, N))
S = np.abs(np.stack([np.fft.rfft(xp[i * hop:i * hop + N] * win, 2 * N) for i in range(F)]))
fr = np.arange(S.shape[1]) * sr / (2 * N)
M0, M1 = 30, 101
B = np.zeros((F, M1 - M0))
for m in range(M0, M1):
    f = 440 * 2 ** ((m - 69 + cents / 100) / 12)
    a, b = np.searchsorted(fr, [f * 2 ** (-0.35 / 12), f * 2 ** (0.35 / 12)])
    B[:, m - M0] = S[:, a:max(b, a + 1)].max(1)
B = np.log1p(B / (np.median(B) + 1e-9) * 1.0)
fl = np.maximum(0, B[3:] - B[:-3]); fl = np.vstack([np.zeros((2, fl.shape[1])), fl, np.zeros((1, fl.shape[1]))])
fl = (fl - fl.mean(0)) / (fl.std(0) + 1e-9)
C = B - B.mean(1, keepdims=True); C /= (C.std(1, keepdims=True) + 1e-9)

achtel = []  # (takt, nr, neue Toene, klingende Toene)
for t in sorted(TAKTE):
    d = TAKTE[t]; n = int(8 * d.get("takte", 1))
    noten = [(a, l, [midi(k) + (FALSCH if 33 <= t <= 43 else 0) for k in ks]) for h in ("rh", "lh") for (a, l, ks, *_) in d.get(h, [])]
    for k in range(n):
        s = 2 * k
        neu = sorted({p for a, l, ks in noten if s - 0.01 <= a < s + 0.3 for p in ks})
        kl = sorted({p for a, l, ks in noten if a < s + 2 and a + l > s for p in ks})
        achtel.append((t, k, neu, kl))
E = len(achtel)
dur = 0.14 * 1.09 ** np.arange(46)                     # 0,14 … 6,8 s je Achtel
df = np.maximum(1, np.round(dur / 0.02).astype(int))
D = len(dur)
q = np.log(dur)[:, None] - np.log(dur)[None, :]
FERM = {(16, 5), (16, 6), (32, 5), (32, 6), (32, 7), (43, 4), (43, 5), (44, 7), (45, 0), (45, 1), (45, 2), (45, 3), (45, 4), (45, 5)}
V = np.full((F, D), -1e9)
start = int(8 / 0.02); V[:start] = 0
back = np.zeros((E, F, D), np.uint8)
ons = np.zeros((E, F)); 
for e, (t, k, neu, kl) in enumerate(achtel):
    if neu:
        o = fl[:, [p - M0 for p in neu]].mean(1)
        ons[e] = np.maximum.reduce([np.roll(o, 1), o, np.roll(o, -1)])
for e, (t, k, neu, kl) in enumerate(achtel):
    vor = achtel[e - 1][:2] if e else None
    kappe = 0.6 if ((t, k) in FERM or vor in FERM) else 4.0
    pen = np.minimum(25 * q ** 2, kappe)
    pen = pen + np.where(np.log(dur)[:, None] > np.log(0.95), 0.0 if (t, k) in FERM else 3.0, 0)
    if e:
        best = np.empty((F, D)); arg = np.empty((F, D), np.uint8)
        for j in range(D):
            z = V - pen[j][None, :]
            a = z.argmax(1); arg[:, j] = a; best[:, j] = z[np.arange(F), a]
        back[e] = arg
    else:
        best = V
    kc = np.concatenate([[0], np.cumsum(C[:, [p - M0 for p in kl]].mean(1) if kl else np.zeros(F))])
    neuV = np.full((F, D), -1e9)
    for j in range(D):
        n = df[j]
        if n >= F: continue
        i = np.arange(F - n)
        g = best[i, j] + 1.0 * ons[e, i] + 1.2 * (kc[i + n] - kc[i]) / n
        neuV[i + n, j] = g
    V = neuV
ende = np.unravel_index(V.argmax(), V.shape)
f, j = ende; zeiten = [f]
for e in range(E - 1, -1, -1):
    f0 = f - df[j]; zeiten.append(f0); j = back[e, f0, j]; f = f0
zeiten = np.array(zeiten[::-1]) * 0.02
takt = {}
for e, (t, k, *_r) in enumerate(achtel):
    takt.setdefault(t, []).append(e)
print(f"Summe {V.max():.1f}, T. 64 beginnt {zeiten[-9]:.2f}, Datei {F * 0.02:.1f} s")
print("Takt Beginn Dauer Viertel/min  z  Achteldauern")
for t, es in takt.items():
    a, b = zeiten[es[0]], zeiten[es[-1] + 1]
    zs = np.mean([ons[e, int(round(zeiten[e] / 0.02))] for e in es if achtel[e][2]] or [0])
    print(f"{t:3d} {a:7.2f} {b - a:6.2f} {len(es) / 2 / (b - a) * 60:6.1f} {zs:5.2f}  " + " ".join(f"{zeiten[e + 1] - zeiten[e]:.2f}" for e in es))
