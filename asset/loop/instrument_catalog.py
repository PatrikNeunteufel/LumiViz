"""Art, Genres und Beschreibung der mitgelieferten Instrumente (S114, Stufe 14;
Entscheid Patrik F3 b: drei Felder in der `.lvinst`, Fassung 3).

    python asset/loop/instrument_catalog.py

Schreibt jede `asset/loop/instruments/*.lvinst` neu: `category`, `genres` und
`description` dazu, `version` auf 3. Eine Datei der Fassung 1 (flach, vierzehn
aus S110) wird dabei zu einer mit einer Schicht — dieselben Werte, `level`
wandert in die Schicht (so liest das Programm Fassung 1 auch). Kein Zufall:
zwei Laeufe ergeben dieselben Dateien.

- **Art** und **Beschreibung** stehen unten in `KATALOG`. Die Art ist nach dem
  Titel und dem Aufbau zugeordnet, nicht nach Klang; die Beschreibung sagt,
  woraus das Instrument gebaut ist, nicht wie es klingt — abgehoert hat es
  niemand.
- **Genres** werden gezaehlt, nicht getippt: ein Instrument traegt das Genre
  jedes mitgelieferten Loops (`*_demo.lvloop`, `genres/*.lvloop`,
  `modelled_instruments/*.lvloop`, `modelled_instruments/full/*.lvloop`), in dem es
  steht. Steht es in keinem, traegt es keins.

`make_examples.py` und `make_genres.py` rufen `ergaenze` vor dem Schreiben,
damit ein neuer Lauf die Felder behaelt. Wer ein Instrument dazulegt, traegt
es hier ein — `main` bricht ab, wenn eine Datei im Katalog fehlt.
"""

import json
from pathlib import Path

from instrument_levels import fassung as pegel_fassung, level as pegel_level

HIER = Path(__file__).resolve().parent

ARTEN = ("keys", "bass", "lead", "pads", "plucked", "wind", "percussion", "drums", "unusual")

# Name der Datei -> (Art, Beschreibung)
KATALOG = {
    # --- Keys
    "piano": ("keys", "A sine with five overtones that fades over a long decay."),
    "house_piano": ("keys", "A bright sine with seven overtones and no sustain, for short chords."),
    "tine_piano": ("keys", "A soft, lightly driven sine body with a short tine two octaves above."),
    "organ": ("keys", "A sine with five overtones that holds at full level while the key is down."),
    "house_organ": ("keys", "A sine with four overtones and a quick attack, for stabbed chords."),
    "clavinet": ("keys", "A driven string per key (Waveguide) with two single coils and a short square bark on top."),
    "clavinet_old": ("keys", "The clavinet before stage 23: a driven plucked string with a short square bark on top."),
    "chord_stab": ("keys", "Three detuned saws through a filter that snaps shut."),
    # S157 (31d-8, SP1 a): geschrieben vom Programm (test_LoopHammerSaite.cpp, LUMIVIZ_GRAND_PIANO_SCHREIBEN=1)
    "grand_piano": ("keys", "A modal hammer-string grand piano: three strings per key with two decay stages, through "
                            "the Steinway D soundboard; decay, brightness and detuning measured against the Salamander "
                            "Yamaha C5."),
    # S302 (31h-1, UF14 a): zwei gedachte Fluegel — `grand_piano` mit den Glasboeden aus 31c-8 (GL1 a, UF8 a)
    "grand_piano_glass": ("keys", "Imagined instrument: the hammer-string grand piano with a soundboard of "
                                  "soda-lime glass, as thick as the wooden one; string load and rim damping are "
                                  "not computed, the strings keep the decay times of the wooden soundboard."),
    "grand_piano_glass_thin": ("keys", "Imagined instrument: the hammer-string grand piano with a soundboard of "
                                       "soda-lime glass, thinned to the weight of the wooden one (about 1 mm); "
                                       "string load and rim damping are not computed, the strings keep the decay "
                                       "times of the wooden soundboard."),
    # --- Bass
    "bass": ("bass", "A filtered saw with a short filter sweep."),
    "acid_bass": ("bass", "A saw through a low filter with a strong sweep."),
    "sub_bass": ("bass", "An almost pure sine that holds."),
    "growl_bass": ("bass", "A heavily driven saw and square with vibrato over a sine sub."),
    "rolling_bass": ("bass", "A short, driven saw with a sine sub, made for fast repeated notes."),
    "slap_bass": ("bass", "Four strings plucked hard (Waveguide) on a bridge single coil, a thump below and a short pop an octave above."),
    "slap_bass_old": ("bass", "The slap bass before stage 23: a plucked string with a thump and a pop."),
    "bass_808": ("bass", "A driven sine with a long decay and a short click."),
    "reese_bass": ("bass", "Three widely detuned saws over a sine sub."),
    "round_bass": ("bass", "A soft sine with two overtones and a short finger noise."),
    "upright_bass": ("bass", "Four strings plucked softly (Extended KS, no body yet) with a woody sine underneath."),
    "upright_bass_old": ("bass", "The upright bass before stage 23: a plucked string with a woody sine body."),
    "finger_bass": ("bass", "Four strings plucked with the fingers (Waveguide) on two single coils, a sine underneath."),
    # --- Lead
    "lead": ("lead", "A bright square with vibrato."),
    "trance_lead": ("lead", "Detuned saws in two octaves with a driven square for bite."),
    "super_saw": ("lead", "Nine saws in three layers, wide, tight and an octave up."),
    "hoover": ("lead", "Widely detuned, driven saws in two octaves with vibrato and a square edge."),
    # --- Pads and strings
    "strings": ("pads", "Three detuned saws with a slow attack and light vibrato."),
    "violin": ("pads", "A single bright saw with a soft attack and strong vibrato."),
    "warm_pad": ("pads", "Three detuned saws through a low filter, very slow in and out."),
    "fifth_pad": ("pads", "Detuned saws on the note and a fifth above, over a sine an octave below."),
    # --- Plucked
    # seit S133 (Stufe 23g, Entscheid S-G1 a) Saiteninstrumente — `make_string_instruments.py`;
    # die Fassung davor heisst <name>_old
    "guitar": ("plucked", "Six strings in standard tuning (Extended KS) through the parlor body."),
    "clean_guitar": ("plucked", "Six strings (Waveguide) with single coils at neck and bridge, a quieter string an octave above."),
    "muted_guitar": ("plucked", "Six strings (Waveguide) that ring briefly, on the bridge single coil, with a short thud."),
    "nylon_guitar": ("plucked", "Six strings plucked with the finger (Extended KS) through the classical guitar body, a warm triangle underneath."),
    "overdrive_guitar": ("plucked", "Six driven strings (Waveguide) on a bridge humbucker: the note, a fifth and an octave."),
    "guitar_old": ("plucked", "The guitar before stage 23: a single plucked string."),
    "clean_guitar_old": ("plucked", "The clean guitar before stage 23: a plucked string with a quieter one an octave above."),
    "muted_guitar_old": ("plucked", "The muted guitar before stage 23: a heavily damped plucked string with a short thud."),
    "nylon_guitar_old": ("plucked", "The nylon guitar before stage 23: a plucked string with a warm triangle underneath."),
    "overdrive_guitar_old": ("plucked", "The overdrive guitar before stage 23: three driven plucked strings."),
    # neu seit S133 (Stufe 23g, Entscheid S-G3 a) — `make_string_instruments.py`
    "jazz_guitar": ("plucked", "Six strings plucked softly (Waveguide) on a neck humbucker, warm and dark."),
    "ukulele": ("plucked", "Four nylon strings in re-entrant tuning, G C E A (Extended KS), short and bright."),
    "drop_d_guitar": ("plucked", "Six driven strings with the low string down to D (Waveguide), on a bridge humbucker."),
    "pizzicato_violin": ("plucked", "Four violin strings plucked with the finger (Extended KS, no body yet), short."),
    "piezo_guitar": ("plucked", "Six strings (Waveguide) taken at the bridge by a piezo, like an acoustic on stage."),
    "pluck": ("plucked", "A square through a filter that snaps shut, without sustain."),
    "trance_pluck": ("plucked", "Detuned saws in two octaves through a snapping filter, over a short sine."),
    # --- Wind
    "brass": ("wind", "Two detuned saws with a filter that opens on the attack, and a square edge."),
    "flute": ("wind", "A triangle with vibrato, a breathy sine an octave above and a short chiff."),
    "sax": ("wind", "A lightly driven square with vibrato and a breathy saw."),
    # --- Percussion
    "bell": ("percussion", "A long sine strike with detuned partials a twelfth and two octaves above."),
    "synth_kalimba": ("percussion", "A short sine tine with a knock and a detuned ring two octaves above."),
    "synth_marimba": ("percussion", "A short sine bar with a mallet click two octaves above."),
    "steel_drum": ("percussion", "A sine with strong overtones, a detuned ring an octave above and a short hit."),
    "synth_vibraphone": ("percussion", "A long sine bar with slow vibrato and a short strike."),
    "clave": ("percussion", "A recorded stroke of claves (ESMUC, CC0); on C6 it sounds as recorded, other notes shift its pitch."),
    "synth_conga": ("percussion", "A short sine skin with a damped string slap; the note sets the pitch of the hit."),
    "cowbell": ("percussion", "A recorded cowbell (TamTam Drum Kits, OLPC); on A5 it sounds as recorded, other notes shift its pitch."),
    # --- Drums (S117, Stufe 11f: `make_drums.py`; alle fuer die Note C2 gebaut)
    "drum_kick": ("drums", "A driven sine that drops almost two octaves, with a short noise click. Built for the note C2."),
    "drum_tom": ("drums", "A sine that drops ten semitones, with a short noise click. Built for the note C2."),
    "drum_snare": ("drums", "Two short sines, one with a strong overtone, under high-passed noise. Built for the note C2."),
    "drum_clap": ("drums", "Four layers of driven, band-passed noise, three short hits and a tail. Built for the note C2."),
    "drum_hat_closed": ("drums", "A very short burst of high-passed noise. Built for the note C2."),
    "drum_hat_open": ("drums", "High-passed noise that rings for half a second. Built for the note C2."),
    # --- Drums, S123 (gerechnet in `make_drums.py`, aus Samples in `make_sample_instruments.py`)
    "drum_kick_808": ("drums", "A long, driven sine that drops an octave quickly, with a short click. Built for the note C2."),
    "drum_tom_low": ("drums", "A low sine that drops eight semitones, with a short click. Built for the note C2."),
    "drum_tom_high": ("drums", "A higher sine that drops eight semitones, with a short click. Built for the note C2."),
    "drum_shaker": ("drums", "Two short bursts of high-passed noise, the second 25 ms later. Built for the note C2."),
    "drum_ride": ("drums", "Long high-passed noise with two high-passed squares as a bell. Built for the note C2."),
    "drum_crash": ("drums", "Two layers of high-passed noise that ring for almost two seconds. Built for the note C2."),
    "drum_brush_tap": ("drums", "A brush tapping the snare: band-passed noise with a little drum head under it. Built for the note C2."),
    "drum_brush_slap": ("drums", "A brush slapping the snare, the accent: brighter noise, more head, a short click. Built for the note C2."),
    "drum_brush_sweep": ("drums", "A brush stirring on the snare: noise that swells and fades, no attack. Built for the note C2."),
    "drum_kick_punch": ("drums", "The 909-style kick sample over a falling sine sub. Built for the note C2."),
    "drum_snare_fat": ("drums", "The 909-style snare sample with a 707-style clap and a noise tail. Built for the note C2."),
    "drum_clap_stack": ("drums", "Two 707-style claps 12 ms apart, left and right, with a finger snap. Built for the note C2."),
    "drum_hat_shake": ("drums", "The 808-style closed hat with a quiet tambourine on the right. Built for the note C2."),
    "drum_beatbox_kick": ("drums", "A beatbox kick over a falling sine sub. Built for the note C2."),
    # --- Unusual
    "alien_choir": ("unusual", "Slow, detuned sines and triangles with deep vibrato in three registers."),
    "cascade": ("unusual", "Four sines that enter one after the other, each higher than the last."),
    "siren": ("unusual", "A square and detuned saws with the deepest vibrato there is."),
    "broken_radio": ("unusual", "A fully driven square with wild vibrato, a driven string and a hum."),
    "ghost": ("unusual", "Widely detuned sines and triangles that take a second to arrive and longer to leave."),
    "reverse_swell": ("unusual", "Detuned saws that swell for a second and then stop at once."),
    # --- Aus mitgelieferten Samples (S123: `make_sample_instruments.py`; die Samples unter samples/, CC BY 3.0)
    "female_choir": ("pads", "Two recorded female voices, aah and oo, held in a loop, left and right."),
    "hum_pad": ("pads", "A recorded female hum with an uh an octave below, slow in and out, over a soft sine."),
    "vocal_lead": ("lead", "A recorded female voice singing ha, held in a loop, with a quiet filtered saw."),
    "vocal_chop": ("lead", "A short recorded female ah with an aah an octave above, for chopped vocal stabs."),
    "harp": ("plucked", "A recorded harp note with a short sine body."),
    "koto": ("plucked", "A recorded koto note that rings for three seconds."),
    "dulcimer": ("plucked", "A recorded hammered dulcimer note with its ringing strings."),
    "thumb_piano": ("percussion", "A recorded thumb piano note with a short tick two octaves above."),
    "shakuhachi": ("wind", "A recorded shakuhachi note, held in a loop, with a breath of band-passed noise."),
    "alto_sax": ("wind", "A recorded alto saxophone note with its own vibrato, held in a loop."),
    "alto_flute": ("wind", "A recorded alto flute note with its own vibrato, held in a loop."),
    "angel_harp": ("plucked", "The recorded harp with a female oo choir that swells in an octave above."),
    "wind_voices": ("pads", "The recorded alto flute and a female hum, held in loops, slow, left and right."),
    # --- Aus Formen (S123: `make_shapes.py`, Fassung 9; die Formen aus asset/contours)
    "shape_heart_pad": ("pads", "Three detuned voices of the heart shape with a slow swell, over a sine an octave below."),
    "shape_rings_choir": ("pads", "The five rings as one path, stereo XY, with deep vibrato and a soft octave above."),
    "shape_infinity_drone": ("unusual", "The figure eight in stereo XY, very slow in and out, with a fifth turned by 90 degrees."),
    "shape_gear_bass": ("bass", "The gear shape, driven; the attack opens its teeth, then it settles to a round tone over a sine."),
    "shape_moon_bass": ("bass", "The crescent moon with few harmonics, warm, over a sine an octave below."),
    "shape_star_lead": ("lead", "The star with forty harmonics, driven, with vibrato and a soft octave above."),
    "shape_bolt_pluck": ("plucked", "The bolt with all its corners on the attack, closing quickly like a filter."),
    "shape_flower_flute": ("wind", "The flower with few harmonics and vibrato, with a breath of band-passed noise."),
    "shape_smiley_keys": ("keys", "One layer per contour of the smiley: face on the note, eyes and mouth above it."),
    "shape_atom_bell": ("percussion", "The core and the three orbits of the atom as four layers, a bell with partials an octave, a twelfth and two octaves up."),
    "shape_cat": ("unusual", "The cat shape sliding up into the note, bright at first, with late vibrato: a meow."),
    # --- S178 (34g, KS4 a): der Kern `bar` (Klasse 4 aus InstrumentsCalculation), geschrieben vom Programm
    # (test_LoopStab.cpp, LUMIVIZ_STAB_INSTRUMENTE_SCHREIBEN=1), gestimmt von InstrumentTuneTool --all --reference
    "marimba": ("percussion", "A modal bar per key (undercut 1 : 4 : 10, rosewood values after Rucz & Ulveczki 2021) struck by a "
                              "mallet, with a closed tube resonator coupled to the first mode; unmeasured."),
    "xylophone": ("percussion", "A modal bar per key (1 : 3 : 9, the Orff xylophone of Rucz & Ulveczki 2021) struck by a hard "
                                "mallet, with a closed tube resonator; unmeasured."),
    "vibraphone": ("percussion", "A modal aluminium bar per key (1 : 4) with a tube resonator whose lids a motor turns (track "
                                 "motor), a damper bar, and a bow at the end of the bar from E-flat 4 (track bowed); unmeasured."),
    "glockenspiel": ("percussion", "A uniform steel bar per key (free-free 1 : 2.757 : 5.404) struck by a mallet, without "
                                   "resonator; unmeasured."),
    "tubular_bells": ("percussion", "A brass tube per key (free-free bending modes), heard an octave below mode 4, struck at the "
                                    "top, with a damper pedal; unmeasured."),
    "celesta": ("keys", "A steel bar per key over a wooden box tuned to the fundamental, struck by a felt hammer (Stulov 2009) "
                        "and damped when the key is released; unmeasured."),
    "kalimba": ("percussion", "A clamped tine per key plucked at its tip (mode ratios after Chapman 2006), without box; "
                              "unmeasured."),
    "tine_electric_piano": ("keys", "A clamped steel tine per key (after Falaize & Helie 2015) with a tone bar, struck by a "
                                    "neoprene hammer (Hunt-Crossley, Soenderbo 2024), heard through a magnetic pickup; unmeasured."),
    "reed_electric_piano": ("keys", "A clamped steel reed per key struck by a felt hammer (Stulov 2009), heard through an "
                                    "electrostatic pickup; unmeasured."),
    # --- S181 (34i, KL2 a): Klasse 1 ohne Fluegel aus InstrumentsCalculation, geschrieben vom Programm
    # (test_LoopKlasse1.cpp, LUMIVIZ_KLASSE1_INSTRUMENTE_SCHREIBEN=1); das Clavinet normiert von InstrumentTuneTool --reference
    "upright_piano": ("keys", "The hammer-string of the grand piano with the bass strings cut to the length of an upright "
                              "(Yamaha U1, report only), heavier strings at the same tension and a larger inharmonicity; soft "
                              "and practice pedals; unmeasured."),
    "honky_tonk_piano": ("keys", "The upright piano with the outer strings of each plain-wire course tuned 1 Hz apart from "
                                 "the middle one at A4 (a tuner's recipe, report only); unmeasured."),
    "electric_grand_piano": ("keys", "The hammer-string grand without soundboard: one string per key up to F#1, two above "
                                     "(report only), 73 keys E1 to E7, heard at the bridge; unmeasured."),
    "clavinet_modal": ("keys", "A string per key struck and held by a tangent, three semitones lower when released (Gabrielli "
                               "et al. 2013), heard through two magnetic pickups and the shelves of the amplifier; modal, next "
                               "to the waveguide clavinet until the listening test; unmeasured."),
    # --- S179 (34h, TM4 a): der Kern `membrane` (Klasse 5 aus InstrumentsCalculation), geschrieben vom Programm
    # (test_LoopTrommel.cpp, LUMIVIZ_TROMMEL_INSTRUMENTE_SCHREIBEN=1), normiert von InstrumentTuneTool --reference;
    # die Kit-Trommeln sind Drums (Pegel ueber die Kits), die anderen Schlagwerk (Pegel hier)
    "low_tom": ("drums", "Two 13-inch heads over a shared shell, their modes with air load, struck by a stick; one sound for "
                         "the role (A2); unmeasured."),
    "bass_drum": ("drums", "Two 22-inch heads over a deep shell, struck near the edge by a felt beater; unmeasured."),
    "snare_drum": ("drums", "A 14-inch batter and a thin resonant head over a shallow shell, with snares as noise keyed by the "
                            "resonant head; strokes, roll and snares off as tracks; unmeasured."),
    "timpani": ("percussion", "A 25-inch kettledrum (Packer 1993) with air load; the key sets the tension, mode (1,1) on the key, "
                              "C3 to G3, and the pitch track bends it; unmeasured."),
    "tabla": ("percussion", "A small head with the loaded centre of the dayan, which makes its modes harmonic (Sathej & "
                            "Adhikari 2008), struck by a finger; unmeasured."),
    "conga": ("percussion", "A head on an open shell, struck by the hand; unmeasured."),
    "bongo": ("percussion", "A 7-inch head on an open shell, struck by the hand; unmeasured."),
    # --- S192 (34j-8, IK2-8 a): der Kern `freeReed` (Klasse 10 aus InstrumentsCalculation, Vorgaben je Taste S190),
    # geschrieben vom Programm (test_LoopZunge.cpp, LUMIVIZ_ZUNGE_INSTRUMENTE_SCHREIBEN=1), gestimmt und normiert von
    # InstrumentTuneTool --all --reference; Art nach dem Aufbau: mit Balg und Tastatur keys, geblasen wind
    "accordion": ("keys", "A free reed per key in its chamber behind a pallet, driven by one bellows for all keys; two "
                          "reeds a musette apart on the treble side (2 Hz at A4, Hergert 2023), the Stradella bass side in "
                          "8' and 4'; half-pressed keys bend through the pallet (Adachi et al. 2026); unmeasured."),
    "harmonium": ("keys", "A free reed per key in its chamber, one wind of 0.2 to 1.5 kPa for all keys (Puranik & Scavone "
                          "2023), behind a case low-pass; unmeasured."),
    "melodica": ("wind", "The free reeds of the accordion treble, one rank, blown through a mouthpiece; half-pressed keys "
                         "bend through the pallet; unmeasured."),
    "harmonica": ("wind", "A small free reed per hole, blown without pallet, the breath of 0.15 to 1 kPa as the wind; "
                          "unmeasured."),
    # --- S243 (34k-9, UT1 a, QL1 a): der Kern `pluckedString` (Klasse 2), geschrieben vom Programm
    # (test_LoopZupfInstrumente.cpp, LUMIVIZ_ZUPF_INSTRUMENTE_SCHREIBEN=1), gestimmt und normiert von
    # InstrumentTuneTool --all --reference; Art nach dem Spiel: mit Tastatur keys, gezupft mit der Hand plucked
    "harpsichord": ("keys", "Two 8' and one 4' string per key on two manuals after the Taskin of 1769, plucked by a quill at a force (Chadefaux et al. "
                            "2013), with stops, coupler, key knock and a buff stop, through the soundboard of a Dulcken; unmeasured."),
    "concert_harp": ("plucked", "The 46 strings of a concert harp (Bell 1988), each key on its string under the pedals, "
                                "plucked by a finger with sympathetic strings, through the harp's soundboard and air; unmeasured."),
    "classical_guitar": ("plucked", "Six nylon strings (Woodhouse et al. 2012) plucked by a finger 16 cm from the bridge, the open "
                                    "strings ringing along, through a measured guitar body (Mores 2021); unmeasured."),
    # GS-4-1 a (S261): Tárrega, *Capricho árabe* — „6.ª en ré“
    "classical_guitar_6d": ("plucked", "The classical guitar with its sixth string tuned down to D (by its tension, at the "
                                       "bridge point of E), for pieces written in that tuning; unmeasured."),
    "lute": ("plucked", "Eight courses in G (Woodhouse & Lynch-Aird 2019), the bass courses with an octave string, plucked "
                        "by a finger, through the lute's soundboard and air; unmeasured."),
    "oud": ("plucked", "Six fretless courses tuned CFADGC (D'Addario EJ95A), plucked like a finger (no risha yet), through the oud's soundboard "
                       "and air; unmeasured."),
    # --- S273 (34m-9, NT1 a): der Kern `lipReed` (Klasse 7), geschrieben vom Programm (test_LoopBlech.cpp,
    # LUMIVIZ_BLECH_INSTRUMENTE_SCHREIBEN=1), gestimmt und normiert von InstrumentTuneTool --all --reference; das
    # Alphorn seit S274 (LR11-2 a, RT3 e, BS3 a)
    "trombone": ("wind", "The lips on a Conn 88H tenor trombone (Braden 2006) with mouthpiece and slide, the lip with two "
                         "modes after Cullen et al. 2000, the blowing pressure as the expression; mutes and wah as lanes; unmeasured."),
    "trumpet": ("wind", "The lips on a Smith-Watkins B-flat trumpet (Harrison-Harsley 2018) with three valves and standard "
                        "fingerings, the lip with two modes after Cullen et al. 2000, the blowing pressure as the expression; "
                        "unmeasured."),
    "alphorn": ("wind", "The lips on an alphorn in F-sharp (Marcinnò et al. 2026, 3.40 m) with a bowl-shaped mouthpiece after "
                        "Schneider 1995; it plays the natural tones 2 to 18 only, the other keys are silent; the lip with "
                        "two modes after Cullen et al. 2000, the blowing pressure as the expression; unmeasured."),
}

_KOPF = ("format", "version", "title", "category", "genres", "description", "level", "layers")


def genres_aus_loops():
    """Name eines Instruments -> sortierte Liste der Genres der Loops, in denen es steht."""
    je_instrument = {}
    # S182: auch die Loops der Instrumente mit Kern (modelled_instruments/, ganze Stuecke unter full/) — die Loops der
    # Nuancen tragen kein Genre und zaehlen deshalb nicht
    dateien = (sorted(HIER.glob("*_demo.lvloop")) + sorted((HIER / "genres").glob("*.lvloop"))
               + sorted((HIER / "modelled_instruments").glob("*.lvloop"))
               + sorted((HIER / "modelled_instruments" / "full").glob("*.lvloop")))
    for datei in dateien:
        daten = json.loads(datei.read_text(encoding="utf-8"))
        genre = daten.get("tags", {}).get("genre", "").strip()
        if not genre:
            continue
        for muster in daten.get("patterns", []):
            name = muster.get("instrument")
            if name:
                je_instrument.setdefault(name, set()).add(genre)
    return {name: sorted(genres) for name, genres in je_instrument.items()}


def ergaenze(name, daten, genres=None):
    """`daten` (eine `.lvinst` als dict, Fassung 1, 2 oder 3) als Fassung 3 mit Art, Genres, Beschreibung."""
    if name not in KATALOG:
        raise KeyError(f"{name}: fehlt in KATALOG (asset/loop/instrument_katalog.py)")
    art, beschreibung = KATALOG[name]
    if art not in ARTEN:
        raise ValueError(f"{name}: unbekannte Art {art!r}")
    if genres is None:
        genres = genres_aus_loops()
    if "layers" in daten:
        level, schichten = daten.get("level", 1.0), daten["layers"]
    else:
        # Fassung 1 ist flach: eine Schicht, `level` ist ihre Lautstaerke
        level, schichten = 1.0, [{k: v for k, v in daten.items() if k not in _KOPF or k == "level"}]
    # der Pegel auf den Bezug (S139, Stufe 27c): aus instrument_pegel.PEGEL, ueber 1 in Fassung 13
    level = pegel_level(name, level)
    neu = {
        # mindestens 3; eine Datei mit Feldern einer spaeteren Fassung (Drums: 6) behaelt ihre Zahl
        "format": "lumiviz-instrument", "version": pegel_fassung(level, max(3, int(daten.get("version", 1)))),
        "title": daten["title"],
        "category": art, "genres": genres.get(name, []), "description": beschreibung,
        "level": level, "layers": schichten,
    }
    # die Saiten (Fassung 10, Stufe 23a) bleiben, wie sie sind — ohne das verloere ein Lauf sie still
    if "strings" in daten:
        neu["strings"] = daten["strings"]
    # die Tastatur (Fassung 16, Stufe 31a) ebenso — S157 (31d-8): `grand_piano` traegt sie
    if "keyboard" in daten:
        neu["keyboard"] = daten["keyboard"]
    return neu


def main():
    from make_examples import als_text

    genres = genres_aus_loops()
    dateien = sorted((HIER / "instruments").glob("*.lvinst"))
    fehlen = [d.stem for d in dateien if d.stem not in KATALOG]
    if fehlen:
        raise SystemExit("Nicht im KATALOG: " + ", ".join(fehlen))
    verwaist = sorted(set(KATALOG) - {d.stem for d in dateien})
    if verwaist:
        raise SystemExit("Im KATALOG, aber ohne Datei: " + ", ".join(verwaist))
    for datei in dateien:
        alt = json.loads(datei.read_text(encoding="utf-8"))
        datei.write_text(als_text(ergaenze(datei.stem, alt, genres)), encoding="utf-8", newline="\n")
    ohne = [d.stem for d in dateien if not genres.get(d.stem)]
    print(len(dateien), "Instrumente;", "ohne Genre:", ", ".join(ohne) if ohne else "keins")


if __name__ == "__main__":
    main()
