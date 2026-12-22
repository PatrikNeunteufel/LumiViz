"""Loslass- und Pedalgeraeusche des Fluegels aus Salamander holen (S303, Spielweisen_Konzept.md §4.1, UF10 a, GR2 a).

    python asset/loop/samples/make_noises.py <Ordner von SalamanderGrandPianoV3_48khz24bit>

*Salamander Grand Piano V3* (Alexander Holm, Yamaha C5) steht unter CC BY 3.0. Die Originale liegen NICHT im Repo, sondern
im Archiv (`docs/archiv/Index_samples.md`, Salamander). Geschrieben werden nach `asset/loop/samples/noises/`:

  grand_rel_021.wav ... grand_rel_108.wav   das Loslassen je Taste (`rel1.wav` = Taste 21), in ganzer Laenge
  grand_pedal_down_1.wav, _2.wav            Pedal ab: die ersten 0,5 s, die letzten 0,15 s ausgeblendet (die Aufnahme ist
                                            6,4 s lang; was danach klingt, sind die freien Saiten)
  grand_pedal_up_1.wav, _2.wav              Pedal auf, in ganzer Laenge

Stereo, 16 Bit, 44100 Hz. Der Pegel bleibt der der Aufnahme: das Programm rechnet ihn nach der SFZ (`loop/Geraeusche.hpp`).
Dazu der Abschnitt Salamander in `CREDITS.md` (alles zwischen den zwei Marken).

Gebraucht: Python 3, numpy, scipy.
"""

import sys
import wave
from pathlib import Path

import numpy as np
from scipy.signal import resample_poly

HIER = Path(__file__).resolve().parent
RATE = 44100
PEDAL_S = 0.5
AUSBLENDEN_S = 0.15
ANFANG = "<!-- Salamander: ab hier schreibt make_noises.py -->"
ENDE = "<!-- Salamander: Ende -->"
DRUMGIZMO = "<!-- DrumGizmo: ab hier schreibt make_drumgizmo.py -->"

NENNUNG = f"""{ANFANG}
## Salamander Grand Piano

The files in `noises/` are the sounds of a grand piano's mechanism: the release of each key and the sustain pedal. They come
from **Salamander Grand Piano V3** by **Alexander Holm** (a Yamaha C5), published under **Creative Commons Attribution 3.0**
(<https://creativecommons.org/licenses/by/3.0/>).

LumiViz changed them: resampled from 48000 to 44100 Hz, written as stereo, 16 bit; of the two recordings of pressing the pedal
only the first 0.5 s, faded out over the last 0.15 s. The level is that of the recording.

| File | What | Source |
|---|---|---|
| `noises/grand_rel_021.wav` to `noises/grand_rel_108.wav` | release of the keys A0 to C8 (MIDI 21 to 108) | `rel1.wav` to `rel88.wav` |
| `noises/grand_pedal_down_1.wav`, `_2.wav` | sustain pedal pressed | `pedalD1.wav`, `pedalD2.wav` |
| `noises/grand_pedal_up_1.wav`, `_2.wav` | sustain pedal released | `pedalU1.wav`, `pedalU2.wav` |

{ENDE}
"""


def lies(pfad):
    with wave.open(str(pfad)) as w:
        assert (w.getframerate(), w.getsampwidth(), w.getnchannels()) == (48000, 3, 2), pfad
        a = np.frombuffer(w.readframes(w.getnframes()), np.uint8).reshape(-1, 3).astype(np.int32)
    x = ((a[:, 0] | (a[:, 1] << 8) | (a[:, 2] << 16)) << 8 >> 8) / 2.0**23
    return resample_poly(x.reshape(-1, 2), 147, 160, axis=0)


def schreib(pfad, x):
    y = np.round(np.clip(x, -1.0, 32767 / 32768) * 32768).clip(-32768, 32767).astype("<i2")
    with wave.open(str(pfad), "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(y.tobytes())


def nennen():
    datei = HIER / "CREDITS.md"
    text = datei.read_bytes().decode("utf-8")
    zeile = "\r\n" if "\r\n" in text else "\n"
    text = text.replace("\r\n", "\n")
    if ANFANG in text:
        davor, rest = text.split(ANFANG)
        danach = rest.split(ENDE)[1].lstrip("\n")
    else:
        davor, danach = text.split(DRUMGIZMO)
        danach = DRUMGIZMO + danach
    neu = davor.rstrip("\n") + "\n\n" + NENNUNG + "\n" + danach
    datei.write_bytes(neu.replace("\n", zeile).encode("utf-8"))


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    quelle = Path(sys.argv[1]) / "48khz24bit"
    ziel = HIER / "noises"
    ziel.mkdir(exist_ok=True)
    for taste in range(21, 109):
        schreib(ziel / f"grand_rel_{taste:03d}.wav", lies(quelle / f"rel{taste - 20}.wav"))
    for i in (1, 2):
        x = lies(quelle / f"pedalD{i}.wav")[: int(PEDAL_S * RATE)]
        n = int(AUSBLENDEN_S * RATE)
        x[-n:] *= np.cos(np.linspace(0, np.pi / 2, n))[:, None] ** 2
        schreib(ziel / f"grand_pedal_down_{i}.wav", x)
        schreib(ziel / f"grand_pedal_up_{i}.wav", lies(quelle / f"pedalU{i}.wav"))
    nennen()
    dateien = list(ziel.glob("*.wav"))
    print(f"{len(dateien)} Dateien, {sum(p.stat().st_size for p in dateien) / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
