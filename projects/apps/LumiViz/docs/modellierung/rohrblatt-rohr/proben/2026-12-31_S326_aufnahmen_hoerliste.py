"""37-9: die Aufnahmen der Hoerliste `rohrblatt_37` zurechtlegen: je Ton eine WAV `<instrument>_<taste>_<staerke>.wav`, Tonhoehe geprueft.

    python -X utf8 -B 2026-12-31_S326_aufnahmen_hoerliste.py <samples/Klasse 8 - Rohrblatt> <zielordner>

Quellen: TinySOL (Klarinette, Altsaxophon, Oboe, Fagott; CC BY 4.0), Iowa MIS (Sopransaxophon ohne Vibrato; frei verwendbar; eine
Datei traegt mehrere Toene hintereinander, sie werden an der Stille getrennt), VCSL (Tenorsaxophon; CC0, Dateinamen zaehlen die Oktave
eins zu tief, `vl2` und `vl3` ohne Angabe der Staerke stehen hier fuer mf und ff). Python 3.12 (Modul `aifc`).
"""
import sys
import warnings
from pathlib import Path

import numpy as np
from scipy.io import wavfile

warnings.simplefilter("ignore", DeprecationWarning)
import aifc  # noqa: E402

SRC, OUT = Path(sys.argv[1]), Path(sys.argv[2])
NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
STRENGTHS = ("pp", "mf", "ff")


def name_of(key):
    return f"{NAMES[key % 12]}{key // 12 - 1}"


def cents(x, rate, key):
    """Abweichung von der Taste in Cent; Pegel der halben Frequenz (gross: der Ton liegt eine Oktave tiefer) und der ungeraden
    Teiltoene (klein: eine Oktave hoeher) in dB."""
    f0 = 440 * 2 ** ((key - 69) / 12)
    y = x[int(0.3 * rate):int(1.3 * rate)]
    y = y * np.hanning(len(y))
    p = np.abs(np.fft.rfft(y, 2 ** 19)) ** 2
    f = np.fft.rfftfreq(2 ** 19, 1 / rate)

    def peak(a):
        b = (f > a * 0.96) & (f < a * 1.04)
        return f[b][np.argmax(p[b])], p[b].max()

    # am ersten Teilton, der nicht weit unter dem staerksten liegt: der Grundton ist am Fagott schwach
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
for inst, folder, short, keys in (("clarinet", "Clarinet_Bb", "ClBb", (53, 67, 79)), ("alto_saxophone", "Sax_Alto", "ASax", (52, 64, 76)),
                                  ("oboe", "Oboe", "Ob", (62, 71, 82)), ("bassoon", "Bassoon", "Bn", (38, 50, 62))):
    for key in keys:
        for s in STRENGTHS:
            file = next((SRC / "TinySOL/Winds" / folder / "ordinario").glob(f"{short}-ord-{name_of(key)}-{s}-*.wav"))
            good &= write(f"{inst}_{key}_{s}", key, *read(file))
for key, part, first in ((60, "C4B4", 60), (72, "C5B5", 72), (82, "C5B5", 72)):
    for s in STRENGTHS:
        rate, x = read(SRC / f"Iowa_MIS_Woodwinds_pre2012/SopranoSax/SopSax.NoVib.{s}.{part}.aiff")
        t = tones(rate, x)
        assert len(t) == 12, (part, s, len(t))
        good &= write(f"soprano_saxophone_{key}_{s}", key, rate, t[key - first])
for key in (52, 62, 72):
    for s, layer in (("mf", "vl2"), ("ff", "vl3")):
        good &= write(f"tenor_saxophone_{key}_{s}", key, *read(SRC / f"VCSL_TenorSaxophone/Non-Vibrato/BrettTenor_NV_Main_{name_of(key - 12)}_{layer}_rr1.wav"))
good &= write("tenor_saxophone_64_staccato", 64, *read(SRC / "VCSL_TenorSaxophone/Staccato/BrettTenor_Staccato_Main_E3_vl2_rr3.wav"))
good &= write("tenor_saxophone_64_vibrato", 64, *read(SRC / "VCSL_TenorSaxophone/Vibrato/BrettTenor_Vib_Main_E3_var3.wav"))
sys.exit(0 if good else 1)
