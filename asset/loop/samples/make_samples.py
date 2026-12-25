"""Write the bundled samples from the originals (S123; decisions Patrik 1 a and 2 a).

    python asset/loop/samples/make_samples.py <folder-with-the-originals> <Clave_son_2-3.wav>

The originals come from the OLPC collection on archive.org (CC BY 3.0, the licence is given per
item in the metadata) and are NOT in the repo; they are downloaded one by one from the ZIPs of the
items, address per file below in `SOURCES` (`<item>/<zip>/<path>`). In the folder an
original is called `<item>__<file>.wav` — the way session S123 stored it (since S155 they are
on the removable drive under `E:/samples/OLPC`, before that `…/Visuals_Project/cmake/OLPC`).

The clave (S128, decision Patrik C1 a) is a single strike from `Clave son 2-3.wav` from
Wikimedia Commons (ESMUC, CC0; original since S155 under `E:/samples/CommonsClave`), see
`CLAVE`.

Per sample: silence at the edges removed (threshold -50 dB, 2 ms kept before it), 10 ms
faded out at the end, the peak to 0.89 (like the sounds of the kit), mono, 16 bit, 44100 Hz.
Plus `CREDITS.md` (goes next to the exe) and on the console the measured pitch of the
sounds with a tone — it is given as `rootNote` in the instruments (`make_sample_instruments.py`).

Needs: Python 3 with numpy and scipy.
"""

import sys
from pathlib import Path

import numpy as np
from scipy.io import wavfile

HERE = Path(__file__).resolve().parent
RATE = 44100
PEAK = 0.89

# Name in the loop (lib:<name>) -> (item on archive.org, ZIP, file in the ZIP, author according to the item, what, tone?)
SOURCES = {
    # --- Voices
    "voice_female_ha": ("ChenSokolovsky", "ChenSokolovsky44.zip", "ChenSokolovsky44/femVoice_ha-c2.wav", "Chen Sokolovsky", "female voice, sung \"ha\"", True),
    "voice_female_hum": ("ChenSokolovsky", "ChenSokolovsky44.zip", "ChenSokolovsky44/femVoice_hm-c2.wav", "Chen Sokolovsky", "female voice, hummed", True),
    "voice_female_uh": ("ChenSokolovsky", "ChenSokolovsky44.zip", "ChenSokolovsky44/femVoice_uh-c2.wav", "Chen Sokolovsky", "female voice, sung \"uh\"", True),
    "voice_female_aah": ("OpenPathMusic44V5", "OpenPathMusic44V5.zip", "OpenPathMusic44V5/singing-womanMA-C-aah.wav", "OpenPathMusic", "female voice, sung \"aah\"", True),
    "voice_female_oo": ("OpenPathMusic44V5", "OpenPathMusic44V5.zip", "OpenPathMusic44V5/singing-womanMA-C-oo.wav", "OpenPathMusic", "female voice, sung \"oo\"", True),
    "voice_female_ah": ("Boulanger44CsoundBookSelected", "Boulanger44CsoundBookSelected.zip", "Boulanger44CsoundBookSelected/voicefemale_ah1.wav", "Richard Boulanger", "female voice, short \"ah\"", True),
    "voice_female_gliss": ("OpenPathMusic44V5", "OpenPathMusic44V5.zip", "OpenPathMusic44V5/female-glissdown.wav", "OpenPathMusic", "female voice, gliding down", False),
    "voice_male_aah": ("OpenPathMusic44V5", "OpenPathMusic44V5.zip", "OpenPathMusic44V5/voice-man-aah.wav", "OpenPathMusic", "male voice, sung \"aah\"", True),
    "voice_male_oo": ("OpenPathMusic44V5", "OpenPathMusic44V5.zip", "OpenPathMusic44V5/voice-man-oo.wav", "OpenPathMusic", "male voice, sung \"oo\"", True),
    "voice_male_la": ("Boulanger44CsoundBookSelected", "Boulanger44CsoundBookSelected.zip", "Boulanger44CsoundBookSelected/voicemale_la.wav", "Richard Boulanger", "male voice, sung \"la\"", True),
    "voice_male_hey": ("OpenPathMusic44V5", "OpenPathMusic44V5.zip", "OpenPathMusic44V5/voice-man-shout-hey.wav", "OpenPathMusic", "male voice, shouted \"hey\"", False),
    # --- Beatbox
    "beatbox_kick": ("ChenSokolovsky", "ChenSokolovsky44.zip", "ChenSokolovsky44/vocalDrum_bd1.wav", "Chen Sokolovsky", "beatbox kick", False),
    "beatbox_snare": ("ChenSokolovsky", "ChenSokolovsky44.zip", "ChenSokolovsky44/vocalDrum_sn.wav", "Chen Sokolovsky", "beatbox snare", False),
    "beatbox_hat_closed": ("ChenSokolovsky", "ChenSokolovsky44.zip", "ChenSokolovsky44/vocalDrum_chh.wav", "Chen Sokolovsky", "beatbox closed hi-hat", False),
    "beatbox_hat_open": ("ChenSokolovsky", "ChenSokolovsky44.zip", "ChenSokolovsky44/vocalDrum_ohh.wav", "Chen Sokolovsky", "beatbox open hi-hat", False),
    # --- Drum machines and percussion
    "kick_909": ("TamTamDrumKits", "TamTamDrumKits44.zip", "tamtamDrumKits44/drum4tr909kick.wav", "TamTam Drum Kits", "909-style kick", False),
    "kick_909_long": ("TamTamDrumKits", "TamTamDrumKits44.zip", "tamtamDrumKits44/drum4tr909bass.wav", "TamTam Drum Kits", "909-style bass drum, long", False),
    "snare_909": ("TamTamDrumKits", "TamTamDrumKits44.zip", "tamtamDrumKits44/drum4tr909sn.wav", "TamTam Drum Kits", "909-style snare", False),
    "snare_808": ("TamTamDrumKits", "TamTamDrumKits44.zip", "tamtamDrumKits44/drum4tr808sn.wav", "TamTam Drum Kits", "808-style snare", False),
    "hat_808_closed": ("TamTamDrumKits", "TamTamDrumKits44.zip", "tamtamDrumKits44/drum4tr808closed.wav", "TamTam Drum Kits", "808-style closed hi-hat", False),
    "clap_707": ("TamTamDrumKits", "TamTamDrumKits44.zip", "tamtamDrumKits44/drum4tr707clap.wav", "TamTam Drum Kits", "707-style clap", False),
    "hat_707_open": ("TamTamDrumKits", "TamTamDrumKits44.zip", "tamtamDrumKits44/drum4tr707open.wav", "TamTam Drum Kits", "707-style open hi-hat", False),
    "tambourine": ("TamTamDrumKits", "TamTamDrumKits44.zip", "tamtamDrumKits44/tambourine_high.wav", "TamTam Drum Kits", "tambourine", False),
    "djembe_low": ("TamTamDrumKits", "TamTamDrumKits44.zip", "tamtamDrumKits44/djembe_low.wav", "TamTam Drum Kits", "djembe, low stroke", False),
    "djembe_slap": ("TamTamDrumKits", "TamTamDrumKits44.zip", "tamtamDrumKits44/djembe_slap.wav", "TamTam Drum Kits", "djembe, slap", False),
    "conga_high": ("TamTamDrumKits", "TamTamDrumKits44.zip", "tamtamDrumKits44/Conga aigu ouvert.wav", "TamTam Drum Kits", "high conga, open", False),
    "cowbell": ("TamTamDrumKits", "TamTamDrumKits44.zip", "tamtamDrumKits44/cowbell.wav", "TamTam Drum Kits", "cowbell", False),
    "cowbell_tip": ("TamTamDrumKits", "TamTamDrumKits44.zip", "tamtamDrumKits44/cowbell_tip.wav", "TamTam Drum Kits", "cowbell, \"tip\" stroke", False),
    "darbuka_doom": ("TamTamDrumKits", "TamTamDrumKits44.zip", "tamtamDrumKits44/darbuka_doom.wav", "TamTam Drum Kits", "darbuka, doum", False),
    "darbuka_tak": ("TamTamDrumKits", "TamTamDrumKits44.zip", "tamtamDrumKits44/darbuka_tak.wav", "TamTam Drum Kits", "darbuka, tak", False),
    "kick_deep": ("MattLange", "MattLange44.zip", "MattLange44/kick1.wav", "Matt Lange", "deep electronic kick", False),
    "snap": ("MattLange", "MattLange44.zip", "MattLange44/snap1.wav", "Matt Lange", "finger snap", False),
    "rim": ("MattLange", "MattLange44.zip", "MattLange44/rim mono 1.wav", "Matt Lange", "rim shot", False),
    # --- Instruments with a tone
    "harp": ("LisaLim", "LisaLim44.zip", "LisaLim44/harpA69.wav", "Lisa Lim", "harp, one note", True),
    "koto": ("LisaLim", "LisaLim44.zip", "LisaLim44/koto-guzhengD61.wav", "Lisa Lim", "koto / guzheng, one note", True),
    "shakuhachi": ("LisaLim", "LisaLim44.zip", "LisaLim44/shakuhachiA69withHarmonics.wav", "Lisa Lim", "shakuhachi, one note with harmonics", True),
    "dulcimer": ("LisaLim", "LisaLim44.zip", "LisaLim44/hammeredDulcimerA57.wav", "Lisa Lim", "hammered dulcimer, one note", True),
    "thumb_piano": ("Berklee44Forsyth", "Berklee44Forsyth.zip", "Berklee44Forsyth/thumbpiano_do.wav", "Berklee (Forsyth)", "thumb piano, one note", True),
    "sax_alto": ("OpenPathMusic44V2", "OpenPathMusic44V2.zip", "OpenPathMusic44V2/saxophone-alto-C-octave1-vib.wav", "OpenPathMusic", "alto saxophone, one note with vibrato", True),
    "flute_alto": ("OpenPathMusic44V2", "OpenPathMusic44V2.zip", "OpenPathMusic44V2/flute-alto-C-vib.wav", "OpenPathMusic", "alto flute, one note with vibrato", True),
}

# The clave: one strike from a played son pattern (2-3). Measured S128: noise floor around
# -101 dBFS, a normal strike around -25 dBFS decays in 90 to 150 ms, to the next one it is
# 500 to 1000 ms. Taken is the strike in the window below (the fourth of the recording, 751 ms
# free), 400 ms of it; then cut like the others.
CLAVE = {
    "name": "clave",
    "fenster_s": (1.95, 2.20),
    "laenge_s": 0.40,
    "was": "claves, one stroke (cut from a played son clave pattern)",
    "urheber": "Escola Superior de Música de Catalunya (ESMUC)",
    "quelle": "https://commons.wikimedia.org/wiki/File:Clave_son_2-3.wav",
}

NOTES =["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]


def read_in(file):
    rate, x = wavfile.read(file)
    if rate != RATE:
        raise SystemExit(f"{file.name}: {rate} Hz, expected {RATE}")
    x = x.astype(np.float64)
    if x.ndim == 2:
        x = x.mean(axis=1)
    return x / 32768.0


def cut(x):
    threshold = 10 ** (-50 / 20) * np.abs(x).max()
    loudness = np.nonzero(np.abs(x) > threshold)[0]
    beginning = max(0, loudness[0] - int(0.002 * RATE))
    end = min(len(x), loudness[-1] + 1)
    y = x[beginning:end].copy()
    result = min(len(y), int(0.010 * RATE))
    y[-result:] *= np.linspace(1.0, 0.0, result)
    return y * (PEAK / np.abs(y).max())


def clave_strike(file):
    """Take the strike in the window from the recording: `laenge_s` long, from 2 ms before the strike."""
    x = read_in(file)  # 24 bit: the scale does not matter, `cut` raises to the peak
    a, b = (int(t * RATE) for t in CLAVE["fenster_s"])
    window = np.abs(x[a:b])
    stroke = a + int(np.nonzero(window > 0.1 * window.max())[0][0])
    beginning = max(0, stroke - int(0.002 * RATE))
    return cut(x[beginning:beginning + int(CLAVE["laenge_s"] * RATE)])


def root_note(x):
    """Root note (MIDI, with a fraction) from the middle of the sound: autocorrelation with YIN normalization."""
    center = len(x) // 2
    piece = x[max(0, center - 4096):center + 4096]
    piece = piece - piece.mean()
    n = len(piece)
    kmin, kmax = int(RATE / 1500), int(RATE / 55)
    d = np.array([np.sum((piece[:n - k] - piece[k:]) ** 2) for k in range(kmax + 1)])
    cmnd = np.ones_like(d)
    cmnd[1:] = d[1:] * np.arange(1, len(d)) / np.maximum(np.cumsum(d[1:]), 1e-12)
    k = kmin + int(np.argmin(cmnd[kmin:]))
    for kk in range(kmin, kmax):  # the first dip below 0.15 — otherwise it is easy to end up an octave too low
        if cmnd[kk] < 0.15:
            k = kk
            while k + 1 < kmax and cmnd[k + 1] < cmnd[k]:
                k += 1
            break
    if 1 <= k < len(cmnd) - 1:  # refine with a parabola
        a, b, c = cmnd[k - 1], cmnd[k], cmnd[k + 1]
        k = k + 0.5 * (a - c) / (a - 2 * b + c) if (a - 2 * b + c) != 0 else k
    return 69 + 12 * np.log2(RATE / k / 440.0)


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    raw = Path(sys.argv[1])
    rows = []
    for name, (entry, zip_, file_path, author, was, tone) in SOURCES.items():
        original = raw / f"{entry}__{Path(file_path).stem.replace(' ', '_')}.wav"
        if not original.is_file():
            # session S123 shortened two names when storing them
            fallback = {"conga_high": "conga_high_open", "rim": "rim_mono_1"}.get(name)
            original = raw / f"{entry}__{fallback}.wav" if fallback else original
        y = cut(read_in(original))
        wavfile.write(HERE / f"{name}.wav", RATE, np.round(y * 32767).astype(np.int16))
        info = f"{len(y) / RATE:5.2f} s"
        if tone:
            g = root_note(y)
            info += f", Ton {NOTES[int(round(g)) % 12]}{int(round(g)) // 12 - 1} (MIDI {g:.2f})"
        print(f"{name:20s} {info}")
        rows.append(f"| `{name}.wav` | {was} | {author} | [{entry}](https://archive.org/details/{entry}), "
                      f"`{zip_}` → `{file_path}` |")
    y = clave_strike(Path(sys.argv[2]))
    wavfile.write(HERE / f"{CLAVE['name']}.wav", RATE, np.round(y * 32767).astype(np.int16))
    print(f"{CLAVE['name']:20s} {len(y) / RATE:5.2f} s")
    # what stands from the first marker on is written by make_noises.py (Salamander) and make_drumgizmo.py — it stays
    marker = "<!-- DrumGizmo: ab hier schreibt make_drumgizmo.py -->"
    old = (HERE / "CREDITS.md").read_text(encoding="utf-8") if (HERE / "CREDITS.md").exists() else ""
    salamander = "<!-- Salamander: ab hier schreibt make_noises.py -->"
    marker = salamander if salamander in old else marker
    back = ("\n" + marker + old.split(marker, 1)[1]) if marker in old else ""
    (HERE / "CREDITS.md").write_text(
        "# Samples — sources and credits\n\n"
        "## OLPC Sound Samples\n\n"
        "These sounds come from the **OLPC Sound Samples** collection (One Laptop per Child music library,\n"
        "compiled by Richard Boulanger and many contributors at Berklee), published on archive.org under\n"
        "**Creative Commons Attribution 3.0** (<https://creativecommons.org/licenses/by/3.0/>).\n\n"
        "LumiViz changed them: silence at the ends removed, a 10 ms fade at the end, the level raised to a\n"
        "peak of 0.89, written as mono, 16 bit, 44100 Hz. In LumiViz a sample `name.wav` is called `lib:name`.\n\n"
        "| File | What | By | Source |\n|---|---|---|---|\n" + "\n".join(rows) + "\n\n"
        "## Claves — Wikimedia Commons\n\n"
        "This sound comes from a recording on Wikimedia Commons, released under **CC0 1.0** (public domain\n"
        "dedication, <https://creativecommons.org/publicdomain/zero/1.0/>). LumiViz took one stroke from it\n"
        "and changed it like the sounds above.\n\n"
        "| File | What | By | Source |\n|---|---|---|---|\n"
        f"| `{CLAVE['name']}.wav` | {CLAVE['was']} | {CLAVE['urheber']} | <{CLAVE['quelle']}> |\n" + back,
        encoding="utf-8", newline="\n")
    print(len(SOURCES) + 1, "Samples, CREDITS.md")


if __name__ == "__main__":
    main()
