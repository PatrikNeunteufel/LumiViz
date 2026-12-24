"""Pegel der mitgelieferten Instrumente (S139, Stufe 27c; docs/audio/Loop_Konzept.md §4n,
Entscheide Patrik LL2 a, LL6 a, LL7 a, LL8 a).

Jedes mitgelieferte Instrument ausser den Drums (Art `drums` — sie kommen mit den Kits,
Stufe 27d) soll mit der Standardprobe (`loop/Pegel.hpp`) gleich laut messen: `BEZUG_LUFS`,
Short-term-Maximum bei Loop 1. Derselbe Wert steht als `kInstrumentBezugLufs` im Programm;
`test_LoopPegel.cpp` vergleicht beide.

`PEGEL` haelt je Instrument `(alt, neu)`: `alt` ist das `level`, mit dem die Skripte es bauen
und mit dem die mitgelieferten Loops gemischt sind; `neu` bringt es auf den Bezug.
`instrument_katalog.ergaenze` setzt `neu` — so bleibt es, auch wenn ein Skript das Instrument
neu schreibt. Die Datei behaelt ihre Fassung: das Programm liest `level` bis +24 dB in jeder
Fassung, und eine Fassung 13 behauptete Felder, die eine von einem Skript gebaute Datei nicht
traegt (das Programm selbst schreibt immer 13).

Ablauf — wer ein Instrument im Klang aendert, misst neu:

1. messen (aus dem Projekt-Root, Release-clang):
       LUMIVIZ_PEGEL_DATEI=<datei.tsv> LumiViz.ReferenceTests --test-case="Loop Pegel: Messung*"
2. ``python asset/loop/instrument_levels.py --messung <datei.tsv>``
   rechnet ``neu = level heute * 10^((BEZUG - gemessen) / 20)``, schreibt `PEGEL` hier hinein
   und alle Instrumente neu (ueber `instrument_katalog.main`).
3. ``python asset/loop/instrument_levels.py --loops``
   zieht jeden mitgelieferten Loop nach, der es noch nicht ist (Fassung unter 11): je
   Instrument-Muster ``volume * alt / neu``; was ueber 1 kaeme, geht in den Fader des Kanals
   (`gain` in dB, LL8 a). Der Loop klingt danach so laut wie vorher. Ein Loop-Skript, das neu
   laeuft, schreibt eine Fassung unter 11 — danach (3) wieder laufen lassen.

**Ein neues Instrument** (S157, `grand_piano`): `--messung` traegt es als `(level vor der Messung, neu)` ein —
richtig fuer Loops, die schon mit dem alten Level gemischt sind. Sind seine Loops fuer den Bezug geschrieben (die
Regel fuer jedes neue Instrument), setzt man danach von Hand `alt = neu`, sonst zieht (3) sie um den ganzen
Unterschied leiser nach (S157: 12,4 dB).

Schreibende Laeufe zuerst in einer Kopie: ``--wurzel <kopie von asset/loop>``.
"""

import argparse
import json
import math
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent

REFERENCE_LUFS = -13.4
LEVEL_MAX = 10 ** (24 / 20)  # +24 dB, `kInstrumentLautMax`

# --- PEGEL: geschrieben von --messung; Name: (alt, neu) ---
LEVELS = {
    "accordion": (0.8904, 0.8904),  # S192 (34j-8): neu, -12.392 LUFS bei 1.0 -> 0.8904 (alt = neu, die Loops fuer den Bezug geschrieben)
    "acid_bass": (1.0, 2.423),
    "alien_choir": (0.6, 0.4009),
    "alto_flute": (0.85, 0.4644),
    "alto_sax": (0.85, 0.5215),
    "angel_harp": (0.75, 0.5827),
    "bass": (1.0, 1.4082),
    "bass_808": (0.8, 0.5325),
    "bass_drum": (4.0235, 4.0235),  # S179 (34h): neu, Kit-Trommel auf dem Bezug wie jedes Kern-Instrument (alt = neu)
    "bell": (0.7, 0.5021),
    "bongo": (4.5714, 4.5714),  # S179 (34h): neu, die Loops fuer den Bezug geschrieben (alt = neu)
    "brass": (0.7, 0.6164),
    "broken_radio": (0.45, 0.3341),
    "cascade": (0.6, 0.5748),
    "celesta": (1.4287, 1.4287),  # S187 (HS-3 a, Hammer nach Kartofelev & Stulov 2014): -13.201 LUFS bei 1.4618 -> 1.4287 (alt = neu); S178 (34g): neu, die Loops fuer den Bezug geschrieben
    "chord_stab": (1.0, 2.5293),
    "classical_guitar_6d": (0.1783, 0.1783),  # S262 (GS-4-1 a): neu, 1.579 LUFS bei 1.0 -> 0.1783 (alt = neu, der Loop kommt fuer den Bezug)
    "classical_guitar": (0.1829, 0.1829),  # S244 (34k-10): -14.681 LUFS bei 0.1578 -> 0.1829 (die Anschlagstufe wirkt jetzt auch am Kern mit Saitensatz; alt = neu); S244 (34k-9-4): neu, 1.0 -> 0.1578
    "clave": (0.49, 1.012),
    "clavinet": (0.705, 1.1452),
    "clavinet_modal": (0.0951, 0.0951),  # S185 (LV1 a): alt = neu, die Loops sind fuer den Bezug geschrieben; S183 (LP2 b, CL1 a): Durchmesser je Taste, Tonabnehmer mit d²: +1.449 LUFS bei 0.5258 -> 0.0951; S181: -7.817 LUFS bei 1.0 -> 0.5258
    "clavinet_old": (0.6, 0.9427),
    "clean_guitar": (0.398, 1.387),
    "clean_guitar_old": (0.7, 2.2392),
    "concert_harp": (5.6481, 5.6481),  # S244 (34k-9-4): neu, -28.438 LUFS bei 1.0 -> 5.6481 (alt = neu, die Loops kommen mit 34k-10 fuer den Bezug)
    "conga": (5.3549, 5.3549),  # S179 (34h): neu, die Loops fuer den Bezug geschrieben (alt = neu)
    "cowbell": (0.64, 1.0833),
    "drop_d_guitar": (0.795, 0.4987),
    "dulcimer": (0.9, 1.0063),
    "electric_grand_piano": (2.6044, 2.6044),  # S187 (HS-3 a, Hammer nach Kartofelev & Stulov 2014): -13.730 LUFS bei 2.5073 -> 2.6044 (alt = neu); S181 (34i): neu, -21.384 LUFS bei 1.0 -> 2.5073 (alt = neu, die Loops fuer den Bezug geschrieben)
    "female_choir": (0.8, 0.5392),
    "fifth_pad": (0.55, 0.5772),
    "finger_bass": (1.0, 1.1852),
    "flute": (0.8, 0.5298),
    "ghost": (0.7, 0.4897),
    "glockenspiel": (0.6842, 0.6842),  # S178 (34g): neu, die Loops fuer den Bezug geschrieben (alt = neu)
    "grand_piano": (4.7215, 4.7215),  # S225 (VB1 a, Vorlauf der Bodenantwort): -13.834 LUFS bei 4.4916 -> 4.7215 (alt = neu); S187 (HS-3 a, Hammer nach Kartofelev & Stulov 2014): -13.897 LUFS bei 4.2418 -> 4.4916 (alt = neu); S160 (HU4-1 a, Boden mit c = 4,5): -13,833 LUFS bei 4,0355 -> 4,2418; die Loops sind fuer den Bezug geschrieben, darum alt = neu (S159: 4,1788 -> 4,0355)
    "grand_piano_glass": (7.3119, 7.3119),  # S302 (31h-1): neu, -17.199 LUFS bei 4.7215 -> 7.3119 (alt = neu)
    "grand_piano_glass_thin": (4.0456, 4.0456),  # S302 (31h-1): neu, -12.058 LUFS bei 4.7215 -> 4.0456 (alt = neu)
    "growl_bass": (0.55, 0.3081),
    "guitar": (1.0, 2.0941),
    "guitar_old": (1.0, 2.2333),
    "harmonica": (1.0457, 1.0457),  # S192 (34j-8): neu, -13.788 LUFS bei 1.0 -> 1.0457 (alt = neu, die Loops fuer den Bezug geschrieben)
    "harmonium": (0.7348, 0.7348),  # S192 (34j-8): neu, -10.723 LUFS bei 1.0 -> 0.7348 (alt = neu, die Loops fuer den Bezug geschrieben)
    "harp": (0.85, 0.6098),
    "harpsichord": (1.6871, 1.6871),  # S244 (34k-9-4): neu, -17.943 LUFS bei 1.0 -> 1.6871 (alt = neu, die Loops kommen mit 34k-10 fuer den Bezug)
    "honky_tonk_piano": (2.4356, 2.4356),  # S187 (HS-3 a, Hammer nach Kartofelev & Stulov 2014): -13.861 LUFS bei 2.3097 -> 2.4356 (alt = neu); S181 (34i): neu, -20.671 LUFS bei 1.0 -> 2.3097 (alt = neu, die Loops fuer den Bezug geschrieben)
    "hoover": (0.45, 0.346),
    "house_organ": (1.0, 0.802),
    "house_piano": (1.0, 1.2222),
    "hum_pad": (0.85, 0.5331),
    "jazz_guitar": (0.51, 1.3465),
    "kalimba": (2.5457, 2.5457),  # S185 (LV1 a): alt = neu, die Loops sind fuer den Bezug geschrieben; S183 (LP2 b, KA1 a): Zupfkraft statt Weg, Kraft am Steg: -23.869 LUFS bei 0.7627 -> 2.5457; S178 (34g): alt = neu
    "koto": (0.8, 0.5774),
    "lead": (1.0, 0.7343),
    "low_tom": (4.5087, 4.5087),  # S179 (34h): neu, Kit-Trommel auf dem Bezug wie jedes Kern-Instrument (alt = neu)
    "lute": (0.6557, 0.6557),  # S244 (34k-10): -15.408 LUFS bei 0.5204 -> 0.6557 (die Anschlagstufe wirkt jetzt auch am Kern mit Saitensatz; alt = neu); S244 (34k-9-4): neu, 1.0 -> 0.5204
    "marimba": (0.5296, 0.5296),  # S178 (34g): neu, die Loops fuer den Bezug geschrieben (alt = neu)
    "melodica": (0.5814, 0.5814),  # S192 (34j-8): neu, -8.689 LUFS bei 1.0 -> 0.5814 (alt = neu, die Loops fuer den Bezug geschrieben)
    "muted_guitar": (1.0, 4.5798),
    "muted_guitar_old": (0.8, 2.7136),
    "nylon_guitar": (0.638, 2.1107),
    "nylon_guitar_old": (0.75, 1.8968),
    "organ": (1.0, 0.539),
    "oud": (0.4818, 0.4818),  # S260 (GS7-3-1 a, 16 Buende, Bezug 5.991 -> 4.191): -7.662 LUFS bei 0.9328 -> 0.4818 (alt = neu); S244 (34k-10): -15.405 LUFS bei 0.7405 -> 0.9328 (die Anschlagstufe wirkt jetzt auch am Kern mit Saitensatz; alt = neu); S244 (34k-9-4): neu, 1.0 -> 0.7405
    "overdrive_guitar": (0.568, 0.3769),
    "overdrive_guitar_old": (0.5, 0.5334),
    "piano": (1.0, 0.6294),
    "piezo_guitar": (0.505, 1.2388),
    "pizzicato_violin": (1.0, 5.559),
    "pluck": (1.0, 2.2722),
    "reed_electric_piano": (0.6153, 0.6153),  # S185 (LV1 a): alt = neu, die Loops sind fuer den Bezug geschrieben; S183 (LP2 b, WU1 a, WU2 a): Zunge je Taste, harter Hammer, Schlitz: -3.455 LUFS bei 1.9335 -> 0.6153; S178 (34g): alt = neu
    "reese_bass": (0.6, 0.5013),
    "reverse_swell": (0.7, 0.6194),
    "rolling_bass": (0.7, 0.9255),
    "round_bass": (0.85, 0.7313),
    "sax": (0.65, 0.2874),
    "shakuhachi": (0.85, 0.8518),
    "shape_atom_bell": (0.55, 0.4807),
    "shape_bolt_pluck": (0.9, 3.8578),
    "shape_cat": (0.75, 0.7265),
    "shape_flower_flute": (0.7, 0.6216),
    "shape_gear_bass": (0.6, 0.3551),
    "shape_heart_pad": (0.55, 0.6922),
    "shape_infinity_drone": (0.5, 0.7073),
    "shape_moon_bass": (0.65, 1.0065),
    "shape_rings_choir": (0.5, 0.7216),
    "shape_smiley_keys": (0.5, 0.5651),
    "shape_star_lead": (0.5, 0.4385),
    "siren": (0.5, 0.3268),
    "slap_bass": (0.938, 0.9635),
    "slap_bass_old": (0.75, 0.8127),
    "snare_drum": (4.9619, 4.9619),  # S179 (34h): neu, Kit-Trommel auf dem Bezug wie jedes Kern-Instrument (alt = neu)
    "steel_drum": (0.7, 0.8557),
    "strings": (1.0, 0.9377),
    "sub_bass": (1.0, 0.4745),
    "super_saw": (0.5, 0.3773),
    "synth_conga": (0.85, 1.5773),
    "synth_kalimba": (0.8, 0.9013),
    "synth_marimba": (0.85, 1.0858),
    "synth_vibraphone": (0.8, 0.6336),
    "tabla": (4.0425, 4.0425),  # S179 (34h): neu, die Loops fuer den Bezug geschrieben (alt = neu)
    "thumb_piano": (0.8, 0.3443),
    "timpani": (2.0289, 2.0289),  # S179 (34h): neu, die Loops fuer den Bezug geschrieben (alt = neu)
    "tine_electric_piano": (1.0763, 1.0763),  # S178 (34g): neu, die Loops fuer den Bezug geschrieben (alt = neu)
    "tine_piano": (0.75, 0.4932),
    "trance_lead": (0.5, 0.4769),
    "trance_pluck": (0.75, 1.8557),
    "trombone": (0.4261, 0.4261),  # S293 (34m-10g-3, Rechenfassung 4): -13.150 LUFS bei 0.4386 -> 0.4261 (alt = neu); S273 (RT1 a, Filter je Rate): -8.511 LUFS bei 0.77 -> 0.4386; S273 (34m-9): neu, bei 44,1 kHz noch mit dem Fehler der Rate gemessen, -11.130 LUFS bei 1.0 -> 0.77 (alt = neu)
    "alphorn": (0.5851, 0.5851),  # S293 (34m-10g-3, Rechenfassung 4): -14.112 LUFS bei 0.5391 -> 0.5851 (alt = neu); S274 (34m-9 nach LR11-2 a, RT3 e): neu, -8.034 LUFS bei 1.0 -> 0.5391 (alt = neu)
    "trumpet": (0.7070, 0.7070),  # S293 (34m-10g-3, Rechenfassung 4): -8.188 LUFS bei 1.2887 -> 0.7070 (alt = neu); S273 (RT1 a, Filter je Rate): -10.375 LUFS bei 1.8256 -> 1.2887; S273 (34m-9): neu, bei 44,1 kHz noch mit dem Fehler der Rate gemessen, -18.628 LUFS bei 1.0 -> 1.8256 (alt = neu)
    "tubular_bells": (0.7476, 0.7476),  # S178 (34g): neu, die Loops fuer den Bezug geschrieben (alt = neu)
    "ukulele": (0.878, 2.8112),
    "upright_bass": (0.954, 0.9867),
    "upright_bass_old": (0.85, 0.9781),
    "upright_piano": (1.9779, 1.9779),  # S187 (HS-3 a, Hammer nach Kartofelev & Stulov 2014): -13.847 LUFS bei 1.8787 -> 1.9779 (alt = neu); S181 (34i): neu, -18.877 LUFS bei 1.0 -> 1.8787 (alt = neu, die Loops fuer den Bezug geschrieben)
    "vibraphone": (0.6094, 0.6094),  # S178 (34g): neu, die Loops fuer den Bezug geschrieben (alt = neu)
    "violin": (1.0, 0.7915),
    "vocal_chop": (0.9, 1.1367),
    "vocal_lead": (0.85, 0.5367),
    "warm_pad": (1.0, 1.3063),
    "wind_voices": (0.8, 0.526),
    "xylophone": (1.3981, 1.3981),  # S178 (34g): neu, die Loops fuer den Bezug geschrieben (alt = neu)
}
# --- Ende PEGEL ---


def level(name, built):
    """Das `level` eines mitgelieferten Instruments: aus `PEGEL`, sonst wie gebaut."""
    entry = LEVELS.get(name)
    return entry[1] if entry else built


def revision(level_value, version):
    """Die Fassung bleibt, wie gebaut (s. oben) — auch ueber 1."""
    return version


def read_measurement(tsv):
    value_list = {}
    for row in Path(tsv).read_text(encoding="utf-8").splitlines():
        parts = row.split("\t")
        if len(parts) < 5 or parts[0] != "instrument" or parts[4] == "drums":
            continue
        value_list[parts[1]] = (float(parts[2]), float(parts[3]))  # gemessen, Volume dabei
    return value_list


def write_levels(loudness_level, file=Path(__file__)):
    text = file.read_text(encoding="utf-8")
    rows = "".join(f"    {json.dumps(n)}: ({a!r}, {b!r}),\n" for n, (a, b) in sorted(loudness_level.items()))
    fresh, count = re.subn(r"(# --- PEGEL: [^\n]*\nPEGEL = \{\n).*?(\}\n# --- Ende PEGEL ---)",
                          lambda m: m.group(1) + rows + m.group(2), text, flags=re.S)
    if count != 1:
        raise SystemExit("Marks of LEVELS not found")
    file.write_text(fresh, encoding="utf-8", newline="\n")


def messung(tsv):
    measured = read_measurement(tsv)
    loudness_level = dict(LEVELS)
    for name, (lufs, volume) in sorted(measured.items()):
        old = loudness_level[name][0] if name in loudness_level else volume
        fresh = volume * 10 ** ((REFERENCE_LUFS - lufs) / 20)
        if fresh > LEVEL_MAX:
            raise SystemExit(f"{name}: would need {fresh:.2f}, more than +24 dB")
        loudness_level[name] = (old, round(fresh, 4))
    write_levels(loudness_level)
    LEVELS.clear()
    LEVELS.update(loudness_level)
    print(len(measured), "instruments measured;", sum(1 for _, n in loudness_level.values() if n > 1.0), "above 1")
    # alle Instrumente neu schreiben: `ergaenze` liest PEGEL frisch aus dieser Datei
    sys.path.insert(0, str(HERE))
    from instrument_catalog import main as catalog
    catalog()


def bundled_loops(wurzel):
    # dieselben Muster wie `lumi_asset(loop …)` in asset/Asset.cmake (S182: modelled_instruments/, …/full/)
    pattern = ("genres/*.lvloop", "vergleich/*.lvloop", "modelled_instruments/*.lvloop", "modelled_instruments/full/*.lvloop",
              "*_demo.lvloop")
    return sorted({p for m in pattern for p in wurzel.glob(m)})


def bring_up_to_date(data):
    """Einen Loop nachziehen (s. oben, 3); gibt zurueck, wie viele Kanaele einen Fader bekamen."""
    factor = {name: old / fresh for name, (old, fresh) in LEVELS.items() if fresh > 0}
    needed = {}
    for m in data.get("patterns", []):
        if m.get("kind") == "instrument" and m.get("instrument") in factor:
            needed[m["name"]] = m.get("volume", 1.0) * factor[m["instrument"]]
        for lane in m.get("tracks", []):
            # S179 (34h): eine Drum-Spur mit einem Instrument auf dem Bezug (alt = neu, die Kit-Trommeln des Kerns
            # membrane) braucht nichts; nachziehen kann das Skript eine Drum-Spur nicht
            if lane.get("instrument") in factor and factor[lane["instrument"]] != 1.0:
                raise SystemExit(f"Drum track with instrument {lane['instrument']}: not supported")
    fader_of = {}
    with_fader = 0
    for k in data.get("channels", []):
        names = {c["pattern"] for c in k.get("clips", [])}
        largest = max([needed.get(n, 0.0) for n in names] + [1.0])
        # auf zwei Stellen aufgerundet, damit keine Lautstaerke ueber 1 kommt
        gain = math.ceil(20 * math.log10(largest) * 100) / 100 if largest > 1.0 else 0.0
        k["gain"] = gain  # immer geschrieben (Fassung 11)
        if gain > 0.0:
            with_fader += 1
        for n in names:
            if fader_of.setdefault(n, gain) != gain:
                raise SystemExit(f"Pattern {n} in channels with different faders")
    for m in data.get("patterns", []):
        if m["name"] in needed:
            fader = 10 ** (fader_of.get(m["name"], 0.0) / 20)
            m["volume"] = min(1.0, round(needed[m["name"]] / fader, 4))
    data["version"] = 11
    return with_fader


def loops(wurzel):
    sys.path.insert(0, str(HERE))
    from make_examples import als_text
    dragged = remaining = 0
    for file_path in bundled_loops(wurzel):
        data = json.loads(file_path.read_text(encoding="utf-8"))
        if int(data.get("version", 1)) >= 11:
            remaining += 1
            continue
        with_fader = bring_up_to_date(data)
        file_path.write_text(als_text(data), encoding="utf-8", newline="\n")
        dragged += 1
        if with_fader:
            print(f"  {file_path.relative_to(wurzel).as_posix()}: {with_fader} channels with fader")
    print(dragged, "loops updated,", remaining, "were already up to date")


def main():
    parts = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parts.add_argument("--messung", help="TSV from test_LoopPegel (LUMIVIZ_PEGEL_DATEI)")
    parts.add_argument("--loops", action="store_true", help="update the bundled loops")
    parts.add_argument("--wurzel", default=str(HERE), help="folder asset/loop (or a copy)")
    args = parts.parse_args()
    if args.messung:
        messung(args.messung)
    if args.loops:
        loops(Path(args.wurzel))


if __name__ == "__main__":
    main()
