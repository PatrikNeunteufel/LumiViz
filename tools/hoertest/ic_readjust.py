"""Readjust the listening lists from InstrumentsCalculation (S186, PN1 a, PN2 a, KZ1 a).

IC matched every sound in one step: measure the raw tone, then a fixed factor to the level of the list. But the
absolute gate (−70 LUFS) makes the integrated loudness of soft raw tones depend on the scale; 18 sounds were
1.2 to 8.8 LU below the level afterwards (finding `docs/modellierung/anbindung-ic/2026-11-10_S186_lv5_pegel_der_hoerlisten.md`).

Per list:
- **PN2 a:** a silent sound (raw tone entirely below −70 LUFS, `lufs_before` −300) is taken out of the list — with its measured
  value, the points that name it, and its file. It is reported (a finding about the model, not about the list).
- **KZ1 a:** a sound under 0.4 s is padded with silence at the end to 0.4 s, so that BS.1770-4 can measure it.
- **LV6-3 a:** a sound without a tone (after the first 20 ms less than −80 dB of its energy, just a pulse) is taken out.
- **LV6-4 a:** a sound that measurably is not on its tone (`WRONG_TONE`, determined by hand from the lines of the spectrum,
  finding `docs/modellierung/anbindung-ic/2026-11-10_S186_lv6_gleiche_klaenge.md` §4) is taken out.
- **LV6-1 a:** sounds that sound the same after matching (remainder of the difference below −60 dB; two sounds of the same
  version whose axes differ only in the strength or only in the instrument) enter the list only once:
  per group of equal strengths the middle one, otherwise the first. Like `ListeningListLevel.hpp` (`clean`) in LumiViz.
- **PN1 a:** every sound is readjusted — amplify, measure again, until at most 0.05 LU from the level. The level drops
  if a peak above 0.99 would result otherwise (like IC: rounded down to 0.1 LU).
What is taken out goes with its measured value, the points that name it, and its file; the ids of the other
points stay. Before the first change to a list its folder is backed up to `<listening place>\\..\\IC_vor_S186\\<list>`,
if there is none there yet. A list with nothing to do stays byte for byte as it is.

The measurement is BS.1770-4 like `lumi::audio::measureLoudness` and HoerTest_Helper (`Loudness.cpp`): K filter, blocks of
400 ms with a step of 100 ms from the first value, gate −70 LUFS absolute and −10 LU relative.

Usage (from the repo root folder):
    python -I tools/hoertest/ic_readjust.py <listening place>\\IC [--repo hoertest/listen/ic] [--dry-run]
With `--repo`, `liste.json` and `klaenge.sha256` then also go into the folder of the versioned lists (AU3-1 a).
Then check: `Hoertest.exe --liste-pruefen <listening place>\\IC\\<list>\\liste.json` (0 errors, 0 outside).
"""
import argparse
import hashlib
import json
import math
import shutil
import struct
import sys
from pathlib import Path

import numpy as np
from scipy.signal import lfilter

PEAK_MAX = 0.99  # like IC (`Collection.cpp`, kPeakMax)
ACCURACY_LU = 0.05  # like the writers of LumiViz (`test_LoopToneBar.cpp`)
BRIEF_S = 0.4
SAME_DB = -60.0  # LV6-1 a
WITHOUT_TONE_DB, WITHOUT_TONE_AFTER_S = -80.0, 0.02  # LV6-3 a
# LV6-4 a (S186): sounds that are not on their tone — (list, start of the id): finding (lines 0.3–1.2 s)
WRONG_TONE = {
    ("08_rohrblatt_rohr", "Tenorsaxophon_H2_"): "spricht in der Oktave (245 Hz stark, 121 Hz bei -32 dB); Fenster des Drucks leer",
    ("09_luftstrahl_rohr", "Shakuhachi_D5_"): "eine Linie bei 3267 Hz (5,56 x Soll), nicht der Ton",
    ("09_luftstrahl_rohr", "Shakuhachi_Ais5_"): "Linien 2493, 3415, 4338 ... Hz, nicht harmonisch zum Soll",
    ("07_lippe_rohr", "Alphorn_A3_"): "Gleichanteil ueber dem RMS, Linien 114, 278, 325 Hz, nicht harmonisch zu 220 Hz",
}
REMARK = "# Nachgeregelt S186 (PN1 a, PN2 a, KZ1 a, LV6-1 a, LV6-3 a, LV6-4 a) mit: python -I tools/hoertest/ic_nachregeln.py (LumiViz)"
REMARK_OLD = "# Nachgeregelt S186 (PN1 a, PN2 a, KZ1 a) mit: python -I tools/hoertest/ic_nachregeln.py (LumiViz)"


# --- WAV -----------------------------------------------------------------------------------------------------------

def read_wav(file_path):
    """Reads a WAV; returns the chunks before and after `data`, format and the values (float64, frames x channels)."""
    b = Path(file_path).read_bytes()
    if b[:4] != b"RIFF" or b[8:12] != b"WAVE":
        raise ValueError("not a WAV: %s" % file_path)
    blocks = []
    pos = 12
    fmt = None
    while pos + 8 <= len(b):
        name = b[pos:pos + 4]
        image_size = struct.unpack_from("<I", b, pos + 4)[0]
        content = b[pos + 8:pos + 8 + image_size]
        blocks.append((name, content))
        if name == b"fmt ":
            tag, channels, rate, _, _, bits = struct.unpack_from("<HHIIHH", content, 0)
            if tag == 0xFFFE:
                tag = struct.unpack_from("<H", content, 24)[0]
            fmt = (tag, channels, rate, bits)
        pos += 8 + image_size + (image_size & 1)
    tag, channels, rate, bits = fmt
    if (tag, bits) != (3, 32):
        raise ValueError("expected 32-bit float: %s %r" % (file_path, fmt))
    data = next(i for n, i in blocks if n == b"data")
    value_list = np.frombuffer(data, dtype="<f4").astype(np.float64).reshape(-1, channels)
    return blocks, rate, value_list


def write_wav(file_path, blocks, value_list):
    """Writes with the same chunks as read, only `data` new (32-bit float)."""
    data = value_list.astype("<f4").tobytes()
    parts = []
    for name, content in blocks:
        if name == b"data":
            content = data
        parts.append(name + struct.pack("<I", len(content)) + content + (b"\0" if len(content) & 1 else b""))
    code_body = b"WAVE" + b"".join(parts)
    Path(file_path).write_bytes(b"RIFF" + struct.pack("<I", len(code_body)) + code_body)


# --- BS.1770-4 -----------------------------------------------------------------------------------------------------

def k_filter(rate):
    fs = float(rate)
    f0, g, q = 1681.974450955533, 3.999843853973347, 0.7071752369554196
    k = math.tan(math.pi * f0 / fs)
    vh = 10 ** (g / 20)
    vb = vh ** 0.4996667741545416
    a0 = 1 + k / q + k * k
    s1 = ([(vh + vb * k / q + k * k) / a0, 2 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0],
          [1.0, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0])
    f0, q = 38.13547087602444, 0.5003270373238773
    k = math.tan(math.pi * f0 / fs)
    a0 = 1 + k / q + k * k
    s2 = ([1.0, -2.0, 1.0], [1.0, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0])
    return s1, s2


def lufs(m):
    return -0.691 + 10 * math.log10(m) if m > 0 else -math.inf


def loudness(value_list, rate):
    """Integrated loudness in LUFS; None if there is no block (under 0.4 s) or all blocks are below −70 LUFS."""
    s1, s2 = k_filter(rate)
    square = np.zeros(value_list.shape[0])
    for c in range(value_list.shape[1]):
        y = lfilter(*s2, lfilter(*s1, value_list[:, c]))
        square += y * y
    block, step = round(0.4 * rate), round(0.1 * rate)
    if len(square) < block:
        return None
    cumulative = np.concatenate(([0.0], np.cumsum(square)))
    from_ = np.arange(0, len(square) - block + 1, step)
    average = (cumulative[from_ + block] - cumulative[from_]) / block
    mean_lufs = np.array([lufs(m) for m in average])
    oversampling = average[mean_lufs > -70.0]
    if oversampling.size == 0:
        return None
    rel = average[mean_lufs > lufs(oversampling.mean()) - 10.0]
    return lufs(rel.mean())


# --- per list ------------------------------------------------------------------------------------------------------

def as_float32(value_list):
    return value_list.astype(np.float32).astype(np.float64)


def adjust(value_list, rate, target_path):
    """Amplifies until the loudness of the float32 file is at most ACCURACY_LU from the target."""
    actual = loudness(value_list, rate)
    result = value_list
    for _ in range(12):
        if abs(actual - target_path) <= ACCURACY_LU:
            return result, actual
        result = as_float32(result * 10 ** ((target_path - actual) / 20))
        actual = loudness(result, rate)
    raise RuntimeError("readjustment does not converge (%.2f instead of %.2f LUFS)" % (actual, target_path))


def lufs_before(list_, sound):
    for m in list_.get("messwerte", []):
        if m.get("achsen") == sound.get("achsen") and m.get("fassung") == sound.get("fassung"):
            for w in m.get("werte", []):
                if w.get("name") == "lufs_vorher":
                    return w.get("wert")
    return None


def without_tone(value_list, rate):
    """LV6-3 a: after the first 20 ms less than −80 dB of the energy of the sound."""
    e = (value_list * value_list).sum(axis=1)
    total, after = e.sum(), e[round(WITHOUT_TONE_AFTER_S * rate):].sum()
    return total > 0 and after < total * 10 ** (WITHOUT_TONE_DB / 10)


def rest_db(a, b):
    """Remainder of the difference of two sounds, both brought to equal energy, in dB."""
    n = min(a.shape[0], b.shape[0])
    a, b = a[:n].ravel(), b[:n].ravel()
    ea, eb = math.sqrt(np.mean(a * a)), math.sqrt(np.mean(b * b))
    if ea == 0 or eb == 0:
        return 0.0
    d = a / ea - b / eb
    return 10 * math.log10(np.mean(d * d) + 1e-300)


def strength_value(s):
    """`e50` -> 50, `a-30` -> -30."""
    i = 0
    while i < len(s) and not (s[i].isdigit() or s[i] == "-"):
        i += 1
    return int(s[i:])


def same(entries):
    """LV6-1 a: [(sound, values)] -> (taken out, representative) — like `hoerliste::clean` in LumiViz."""
    root_node = list(range(len(entries)))

    def find(i):
        while root_node[i] != i:
            root_node[i] = root_node[root_node[i]]
            i = root_node[i]
        return i

    for i in range(len(entries)):
        for j in range(i + 1, len(entries)):
            (ki, wi), (kj, wj) = entries[i], entries[j]
            if ki.get("fassung") != kj.get("fassung"):
                continue
            ai, aj = ki.get("achsen", {}), kj.get("achsen", {})
            different = sorted(s for s in set(ai) | set(aj) if ai.get(s) != aj.get(s))
            if different not in (["staerke"], ["instrument"]):
                continue
            if rest_db(wi, wj) < SAME_DB:
                root_node[find(j)] = find(i)
    groups = {}
    for i in range(len(entries)):
        groups.setdefault(find(i), []).append(i)
    extracted, representatives = [], []
    for g in groups.values():
        if len(g) < 2:
            continue
        instrument = entries[g[0]][0]["achsen"].get("instrument")
        strengths = all(entries[i][0]["achsen"].get("instrument") == instrument for i in g)
        series = sorted(g, key=lambda i: strength_value(entries[i][0]["achsen"]["staerke"])) if strengths else g
        stays = series[(len(series) - 1) // 2] if strengths else series[0]
        if strengths:
            representatives.append(entries[stays][0]["id"])
        extracted += [entries[i][0]["id"] for i in series if i != stays]
    return extracted, representatives


def edit(folder, dry_run):
    list_path = folder / "liste.json"
    list_ = json.loads(list_path.read_text(encoding="utf-8"))
    loudness_level = float(list_["pegel"]["lufs"])
    sounds = []  # (sound, chunks, rate, values, padded)
    still = []
    for k in list_["klaenge"]:
        blocks, rate, value_list = read_wav(folder / k["datei"])
        previous = lufs_before(list_, k)
        brief = value_list.shape[0] < round(BRIEF_S * rate)
        if not brief and loudness(value_list, rate) is None:
            if previous is not None and previous > -299:
                raise RuntimeError("%s: silent in the file, but lufs_vorher %s" % (k["id"], previous))
            still.append(k["id"])
            continue
        if brief:  # KZ1 a
            value_list = np.vstack((value_list, np.zeros((round(BRIEF_S * rate) - value_list.shape[0], value_list.shape[1]))))
            if loudness(value_list, rate) is None:
                still.append(k["id"])
                continue
        sounds.append((k, blocks, rate, value_list, brief))

    # LV6-4 a, LV6-3 a, LV6-1 a — before the level (the remainder of the difference does not depend on the scale)
    wrong_button = [k["id"] for k, _, _, _, _ in sounds
              if any(folder.name == l and k["id"].startswith(p) for l, p in WRONG_TONE)]
    without = [k["id"] for k, _, r, w, _ in sounds if k["id"] not in wrong_button and without_tone(w, r)]
    equal, representatives = same([(k, w) for k, _, _, w, _ in sounds if k["id"] not in wrong_button + without])
    extracted = wrong_button + without + equal
    sounds = [t for t in sounds if t[0]["id"] not in extracted]

    to_do = bool(still) or bool(extracted) or any(brief or abs(loudness(w, r) - loudness_level) > ACCURACY_LU for _, _, r, w, brief in sounds)
    if not to_do:
        print("%s: nothing to do (level %.1f LUFS, %d sounds)" % (folder.name, loudness_level, len(sounds)))
        return False

    # the level: at most the previous one, low enough that no peak goes above PEAK_MAX
    target_path = loudness_level
    while True:
        adjusted = [adjust(w, r, target_path) for _, _, r, w, _ in sounds]
        peak = max(float(np.abs(w).max()) for w, _ in adjusted)
        if peak <= PEAK_MAX:
            break
        target_path = math.floor((target_path + 20 * math.log10(PEAK_MAX / peak)) * 10) / 10

    changed = []
    for (k, _, _, old, brief), (fresh, actual) in zip(sounds, adjusted):
        if brief or not np.array_equal(old, fresh):
            changed.append(k["id"])
    deviation = max(abs(actual - target_path) for _, actual in adjusted)
    print("%s: level %.1f -> %.1f LUFS, peak %.2f dBFS, %d of %d sounds new, at most %.3f LU from the level; "
          "filled up (KZ1 a): %s; silent, taken out (PN2 a): %s" % (
              folder.name, loudness_level, target_path, 20 * math.log10(peak), len(changed), len(sounds), deviation,
              ", ".join(k["id"] for k, _, _, _, brief in sounds if brief) or "-", ", ".join(still) or "-"))
    for p in wrong_button:
        print("  not on pitch, taken out (LV6-4 a): %s — %s" % (
            p, next(b for (l, a), b in WRONG_TONE.items() if folder.name == l and p.startswith(a))))
    if without:
        print("  without tone, taken out (LV6-3 a): %s" % ", ".join(without))
    if equal:
        print("  sounding the same, taken out (LV6-1 a): %s; remaining: %s" % (", ".join(equal), ", ".join(representatives)))
    if dry_run:
        return True

    # backup of the folder before the first change (like S186 PN1 a)
    backup = folder.parent.parent / "IC_vor_S186" / folder.name
    if not backup.exists():
        shutil.copytree(folder, backup)
        print("  saved to %s" % backup)

    # files
    for (k, blocks, _, _, _), (fresh, _) in zip(sounds, adjusted):
        if k["id"] in changed:
            write_wav(folder / k["datei"], blocks, fresh)
    way = set(still) | set(extracted)
    for k in list_["klaenge"]:
        if k["id"] in way:
            (folder / k["datei"]).unlink()

    # list: level, without the silent sounds, their measured values and the points that name them
    axes_removed = [(k.get("achsen"), k.get("fassung")) for k in list_["klaenge"] if k["id"] in way]
    list_["pegel"]["lufs"] = target_path
    list_["klaenge"] = [k for k in list_["klaenge"] if k["id"] not in way]
    list_["messwerte"] = [m for m in list_.get("messwerte", []) if (m.get("achsen"), m.get("fassung")) not in axes_removed]
    points_removed = [p["id"] for p in list_["punkte"]
                  if p.get("klang") in way or any(x in way for x in p.get("klaenge", []))]
    list_["punkte"] = [p for p in list_["punkte"] if p["id"] not in points_removed]
    if points_removed:
        print("  points taken out: %s" % ", ".join(points_removed))
    list_path.write_text(json.dumps(list_, ensure_ascii=False, indent=2) + "\n", encoding="utf-8", newline="\n")

    # fingerprints: the header stays, below it the note, then per sound in the order of the list
    sums_path = folder / "klaenge.sha256"
    header = [z for z in sums_path.read_text(encoding="utf-8").splitlines()
            if z.startswith("#") and z not in (REMARK, REMARK_OLD)]
    rows = header + [REMARK]
    for k in list_["klaenge"]:
        rows.append("%s  %s" % (hashlib.sha256((folder / k["datei"]).read_bytes()).hexdigest(), k["datei"]))
    sums_path.write_text("\n".join(rows) + "\n", encoding="utf-8", newline="\n")
    return True


def main():
    a = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    a.add_argument("listening_point", type=Path, help="folder with the IC lists (…\\cmake\\hoerproben\\IC)")
    a.add_argument("--repo", type=Path, help="folder of the versioned IC lists (hoertest/listen/ic)")
    a.add_argument("--dry-run", action="store_true", help="only compute and report, write nothing")
    arg = a.parse_args()
    for folder in sorted(p.parent for p in arg.listening_point.glob("*/liste.json")):
        if (folder / "abgeloest.txt").exists():  # LG1 a (S186): replaced by a list of LumiViz, not listened to
            print("%s: replaced, skipped" % folder.name)
            continue
        if edit(folder, arg.dry_run) and arg.repo and not arg.dry_run:
            target_path = arg.repo / folder.name
            if not target_path.is_dir():
                sys.exit("no folder %s in the repo" % target_path)
            for file in ("liste.json", "klaenge.sha256"):
                shutil.copyfile(folder / file, target_path / file)


if __name__ == "__main__":
    main()
