"""Fetch acoustic drums from DrumGizmo (S124, stage 21d; decisions Patrik K6b a, K6c a, D1 a).

    python asset/loop/samples/make_drumgizmo.py verzeichnis <folder>

The kits DRSKit 2.1 and CrocellKit 1.1 from drumgizmo.org are under CC BY 4.0. They are
several GB in size; only a few strikes per role are needed. That is why this script never
loads a whole package (decision D1 a), but first reads the directory of every ZIP through partial
requests (HTTP Range) and later only the selected files. The originals are NOT
in the repo, but in `<folder>` (in S124: `...\\Visuals_Project\\cmake\\DrumGizmo`; since S155 on the
removable drive under `E:\\samples\\DrumGizmo`).

Steps:
  verzeichnis  reads the directory of every ZIP into `<folder>/<kit>_inhalt.json`
               (name, packed and unpacked size, position in the ZIP) and fetches the
               XML files of the kits (a few KB): they name the strength of every strike
               (`power`) and which channel of the WAV is which microphone
  holen        fetches the selected strikes (`SELECTION`, decision D1b: 37 files, 296.5 MB; plus D4 a:
               the shank crash instead of the tip, 13.98 MB)
               into `<folder>/<kit>/<instrument>/samples/`; existing ones of the right size
               stay, every new one is checked against the checksum of the ZIP
  schreiben    mixes every strike into a stereo sample `<name>.wav` in this folder
               (decision D2 a: stereo, 16 bit, 44100 Hz; D6 a, replaces D3 a and D5 a: the whole
               length of the recording, only the silence up to 2 ms before the strike removed and 10 ms
               faded out at the end; the peak to 0.89 like the other samples) and writes the
               section DrumGizmo in `CREDITS.md` (everything from the marker `MARKER` on)

The mix (set by Claude, S124; it is listened to on the audio probes): the close microphones
of the struck drum 0 dB in the center, the overheads -6 dB left and right (a middle one
in the center), the room -12 dB left and right; the close microphones of other drums are dropped,
they carry only crosstalk. A second close microphone (snare bottom, kick outside) is inverted
if it runs against the first in the first 30 ms.

Per entry in `SELECTION` the strike is chosen whose strength (`power` in the XML of the
instrument) lies nearest to the position in the span: soft 25 %, medium 60 %, full 90 %
(set by Claude, S124).

Needs: Python 3; for `write_out` also numpy and scipy.
"""

import json
import xml.etree.ElementTree as ET
import struct
import sys
import urllib.request
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
RATE = 44100
PEAK = 0.89
START_DB = -50.0         # before that is silence: measured against the peak
FADE_OUT_S = 0.010      # D6 a: only the end of the file
# First D3 a (down to -50 dB below the peak), then D5 a (down to -60 dB on the RMS value): both cut into the
# release tail and in the end saved only 3 MB. The recordings of DrumGizmo ring out into silence by themselves and are
# at most 23.8 s long (the program takes 30 s) — they stay whole (D6 a, S124).
MARKER = "<!-- DrumGizmo: ab hier schreibt make_drumgizmo.py -->"

# Per kit: microphone -> (kind, side); kind nah = close microphone, oh = overhead, raum = room
MICROPHONES = {
    "DRSKit": {"AmbL": ("raum", "L"), "AmbR": ("raum", "R"), "OHL": ("oh", "L"), "OHR": ("oh", "R")},
    "CrocellKit": {"AmbLeft": ("raum", "L"), "AmbRight": ("raum", "R"), "OHLeft": ("oh", "L"),
                   "OHRight": ("oh", "R"), "OHCenter": ("oh", "M")},
}
LEVELS_DB = {"nah": 0.0, "oh": -6.0, "raum": -12.0}

# Per instrument its own close microphones (the first is the main microphone); none = only overheads and room
OWN = {
    "Kdrum_without_contact": ["Kdrum_front", "Kdrum_back"],
    "Snare": ["Snare_top", "Snare_bottom", "SnareTop", "SnareBottom"],
    "Snare_rim": ["Snare_top", "Snare_bottom"],
    "Hihat_closed": ["Hihat"], "Hihat_foot": ["Hihat"], "Hihat_open": ["Hihat"],
    "HihatClosed": ["Hihat"], "HihatOpen": ["Hihat"],
    "Tom1": ["Tom1"], "Tom2": ["Tom2"], "Tom3": ["Tom3"], "FTom1": ["FTom1"], "FTom2": ["FTom2"],
    "Ride_tip": ["Ride"], "RideR": ["Ride"],
    "KDrumL": ["KDrumInside", "KDrumOutside"], "KDrumR": ["KDrumInside", "KDrumOutside"],
}

# What is written in CREDITS.md: kit -> (title, page, who, sentence on the origin)
ORIGIN = {
    "DRSKit": ("DRSKit 2.1", "https://drumgizmo.org/wiki/doku.php?id=kits:drskit", "the DrumGizmo team and Jes Eiler of DRSDrums",
               "A collaboration between the DrumGizmo team and Jes Eiler of DRSDrums, who lent the kit."),
    "CrocellKit": ("CrocellKit 1.1", "https://drumgizmo.org/wiki/doku.php?id=kits:crocellkit", "the DrumGizmo team",
                   "The kit of the Danish metal band Crocell, sampled by the DrumGizmo team at JBOSound (Jacob Olsen) "
                   "while the band recorded its album Relics."),
}
WAS = {"leise": "soft", "mittel": "medium", "voll": "hard"}

KITS = {
    "DRSKit": "https://drumgizmo.org/kits/DRSKit/DRSKit2_1.zip",
    "CrocellKit": "https://drumgizmo.org/kits/CrocellKit/CrocellKit1_1.zip",
}


def get_range(url, from_, to):
    """The bytes from `from_` to `to` (inclusive) — a partial request."""
    range_request = urllib.request.Request(url, headers={"Range": f"bytes={from_}-{to}", "User-Agent": "LumiViz-make_drumgizmo"})
    with urllib.request.urlopen(range_request, timeout=60) as response:
        if response.status != 206:
            raise SystemExit(f"{url}: the server does not serve partial content (HTTP {response.status})")
        return response.read()


def image_size(url):
    range_request = urllib.request.Request(url, method="HEAD", headers={"User-Agent": "LumiViz-make_drumgizmo"})
    with urllib.request.urlopen(range_request, timeout=60) as response:
        return int(response.headers["Content-Length"])

SCALE_STEP = {"leise": 0.25, "mittel": 0.6, "voll": 0.9}  # share of the span of the strengths

# Name in the loop (lib:<name>) -> (kit, instrument in the kit, strength)
SELECTION = {
    # DRSKit: Rock'n'Roll, Hardrock, Jazz Brushes
    "drs_kick": ("DRSKit", "Kdrum_without_contact", "mittel"),
    "drs_kick_hard": ("DRSKit", "Kdrum_without_contact", "voll"),
    "drs_kick_soft": ("DRSKit", "Kdrum_without_contact", "leise"),
    "drs_snare": ("DRSKit", "Snare", "mittel"),
    "drs_snare_hard": ("DRSKit", "Snare", "voll"),
    "drs_rim": ("DRSKit", "Snare_rim", "mittel"),
    "drs_hat": ("DRSKit", "Hihat_closed", "mittel"),
    "drs_hat_hard": ("DRSKit", "Hihat_closed", "voll"),
    "drs_hat_foot": ("DRSKit", "Hihat_foot", "mittel"),
    "drs_hat_open": ("DRSKit", "Hihat_open", "mittel"),
    "drs_hat_open_hard": ("DRSKit", "Hihat_open", "voll"),
    "drs_tom1": ("DRSKit", "Tom1", "mittel"),
    "drs_tom2": ("DRSKit", "Tom2", "mittel"),
    "drs_tom3": ("DRSKit", "Tom3", "mittel"),
    "drs_tom1_hard": ("DRSKit", "Tom1", "voll"),
    "drs_tom2_hard": ("DRSKit", "Tom2", "voll"),
    "drs_tom3_hard": ("DRSKit", "Tom3", "voll"),
    "drs_ride": ("DRSKit", "Ride_tip", "mittel"),
    "drs_ride_soft": ("DRSKit", "Ride_tip", "leise"),
    "drs_crash_left": ("DRSKit", "Crash_left_tip", "mittel"),
    "drs_crash_left_hard": ("DRSKit", "Crash_left_tip", "voll"),
    # decision D4 a (S124): the shank instead of the tip — the tip strike stayed 6.6 dB below crash 1
    "drs_crash_right_shank_hard": ("DRSKit", "Crash_right_shank", "voll"),
    # CrocellKit: Heavy Metal
    "crocell_kick_left": ("CrocellKit", "KDrumL", "voll"),
    "crocell_kick_right": ("CrocellKit", "KDrumR", "voll"),
    "crocell_snare": ("CrocellKit", "Snare", "voll"),
    "crocell_hat": ("CrocellKit", "HihatClosed", "voll"),
    "crocell_hat_open": ("CrocellKit", "HihatOpen", "voll"),
    "crocell_tom1": ("CrocellKit", "Tom1", "voll"),
    "crocell_tom2": ("CrocellKit", "Tom2", "voll"),
    "crocell_tom3": ("CrocellKit", "FTom1", "voll"),
    "crocell_tom4": ("CrocellKit", "FTom2", "voll"),
    "crocell_ride": ("CrocellKit", "RideR", "voll"),
    "crocell_crash1": ("CrocellKit", "CrashL", "voll"),
    "crocell_crash2": ("CrocellKit", "CrashR", "voll"),
    "crocell_crash3": ("CrocellKit", "CrashRXtra", "voll"),
    "crocell_china": ("CrocellKit", "ChinaL", "voll"),
    "crocell_splash": ("CrocellKit", "SplashL", "voll"),
}


def read_directory(url):
    """The central directory of the ZIP (ZIP64 too): per file name, sizes, position."""
    total = image_size(url)
    tail_length = min(total, 65536 + 22)
    tail = get_range(url, total - tail_length, total - 1)
    end = tail.rfind(b"PK\x05\x06")
    if end < 0:
        raise SystemExit(f"{url}: no end of the directory found")
    (_, _, _, _, count, cd_size, cd_offset, _) = struct.unpack("<IHHHHIIH", tail[end:end + 22])
    if count == 0xFFFF or cd_size == 0xFFFFFFFF or cd_offset == 0xFFFFFFFF:
        # ZIP64: the pointer stands 20 bytes before the end of the directory
        pointer = tail[end - 20:end]
        if pointer[:4] != b"PK\x06\x07":
            raise SystemExit(f"{url}: ZIP64 without pointer")
        (z64_offset,) = struct.unpack("<Q", pointer[8:16])
        z64 = get_range(url, z64_offset, z64_offset + 55)
        if z64[:4] != b"PK\x06\x06":
            raise SystemExit(f"{url}: ZIP64 end not found")
        count, cd_size, cd_offset = struct.unpack("<QQQ", z64[32:56])
    directory = get_range(url, cd_offset, cd_offset + cd_size - 1)
    files = []
    pos = 0
    for _ in range(count):
        if directory[pos:pos + 4] != b"PK\x01\x02":
            raise SystemExit(f"{url}: directory broken at {pos}")
        (compression_method, crc, packed, unpacked, nlen, elen, clen, placement) = struct.unpack(
            "<H4xIIIHHH8xI", directory[pos + 10:pos + 46])  # time and date skipped
        name = directory[pos + 46:pos + 46 + nlen].decode("utf-8", "replace")
        extra = directory[pos + 46 + nlen:pos + 46 + nlen + elen]
        # ZIP64 field: the large values in the order unpacked, packed, position
        e = 0
        while e + 4 <= len(extra):
            id_, length = struct.unpack("<HH", extra[e:e + 4])
            if id_ == 0x0001:
                value_list = extra[e + 4:e + 4 + length]
                w = 0
                if unpacked == 0xFFFFFFFF:
                    (unpacked,) = struct.unpack("<Q", value_list[w:w + 8]); w += 8
                if packed == 0xFFFFFFFF:
                    (packed,) = struct.unpack("<Q", value_list[w:w + 8]); w += 8
                if placement == 0xFFFFFFFF:
                    (placement,) = struct.unpack("<Q", value_list[w:w + 8]); w += 8
            e += 4 + length
        files.append({"name": name, "methode": compression_method, "crc": crc, "gepackt": packed,
                        "ungepackt": unpacked, "lage": placement})
        pos += 46 + nlen + elen + clen
    return {"url": url, "groesse": total, "verzeichnis_bytes": cd_size, "dateien": files}


def get_file(url, entry):
    """Fetch one file from the ZIP — only its bytes, through the local header."""
    header = get_range(url, entry["lage"], entry["lage"] + 29)
    if header[:4] != b"PK\x03\x04":
        raise SystemExit(f"{entry['name']}: no local header")
    nlen, elen = struct.unpack("<HH", header[26:30])
    beginning = entry["lage"] + 30 + nlen + elen
    data = get_range(url, beginning, beginning + entry["gepackt"] - 1) if entry["gepackt"] else b""
    if entry["methode"] == 8:
        data = zlib.decompress(data, -15)
    elif entry["methode"] != 0:
        raise SystemExit(f"{entry['name']}: Packart {entry['methode']} unknown")
    if zlib.crc32(data) != entry["crc"]:
        raise SystemExit(f"{entry['name']}: checksum wrong")
    return data


def directory(folder):
    folder.mkdir(parents=True, exist_ok=True)
    for kit, url in KITS.items():
        content = read_directory(url)
        target_path = folder / f"{kit}_inhalt.json"
        target_path.write_text(json.dumps(content, indent=1), encoding="utf-8")
        print(f"{kit}: {len(content['dateien'])} files, directory {content['verzeichnis_bytes']} Byte -> {target_path}")
        xml = [e for e in content["dateien"] if e["name"].lower().endswith(".xml")]
        fetched = 0
        for entry in xml:
            file = folder / entry["name"]
            if not file.exists():
                file.parent.mkdir(parents=True, exist_ok=True)
                file.write_bytes(get_file(url, entry))
            fetched += entry["gepackt"]
        print(f"  {len(xml)} XML files, {fetched} bytes packed")


def select(folder, kit, instrument, velocity_level):
    """The strike according to `SCALE_STEP`: (file in the folder of the instrument, power, channels per microphone)."""
    root_node = ET.parse(folder / kit / instrument / f"{instrument}.xml").getroot()
    probes = []
    for probe in root_node.iter("sample"):
        files = probe.findall("audiofile")
        channels = {a.get("channel"): int(a.get("filechannel")) for a in files}
        probes.append((float(probe.get("power")), files[0].get("file"), channels))
    probes.sort(key=lambda p: p[0])
    target_path = probes[0][0] + SCALE_STEP[velocity_level] * (probes[-1][0] - probes[0][0])
    power, file, channels = min(probes, key=lambda p: abs(p[0] - target_path))
    return file, power, channels


def fetch_job(folder):
    content = {kit: {e["name"]: e for e in json.loads((folder / f"{kit}_inhalt.json").read_text(encoding="utf-8"))["dateien"]}
              for kit in KITS}
    sum_ = 0
    for name, (kit, instrument, velocity_level) in SELECTION.items():
        file, power, _ = select(folder, kit, instrument, velocity_level)
        entry = content[kit][f"{kit}/{instrument}/{file}"]
        target_path = folder / entry["name"]
        if target_path.exists() and target_path.stat().st_size == entry["ungepackt"]:
            print(f"{name:22s} already there: {entry['name']}")
            continue
        target_path.parent.mkdir(parents=True, exist_ok=True)
        target_path.write_bytes(get_file(KITS[kit], entry))
        sum_ += entry["gepackt"]
        print(f"{name:22s} {entry['name']}  power {power:.3f}  {entry['gepackt'] / 1e6:.2f} MB")
    print(f"fetched: {sum_} Byte ({sum_ / 1e6:.1f} MB)")


def mix(kit, instrument, x, rate, channels, log):
    """The microphones of a strike to stereo (columns L, R)."""
    import numpy as np

    own = [m for m in OWN.get(instrument, []) if m in channels]
    left = np.zeros(len(x))
    right = np.zeros(len(x))
    main_entry = None
    for microphone, channel in channels.items():
        lane = x[:, channel - 1].astype(np.float64)
        kind, side_name = MICROPHONES[kit].get(microphone, ("nah", "M"))
        if kind == "nah":
            if microphone not in own:
                continue  # another drum: only crosstalk
            if main_entry is None and microphone == own[0]:
                main_entry = lane
        g = 10 ** (LEVELS_DB[kind] / 20)
        if side_name in ("L", "M"):
            left += g * lane
        if side_name in ("R", "M"):
            right += g * lane
    # a second close microphone against the first? Then inverted (in the first 30 ms after the strike)
    if len(own) > 1 and main_entry is not None:
        stroke = int(np.argmax(np.abs(main_entry) > 0.1 * np.abs(main_entry).max()))
        piece = slice(stroke, stroke + int(0.030 * rate))
        for microphone in own[1:]:
            lane = x[:, channels[microphone] - 1].astype(np.float64)
            if np.dot(main_entry[piece], lane[piece]) < 0:
                left -= 2 * lane
                right -= 2 * lane
                log.append(f"{microphone} gedreht")
    return np.stack([left, right], axis=1)


def shorten(y, rate):
    """D6 a: from 2 ms before the strike to the end of the file; the last 10 ms faded out."""
    import numpy as np

    peaks = np.abs(y).max(axis=1)
    beginning = max(0, int(np.nonzero(peaks > peaks.max() * 10 ** (START_DB / 20))[0][0]) - int(0.002 * rate))
    z = y[beginning:].copy()
    result = min(len(z), int(FADE_OUT_S * rate))
    if result > 1:
        z[-result:] *= (0.5 + 0.5 * np.cos(np.linspace(0.0, np.pi, result)))[:, None]
    return z * (PEAK / np.abs(z).max())


def write_out(folder):
    import warnings

    import numpy as np
    from scipy.io import wavfile
    from scipy.signal import resample_poly

    warnings.filterwarnings("ignore", message="Chunk")  # DrumGizmo WAVs carry sections of their own
    rows = {kit: [] for kit in KITS}
    total = 0
    for name, (kit, instrument, velocity_level) in SELECTION.items():
        file, power, channels = select(folder, kit, instrument, velocity_level)
        rate, x = wavfile.read(folder / kit / instrument / file)
        log = []
        y = mix(kit, instrument, x, rate, channels, log)
        if rate != RATE:
            from math import gcd
            t = gcd(RATE, rate)
            y = resample_poly(y, RATE // t, rate // t, axis=0)
        y = shorten(y, RATE)
        target_path = HERE / f"{name}.wav"
        wavfile.write(target_path, RATE, np.round(y * 32767).astype(np.int16))
        total += target_path.stat().st_size
        print(f"{name:22s} {len(y) / RATE:5.2f} s  {target_path.stat().st_size / 1e6:5.2f} MB  {', '.join(log)}")
        rows[kit].append(f"| `{name}.wav` | {instrument.replace('_', ' ')}, {WAS[velocity_level]} hit | `{kit}/{instrument}/{file}` |")
    section = [MARKER, "", "## Acoustic drums — DrumGizmo", ""]
    section += [
        "These sounds come from two drum kits made for **DrumGizmo** (<https://drumgizmo.org>), released under",
        "**Creative Commons Attribution 4.0 International** (<https://creativecommons.org/licenses/by/4.0/>).",
        "When the samples are used in a composition, any context in which other credits (e.g. to performers) are",
        "presented must include an attribution — for example: *Drums: DRSKit / CrocellKit by the DrumGizmo team, CC BY 4.0.*",
        "",
        "LumiViz changed them: of each hit, the close microphones of the drum that was hit (centre), the",
        "overheads at -6 dB (left and right) and the room microphones at -12 dB (left and right) are mixed to",
        "stereo; the close microphones of the other drums are left out. Silence before the hit is removed, the",
        "last 10 ms are faded out, the level is raised to a peak of 0.89, written as stereo, 16 bit, 44100 Hz.",
        "In LumiViz a sample `name.wav` is called `lib:name`.",
        "",
    ]
    for kit, (title, side_name, who, set_) in ORIGIN.items():
        section += [f"### {title}", "", f"By {who}. {set_} Source: <{side_name}>, `{KITS[kit]}`.", "",
                      "| File | What | File in the kit |", "|---|---|---|"] + rows[kit] + [""]
    credits = HERE / "CREDITS.md"
    old = credits.read_text(encoding="utf-8") if credits.exists() else ""
    front = old.split(MARKER)[0].rstrip("\n") + "\n\n"
    credits.write_text(front + "\n".join(section), encoding="utf-8", newline="\n")
    print(f"{len(SELECTION)} Samples, {total / 1e6:.1f} MB, CREDITS.md")


def main():
    if len(sys.argv) != 3 or sys.argv[1] not in ("verzeichnis", "holen", "schreiben"):
        raise SystemExit(__doc__)
    folder = Path(sys.argv[2])
    if sys.argv[1] == "verzeichnis":
        directory(folder)
    elif sys.argv[1] == "holen":
        fetch_job(folder)
    elif sys.argv[1] == "schreiben":
        write_out(folder)


if __name__ == "__main__":
    main()
