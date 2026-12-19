"""Probe 34m-10g-3 (S293): Solo gegen Begleitung in den drei ganzen Stuecken des Blechs mit Rechenfassung 4.

Aufruf: python 2026-12-20_S293_balance_stuecke.py <ordner>
Der Ordner traegt je Stueck `<stueck>_solo.wav` und `<stueck>_begl.wav` (dieselbe Datei mit nur dem Solo- bzw. nur den
uebrigen Kanaelen, Fader wie ausgeliefert, Lautstaerke 0,125, ohne Limiter; `LUMIVIZ_LOOP_WAV`). Gemessen wie S276 / S277
(`2026-12-15_S277_kuehreihen_mischen.py`): Short-term 3 s im Schritt 1 s, K-Bewertung, nur Fenster, in denen beide spielen.
Entschieden: Guilmant +3,8 / -3,5 / +11,0 (GL1 a), Arban +4,3 / -4,4 / +8,6 (AR4 a), Kuehreihen +4,2 / +1,7 / +8,3 (KH3 a).
"""
import sys
import wave
from pathlib import Path

import numpy as np
from scipy.signal import lfilter

B1 = [1.53512485958697, -2.69169618940638, 1.19839281085285]
A1 = [1.0, -1.69065929318241, 0.73248077421585]
B2, A2 = [1.0, -2.0, 1.0], [1.0, -1.99004745483398, 0.99007225036621]
SOLL = {"guilmant": (3.8, -3.5, 11.0), "arban": (4.3, -4.4, 8.6), "kuehreihen": (4.2, 1.7, 8.3)}


def st(pfad):
    with wave.open(str(pfad)) as w:
        rate, kan = w.getframerate(), w.getnchannels()
        x = np.frombuffer(w.readframes(w.getnframes()), dtype="<i2").astype(np.float64).reshape(-1, kan) / 32768
    y = lfilter(B2, A2, lfilter(B1, A1, x, axis=0), axis=0)
    c = np.concatenate([[0.0], np.cumsum((y ** 2).sum(axis=1))])
    f = 3 * rate
    return np.array([-0.691 + 10 * np.log10(max((c[i + f] - c[i]) / f, 1e-20)) for i in range(0, len(x) - f, rate)])


o = Path(sys.argv[1])
for name, soll in SOLL.items():
    s, b = st(o / f"{name}_solo.wav"), st(o / f"{name}_begl.wav")
    n = min(len(s), len(b))
    s, b = s[:n], b[:n]
    m = (s > -60) & (b > -60)
    d = s[m] - b[m]
    print(f"{name}: Solo - Begleitung Median {np.median(d):+.1f} (10 % {np.percentile(d, 10):+.1f}, 90 % {np.percentile(d, 90):+.1f}), "
          f"entschieden {soll[0]:+.1f} / {soll[1]:+.1f} / {soll[2]:+.1f}; {m.sum()} Fenster")
