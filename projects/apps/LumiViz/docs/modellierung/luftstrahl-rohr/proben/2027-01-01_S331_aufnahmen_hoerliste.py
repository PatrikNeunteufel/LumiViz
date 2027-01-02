"""38-9: die Aufnahmen der Hoerliste `luftstrahl_38` zurechtlegen: je Ton eine WAV `<instrument>_<taste>_<staerke>.wav`, Tonhoehe geprueft.

    python -X utf8 -B 2027-01-01_S331_aufnahmen_hoerliste.py <samples/Klasse 9 - Luftstrahl-Rohr> <asset/loop/samples> <zielordner>

Quellen: Iowa MIS (Querfloete ohne und mit Vibrato, Altfloete; frei verwendbar; eine Datei traegt mehrere Toene hintereinander, sie
werden an der Stille getrennt), VCSL (Renaissance-Orgel 8 Fuss; CC0, die Dateinamen zaehlen die Oktave eins zu tief, das Programm prueft
es an der Tonhoehe), OLPC (Shakuhachi A4, Lisa Lim; CC BY 3.0, liegt im Repo). Python 3.12 (Modul `aifc`).
"""
import sys
import warnings
from pathlib import Path

import numpy as np
from scipy.io import wavfile

warnings.simplefilter("ignore", DeprecationWarning)
import aifc  # noqa: E402

SRC, LIB, OUT = (Path(a) for a in sys.argv[1:4])
NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]


def name_of(key):
    return f"{NAMES[key % 12]}{key // 12 - 1}"


def cents(x, rate, key):
    """Abweichung von der Taste in Cent; Pegel der halben Frequenz (gross: der Ton liegt eine Oktave tiefer) und der ungeraden
    Teiltoene (klein: eine Oktave hoeher) in dB."""
    f0 = 440 * 2 ** ((key - 69) / 12)
    y = x[int(0.3 * rate):int(1.3 * rate)]
    p = np.abs(np.fft.rfft(y * np.hanning(len(y)), 2 ** 19)) ** 2
    f = np.fft.rfftfreq(2 ** 19, 1 / rate)

    def peak(a):
        b = (f > a * 0.96) & (f < a * 1.04)
        return f[b][np.argmax(p[b])], p[b].max()

    best = max(peak(f0 * k)[1] for k in range(1, 7))
    k = next(k for k in range(1, 7) if peak(f0 * k)[1] > best * 10 ** -2.5)
    low = 10 * np.log10(max(peak(f0 / 2)[1], peak(f0 * 1.5)[1]) / best)
    odd = 10 * np.log10(max(peak(f0 * i)[1] for i in (1, 3, 5)) / best)
    return 1200 * np.log2(peak(f0 * k)[0] / (f0 * k)), low, odd


def read(path):
    if path.suffix == ".wav":
        rate, x = wavfile.read(path)
        x = x.astype(float) / (np.iinfo(x.dtype).max if x.dtype.kind == "i" else 1.0)
    else:
        with aifc.open(str(path)) as a:
            rate, n, c, w = a.getframerate(), a.getnframes(), a.getnchannels(), a.getsampwidth()
            assert w == 2, path
            x = np.frombuffer(a.readframes(n), ">i2").reshape(-1, c).astype(float) / 32767
    return rate, x.mean(axis=1) if x.ndim > 1 else x


def write(name, key, rate, x):
    deviation, low, odd = cents(x, rate, key)
    ok = abs(deviation) < 45 and low < -15 and odd > -20
    print(f"{name:32s} {deviation:+6.1f} Cent, halbe Frequenz {low:6.1f} dB, ungerade {odd:6.1f} dB, {len(x) / rate:5.2f} s{'' if ok else '   <<<'}")
    x = x / np.abs(x).max() * 0.7
    wavfile.write(OUT / (name + ".wav"), rate, np.round(np.repeat(x[:, None], 2, axis=1) * 32767).astype(np.int16))
    return ok


def tones(rate, x):
    """Die Toene einer Iowa-Datei: Stuecke ueber -40 dB unter der Spitze, laenger als 0,5 s."""
    n = rate // 100
    level = np.sqrt((x[:len(x) // n * n].reshape(-1, n) ** 2).mean(axis=1))
    on = level > level.max() * 10 ** (-40 / 20)
    out, start = [], None
    for i, a in enumerate(np.append(on, False)):
        if a and start is None:
            start = i
        if not a and start is not None:
            if i - start > 50:
                out.append(x[max(0, start - 5) * n:i * n])
            start = None
    return out


OUT.mkdir(parents=True, exist_ok=True)
good = True
# Instrument, Ordner, Kopf des Namens, [(Taste, Staerke, Bereich, erste Taste, Zahl der Toene)]
IOWA = [
    ("flute", "Flute", "Flute.nonvib", [(64, "mf", "B3B4", 59, 13), (76, "pp", "B4Bb5", 71, 12), (76, "mf", "C5B5", 72, 12), (76, "ff", "C5B5", 72, 12),
                                        (90, "mf", "C6B6", 84, 12)]),
    ("flute", "Flute", "Flute.vib", [(76, "vibrato", "C5B5", 72, 12)]),
    ("alto_flute", "AltoFlute", "AltoFlute", [(57, "mf", "G3B3", 55, 5), (69, "pp", "C4B4", 60, 12), (69, "mf", "C4B4", 60, 12), (69, "ff", "C4B4", 60, 12),
                                              (81, "mf", "C5B5", 72, 12)]),
]
for inst, folder, head, entries in IOWA:
    for key, s, part, first, number in entries:
        rate, x = read(SRC / f"Iowa_MIS_Flutes_pre2012/{folder}/{head}.{'mf' if s == 'vibrato' else s}.{part}.aiff")
        t = tones(rate, x)
        if len(t) != number:
            print(f"{head}.{s}.{part}: {len(t)} statt {number} Toene   <<<")
            good = False
            continue
        good &= write(f"{inst}_{key}_{s}", key, rate, t[key - first])
for key in (36, 48, 60, 84):
    good &= write(f"pipe_organ_{key}_mf", key, *read(next((SRC / "VCSL_AltoRecorder_Organ/Renaissance Organ/8ft").glob(f"RenOrgan_8foot_Room_{name_of(key - 12)}_rr*.wav"))))
good &= write("shakuhachi_69_mf", 69, *read(LIB / "shakuhachi.wav"))
sys.exit(0 if good else 1)
