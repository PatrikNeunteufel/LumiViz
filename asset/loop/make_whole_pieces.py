"""The whole pieces under `modelled_instruments/full/` (subplan GS, docs/audio/Spielweisen_Konzept.md §5), with the
shared writer `whole_piece.py`. The nocturne is still written by `make_grand_piano_loops.py`.

**`impromptu_op86_demo`** (GS-5-9, S259): Fauré, *Impromptu* op. 86, on `concert_harp` — data
`faure_impromptu_op86.py` (Durand 1904). Pedal lane according to GS12 a / GS12-1 a (start in D flat major, the printed
changes from `ped`, the added ones from `ADDED`), *Let ring* on every note according to GS14 a (the edition carries no
damping mark, GS-5-6), flageolets at sounding pitch according to GS13 a. Tempo fixed at ♩ = 76 according to GS17 a (like
N4 a): the tempo marks are in the data per bar (`tempo=`; Meno mosso bar 38, Allegro con moto bar 95, Molto slargando
bar 186, fermatas …) and are entered with the tempo lane (TP1 a). Dynamics with the table of the harp according to
GS18-1 a and GS18-2 a (DY2 a, corrected by loudness between mf and f). 12 beats per loop bar (four 3/4 bars), because a
pattern has at most 64 bars (`kBarsMax`); from bar 186 on the 4/4 bars carry 16 steps (`bars` = 4/3 in the data).

**`touchiat_remel_maia_demo`** (GS-6, S260): *Touchiat Remel Maïa*, Yafil / Rouanet No. 23 (public domain), on `oud` —
data `touchiat_remel_maia.py`. The right hand an octave lower (GS7-2 a, GS7-3 a), repeats according to `SEQUENCE`
(221 bars), table of the oud according to GS7-4 a / GS7-4-1 a, the accompanying rhythm of the edition on conga (doum) and
bongo (tek) according to GS5-1 a. Tempo fixed at ♪ = 160.

**`prelude_op28_4_demo`, `prelude_op28_15_demo`** (CH5 a, CH6 a, S264): Chopin, Préludes Op. 28 No. 4 and No. 15,
on `grand_piano` — data `chopin_preludes.py` (B&H 1878–80, checked against the first edition of 1839).

**`nihavend_pesrev_demo`** (GS-6, S264): Osmân Bey, *Nihâvend Peşrev*, on `oud` with conga and bongo — data
`nihavend_pesrev.py` (CMO1-I/11.54, CC BY-SA 4.0; the loop under the same licence, GS8 a).

**`etude_op10_4_demo`** (CH3 a, ET1 a, S264): Chopin, Etude Op. 10 No. 4, on `grand_piano` — data
`etude_op10_4.py` (Breitkopf & Haertel 1880, public domain).

**`mozart_kv525_1_demo` to `mozart_kv525_4_demo`** (36-11, BO49 a to BO51 a, S323): Mozart, *Eine kleine Nachtmusik* K. 525, all four movements, on the
sections of violins, violas and cellos — data `mozart_kv525_1.py` to `_4.py`. With `--local` the same with double basses, only on
this computer (BO16 a).

**`mozart_kv285_1_demo` to `mozart_kv285_3_demo`** (38-10, FL44 a, S331): Mozart, Quartet in D K. 285, all three movements, on flute, violin, viola
and cello — data `mozart_kv285_1.py` to `_3.py` (Breitkopf & Haertel 1882).

**`maple_leaf_rag_demo`, `entertainer_demo`** (GS-3, S261): Joplin on `honky_tonk_piano` — data `maple_leaf_rag.py`,
`the_entertainer.py` (Mutopia, checked against the first editions Stark 1899 / 1902). Dynamics from the table of the
grand piano (DY2 a), pedal according to GS10 a, tempo fixed according to GS9-2 a.

Usage: python make_whole_pieces.py [--only <part of the name>] [--local] (writes into the repo).

**Afterwards for the brass pieces** (Arban, Guilmant, Kuehreihen; 6E-1 a, S284): the breath marks are set by the C++ part,
which knows the flow law of the core — from the project root
``LUMIVIZ_BRASS_WHOLE_BREATH_WRITE=1 LumiViz.IntegrationTests --test-case="*34m-10f-6e*"`` (*Breathe from notes* with 4 l,
*Lungs* on, *Spread* on). Without this step the case fails.
"""

import argparse
import math
from functools import partial
from pathlib import Path

import capricho_arabe
import chopin_preludes
import nocturne_cis_moll
import arban_fantaisie_brillante
import ballade_op23
import etude_op10_4
import faure_impromptu_op86
import guilmant_morceau_op88
import kuehreihen_appenzeller
import maple_leaf_rag
import mozart_kv285_1
import mozart_kv285_2
import mozart_kv285_3
import mozart_kv498_1
import mozart_kv498_2
import mozart_kv498_3
import mozart_kv498_1
import mozart_kv498_2
import mozart_kv498_3
import mozart_kv525_1
import mozart_kv525_2
import mozart_kv525_3
import mozart_kv525_4
import nihavend_pesrev
import the_entertainer
import touchiat_remel_maia
from whole_piece import PieceSet, Piece, lane_list
from make_examples import as_text
from make_grand_piano_loops import NOCTURNE_ACCENT_DB, NOCTURNE_STEPS


def lungs(scale_factor):
    """34m-10f-3 (LV1 a, FS1-1 a): the lungs of a brass pattern — off (default 4 l), the scale of the dynamics of the piece:
    the levels are the table times `scaleFactor` (AR4 a, GL1 a, KH3 a), the flow reads the level divided by it."""
    return {"on": False, "capacity": 4.0, "dynamicScale": scale_factor}

HERE = Path(__file__).resolve().parent

# GS18-1 a, GS18-2 a / GS18-2-1 a (S259): the table of the grand piano (DY2 a), corrected between mf and f by the
# loudness measured on the VCSL concert harp — maximum momentary loudness (400 ms, K-weighting) of f against mf, median
# over 18 pairs 6.2 LU (the partial fit from ZD1 a gave 9.6 dB and spread the Fauré too far when listening); pp -> ff
# 21.2 dB stays below the upper limit of 34 dB (playing limits pp / ff, Weinzierl et al. 2018, Tab. I and report 47 of
# the Werkbank). The level acts linearly on the harp (ZD1-1 a), one dB of the table is one dB at the output.
STEPS_HARP = {"ppp": -24.2, "pp": -21.2, "p": -17.2, "mp": -14.2, "mf": -10.2, "f": -4, "ff": 0}

FAURE_BEATS = 12  # per loop bar: four 3/4 bars
FAURE_SET = PieceSet(bar=12, pickup_bar=0, levels=STEPS_HARP, default_value="ff", voices={"rh": 1, "lh": 2}, let_ring=True)
# Level according to LV1 a (GS-7, S259): at 0.35 the peak over two passes was -3.153 dBFS, so at 0.44
# -1.165 dBFS; the limiter stays on as in every loop but does not act
FAURE_VOLUME = 0.44
FAURE_GAIN_DB = 0.0
FAURE_LIMITER = True


def impromptu_op86_demo():
    piece = Piece(faure_impromptu_op86.BARS, FAURE_SET)
    notes = piece.notes()
    pedals = piece.harp_pedals(faure_impromptu_op86.D_FLAT_MAJOR, faure_impromptu_op86.ADDED)
    missing = piece.unplayable(pedals)
    assert not missing, f"unter der Pedal-Spur nicht spielbar: {missing[:10]}"
    bars = math.ceil(max(n[0] + n[1] for n in notes) / (4 * FAURE_BEATS))
    pattern_ = {
        "name": "Harp", "kind": "instrument", "bars": bars, "instrument": "concert_harp", "volume": 0.8, "pan": 0.0,
        "mute": False, "notes": notes, "voices": ["Right hand", "Left hand"], "lanes": lane_list(switches=pedals),
    }
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": 76, "beatsPerBar": FAURE_BEATS, "stepsPerBeat": 4, "swing": 0.0,
        "tempo": piece.tempo(76),
        "volume": FAURE_VOLUME, "limiter": FAURE_LIMITER,
        "tags": {"title": "Impromptu Op. 86", "artist": "Gabriel Fauré", "genre": "Classical"},
        "patterns": [pattern_],
        "channels": [{"name": "Harp", "enabled": True, "clips": [{"pattern": "Harp", "start": 0, "repeat": 1}],
                      "gain": FAURE_GAIN_DB}],
    }


# GS7-4 a / GS7-4-1 a (S260): the distances of the Iowa guitar (maximum momentary loudness: ff-mf 5.2, mf-pp 9.1 LU),
# widened by 1 / 0.736 — the model of the oud gives 0.74 LU per dB of level (tilt of the pluck around 1 kHz, GZ6 a)
STEPS_OUD = {"ppp": -22.8, "pp": -19.2, "p": -14.3, "mp": -10.6, "mf": -7.1, "f": -3.5, "ff": 0}
TOUCHIA_BEATS = 8  # four 4/8 bars per loop bar (2 quarters each), a pattern has at most 64 bars
TOUCHIA_SET = PieceSet(bar=8, pickup_bar=0, levels=STEPS_OUD, default_value="f", voices={"rh": 1}, accent_db=5.4, gabel_db=5.4)
# GS5-1 a (S260, by ear): doum on the conga (center), tek on the bongo (rim), like audio probe 4
TOUCHIA_DOUM, TOUCHIA_TEK = 0.8, 0.55
# Level according to LV1 a (GS-7, S260): at 0.5 the peak was 1.064, so at 0.41 it is 0.873 = -1.18 dBFS
TOUCHIA_VOLUME = 0.41
TOUCHIA_GAIN_DB = 0.0
TOUCHIA_LIMITER = True


def touchiat_remel_maia_demo():
    """GS7-2 a: the right hand an octave lower (GS7-3 a, oud up to E5), repeats written out according to `SEQUENCE`;
    the accompanying rhythm of the edition on conga and bongo in every measured bar (not in the free final bar).
    Tempo fixed at ♪ = 160 (♩ = 80) according to the edition; *più vivo* (bar 157) and the final *rall.* are in the data
    (`tempo=`) for the tempo lane (TP1 a)."""
    bars, free = {}, set()
    for i, k in enumerate(touchiat_remel_maia.SEQUENCE, start=1):
        bar = dict(touchiat_remel_maia.BARS[k])
        bar["8va"] = {"rh": -1}
        bars[i] = bar
        if "bars" in bar:
            free.add(i)
    piece = Piece(bars, TOUCHIA_SET)
    notes = piece.notes()
    steps = round(piece.end)  # the free final bar carries 25/4 bars = 50 steps
    low, high = [0.0] * steps, [0.0] * steps
    for i in bars:
        if i in free:
            continue
        beginning = round(piece.position(i, 0))
        for s in touchiat_remel_maia.RHYTHM["low"]:
            low[beginning + s] = TOUCHIA_DOUM
        for s in touchiat_remel_maia.RHYTHM["high"]:
            high[beginning + s] = TOUCHIA_TEK
    loop_bars = math.ceil(steps / (4 * TOUCHIA_BEATS))
    length = loop_bars * 4 * TOUCHIA_BEATS
    low += [0.0] * (length - steps)
    high += [0.0] * (length - steps)

    def lane(name, instrument, note, strike, volume_m3):
        return {"name": name, "sound": "", "volume": volume_m3, "pan": 0.0, "mute": False, "instrument": instrument,
                "note": note, "length": 1000, "coreTracks": {"stroke": strike}}

    oud = {"name": "Oud", "kind": "instrument", "bars": loop_bars, "instrument": "oud", "volume": 0.8, "pan": 0.0,
           "mute": False, "notes": notes, "voices": ["Melody"], "lanes": lane_list()}
    drum = {"name": "Drums", "kind": "drumkit", "bars": loop_bars,
               "tracks": [lane("Doum", "conga", 63, 1, 0.638), lane("Tek", "bongo", 60, 2, 0.637)], "rows": [low, high]}
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": 80, "beatsPerBar": TOUCHIA_BEATS, "stepsPerBeat": 4,
        "tempo": piece.tempo(80),
        "swing": 0.0, "volume": TOUCHIA_VOLUME, "limiter": TOUCHIA_LIMITER,
        "tags": {"title": "Touchiat Remel Maïa", "artist": "Traditional (Yafil, Rouanet)", "genre": "World"},
        "patterns": [oud, drum],
        "channels": [{"name": "Oud", "enabled": True, "clips": [{"pattern": "Oud", "start": 0, "repeat": 1}],
                      "gain": TOUCHIA_GAIN_DB},
                     {"name": "Drums", "enabled": True, "clips": [{"pattern": "Drums", "start": 0, "repeat": 1}],
                      "gain": TOUCHIA_GAIN_DB}],
    }


# GS-3 (S261): the rags on `honky_tonk_piano` (GS1 a / b). Dynamics from the table of the grand piano (DY2 a) based on the
# first editions (Stark 1899 / 1902, finding GS-3), accents of the edition (^, v, fz) with `accent_db` like the nocturne.
# Pedal according to GS10 a: down a thirty-second note after every bass of the basic beat (steps 0 and 4), up a
# quarter step before the next one (bass and offbeat connected, basses separate); the editions carry no *Ped.*.
# In the final bar the pedal stays down (final chord). 8 beats per loop bar (four 2/4 bars), because a pattern
# has at most 64 bars (`kBarsMax`).
RAG_BEATS = 8
RAG_PEDAL = [(0.5, 1), (3.75, 0), (4.5, 1), (7.75, 0)]


def rag_set(pickup_bar):
    return PieceSet(bar=8, pickup_bar=pickup_bar, levels=NOCTURNE_STEPS, default_value="f", voices={"rh": 1, "lh": 2},
                accent_db=NOCTURNE_ACCENT_DB, gabel_db=4.0, pedal_rules={"rag": RAG_PEDAL, "schluss": [(0.5, 1)]})


# Level according to LV1 a (GS-7, S261): at 0.35 the peak over two passes was -0.774 dBFS (Maple Leaf) and
# +2.394 dBFS (Entertainer: accents and fz on f), hence 0.33 and 0.23
RAG_VOLUME = {"maple_leaf_rag": 0.33, "the_entertainer": 0.23}
RAG_GAIN_DB = 0.0
RAG_LIMITER = True


def rag_demo(data, pickup_bar, title, name):
    ending = max(data.BARS)
    bars = {t: {**v, "ped": v["ped"] or ("schluss" if t == ending else "rag")} for t, v in data.BARS.items()}
    piece = Piece(bars, rag_set(pickup_bar))
    notes = piece.notes()
    loop_bars = math.ceil(max(n[0] + n[1] for n in notes) / (4 * RAG_BEATS))
    pattern_ = {
        "name": "Piano", "kind": "instrument", "bars": loop_bars, "instrument": "honky_tonk_piano", "volume": 0.8,
        "pan": 0.0, "mute": False, "notes": notes, "voices": ["Right hand", "Left hand"],
        "lanes": lane_list(piece.pedal()),
    }
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": data.TEMPO, "beatsPerBar": RAG_BEATS, "stepsPerBeat": 4,
        "swing": 0.0, "volume": RAG_VOLUME[name], "limiter": RAG_LIMITER, "tempo": piece.tempo(data.TEMPO),
        "tags": {"title": title, "artist": "Scott Joplin", "genre": "Ragtime"},
        "patterns": [pattern_],
        "channels": [{"name": "Piano", "enabled": True, "clips": [{"pattern": "Piano", "start": 0, "repeat": 1}],
                      "gain": RAG_GAIN_DB}],
    }


def maple_leaf_rag_demo():
    """*Maple Leaf Rag* (Stark 1899), eighth-note pickup (step 6 of bar 0), ♩ = 122 according to GS9-2 a."""
    return rag_demo(maple_leaf_rag, 6, "Maple Leaf Rag", "maple_leaf_rag")


def entertainer_demo():
    """*The Entertainer* (Stark 1902), without pickup, ♩ = 106 according to GS9-2 a; *Repeat 8va* in the data."""
    return rag_demo(the_entertainer, 0, "The Entertainer", "the_entertainer")


# GS-4 (S262): Tárrega, *Capricho árabe*, on `classical_guitar_6d` (GS-4-1 a). The data in sixteenths, the loop
# with 16 steps per beat (single and double grace notes on steps of their own, otherwise the planning merges them with
# the main note into one stroke and the slur is lost); 8 beats per loop bar (two 4/4 bars), a
# pattern has at most 64 bars. The introduction (bars 1–12) in 3/4: `bars` 3/4 of a 4/4 bar, the free run in
# bar 11 a whole one. Strings without a circled number in the barré taken from the hand position (CA1 a: the planning
# placed 236 of 334 differently). Tempo according to CA2-1 a (S263): no printed number (Orfeo Tracio 2087 only
# "Andantino."), the middle of the recordings by the pupils Fortea (≈ 87, one 78 rpm side) and Robledo (≈ 56, with fermatas
# and silence) as the mean over 281 quarters
# (report 50, `docs/modellierung/gezupfte-saite/recherche/2026-12-11_S263_tarrega_tempo_werkbank.md`); to be submitted again
# if IMSLP #24145 or #266946 carry a metronome number (CA2-2 a).
CAPRICHO_BEATS = 8
CAPRICHO_FINE = 4
CAPRICHO_TEMPO = 72  # CA2-1 a
# CA3 a (S262): the distances of the Iowa guitar (GS7-4 a) divided by the factor of the guitar model in D, 0.705 LU
# per dB (median over eight placements, measurement case `LUMIVIZ_CA3_MEASUREMENT`); accent and hairpin 4 dB / 0.705
STEPS_GUITAR = {"ppp": -23.8, "pp": -20.0, "p": -14.9, "mp": -11.1, "mf": -7.4, "f": -3.7, "ff": 0}
CAPRICHO_SET = PieceSet(bar=16, pickup_bar=0, levels=STEPS_GUITAR, default_value="mf", voices={"o": 1, "m": 2, "u": 3},
                     accent_db=5.7, gabel_db=5.7, strings_written=("E5", "B4", "G4", "D4", "A3", "D3"),
                     octaves_lower=1, fineness=CAPRICHO_FINE, string_from_barre=True)
# Level according to LV1 a (S262): at 0.5 the peak over two passes was -11.225 dBFS; the volume only goes
# up to 1 (-5.2 dBFS), the fader carries the rest; S263 at ♩ = 72 with 3.9 dB -2.032 dBFS, hence 4.8 dB
CAPRICHO_VOLUME = 1.0
CAPRICHO_GAIN_DB = 4.8
CAPRICHO_LIMITER = True


def capricho_arabe_demo():
    """*Capricho árabe* (Antich y Tena, A. y T. 357), 73 bars without repeats; tempo fixed (CA2-1 a), the
    tempo marks (acel., rit., a tempo, fermatas) are in `anm` for the tempo lane (TP1 a)."""
    bars = {}
    for t, v in capricho_arabe.BARS.items():
        bar = dict(v)
        if t <= 12:  # introduction in 3/4
            bar["bars"] = bar.get("bars", 1) * 3 / 4
        bars[t] = bar
    piece = Piece(bars, CAPRICHO_SET)
    notes = piece.notes()
    loop_bars = math.ceil(max(n[0] + n[1] for n in notes) / (CAPRICHO_BEATS * 4 * CAPRICHO_FINE))
    pattern_ = {
        "name": "Guitar", "kind": "instrument", "bars": loop_bars, "instrument": "classical_guitar_6d", "volume": 0.8,
        "pan": 0.0, "mute": False, "notes": notes, "voices": ["Melody", "Middle", "Bass"], "lanes": lane_list(),
    }
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": CAPRICHO_TEMPO, "beatsPerBar": CAPRICHO_BEATS,
        "tempo": piece.tempo(CAPRICHO_TEMPO),
        "stepsPerBeat": 4 * CAPRICHO_FINE, "swing": 0.0, "volume": CAPRICHO_VOLUME, "limiter": CAPRICHO_LIMITER,
        "tags": {"title": "Capricho árabe", "artist": "Francisco Tárrega", "genre": "Classical"},
        "patterns": [pattern_],
        "channels": [{"name": "Guitar", "enabled": True, "clips": [{"pattern": "Guitar", "start": 0, "repeat": 1}],
                      "gain": CAPRICHO_GAIN_DB}],
    }


# CH3 a / ET1 a (S263–S264): Chopin, Etude Op. 10 No. 4, on `grand_piano` — data `etude_op10_4.py` (B&H 1880, one agent
# per page, merged in S264). Presto 𝅗𝅥 = 88, that is ♩ = 176 (CH2 a: no tempo change); 8 beats per loop bar
# (two 4/4 bars), a pattern has at most 64 bars. Pickup of a quarter (step 12 of bar 0). Dynamics from the
# table of the grand piano (DY2 a), fff like ff (0 dB is the upper limit); sf as an accent. Pedal only where the edition
# sets it (Ped. in bar 79 up to the star after the end, N3 a).
ETUDE_BEATS = 8
ETUDE_TEMPO = 176
ETUDE_SET = PieceSet(bar=16, pickup_bar=12, levels={**NOCTURNE_STEPS, "fff": 0}, default_value="f", voices={"rh": 1, "lh": 2},
                  accent_db=NOCTURNE_ACCENT_DB, gabel_db=4.0)
# Level according to LV1 a (S264): at 0.35 the peak over two passes was +3.248 dBFS, so at 0.2133 -1.05 dBFS
ETUDE_VOLUME = 0.2165  # LV1 a (S310, grand piano of 31i-6): at 0.2133 the peak was -1.182 dBFS
ETUDE_GAIN_DB = 0.0
ETUDE_LIMITER = True


def etude_op10_4_demo():
    """Etude Op. 10 No. 4 (B&H 1880), 82 bars and a pickup without repeats; tempo fixed."""
    piece = Piece(etude_op10_4.BARS, ETUDE_SET)
    notes = piece.notes()
    loop_bars = math.ceil(max(n[0] + n[1] for n in notes) / (4 * ETUDE_BEATS))
    pattern_ = {
        "name": "Piano", "kind": "instrument", "bars": loop_bars, "instrument": "grand_piano", "volume": 0.8,
        "pan": 0.0, "mute": False, "notes": notes, "voices": ["Right hand", "Left hand"],
        "lanes": lane_list(piece.pedal()),
    }
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": ETUDE_TEMPO, "beatsPerBar": ETUDE_BEATS, "stepsPerBeat": 4,
        "tempo": piece.tempo(ETUDE_TEMPO),
        "swing": 0.0, "volume": ETUDE_VOLUME, "limiter": ETUDE_LIMITER,
        "tags": {"title": "Étude Op. 10 No. 4", "artist": "Frédéric Chopin", "genre": "Classical"},
        "patterns": [pattern_],
        "channels": [{"name": "Piano", "enabled": True, "clips": [{"pattern": "Piano", "start": 0, "repeat": 1}],
                      "gain": ETUDE_GAIN_DB}],
    }


# GS-6 (S263–S264): Tanburi Büyük Osmân Bey, Nihâvend Peşrev (Devr-i kebîr), on `oud` — data `nihavend_pesrev.py`
# (CMO1-I/11.54, CC BY-SA 4.0; the loop is under the same licence, GS8 a). Like the Touchia: the melody an octave
# lower (written an octave higher than played), table of the oud (GS7-4-1 a), default f (the edition has no
# dynamics); the sequence of the hânes with repeats written out (`SEQUENCE`, 128 score bars = 32 cycles). One
# loop bar = one cycle of the usûl: 14 half notes, 8 sixteenths per half note (the edition counts "14, 1 = 𝅗𝅥"). Usûl after
# the line of the edition (`USUL`) in every cycle: düm on the conga (center), tek on the bongo (rim) — PS2-1 a (S264, by
# ear: probe 4 like the Touchia, GS5-1 a).
PESREV_BEATS = 14
# PS1-1 a (S264): ♩ = 80 after Rauf Yekta 1922 (Lavignac, Encyclopédie I/5, p. 3049: Péchrev in Devr-i kebîr, 2e forme,
# 14/2, "(𝅗𝅥 = 40)"), transferred — no number for this piece itself; Yekta's usûl line agrees in the
# main beats with `USUL` (report 51 of the Werkbank)
PESREV_TEMPO = 40  # half notes per minute
PESREV_SET = PieceSet(bar=32, pickup_bar=0, levels=STEPS_OUD, default_value="f", voices={"rh": 1}, accent_db=5.4, gabel_db=5.4)
PESREV_DUEM, PESREV_TEK = 0.8, 0.55
# Level according to LV1 a (S264): at 0.5 the peak over two passes was -1.170 dBFS, so at 0.5069 -1.05 dBFS
PESREV_VOLUME = 0.5069
PESREV_GAIN_DB = 0.0
PESREV_LIMITER = True


def nihavend_pesrev_demo():
    """*Nihâvend Peşrev* (CMO1-I/11.54), four hânes with teslîm, each repeated with first and second ending."""
    bars = {}
    for i, k in enumerate(nihavend_pesrev.SEQUENCE, start=1):
        bar = dict(nihavend_pesrev.BARS[k])
        bar["8va"] = {"rh": -1}
        bars[i] = bar
    piece = Piece(bars, PESREV_SET)
    notes = piece.notes()
    steps = round(piece.end)
    round_trip = nihavend_pesrev.CYCLE
    assert steps % round_trip == 0, f"die Folge geht nicht in Umlaeufen auf: {steps}"
    round_trips = steps // round_trip
    duem, tek = [0.0] * steps, [0.0] * steps
    for u in range(round_trips):
        for s in nihavend_pesrev.USUL["duem"]:
            duem[u * round_trip + s] = PESREV_DUEM
        for s in nihavend_pesrev.USUL["tek"]:
            tek[u * round_trip + s] = PESREV_TEK

    def lane(name, instrument, note, strike, volume_m3):
        return {"name": name, "sound": "", "volume": volume_m3, "pan": 0.0, "mute": False, "instrument": instrument,
                "note": note, "length": 1000, "coreTracks": {"stroke": strike}}

    oud = {"name": "Oud", "kind": "instrument", "bars": round_trips, "instrument": "oud", "volume": 0.8, "pan": 0.0,
           "mute": False, "notes": notes, "voices": ["Melody"], "lanes": lane_list()}
    drum = {"name": "Drums", "kind": "drumkit", "bars": round_trips,
               "tracks": [lane("Duem", "conga", 63, 1, 0.638), lane("Tek", "bongo", 60, 2, 0.637)], "rows": [duem, tek]}
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": PESREV_TEMPO, "beatsPerBar": PESREV_BEATS, "stepsPerBeat": 8,
        "swing": 0.0, "volume": PESREV_VOLUME, "limiter": PESREV_LIMITER,
        "tags": {"title": "Nihâvend Peşrev", "artist": "Tanburi Büyük Osmân Bey", "genre": "World"},
        "patterns": [oud, drum],
        "channels": [{"name": "Oud", "enabled": True, "clips": [{"pattern": "Oud", "start": 0, "repeat": 1}],
                      "gain": PESREV_GAIN_DB},
                     {"name": "Drums", "enabled": True, "clips": [{"pattern": "Drums", "start": 0, "repeat": 1}],
                      "gain": PESREV_GAIN_DB}],
    }


# CH5 a / CH6 a (S264): Chopin, Préludes Op. 28 No. 4 and No. 15, on `grand_piano` — data `chopin_preludes.py`
# (complete edition B&H volume VI, checked against the first edition of 1839). Both in a steady tempo: *stretto*, *smorz.*,
# *slentando*, *ritenuto* and fermatas are under `anm` for the tempo lane (TP1 a). Tempo provisionally ♩ = 50 (No. 4,
# quarter in alla breve) and ♩ = 60 (No. 15), sourced by job 52 of the Werkbank (CH6 a). Table of the grand piano (DY2 a),
# default p, sf as an accent; pedal according to the edition (N3 a). 8 beats per loop bar (two bars).
PRELUDE_BEATS = 8
PRELUDE_TEMPO = {4: 59, 15: 75}  # CH6-1 a, CH6-2 a (S265): after Cortot, report 52
PRELUDE_PICKUP_BAR = {4: 12, 15: 0}
# Level according to LV1 a (S264): at 0.35 the peak over two passes was -9.151 (No. 4) and -6.514 dBFS (No. 15),
# hence 0.8894 and 0.6565 for -1.05 dBFS (at ♩ = 50 / 60). Measured again in S265 at ♩ = 59 / 75 with 0.8894 / 0.6565:
# +0.416 and -0.635 dBFS, hence 0.7513 and 0.6259 for -1.05 dBFS. SPT-6a (S267): No. 15 with the tempo lane (middle part
# ♩ = 87) at 0.6259 -1.496 dBFS, hence 0.6588; Maple Leaf with the lane at 0.33 -1.249 dBFS (stays, two digits).
# SPT-6b (S267): No. 4 with the agogics at 0.7513 -0.247 dBFS, hence 0.6849; No. 15 stays (-1.051).
# MS1-3 a (S302, 31e-2 sympathetic resonance): No. 15 at 0.6588 -0.43 dBFS, hence 0.6131.
# S310 (grand piano of 31i-6): No. 4 at 0.6849 -2.926 dBFS, No. 15 at 0.6131 -2.229 dBFS, hence 0.85 and 0.7022.
PRELUDE_VOLUME = {4: 0.85, 15: 0.7022}
PRELUDE_GAIN_DB = 0.0
PRELUDE_LIMITER = True


def prelude_demo(nr, bars, title):
    set_ = PieceSet(bar=16, pickup_bar=PRELUDE_PICKUP_BAR[nr], levels={**NOCTURNE_STEPS, "fff": 0}, default_value="p",
                voices={"rh": 1, "lh": 2}, accent_db=NOCTURNE_ACCENT_DB, gabel_db=4.0)
    piece = Piece(bars, set_)
    notes = piece.notes()
    loop_bars = math.ceil(max(n[0] + n[1] for n in notes) / (4 * PRELUDE_BEATS))
    pattern_ = {
        "name": "Piano", "kind": "instrument", "bars": loop_bars, "instrument": "grand_piano", "volume": 0.8,
        "pan": 0.0, "mute": False, "notes": notes, "voices": ["Right hand", "Left hand"],
        "lanes": lane_list(piece.pedal()),
    }
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": PRELUDE_TEMPO[nr], "beatsPerBar": PRELUDE_BEATS,
        "stepsPerBeat": 4, "swing": 0.0, "volume": PRELUDE_VOLUME[nr], "limiter": PRELUDE_LIMITER,
        "tempo": piece.tempo(PRELUDE_TEMPO[nr]),
        "tags": {"title": title, "artist": "Frédéric Chopin", "genre": "Classical"},
        "patterns": [pattern_],
        "channels": [{"name": "Piano", "enabled": True, "clips": [{"pattern": "Piano", "start": 0, "repeat": 1}],
                      "gain": PRELUDE_GAIN_DB}],
    }


def prelude_op28_4_demo():
    """Prélude in E minor Op. 28 No. 4 (Largo), 25 bars and a pickup."""
    return prelude_demo(4, chopin_preludes.BARS_4, "Prélude Op. 28 No. 4")


def prelude_op28_15_demo():
    """Prélude in D flat major Op. 28 No. 15 (Sostenuto)."""
    return prelude_demo(15, chopin_preludes.BARS_15, "Prélude Op. 28 No. 15")


# BA1 a / BA2 a (S268): Chopin, Nocturne in C sharp minor (Lento con gran espressione, op. posth.), on `grand_piano` — data
# `nocturne_cis_moll.py` (Benicke 1875). Tempo ♩ = 61 (S302, BA4 a): median of three recordings over bars 5–20 (56.5 /
# 61.0 / 68.7; report 54 with a cross-check), no printed number found; the edition carries only "Lento con gran
# espressione", the tempo words (poco piu mosso, rallent., Adagio, a tempo, rall.) and fermatas are under `tempo` for the
# tempo lane. Table of the grand piano (DY2 a), default p, accent like the nocturne; pedal according to the edition (N3 a,
# printed only in bars 5, 6, 21). Bars 33–43 in 3/4 take 0.75 score bars each (`bars`). 8 beats per loop bar like the
# préludes.
NOCTURNE_CIS_TEMPO = 61  # measured (S302)
NOCTURNE_C_SHARP_VOLUME = 0.5381  # LV1 a (S310, grand piano of 31i-6): at 0.6105 the peak was +0.045 dBFS
NOCTURNE_CIS_GAIN_DB = 0.0
NOCTURNE_CIS_LIMITER = True


def nocturne_cis_moll_demo():
    """Nocturne in C sharp minor op. posth. (Lento con gran espressione), 64 bars."""
    set_ = PieceSet(bar=16, pickup_bar=0, levels={**NOCTURNE_STEPS, "fff": 0}, default_value="p",
                voices={"rh": 1, "lh": 2}, accent_db=NOCTURNE_ACCENT_DB, gabel_db=4.0)
    piece = Piece(nocturne_cis_moll.BARS, set_)
    notes = piece.notes()
    loop_bars = math.ceil(max(n[0] + n[1] for n in notes) / (4 * PRELUDE_BEATS))
    pattern_ = {
        "name": "Piano", "kind": "instrument", "bars": loop_bars, "instrument": "grand_piano", "volume": 0.8,
        "pan": 0.0, "mute": False, "notes": notes, "voices": ["Right hand", "Left hand"],
        "lanes": lane_list(piece.pedal()),
    }
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": NOCTURNE_CIS_TEMPO, "beatsPerBar": PRELUDE_BEATS,
        "stepsPerBeat": 4, "swing": 0.0, "volume": NOCTURNE_C_SHARP_VOLUME, "limiter": NOCTURNE_CIS_LIMITER,
        "tempo": piece.tempo(NOCTURNE_CIS_TEMPO),
        "tags": {"title": "Nocturne in C-sharp minor, Op. posth.", "artist": "Frédéric Chopin", "genre": "Classical"},
        "patterns": [pattern_],
        "channels": [{"name": "Piano", "enabled": True, "clips": [{"pattern": "Piano", "start": 0, "repeat": 1}],
                      "gain": NOCTURNE_CIS_GAIN_DB}],
    }


# BA1 a / BA2 a / BA3 a (S268): Chopin, Ballade No. 1 in G minor Op. 23, on `grand_piano` — data `ballade_op23.py`
# (complete edition B&H 1878, after the first edition of 1836 where the scan is coarse). Tempo per section measured on three
# recordings (S302, BA4 a: report 54 with a cross-check), as a tempo lane from `bpm` in the data, the field BPM is the
# Largo; Largo, Moderato, meno mosso, animato, Presto con fuoco and the other words are under `tempo` for the tempo
# lane. Table of the grand piano (DY2 a), default p, fff like ff; pedal according to the edition (N3 a). 6/4 bars take
# 1.5 score bars (`bars`); 12 beats per loop bar.
BALLADE_TEMPO = 57  # Largo, measured (S302)
BALLADE_BEATS = 12
BALLADE_VOLUME = 0.1972  # LV1 a (S310, grand piano of 31i-6): at 0.2091 the peak was -0.544 dBFS
BALLADE_GAIN_DB = 0.0
BALLADE_LIMITER = True


def ballade_op23_demo():
    """Ballade No. 1 in G minor Op. 23, 264 bars."""
    set_ = PieceSet(bar=16, pickup_bar=0, levels={**NOCTURNE_STEPS, "fff": 0}, default_value="p",
                voices={"rh": 1, "lh": 2}, accent_db=NOCTURNE_ACCENT_DB, gabel_db=4.0)
    piece = Piece(ballade_op23.BARS, set_)
    notes = piece.notes()
    loop_bars = math.ceil(max(n[0] + n[1] for n in notes) / (4 * BALLADE_BEATS))
    pattern_ = {
        "name": "Piano", "kind": "instrument", "bars": loop_bars, "instrument": "grand_piano", "volume": 0.8,
        "pan": 0.0, "mute": False, "notes": notes, "voices": ["Right hand", "Left hand"],
        "lanes": lane_list(piece.pedal()),
    }
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": BALLADE_TEMPO, "beatsPerBar": BALLADE_BEATS,
        "stepsPerBeat": 4, "swing": 0.0, "volume": BALLADE_VOLUME, "limiter": BALLADE_LIMITER,
        "tempo": piece.tempo(BALLADE_TEMPO),
        "tags": {"title": "Ballade No. 1 in G minor, Op. 23", "artist": "Frédéric Chopin", "genre": "Classical"},
        "patterns": [pattern_],
        "channels": [{"name": "Piano", "enabled": True, "clips": [{"pattern": "Piano", "start": 0, "repeat": 1}],
                      "gain": BALLADE_GAIN_DB}],
    }


# 34m-10b (S276, GSB3 a, G1 a, G2 a): Guilmant, *Morceau symphonique* op. 88, trombone and piano — data
# `guilmant_morceau_op88.py` (Durand 1902). The trombone on `trombone` with the dynamics table per key according to DT2 a:
# pp and mf from the Iowa recording of 1997 relative to ff at the same key, averaged over five neighboring keys, p and f in
# the middle (writer and measurement `docs/modellierung/lippe-rohr/proben/2026-12-15_S276_dynamiktafel_posaune.py`,
# `…_iowa_posaune_pp_mf_ff.md`); in brass the velocity level is the level of the sustained tone (BD1 a–BD3 a). The piano on
# `grand_piano` with the table of the grand piano (DY2 a), pedal as printed (N3 a). Tempo from `TEMPO` of the data as a
# tempo lane (♩ = 63 / 104); fermatas and cadenza are in `anm`. 16 beats per loop bar (four 4/4 bars), the
# 3/4 bars take 0.75 score bars.
STEPS_TROMBONE = {
    34: {"pp": -20.2, "p": -14.8, "mf": -9.4, "f": -4.7, "ff": 0.0},
    41: {"pp": -20.6, "p": -14.8, "mf": -9.1, "f": -4.5, "ff": 0.0},
    42: {"pp": -21.1, "p": -15.1, "mf": -9.2, "f": -4.6, "ff": 0.0},
    43: {"pp": -21.9, "p": -15.4, "mf": -9.0, "f": -4.5, "ff": 0.0},
    44: {"pp": -21.9, "p": -15.4, "mf": -8.8, "f": -4.4, "ff": 0.0},
    45: {"pp": -21.7, "p": -15.2, "mf": -8.8, "f": -4.4, "ff": 0.0},
    46: {"pp": -21.8, "p": -15.3, "mf": -8.7, "f": -4.4, "ff": 0.0},
    47: {"pp": -21.3, "p": -15.0, "mf": -8.7, "f": -4.3, "ff": 0.0},
    48: {"pp": -21.5, "p": -15.1, "mf": -8.7, "f": -4.4, "ff": 0.0},
    49: {"pp": -22.4, "p": -15.7, "mf": -9.1, "f": -4.6, "ff": 0.0},
    50: {"pp": -22.9, "p": -16.2, "mf": -9.5, "f": -4.7, "ff": 0.0},
    51: {"pp": -23.2, "p": -16.5, "mf": -9.8, "f": -4.9, "ff": 0.0},
    52: {"pp": -23.5, "p": -16.8, "mf": -10.0, "f": -5.0, "ff": 0.0},
    53: {"pp": -23.6, "p": -16.7, "mf": -9.9, "f": -4.9, "ff": 0.0},
    54: {"pp": -23.7, "p": -16.8, "mf": -10.0, "f": -5.0, "ff": 0.0},
    55: {"pp": -24.0, "p": -17.0, "mf": -10.0, "f": -5.0, "ff": 0.0},
    56: {"pp": -24.2, "p": -17.0, "mf": -9.9, "f": -5.0, "ff": 0.0},
    57: {"pp": -24.7, "p": -17.1, "mf": -9.5, "f": -4.8, "ff": 0.0},
    58: {"pp": -24.3, "p": -16.8, "mf": -9.2, "f": -4.6, "ff": 0.0},
    59: {"pp": -24.3, "p": -16.6, "mf": -8.9, "f": -4.4, "ff": 0.0},
    60: {"pp": -24.2, "p": -16.5, "mf": -8.8, "f": -4.4, "ff": 0.0},
    61: {"pp": -23.8, "p": -16.2, "mf": -8.7, "f": -4.3, "ff": 0.0},
    62: {"pp": -23.9, "p": -16.4, "mf": -8.8, "f": -4.4, "ff": 0.0},
    63: {"pp": -23.4, "p": -16.2, "mf": -8.9, "f": -4.5, "ff": 0.0},
    64: {"pp": -22.3, "p": -15.4, "mf": -8.6, "f": -4.3, "ff": 0.0},
    65: {"pp": -21.1, "p": -14.7, "mf": -8.4, "f": -4.2, "ff": 0.0},
    66: {"pp": -20.3, "p": -14.2, "mf": -8.2, "f": -4.1, "ff": 0.0},
    67: {"pp": -19.0, "p": -13.4, "mf": -7.7, "f": -3.9, "ff": 0.0},
    68: {"pp": -18.5, "p": -13.0, "mf": -7.6, "f": -3.8, "ff": 0.0},
    69: {"pp": -18.0, "p": -12.7, "mf": -7.4, "f": -3.7, "ff": 0.0},
    70: {"pp": -17.6, "p": -12.4, "mf": -7.2, "f": -3.6, "ff": 0.0},
    71: {"pp": -17.4, "p": -12.3, "mf": -7.1, "f": -3.6, "ff": 0.0},
    72: {"pp": -17.1, "p": -12.1, "mf": -7.2, "f": -3.6, "ff": 0.0},
    73: {"pp": -17.1, "p": -12.1, "mf": -7.2, "f": -3.6, "ff": 0.0},
    74: {"pp": -17.1, "p": -12.1, "mf": -7.2, "f": -3.6, "ff": 0.0},
}
# Agogics according to AG4 a / AG6 a (table for pieces without a measurement), as ♩ values because the Guilmant changes
# between 63 and 104 (`agogik` refers to the field BPM of the loop): fermata over a note duration × 1.28, over a rest
# no stretch; *Rall.* ramp to 0.60 (q = 3). Bar 36 *Rall.* over the last four quarters of the cadenza (placed in the print
# at the end of the cadenza), then a tempo; bars 107–108 *Rall.* (piano "Rall.", trombone bar 107) up to the end of 108,
# bar 109 in the tempo reached. *Con calma* (81/83), *Calmato* (97/104) and *Più mosso* (130) without a number stay in the
# basic tempo (AG5 a). Entries like `bpm` in `whole_piece.py`: (step, ♩) jump, (step, ♩, q) ramp up to here.
GUILMANT_AGOGICS = {
    36: [(0, 63 / 1.28), (8, 63), (63, 63)],
    37: [(0, 63 * 0.6, 3), (0, 63)],
    38: [(0, 63 / 1.28), (12, 63)],
    107: [(0, 104)],
    109: [(0, 104 * 0.6, 3), (8, 104 * 0.6 / 1.28)],
    119: [(0, 63 / 1.28)],
    159: [(0, 104 / 1.28)],
}
GUILMANT_BEATS = 16
# GL1 a (S276): in the piece both tables (trombone DT2 a, piano DY2 a) and the accent of the piano times 0.5, the trombone
# +14 dB in the channel. Computed (`docs/modellierung/lippe-rohr/proben/2026-12-15_S276_guilmant_lautheit.md`): with the
# full tables LRA 21.8 LU and the trombone in the median 10.9 dB below the piano; this way LRA 14.9 LU, the trombone 3.8
# dB above.
GUILMANT_DYNAMICS = 0.5
# S293 (34m-10g-3): with algorithm version 4 and +14 dB the trombone was only +1.7 dB above the piano in the median; +16
# dB holds GL1 a (+3.7)
GUILMANT_TROMBONE_DB = 16.0
# LV1 a (S276): at 0.5 the peak over two passes was +4.109 dBFS, so at 0.2714 it is -1.2 dBFS; S277
# (34m-10c, algorithm version 3: the trombone in ff louder at the high keys) at 0.2714 −0.161 dBFS, at 0.2408 −1.2 dBFS;
# S293 (34m-10g-3, algorithm version 4, trombone +16 dB) at 0.2408 +0.592 dBFS, at 0.1959 −1.2 dBFS; S302 (MS1-3 a, 31e-2
# sympathetic resonance) at 0.1959 −0.23 dBFS, at 0.1782 −1.05 dBFS
GUILMANT_VOLUME = 0.2106  # LV1 a (S310, grand piano of 31i-6): at 0.1782 the peak was -2.502 dBFS
GUILMANT_GAIN_DB = 0.0
GUILMANT_LIMITER = True


def piano_pedal(ped, bottom):
    """"Ped." / "*" of a bar as pedal points (start, 1|0); `bottom`: the pedal is down from the bar before. A
    "Ped." with the pedal down is a change: up at the mark, down again a quarter step later.
    Returns the points and whether the pedal is down at the end."""
    points = []
    for step, character in sorted(ped, key=lambda p: p[0]):
        if character == "Ped.":
            points += [(step, 0), (step + 0.25, 1)] if bottom else [(step, 1)]
            bottom = True
        elif character == "*":
            points.append((step, 0))
            bottom = False
    return points, bottom


def guilmant_demo():
    """Morceau symphonique op. 88, 159 bars, trombone and piano."""
    tempo = guilmant_morceau_op88.TEMPO
    trombone_bars = {t: {**v, "bpm": ([(0, tempo[t])] if t in tempo else []) + GUILMANT_AGOGICS.get(t, [])}
                     for t, v in guilmant_morceau_op88.BARS.items()}
    # the pedal of a bar depends on the pedal before it (a "Ped." with the pedal down is a change)
    piano_bars, bottom = {}, False
    for t, v in sorted(guilmant_morceau_op88.PIANO.items()):
        points, bottom = piano_pedal(v.get("ped", []), bottom)
        piano_bars[t] = {**v, "bars": guilmant_morceau_op88.BARS[t]["bars"], "ped": points}
    f = GUILMANT_DYNAMICS
    trombone_table = {t: {z: db * f for z, db in v.items()} for t, v in STEPS_TROMBONE.items()}
    trombone = Piece(trombone_bars, PieceSet(bar=16, pickup_bar=0, levels=trombone_table[60], default_value="p", voices={"tb": 1},
                                         steps_per_key=trombone_table, slur_at="tb"))
    keyboard = Piece(piano_bars, PieceSet(bar=16, pickup_bar=0, levels={z: db * f for z, db in NOCTURNE_STEPS.items()},
                                         default_value="p", voices={"rh": 1, "rh2": 2, "lh": 3, "lh2": 4},
                                         accent_db=NOCTURNE_ACCENT_DB * f))
    notes_p, notes_k = trombone.notes(), keyboard.notes()
    bars = math.ceil(max(n[0] + n[1] for n in notes_p + notes_k) / (4 * GUILMANT_BEATS))
    pattern_p = {"name": "Trombone", "kind": "instrument", "bars": bars, "instrument": "trombone", "volume": 0.8,
                "pan": -0.15, "mute": False, "notes": notes_p, "voices": ["Trombone"], "lanes": lane_list(), "lungs": lungs(f)}
    pattern_k = {"name": "Piano", "kind": "instrument", "bars": bars, "instrument": "grand_piano", "volume": 0.8,
                "pan": 0.1, "mute": False, "notes": notes_k,
                "voices": ["Right hand", "Right hand 2", "Left hand", "Left hand 2"], "lanes": lane_list(keyboard.pedal())}
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": guilmant_morceau_op88.TEMPO[1], "beatsPerBar": GUILMANT_BEATS,
        "stepsPerBeat": 4, "swing": 0.0, "volume": GUILMANT_VOLUME, "limiter": GUILMANT_LIMITER,
        "tempo": trombone.tempo(guilmant_morceau_op88.TEMPO[1]),
        "tags": {"title": "Morceau symphonique, Op. 88", "artist": "Alexandre Guilmant", "genre": "Classical"},
        "patterns": [pattern_p, pattern_k],
        "channels": [{"name": n, "enabled": True, "clips": [{"pattern": n, "start": 0, "repeat": 1}],
                      "gain": GUILMANT_GAIN_DB + (GUILMANT_TROMBONE_DB if n == "Trombone" else 0.0)}
                     for n in ("Trombone", "Piano")],
    }


# 34m-10b (S276, GSB2 a, AR1 a–AR3-1 a): Arban, *Fantaisie brillante*, cornet and piano — data
# `arban_fantaisie_brillante.py` (Richault 1861; the part at sounding pitch, `FORM` with all Fin / D.C. / al Coda). The
# cornet on `trumpet` with the dynamics table per key according to AR3-1 a: the distance pp–ff per key from the TU
# trumpet (Weinzierl et al.; the Iowa trumpet is no use, mf = ff), averaged over five neighboring keys, mf at 0.61 of
# the way pp -> ff as on the Iowa trombone, p and f in the middle (writer and measurement
# `docs/modellierung/lippe-rohr/proben/2026-12-15_S276_dynamiktafel_trompete.py`, `…_trompete_dynamik.md`).
STEPS_TRUMPET = {
    54: {"pp": -25.6, "p": -17.8, "mf": -10.0, "f": -5.0, "ff": 0.0},
    55: {"pp": -24.5, "p": -17.0, "mf": -9.6, "f": -4.8, "ff": 0.0},
    56: {"pp": -24.0, "p": -16.7, "mf": -9.4, "f": -4.7, "ff": 0.0},
    57: {"pp": -22.9, "p": -15.9, "mf": -8.9, "f": -4.5, "ff": 0.0},
    58: {"pp": -22.7, "p": -15.8, "mf": -8.9, "f": -4.4, "ff": 0.0},
    59: {"pp": -22.2, "p": -15.4, "mf": -8.7, "f": -4.3, "ff": 0.0},
    60: {"pp": -22.8, "p": -15.9, "mf": -8.9, "f": -4.5, "ff": 0.0},
    61: {"pp": -24.1, "p": -16.7, "mf": -9.4, "f": -4.7, "ff": 0.0},
    62: {"pp": -24.6, "p": -17.1, "mf": -9.6, "f": -4.8, "ff": 0.0},
    63: {"pp": -26.0, "p": -18.1, "mf": -10.1, "f": -5.1, "ff": 0.0},
    64: {"pp": -26.6, "p": -18.5, "mf": -10.4, "f": -5.2, "ff": 0.0},
    65: {"pp": -26.8, "p": -18.6, "mf": -10.5, "f": -5.2, "ff": 0.0},
    66: {"pp": -26.1, "p": -18.1, "mf": -10.2, "f": -5.1, "ff": 0.0},
    67: {"pp": -25.5, "p": -17.7, "mf": -9.9, "f": -5.0, "ff": 0.0},
    68: {"pp": -25.2, "p": -17.5, "mf": -9.8, "f": -4.9, "ff": 0.0},
    69: {"pp": -24.8, "p": -17.2, "mf": -9.7, "f": -4.8, "ff": 0.0},
    70: {"pp": -24.5, "p": -17.0, "mf": -9.6, "f": -4.8, "ff": 0.0},
    71: {"pp": -24.3, "p": -16.9, "mf": -9.5, "f": -4.7, "ff": 0.0},
    72: {"pp": -24.1, "p": -16.8, "mf": -9.4, "f": -4.7, "ff": 0.0},
    73: {"pp": -23.1, "p": -16.0, "mf": -9.0, "f": -4.5, "ff": 0.0},
    74: {"pp": -23.0, "p": -16.0, "mf": -9.0, "f": -4.5, "ff": 0.0},
    75: {"pp": -22.7, "p": -15.8, "mf": -8.8, "f": -4.4, "ff": 0.0},
    76: {"pp": -22.5, "p": -15.7, "mf": -8.8, "f": -4.4, "ff": 0.0},
    77: {"pp": -21.6, "p": -15.0, "mf": -8.4, "f": -4.2, "ff": 0.0},
    78: {"pp": -20.7, "p": -14.4, "mf": -8.1, "f": -4.0, "ff": 0.0},
    79: {"pp": -18.8, "p": -13.0, "mf": -7.3, "f": -3.7, "ff": 0.0},
    80: {"pp": -17.2, "p": -11.9, "mf": -6.7, "f": -3.3, "ff": 0.0},
    81: {"pp": -15.8, "p": -11.0, "mf": -6.2, "f": -3.1, "ff": 0.0},
    82: {"pp": -15.3, "p": -10.6, "mf": -6.0, "f": -3.0, "ff": 0.0},
}
# Tempo per part according to AR2 a (`docs/modellierung/lippe-rohr/recherche/2026-12-15_S276_arban_tempo.md`: the first
# edition without a number, the numbers after the arrangement by Hunsberger for Marsalis, Alfred 2011): notated bar from
# which ♩ applies
ARBAN_TEMPO = {1: 120, 9: 96, 59: 104, 77: 108, 104: 112, 114: 156, 131: 112, 141: 96, 158: 120}
# *rall.* / *ritard.* (AG6 a): ramp to 0.60 (q = 3) over this many played bars from the notated one on, then the tempo
# of the part; the fermata of the final bar as duration × 1.28 (AG4 a)
ARBAN_RALL = {23: 1, 66: 2, 75: 2, 102: 2, 126: 1, 130: 1}
ARBAN_BEATS = 16
# AR4 a (S277): in the piece both tables (trumpet AR3-1 a, piano DY2 a) and the accent of the piano times 0.5, the
# trumpet +12 dB in the channel. Computed (`docs/modellierung/lippe-rohr/proben/2026-12-15_S277_arban_lautheit.md`): with
# channel 0 dB the trumpet was 7.7 dB below the piano in the median; this way 4.3 dB above (10 %: -4.4), LRA 10.5 LU — the
# balance of the Guilmant according to GL1 a (+3.8 / -3.5)
ARBAN_DYNAMICS = 0.5
ARBAN_TRUMPET_DB = 12.0
# LV1 a (S277): at 0.5 the peak over two passes was +6.472 dBFS, so at 0.2067 it is -1.2 dBFS
ARBAN_VOLUME = 0.196  # LV1 a (S310, grand piano of 31i-6): at 0.2067 the peak was -0.592 dBFS
ARBAN_LIMITER = True


def arban_tempo_bar(t):
    return ARBAN_TEMPO[max(k for k in ARBAN_TEMPO if k <= t)]


def arban_demo():
    """Fantaisie brillante, 162 notated bars, played according to `FORM` (193 bars), trumpet and piano."""
    data = arban_fantaisie_brillante
    form = data.FORM
    bpm = {i: [] for i in range(1, len(form) + 1)}
    for i, t in enumerate(form, start=1):
        tempo = arban_tempo_bar(t)
        if i == 1 or arban_tempo_bar(form[i - 2]) != tempo:
            bpm[i].append((0, tempo))
        if t in ARBAN_RALL:
            bpm[i].append((0, tempo))
            j = i + ARBAN_RALL[t]
            if j in bpm:
                bpm[j] = [(0, tempo * 0.6, 3), (0, arban_tempo_bar(form[j - 1]))] + bpm[j]
    bpm[len(form)].append((0, arban_tempo_bar(form[-1]) / 1.28))
    trumpet_bars, piano_bars, bottom = {}, {}, False
    for i, t in enumerate(form, start=1):
        trumpet_bars[i] = {**data.BARS[t], "bpm": bpm[i]}
        points, bottom = piano_pedal(data.PIANO[t].get("ped", []), bottom)
        piano_bars[i] = {**data.PIANO[t], "bars": data.BARS[t]["bars"], "ped": points}
    f = ARBAN_DYNAMICS
    parameter_table = {t: {z: db * f for z, db in v.items()} for t, v in STEPS_TRUMPET.items()}
    trumpet = Piece(trumpet_bars, PieceSet(bar=16, pickup_bar=0, levels=parameter_table[70], default_value="mf", voices={"tb": 1},
                                           steps_per_key=parameter_table, slur_at="tb"))
    keyboard = Piece(piano_bars, PieceSet(bar=16, pickup_bar=0, levels={z: db * f for z, db in NOCTURNE_STEPS.items()},
                                         default_value="mf", voices={"rh": 1, "rh2": 2, "lh": 3, "lh2": 4},
                                         accent_db=NOCTURNE_ACCENT_DB * f))
    notes_t, notes_k = trumpet.notes(), keyboard.notes()
    bars = math.ceil(max(n[0] + n[1] for n in notes_t + notes_k) / (4 * ARBAN_BEATS))
    pattern_t = {"name": "Trumpet", "kind": "instrument", "bars": bars, "instrument": "trumpet", "volume": 0.8,
                "pan": -0.15, "mute": False, "notes": notes_t, "voices": ["Trumpet"], "lanes": lane_list(), "lungs": lungs(f)}
    pattern_k = {"name": "Piano", "kind": "instrument", "bars": bars, "instrument": "grand_piano", "volume": 0.8,
                "pan": 0.1, "mute": False, "notes": notes_k,
                "voices": ["Right hand", "Right hand 2", "Left hand", "Left hand 2"], "lanes": lane_list(keyboard.pedal())}
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": ARBAN_TEMPO[1], "beatsPerBar": ARBAN_BEATS,
        "stepsPerBeat": 4, "swing": 0.0, "volume": ARBAN_VOLUME, "limiter": ARBAN_LIMITER,
        "tempo": trumpet.tempo(ARBAN_TEMPO[1]),
        "tags": {"title": "Fantaisie brillante", "artist": "Jean-Baptiste Arban", "genre": "Classical"},
        "patterns": [pattern_t, pattern_k],
        "channels": [{"name": n, "enabled": True, "clips": [{"pattern": n, "start": 0, "repeat": 1}],
                      "gain": ARBAN_TRUMPET_DB if n == "Trumpet" else 0.0}
                     for n in ("Trumpet", "Piano")],
    }


# 34m-10b (S277, GSB4 a, GSB4-1 a, KH1 a, KH2 a): *Kuehreihen der Appenzeller* No. 9 with Huber's accompaniment for
# guitar and piano — data `kuehreihen_appenzeller.py` (Bern 1826, in G major as printed). Everything a semitone
# lower (GSB4-1 a): guitar and piano in equal temperament, the guitar an octave more (it sounds below the notation); the
# vocal part tone by tone onto the natural tone of the same number of the alphorn in F# (LR10 a, LR19 a) — the fa (C5 / C#5)
# is the 11th, E5 the 13th natural tone; a tone outside aborts the writer.
KUEH_NATURAL_TONE = {62: 6, 67: 8, 69: 9, 71: 10, 72: 11, 73: 11, 74: 12, 76: 13, 77: 14, 78: 15, 79: 16}
ALPHORN_KEY = {6: 61, 7: 64, 8: 66, 9: 68, 10: 70, 11: 72, 12: 73, 13: 74, 14: 76, 15: 77, 16: 78}
# Tempo according to KH6 a (S278): ♩ = 76 throughout as an assumption — Huber prints no tempo and no change; Tarenne 1813
# (version "von 1750", Tobler 1903 p. 139) "Andante con moto"; no number sourced (research S277 / KH4 a, job 55
# of the Werkbank, `docs/modellierung/lippe-rohr/recherche/2026-12-15_S278_kuehreihen_tempo_werkbank.md`). The eighth
# stays the same across all time signatures. Fermata over a note: duration × 1.28
# (AG4 a).
KUEH_TEMPO = 76
KUEH_BEATS = 16  # Beats per bar of the loop (a pattern carries at most 64 bars; like Guilmant and Arban)
# No dynamics are printed: everything mf. The tables × 0.5 as in GL1 a / AR4 a; for the alphorn, which has no measured
# table, the mf of the trumpet (AR3-1 a, median of the keys −9.6 dB). KH3 a (S277): alphorn +12 dB, guitar and piano 0 dB
# (`docs/modellierung/lippe-rohr/proben/2026-12-15_S277_kuehreihen_lautheit.md`: alphorn − accompaniment +4.2 / +1.7 /
# +8.3 dB, the balance of GL1 a and AR4 a; guitar − piano −0.8 dB).
KUEH_DYNAMICS = 0.5
KUEH_ALPHORN_MF = -9.6
# S293 (34m-10g-3): with algorithm version 4 and +12 dB the alphorn was +5.8 dB above the accompaniment in the median;
# +10 dB holds KH3 a (+3.8)
KUEH_ALPHORN_DB = 10.0
KUEH_GUITAR_DB = 0.0
# LV1 a (S277): at 0.5 the peak over two passes was −2.350 dBFS, so at 0.5708 it is −1.2 dBFS; S279
# (34m-10d, fluctuation and noise of the alphorn, RZ8 a) at 0.5708 −0.828 dBFS, at 0.5468 −1.2 dBFS; S284 (6E-1 a, with
# breathing, lip and spread) at 0.5468 −0.265 dBFS, so at 0.491 −1.2 dBFS (like the version with breathing from S283)
# S293 (34m-10g-3, algorithm version 4, alphorn +10 dB) at 0.491 −1.863 dBFS, at 0.5299 −1.2 dBFS; S297 (34m-10h-5,
# slurred by syllables, three tones corrected) at 0.5299 −2.164 dBFS, at 0.5921 −1.2 dBFS
KUEH_VOLUME = 0.6303  # LV1 a (S310, grand piano of 31i-6): at 0.5921 the peak was -1.594 dBFS
KUEH_LIMITER = True


def kuehreihen_demo():
    """Kuehreihen der Appenzeller, 124 bars, alphorn, guitar and piano."""
    data = kuehreihen_appenzeller.BARS
    bars = {}
    for t, v in data.items():
        bpm = [(0, KUEH_TEMPO)] if t > 1 and "fermate" in data[t - 1] else []
        if "fermate" in v:
            bpm.append((v["fermate"], round(KUEH_TEMPO / 1.28, 4)))
        bars[t] = {**v, "bpm": bpm, "dyn": []}
    f = KUEH_DYNAMICS
    alphorn = Piece(bars, PieceSet(bar=16, pickup_bar=0, levels={"mf": KUEH_ALPHORN_MF * f}, default_value="mf",
                                 voices={"st": 1}, slur_at="st"))
    guitar = Piece(bars, PieceSet(bar=16, pickup_bar=0, levels={z: db * f for z, db in STEPS_GUITAR.items()},
                                 default_value="mf", voices={"git": 1, "git2": 2}))
    keyboard = Piece(bars, PieceSet(bar=16, pickup_bar=0, levels={z: db * f for z, db in NOCTURNE_STEPS.items()},
                                 default_value="mf", voices={"rh": 1, "rh2": 2, "lh": 3, "lh2": 4},
                                 accent_db=NOCTURNE_ACCENT_DB * f))
    notes_a = alphorn.notes()
    for n in notes_a:
        if n[2] not in KUEH_NATURAL_TONE:
            raise ValueError(f"Kuehreihen: {n[2]} at step {n[0]} is not a natural tone of the alphorn")
        n[2] = ALPHORN_KEY[KUEH_NATURAL_TONE[n[2]]]
    notes_g = [[*n[:2], n[2] - 13, *n[3:]] for n in guitar.notes()]
    notes_k = [[*n[:2], n[2] - 1, *n[3:]] for n in keyboard.notes()]
    loop_bars = math.ceil(max(n[0] + n[1] for n in notes_a + notes_g + notes_k) / (4 * KUEH_BEATS))
    pattern = [
        {"name": "Alphorn", "kind": "instrument", "bars": loop_bars, "instrument": "alphorn", "volume": 0.8,
         "pan": 0.0, "mute": False, "notes": notes_a, "voices": ["Alphorn"], "lanes": lane_list(), "lungs": lungs(f)},
        {"name": "Guitar", "kind": "instrument", "bars": loop_bars, "instrument": "classical_guitar", "volume": 0.8,
         "pan": -0.25, "mute": False, "notes": notes_g, "voices": ["Guitar", "Guitar 2"], "lanes": lane_list()},
        {"name": "Piano", "kind": "instrument", "bars": loop_bars, "instrument": "grand_piano", "volume": 0.8,
         "pan": 0.25, "mute": False, "notes": notes_k,
         "voices": ["Right hand", "Right hand 2", "Left hand", "Left hand 2"], "lanes": lane_list()},
    ]
    gain = {"Alphorn": KUEH_ALPHORN_DB, "Guitar": KUEH_GUITAR_DB, "Piano": 0.0}
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": KUEH_TEMPO, "beatsPerBar": KUEH_BEATS,
        "stepsPerBeat": 4, "swing": 0.0, "volume": KUEH_VOLUME, "limiter": KUEH_LIMITER,
        "tempo": alphorn.tempo(KUEH_TEMPO),
        "tags": {"title": "Kuehreihen der Appenzeller", "artist": "Swiss traditional, arr. Ferdinand Huber",
                 "genre": "Folk"},
        "patterns": pattern,
        "channels": [{"name": n, "enabled": True, "clips": [{"pattern": n, "start": 0, "repeat": 1}], "gain": gain[n]}
                     for n in ("Alphorn", "Guitar", "Piano")],
    }


# 36-11 (S323, BO49 a to BO51 a): Mozart, *Eine kleine Nachtmusik* KV 525, four string sections — data
# `mozart_kv525_1.py` to `_4.py` (Mutopia 2230, checked against Eulenburg 218 and the parts of Andre). All printed repeats:
# one pattern per section (a pattern carries at most 64 bars), the repeat is the same pattern again.
# Dynamics: the measured range pp to ff of each instrument (median of the collections, report 2026-12-26_S311_zielgroessen.md
# §4), in even steps as the bow plays them (BO20 a). Tempo (BO52 a): only words are printed; the numbers follow Breidenstein 2019,
# *Mozart's Tempo-System*, and recordings on period instruments (report 2026-12-29_S323_kv525_ausgaben.md §5). Staccato half of the value (set, no source), *cresc.* up to the next sign.
KV525_RANGE = {"violin": 18.0, "viola": 17.3, "cello": 16.7, "bass": 16.7}
KV525_STACCATO = 0.5
# name, field of the data, instrument, range, pan, gain in dB. The files of the sections are as loud as one player; the
# gains give the balance of 8 - 6 - 4 - 4 players and 2 double basses (10 lg N: +3.0, +1.8, 0, 0, -3.0 dB against the
# violas; the numbers of players set, no source), measured at the unison of the first four bars (violins 1 -34.3,
# violins 2 -33.0, violas -31.5, cellos -32.2, basses -30.1 LUFS)
KV525_PARTS = [("Violins 1", "VIOLIN1", "violin_section", "violin", -0.45, 6.0),
               ("Violins 2", "VIOLIN2", "violin_section", "violin", -0.15, 3.0),
               ("Violas", "VIOLA", "viola_section", "viola", 0.15, 0.0),
               ("Cellos", "CELLO", "cello_section", "cello", 0.4, 1.0)]
# only on this computer until the licence of the body of the double bass is settled (BO16 a, BO51 a): the cello part an
# octave lower, where that is below E1 in the octave of the cello
KV525_BASS = ("Double basses", "CELLO", "double_bass_section", "bass", 0.45, -3.0)
BASS_LOWEST = 28


def kv525_section(bars, numbers, pickup):
    """The bars of a section, counted from 0. With a pickup it runs from the pickup in its first bar to the one in its last (None:
    an empty bar), so that every section fills whole bars of the loop (N7 a: the pickup lies at 0)."""
    out = {}
    for k, t in enumerate(numbers):
        bar = bars[t] if t is not None else {"v1": [], "v2": [], "dyn": []}
        if pickup and k in (0, len(numbers) - 1):
            bar = {f: [e for e in bar.get(f, []) if (e[0] >= pickup) == (k == 0)] for f in ("v1", "v2", "dyn")}
            if k and any(e[0] + e[1] > pickup for f in ("v1", "v2") for e in bar[f]):
                raise ValueError(f"bar {t}: a note reaches beyond the end of the section")
        out[k] = bar
    return out


def kv525_level(bars, first, pickup, before):
    """The letter that applies at the beginning of a section: the last one printed before it."""
    level, t = None, before.get(first, first - 1)
    earlier = [z for s, z in bars[first]["dyn"] if s < pickup]
    while level is None:
        level = next((z for z in reversed(earlier) if z in ("pp", "p", "mf", "f", "ff", "sfp")), None)
        if t not in bars:
            break
        earlier, t = [z for _, z in bars[t]["dyn"]], before.get(t, t - 1)
    return "p" if level == "sfp" else level or "f"


def mozart_kv525(data, title, bpm, volume, parts):
    """A movement: one pattern per section and part, the clips in the order of `data.FORM`."""
    patterns, channels = [], []
    pickup, bar = data.PICKUP, data.BAR
    lengths = {name: len(numbers) - (1 if pickup else 0) for name, numbers in data.SECTIONS}
    for name, field_, instrument, range_, pan, gain in parts:
        levels = {z: -KV525_RANGE[range_] * (4 - i) / 4 for i, z in enumerate(("pp", "p", "mf", "f", "ff"))}
        bars = getattr(data, field_)
        for section, numbers in data.SECTIONS:
            start = kv525_level(bars, numbers[0], pickup, getattr(data, "BEFORE", {}))
            piece = Piece(kv525_section(bars, numbers, pickup),
                          PieceSet(bar=bar, pickup_bar=pickup, levels=levels, default_value=start, voices={"v1": 1, "v2": 2},
                                   staccato=KV525_STACCATO, long_hairpins=True))
            notes = piece.notes()
            if range_ == "bass":
                notes = [[*n[:2], n[2] - 12 if n[2] - 12 >= BASS_LOWEST else n[2], *n[3:]] for n in notes]
            patterns.append({"name": f"{name} {section}", "kind": "instrument", "bars": lengths[section], "instrument": instrument,
                             "volume": 0.8, "pan": pan, "mute": False, "notes": notes, "voices": [name, name + " (lower)"],
                             "lanes": lane_list()})
        clips, at = [], 0
        for section in data.FORM:
            clips.append({"pattern": f"{name} {section}", "start": at, "repeat": 1})
            at += lengths[section]
        channels.append({"name": name, "enabled": True, "clips": clips, "gain": gain})
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": bpm, "beatsPerBar": bar // 4, "stepsPerBeat": 4, "swing": 0.0, "volume": volume,
        "limiter": True, "tags": {"title": title, "artist": "Wolfgang Amadeus Mozart", "genre": "Classical"},
        "patterns": patterns, "channels": channels,
    }


# data, title, tempo in quarters (BO52 a), volume in the repo (LV1 a, S323: at 0.5 the peaks
# over two passes were -6.713, -3.414, -7.396, -4.416 dBFS), volume with basses
KV525 = {1: (mozart_kv525_1, "Eine kleine Nachtmusik K. 525, 1. Allegro", 144, 0.9432, 0.93),
         2: (mozart_kv525_2, "Eine kleine Nachtmusik K. 525, 2. Romanze", 80, 0.6452, 0.65),
         3: (mozart_kv525_3, "Eine kleine Nachtmusik K. 525, 3. Menuetto", 132, 1.0, 0.99),
         4: (mozart_kv525_4, "Eine kleine Nachtmusik K. 525, 4. Rondo", 176, 0.7241, 0.71)}


def kv525_demo(nr):
    data, title, bpm, volume, _ = KV525[nr]
    return mozart_kv525(data, title, bpm, volume, KV525_PARTS)


def kv525_bass(nr):
    data, title, bpm, _, volume = KV525[nr]
    return mozart_kv525(data, title, bpm, volume, [*KV525_PARTS, KV525_BASS])


# 37-10 (S326, RO31 a, RO32 a): Mozart, Trio in E flat K. 498 ("Kegelstatt"), clarinet in B flat, viola and piano, three
# movements - data `mozart_kv498_1.py` to `_3.py` (Mutopia 250, checked against Breitkopf & Haertel 1879, plate W.A.M. 498).
# All printed repeats, one pattern per section and part (a pattern carries at most 64 bars). Dynamics: the clarinet with the
# measured range pp to ff of its keys in the tuned instrument (21.3 LU, report 2026-12-31_S326_stimmer.md), the viola as in K. 525
# (17.3), both in even steps; the piano with its table (DY2 a). No pedal is printed, none is added. Staccato half of the value as in
# K. 525 (set, no source). Tempo: only words are printed; the numbers are the median of recordings (report
# 2026-12-31_S326_ganze_stuecke_rohrblatt.md section 6).
KV498_RANGE = {"clarinet": 21.3, "viola": 17.3}
KV498_STACCATO = 0.5
KV498_TRANSPOSE = -2  # the clarinet in B flat sounds a tone below its notes
# Factor on the tables of all three and on the accent. Computed for 1 and 0.5: with the full tables the loudness range is 10.0 /
# 14.6 / 14.7 LU, below the 14.9 LU of GL1 a, so nothing is halved here.
KV498_DYNAMICS = 1.0
# Gain of the channels in dB. Without it the clarinet lies 2.7 / 0.8 / 4.7 dB below the piano where both sound (median of the
# momentary loudness, 1st to 3rd movement), the viola 3.3 / 3.2 dB above and 0.3 dB below. Now both lie on average over the
# movements 3 to 4 dB above the piano, as the solo in GL1 a.
KV498_GAIN = {"Clarinet": 7.0, "Viola": 1.0, "Piano": 0.0}
KV498_FERMATA = 1.28  # AG4 a: how much longer a note or rest under a fermata lasts


def kv498_level(bars, first, before):
    """The letter that applies at the beginning of a section: the last one printed before it, "f" at the very start."""
    t = before.get(first, first - 1)
    while t in bars:
        for _, z in reversed(bars[t]["dyn"]):
            if z in ("pp", "p", "mp", "mf", "f", "ff", "sfp"):
                return "p" if z == "sfp" else z
        t = before.get(t, t - 1)
    return "f"


def kv498_demo(nr):
    data, title, bpm, volume, fermatas = KV498[nr]
    before = getattr(data, "BEFORE", {})
    bar = data.BAR
    levels = {who: {z: -range_ * KV498_DYNAMICS * (4 - i) / 4 for i, z in ((0, "pp"), (1, "p"), (1.5, "mp"), (2, "mf"), (3, "f"), (4, "ff"))}
              for who, range_ in KV498_RANGE.items()}
    levels["piano"] = {z: v * KV498_DYNAMICS for z, v in NOCTURNE_STEPS.items()}
    parts = [("Clarinet", "CLARINET", "clarinet", levels["clarinet"], {"v1": 1, "v2": 2}, ["Clarinet", "Clarinet (lower)"], -0.25),
             ("Viola", "VIOLA", "viola", levels["viola"], {"v1": 1, "v2": 2}, ["Viola", "Viola (lower)"], 0.25),
             ("Piano", "PIANO", "grand_piano", levels["piano"], {"rh": 1, "rh2": 2, "lh": 3, "lh2": 4},
              ["Right hand", "Right hand 2", "Left hand", "Left hand 2"], 0.0)]
    patterns, channels, beginnings = [], [], []
    for name, field_, instrument, table, voices, voice_names, pan in parts:
        bars = getattr(data, field_)
        for section, numbers in data.SECTIONS:
            piece = Piece({k: bars[t] for k, t in enumerate(numbers)},
                          PieceSet(bar=bar, pickup_bar=0, levels=table, default_value=kv498_level(bars, numbers[0], before), voices=voices,
                                   accent_db=NOCTURNE_ACCENT_DB * KV498_DYNAMICS, staccato=KV498_STACCATO, long_hairpins=True))
            notes = piece.notes()
            if name == "Clarinet":
                notes = [[*n[:2], n[2] + KV498_TRANSPOSE, *n[3:]] for n in notes]
            patterns.append({"name": f"{name} {section}", "kind": "instrument", "bars": len(numbers), "instrument": instrument, "volume": 0.8,
                             "pan": pan, "mute": False, "notes": notes, "voices": voice_names, "lanes": lane_list()})
        clips, at = [], 0
        for section in data.FORM:
            clips.append({"pattern": f"{name} {section}", "start": at, "repeat": 1})
            at += len(dict(data.SECTIONS)[section])
        beginnings = [c["start"] for c in clips]
        channels.append({"name": name, "enabled": True, "clips": clips, "gain": KV498_GAIN[name]})
    # a fermata as a slower tempo over the note or rest under it (bar, start, duration in sixteenths)
    tempo = []
    for t, start, duration in fermatas:
        for at, section in zip(beginnings, data.FORM):
            numbers = list(dict(data.SECTIONS)[section])
            if t in numbers:
                from_ = (at + numbers.index(t)) * bar + start
                tempo += [{"position": p, "bpm": b, "q": 3} for p, b in ((from_, bpm), (from_, round(bpm / KV498_FERMATA, 4)),
                                                                        (from_ + duration, round(bpm / KV498_FERMATA, 4)), (from_ + duration, bpm))]
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": bpm, "beatsPerBar": bar // 4, "stepsPerBeat": 4, "swing": 0.0, "volume": volume,
        "limiter": True, **({"tempo": tempo} if tempo else {}), "tags": {"title": title, "artist": "Wolfgang Amadeus Mozart", "genre": "Classical"},
        "patterns": patterns, "channels": channels,
    }


# data, title, tempo in quarters, volume (LV1 a, S326: the peaks were -6.560 dBFS at 0.5, -2.088 at 0.5 and -0.464 at 0.8343, now -1.05), fermatas
# (bar, start, duration)
KV498 = {1: (mozart_kv498_1, "Trio in E flat K. 498 (Kegelstatt), 1. Andante", 66, 0.943, [(54, 10, 2)]),
         2: (mozart_kv498_2, "Trio in E flat K. 498 (Kegelstatt), 2. Menuetto", 135, 0.5635, []),
         3: (mozart_kv498_3, "Trio in E flat K. 498 (Kegelstatt), 3. Rondeaux", 127, 0.7799, [])}


# 38-10 (S331, FL44 a): Mozart, Quartet in D K. 285, flute, violin, viola and cello, three movements - data `mozart_kv285_1.py` to `_3.py` (read
# by hand from Breitkopf & Haertel 1882, plate W.A.M. 285). All printed repeats, one pattern per section and part. Dynamics: the flute with the
# range pp to ff of its keys in the tuned instrument (11.5 LU, report 2027-01-01_S331_kern_jetpipe.md section 4), the strings as in K. 525, in
# even steps. Staccato half of the value as in K. 525, a dotted sixteenth 0.8 of it (set, no source). In the Adagio the strings play *Pizzicato*.
# Tempo: only words are printed; the numbers are the median of recordings (report 2027-01-02_S331_ganzes_stueck_floete.md).
KV285_RANGE = {"flute": 11.5, "violin": 18.0, "viola": 17.3, "cello": 16.7}
KV285_STACCATO, KV285_STACCATO_SHORT = 0.5, 0.8
PIZZICATO = 16384  # `Articulation` (Articulation.hpp)
# name, field of the data, instrument, pan
KV285_PARTS = [("Flute", "FLUTE", "flute", -0.3), ("Violin", "VIOLIN", "violin", -0.1), ("Viola", "VIOLA", "viola", 0.15),
               ("Cello", "CELLO", "cello", 0.35)]


def fermata_tempo(data, bpm, fermatas):
    """The tempo lane with a slower tempo over each fermata (bar, start, duration in sixteenths; AG4 a)."""
    tempo, at = [], 0
    for section in data.FORM:
        numbers = list(dict(data.SECTIONS)[section])
        for t, start, duration in fermatas:
            if t in numbers:
                from_ = (at + numbers.index(t)) * data.BAR + start
                slow = round(bpm / KV498_FERMATA, 4)
                tempo += [{"position": p, "bpm": b, "q": 3} for p, b in ((from_, bpm), (from_, slow), (from_ + duration, slow), (from_ + duration, bpm))]
        at += len(numbers)
    return tempo


def kv285_demo(nr):
    data, title, bpm, volume, fermatas, gain = KV285[nr]
    bar = data.BAR
    patterns, channels = [], []
    for name, field_, instrument, pan in KV285_PARTS:
        levels = {z: -KV285_RANGE[instrument] * (4 - i) / 4 for i, z in enumerate(("pp", "p", "mf", "f", "ff"))}
        bars = getattr(data, field_)
        for section, numbers in data.SECTIONS:
            piece = Piece({k: bars[t] for k, t in enumerate(numbers)},
                          PieceSet(bar=bar, pickup_bar=0, levels=levels, default_value=kv498_level(bars, numbers[0], {}), voices={"v1": 1, "v2": 2},
                                   staccato=KV285_STACCATO, staccato_short=KV285_STACCATO_SHORT, long_hairpins=True,
                                   kind=PIZZICATO if nr == 2 and instrument != "flute" else 0))
            patterns.append({"name": f"{name} {section}", "kind": "instrument", "bars": len(numbers), "instrument": instrument, "volume": 0.8,
                             "pan": pan, "mute": False, "notes": piece.notes(), "voices": [name, name + " (lower)"], "lanes": lane_list()})
        clips, at = [], 0
        for section in data.FORM:
            clips.append({"pattern": f"{name} {section}", "start": at, "repeat": 1})
            at += len(dict(data.SECTIONS)[section])
        channels.append({"name": name, "enabled": True, "clips": clips, "gain": gain[instrument]})
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": bpm, "beatsPerBar": bar // 4, "stepsPerBeat": 4, "swing": 0.0, "volume": volume,
        "limiter": True, "tempo": fermata_tempo(data, bpm, fermatas), "tags": {"title": title, "artist": "Wolfgang Amadeus Mozart", "genre": "Classical"},
        "patterns": patterns, "channels": channels,
    }


# Gain of the channels in dB. Without it the flute lies 2.9 dB below the three strings where both sound (1st movement; 2nd 0.5 above, 3rd 3.7
# below; median of the momentary loudness), the violin 2 to 4 dB below the viola. Now the flute lies 3.0 to 3.7 dB above the strings, as the
# solo in GL1 a, the violin 1 to 3 dB above the viola, viola and cello alike.
KV285_GAIN = {"flute": 7.0, "violin": 3.0, "viola": -2.0, "cello": 0.0}
# data, title, tempo in quarters, volume (LV1 a, S331: at 0.5 the peaks over two passes were -4.019, -3.949, -4.727 dBFS), fermatas (bar,
# start, duration), gain
KV285 = {1: (mozart_kv285_1, "Flute Quartet in D K. 285, 1. Allegro", 126, 0.6917, [(148, 8, 4)], KV285_GAIN),
         2: (mozart_kv285_2, "Flute Quartet in D K. 285, 2. Adagio", 38, 0.6862, [], {**KV285_GAIN, "flute": 4.0}),
         3: (mozart_kv285_3, "Flute Quartet in D K. 285, 3. Rondeau", 124, 0.7504, [], KV285_GAIN)}


LOCAL_LOOPS = {f"local/loops/mozart_kv525_{nr}_bass": partial(kv525_bass, nr) for nr in KV525}  # only with --local, not in the repo

LOOPS = {**{f"modelled_instruments/full/mozart_kv525_{nr}_demo": partial(kv525_demo, nr) for nr in KV525},
         **{f"modelled_instruments/full/mozart_kv498_{nr}_demo": partial(kv498_demo, nr) for nr in KV498},
         **{f"modelled_instruments/full/mozart_kv498_{nr}_demo": partial(kv498_demo, nr) for nr in KV498},
         **{f"modelled_instruments/full/mozart_kv285_{nr}_demo": partial(kv285_demo, nr) for nr in KV285},
         "modelled_instruments/full/impromptu_op86_demo": impromptu_op86_demo,
         "modelled_instruments/full/touchiat_remel_maia_demo": touchiat_remel_maia_demo,
         "modelled_instruments/full/maple_leaf_rag_demo": maple_leaf_rag_demo,
         "modelled_instruments/full/entertainer_demo": entertainer_demo,
         "modelled_instruments/full/capricho_arabe_demo": capricho_arabe_demo,
         "modelled_instruments/full/etude_op10_4_demo": etude_op10_4_demo,
         "modelled_instruments/full/nihavend_pesrev_demo": nihavend_pesrev_demo,
         "modelled_instruments/full/prelude_op28_4_demo": prelude_op28_4_demo,
         "modelled_instruments/full/prelude_op28_15_demo": prelude_op28_15_demo,
         "modelled_instruments/full/nocturne_cis_moll_demo": nocturne_cis_moll_demo,
         "modelled_instruments/full/ballade_op23_demo": ballade_op23_demo,
         "modelled_instruments/full/guilmant_morceau_op88_demo": guilmant_demo,
         "modelled_instruments/full/arban_fantaisie_brillante_demo": arban_demo,
         "modelled_instruments/full/kuehreihen_appenzeller_demo": kuehreihen_demo}


def main():
    parts = argparse.ArgumentParser(description=__doc__.split(chr(10))[0])
    parts.add_argument("--only", metavar="TEXT", help="only the loops whose name contains this")
    parts.add_argument("--local", action="store_true", help="only the versions with double basses, to local/loops (not in the repo)")
    arguments = parts.parse_args()
    loops = {n: b for n, b in (LOCAL_LOOPS if arguments.local else LOOPS).items() if (arguments.only or "") in n}
    for name, build in loops.items():
        target_path = HERE / (name + ".lvloop")
        target_path.parent.mkdir(parents=True, exist_ok=True)
        data = build()
        data.setdefault("tempo", [])  # the tempo lane is always written (SPT-6a); empty without `bpm` in the data
        target_path.write_text(as_text(data), encoding="utf-8", newline="\n")
    print(len(loops), "whole piece(s)")


if __name__ == "__main__":
    main()
