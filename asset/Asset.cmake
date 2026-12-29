# ==============================================================================
# Asset.cmake — what goes from asset/ next to the exe
# ==============================================================================
#
# THIS is where to list what LumiViz bundles. Nowhere else: the CMakeLists.txt in
# the project root only includes this list, and asset/AssetSync.cmake executes it
# on every build of LumiViz.
# Governing document: projects/apps/LumiViz/docs/core-services/Datenablage_Konzept.md
# (decisions Patrik S114: D2 a, D3 a, D4 a, D10 c).
#
#   lumi_asset(<area> [TO <target>] [ONLY <pattern>...] [WITHOUT <file name>...])
#
#   <area>     folder under asset/ (nested ones too: img/logo/icons)
#   TO         target relative to the folder of the exe; asset/<area> if omitted
#   ONLY       only these patterns, relative to the area, ONE folder per pattern
#              (kit/*.wav does not match subfolders of kit). Without ONLY:
#              everything, with all subfolders.
#   WITHOUT    file names that are not taken along from any folder of the area
#
# The sync copies what has changed and REMOVES from the target what does not (or
# no longer) belong here. So never put anything into the target by hand.
#
# ⚠ OWN WORKS ONLY. What is listed here is distributed with the exe. Third-party
# presets, shaders and textures do not belong here — see
# THIRD_PARTY_NOTICES.md, "Nicht enthaltene Inhalte". The only exception: the
# samples under loop/samples (CC BY 3.0, CC BY 4.0, CC0, with attribution; below at loop) and the
# chord diagrams from chords-db under loop/chords (MIT, with attribution in chords/CREDITS.md; S137). Also left out are
# maintenance notes (README.md), generator scripts and working files.
#
# Changed a file under asset/? Build LumiViz — the program reads the
# copy next to the exe (switch for this: Settings, "Bundled Data").
# ==============================================================================

# ------------------------------------------------------------------------------
# 1. What the program looks up itself         ->  <exe>/asset/<area>
#    (core/Bundled.hpp; a new area needs a caller there)
# ------------------------------------------------------------------------------

# Presets of the effect modules (NodePresetStore)
lumi_asset(nodepresets      WITHOUT "README.md")

# Shader templates (ShaderTemplates)
lumi_asset(shadertemplates  WITHOUT "README.md")

# Karaoke: trail presets (TrailPresetStore) and the karaoke presets beside them
lumi_asset(karaoke          WITHOUT "README.md")

# Composer: fades, shapes, mutes (FormPresets, Mute)
lumi_asset(composer         WITHOUT "README.md")

# Loop: the kit, the bundled samples, the instruments, the computed bodies
# (instrument_bodies/*.lvinstbody — the app reads only bodies, never build plans; BM5 a, S148), the example loops.
# Not: make_*.py, README.md and working files in the folder (test.lvloop,
# DDdemo.lvloop, ...) — an example is named <name>_demo.lvloop or lives under
# genres/; under vergleich/ the comparisons old versus new (S133, make_string_loops.py); under modelled_instruments/ the
# loops of the instruments with a core (S182, IL1 a–IL3 a: per instrument one loop of the nuances, the ensemble, the
# examples per family), under modelled_instruments/full/ whole pieces (nocturne_demo). The samples under samples/ are
# the one exception to "own works only": third-party recordings under CC BY 3.0, CC BY 4.0 and CC0 (decision 2 a, Patrik
# S123) — their attribution samples/CREDITS.md goes along, and THIRD_PARTY_NOTICES.md lists them. CREDITS.md names the
# editions from which public-domain works were transcribed (nocturne_demo, S158). instruments/CREDITS.md names the
# sources of the values of the instruments (IK2-12 a, S177; written by make_instrument_credits.py from
# instrument_quellen.json — the register itself does not go along, WZ2 a). Under midi/ our own MIDI file for trying out
# the import (S301, stage 35e). Never: local/ — instruments and bodies whose licence is not settled (36-10d; not in the
# repo either).
lumi_asset(loop
    ONLY "kit/*.wav"
        "samples/*.wav"
        "samples/noises/*.wav"
        "samples/CREDITS.md"
        "kits/*.lvkit"
        "chords/*.lvchords"
        "chords/CREDITS.md"
        "chords/types.json"
        "instruments/*.lvinst"
        "instruments/CREDITS.md"
        "instrument_bodies/*.lvinstbody"
        "genres/*.lvloop"
        "vergleich/*.lvloop"
        "modelled_instruments/*.lvloop"
        "modelled_instruments/full/*.lvloop"
        "*_demo.lvloop"
        "midi/*.mid"
        "CREDITS.md")

# Shapes (shape/contour): the bundled drawings. Not: make_contours.py
# and README.md.
lumi_asset(contours
    ONLY "*.lvcontour")

# Format icons (PresetTypeIcons) and the script that registers them in Windows.
# Not: the Python scripts that generate them.
lumi_asset(img/logo/icons
    ONLY "*.ico"
        "*.svg"
        "register_file_icons.ps1")

# ------------------------------------------------------------------------------
# 2. Collections the user opens                    ->  <exe>/<name>
# ------------------------------------------------------------------------------

# Bundled presets (S73) — maintenance: asset/presets/README.md.
# UI/StartPreset.hpp hard-codes <exe>/presets/avs/EyeCandy2/02_flowers.avs.
lumi_asset(presets TO "presets" WITHOUT "README.md")

# To be clarified later, without priority (Patrik S114): examples from
# examples, composits, shadertoys, effectchain — check the origin first,
# folder by folder.
