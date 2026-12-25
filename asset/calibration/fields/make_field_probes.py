# -*- coding: utf-8 -*-
"""Creates the field probes (strand E, concept §9): one preset per module and per field.

The input is `inventory_docs.json` (harvest_field_docs.py) — that is, the machine-
derived list of ALL fields with default, value range and, for script fields,
the writable variables.

Per node type this creates:
  <typkey>/_default.lvfx   background + device under test, all fields at their default
  <typkey>/<field>.lvfx    the same, EXACTLY one field deviating

The verdict comes from `run_field_probes.py`: if the two images do not
differ, the field cannot have an effect. Because both runs see the same background and
the same synthetic audio, everything cancels out except the field.

--------------------------------------------------------------- the counter value
A preset is only as good as its counter value. The rules, in this order:

  bool          inverted
  number with a range     the permissible value with the LARGEST distance from the default
                          (lo or hi) — small steps vanish in the noise
  number without a range  0 -> 1, otherwise triple
  color         0xFF00FF (clearly different from any usual default)
  color table   strong colors, deviating at EVERY position — for a table
                of fixed length as many as it has positions (see below)
  script field  `<variable> = <its counter value>` — the variables are given in
                the Doxygen of the struct, their range in the panel. So the formula
                is not guessed but derived from the same knowledge as the
                counter value of the field itself.
  text/other    only via HANDCRAFTED (below) — an image path or a
                Movement expression cannot be derived.

Where a rule misses, the runner reports "no difference". That is then
NOT a finding about the field but one about the counter value — it belongs in HANDCRAFTED.
This distinction is the reason why the report knows two verdicts.

Usage:  python make_field_probes.py [typkey ...] [--out DIR]
"""
from __future__ import annotations

import argparse
import base64
import json
import sys
from pathlib import Path

import lvfx_lib as L

# The test asset of the image nodes: 16x16 with four quadrants (red/green/blue/white).
# Deliberately tiny and embedded — `imageData` carries the image file as base64, so
# a chain stands on its own (decision S53) and the probe needs no
# search path. The four quadrants make mirroring and channel errors visible,
# just like the color fields of the background.
TEST_IMAGE_B64 = base64.b64encode((Path(__file__).parent / "testbild.png")
                                .read_bytes()).decode("ascii")

# The test videos (make_test_video.py). The AVI node loads from disk via Video for
# Windows, not embedded.
#
# BARE NAME, no absolute path (S73): since S73 `loadChainFile` also calls
# `resolveAviPaths` — the upward search finds the file from the probe folder,
# two levels up. Before, `.resolve()` stood here, and the generated
# probes carried the absolute path of their creator: dead on every other
# machine, and the user name was in the public repo.
TEST_VIDEO = "testvideo.avi"
# 24 bits, the normal case for uncompressed AVIs — until S55 `runAvi` silently
# discarded exactly these. That is why the two path probes run on it:
# if the fix breaks, `avi.filename` immediately reports STUMM.
TEST_VIDEO24 = "testvideo24.avi"

# EXCEPTION `avi.resolvedPath`: this field IS the absolute path — the probe
# sets it without `filename`, and `resolveAviPaths` deliberately does not touch a
# `resolvedPath` that is set. A relative value would have no effect there,
# so it stays with the resolved path. This one probe is therefore tied to the
# machine on which it was created and has to be rebuilt before use.
TEST_VIDEO24_ABS = (Path(__file__).parent / "testvideo24.avi").resolve().as_posix()

HERE = Path(__file__).parent
DOCS = HERE / "inventory_docs.json"
OUT = HERE / "probes"

# Fields whose counter value can NOT be derived — by hand here, with the
# reason. Empty value = deliberately skipped (cannot be checked meaningfully).
HANDCRAFTED: dict[str, object] = {
    # Timescope: the counter value 0 was pixel for pixel the same mode as
    # the default — the probe reported STUMM although the field has an effect. Measured
    # (S56): blend 0 against the default 0.0000 · blend 1 0.0249 · blend 2 0.1815.
    #
    # The reason is NOT that the struct default 3 ("follow the Set Render
    # Mode") amounts to that node's default 0 — that was my first, imprecise
    # explanation. The deserializer carries its OWN default for this field,
    # namely 0; so a loaded probe gets 0 directly. One of
    # 20 such cases of double maintenance, guarded since S56 (`test_FieldInventory.cpp`,
    # "the defaults are maintained only ONCE") and kept as a work list in
    # `Offene_Punkte.md §1d`.
    #
    # 2 (50/50) is used because it is the only one that does not coincide with the
    # default even if a Set Render Mode with a different
    # `lineBlend` gets into the background later.
    "timescope.blend": 2,
    # The Text node advances the word after `normSpeed` frames. The
    # rule value (range 1..600 -> 600) NEVER changes within 181 frames, and the
    # default 15 lands on word 0 of four again after 12 changes — both
    # show the same word. 60 gives three changes and thus word 3 (S56).
    "text.normSpeed": 60,
    # `feedback` means "trail persistence 0..1", but the shader reads it only
    # as a SWITCH (`params.feedback > 0.01f ? 2 : 0`,
    # MultiEffectVisualizer.cpp:10506). The rule value 1.0 is thus the same
    # mode as the default 0.5. Only 0 changes it. That the field promises a
    # strength and delivers a switch is recorded as an observation in
    # `Offene_Punkte.md` — here it is only about an effective counter value.
    "fractalZoomer.feedback": 0.0,
    # Kleinian colors via `fract(number of reflections * colorScale)`, and the
    # number of reflections is an INTEGER: every integer value gives exactly
    # 0, i.e. a single-color disc. In the range 0.01..8.0 the rule picks the
    # largest distance from the default — and thus ended up at 8.0, the next
    # integer value. Two identical images, verdict "mute" (S56).
    "kleinian.colorScale": 0.45,
    # ---------------------------------------------------------------- S56
    # Interferences: `rotation` is a FULL turn in 0..255 — the
    # rule value 255 is the same position as the default 0.
    "interferences.rotation": 64,
    # The inversion loop breaks as soon as the point is OUTSIDE the inversion
    # circle once (`else break`) — so it runs only a few rounds,
    # and the upper limit 200 (the rule value for default 30) no longer changes anything.
    # A counter value must CUT OFF the tiling, not extend it.
    "kleinian.iterations": 1,
    # Movement: the expression IS the field. `d=d*0.5` pulls the image to the center —
    # immediately visible on the color fields of the background.
    "movement.code": "d=d*0.5",
    # Dynamic Movement / Distance Modifier / Shift: the same logic.
    "dynamicMovement.pointCode": "d=d*0.5",
    # Dynamic Distance Modifier: the field is called `pixelCode`, not `code` —
    # that is what the probe failed on first, not the formula. `d` is a
    # normalized distance (in: target, out: source), so `d=d` is the
    # identity and `d=d*0.6` a compression. Both proven on the original
    # (r_ddm.cpp:287-289) and measured: empty and `d=d` deliver the same image,
    # `d=d*0.6` a different one.
    "dynamicDistanceModifier.pixelCode": "d=d*0.6",
    # The slot probes of these two nodes write to `reg00` — their
    # point code reads it (see BASE_CONFIG). `reg00` is preset-global and
    # survives the change of slot, a local variable would not.
    **{f"dynamicDistanceModifier.{f}": "reg00=1.4"
       for f in ("initCode", "frameCode", "beatCode")},
    **{f"triangle.{f}": "reg00=1" for f in ("initCode", "frameCode", "beatCode")},
    "texerII.initCode": "reg00=0.1",
    # Blend controls whose rule value (largest distance) falls on a mode
    # that looks like the default on our background. 50/50 is
    # the mode that always differs visibly.
    "starfield.blend": 2,
    "bufferSave.blend": 2,
    "texer.blend": 2,
    "dotGrid.blend": 2,
    # Movement: the two built-in modifications are 1 ("slight fuzzify",
    # barely visible) and 7 ("blocky partial out", clear). The rule value
    # takes 1 and vanishes in the noise.
    "movement.builtinRemap": 7,
    # SuperScope: 1 (lines) versus 2 (thick lines) looks almost identical at the
    # same line width — the jump to DOTS is the
    # visible change of the drawing kind.
    "superScope.renderMode": 0,
    # (`rotatingStars.bandHi` stood here with the counter value 5 — with
    # this test signal it is fundamentally not checkable and has therefore been moved to
    # NOT_CHECKABLE, including the proof.)
    # 3D camera: the depth of the look-at target. It ADDITIONALLY needs a
    # look-at target beside the axis (see BASE_CONFIG) — otherwise every value is
    # the same viewing direction.
    "camera3d.tz": 3.0,
    # Convolution: a CONVOLUTION KERNEL is not a color table. The list rule
    # filled all 49 positions with palette colors (weights around 16 million) —
    # the image overdrives completely and the probe reports "has an effect" without
    # having measured anything. The Laplace kernel is the same one that the
    # base configuration of the neighboring fields uses (S57).
    "convolution.kernel": ([0] * 16 + [0, -1, 0] + [0] * 4 + [-1, 4, -1] +
                           [0] * 4 + [0, -1, 0] + [0] * 16),
    # Effect List: the LENGTH of the beat window in frames. The damping for
    # wide ranges (1..200 with default 1) made triple of it, i.e.
    # 3 — and with a final frame five frames after the beat (186, see runner)
    # three frames have expired just as one has. Both windows closed,
    # both images equal, verdict "mute" (S57). For a frame COUNT the
    # wide value is the right one: 200 keeps the window open over the whole run.
    "list.onBeatFrames": 200,
    # Multi Delay: the SUCCESSOR reads the shared buffer back (mode 2),
    # so the device under test must WRITE it. The rule value 2 made both of them
    # readers — the ring stayed empty, and "off" (0) and "read" (2) are the same
    # no-op on an empty ring (S57).
    "multiDelay.mode": 1,
    # Buffer Blend: `8` means "the current frame", `0..7` a storage slot
    # (`bufA >= 8 ? cur : poolTexture(bufA)`). The harvester finds no range for
    # these two fields, so the fallback rule "triple" applied — and 24
    # is the current frame just like the default 8. Two identical images.
    "bufferBlend.bufferA": 0,
    "bufferBlend.bufferB": 0,
    # Effect List: the variables of its slots are `enabled`, `clear`, `beat`,
    # `alphain`, `alphaout` — a derived counter value sets one of them in the
    # INIT slot, and the frame slot overwrites it again one line later.
    # So here the init slot can only have an effect via a shared variable
    # (the same design as Triangle/DDM): it sets `reg00`, the frame slot of the
    # base configuration reads it as `enabled`.
    "list.initCode": "reg00=1",
    # Triangle: the derived counter value sets variables but no CORNERS —
    # so the node draws nothing, and the comparison runs against a
    # ground that draws nothing either. A point code IS the geometry here
    # (the same logic as with Movement).
    "triangle.pointCode": ("x1=-0.8;y1=-0.6; x2=0.8;y2=-0.6; x3=0;y3=0.8; "
                           "red=1;green=0.3;blue=0"),
    # Global Variables sets preset-wide registers; this only becomes visible
    # in a node after it that reads them (see SUCCESSORS).
    **{f"jherikoGlobal.{f}": "reg00=0.9"
       for f in ("initCode", "frameCode", "beatCode")},
    "dynamicShift.frameCode": "x=x+0.2; y=y+0.1",
    # Images: `imageData` carries the file itself, so the test image is the
    # counter value. `filename`, on the other hand, is only the note of origin — it draws
    # nothing and therefore gets no probe.
    "picture.imageData": TEST_IMAGE_B64,
    "pictureII.imageData": TEST_IMAGE_B64,
    "texer.imageData": TEST_IMAGE_B64,
    "texerII.imageData": TEST_IMAGE_B64,
    # (`*.filename` is now in NOT_CHECKABLE — it is a note of origin,
    # loading is done from `imageData`. As an empty HANDCRAFTED entry it looked like
    # open work although it is done.)
    # BIT FIELDS: the rule value (largest distance in the range) only adds bits.
    # `mirror.mode` 4 -> 12 means "left→right AND right→left" and looks
    # like the default on the background. A counter value must change the
    # AXIS here, not increase the number of bits (finding S54).
    "mirror.mode": 1,  # 4 = left→right, 1 = top→bottom
    # 3D camera: default 0 for position and look-at target, panel range ±1000. The
    # extreme value pushes the camera out of the scene — then BOTH are empty and the
    # probe reports "mute". These values shift visibly without losing the
    # scene (look-at target is at the origin, object fills [-1,1]).
    "camera3d.px": 1.5, "camera3d.py": 1.5,
    # `tz` is deliberately NOT here: it had a second entry further up
    # (3.0), and in a Python dict the LATER one wins — the 0.6 silently made the
    # correction ineffective. Exactly the own goal from S56, only the other way round
    # (the new line stood before the old one).
    "camera3d.tx": 0.6, "camera3d.ty": 0.6,
    "camera3d.fogStart": 2.0, "camera3d.fogEnd": 5.0,
    # Colorfade reorders the three faders per pixel by the channel order: the
    # SECOND always lands on the largest channel (r_colorfade.cpp:176-186).
    # On our test bars that is 255 — a POSITIVE counter value is
    # clipped away there and the probe reports "weak". The default is -8, so the
    # distance rule picks +32; but here the direction counts, not
    # the distance (finding S55). `faderG` does not need the entry: its
    # default is +8, so the rule value is -32 anyway.
    "colorfade.beatFaderG": -32,
    # Beat WINDOW: the rule value would be triple the default, i.e. 3 — with
    # a run length of 55 (24 frames after the beat) a window of 3
    # has expired just as one of 1. 30 lasts to the end.
    "colorfade.onBeatFrames": 30,
    "avi.filename": TEST_VIDEO24,
    "avi.resolvedPath": TEST_VIDEO24_ABS,
    # ------------------------------------------------------------------------
    # EFFECT scripts (S55). Not to be confused with the PARAMETER scripts of
    # strand D: those compute the fields of the node once per frame, and
    # the harvester itself reads their variables from `runParamScript`. The ones here
    # run per point / grid point / table entry, have an entirely different
    # set of variables and their own carrier (ScriptSlotHost, ScriptGrid,
    # ScriptLut) — so there is nothing to derive, only to insert. A
    # counter value here is simply a DIFFERENT expression.
    # The point/curve slots themselves NO longer need HANDCRAFTED: since S55
    # `harvest_field_docs.py` harvests the variables of these carriers (third
    # mechanism, `number("…")` in the renderer or in the module), and the generator
    # builds the same probes from them as for the parameter scripts.
    #
    # Init/frame/beat of THESE nodes remain manual work, for a
    # reason that no harvest can know: the point/curve code runs
    # AFTERWARDS and per element — it overwrites everything a frame slot
    # wrote to the same variable. Measured: with the automatic
    # counter value all three slots of Color Modifier and Dynamic
    # Movement reported "mute". So the slot under test writes `reg00`, and the
    # point code from the BASE_CONFIG reads it — the same design as with
    # Triangle and DDM since S54.
    **{f"superScope.{f}": "reg00=0.75"
       for f in ("initCode", "frameCode", "beatCode")},
    **{f"dynamicMovement.{f}": "reg00=1.6"
       for f in ("initCode", "frameCode", "beatCode")},
    **{f"colorModifier.{f}": "reg00=0.15"
       for f in ("initCode", "frameCode", "beatCode")},
    # ------------------------------------------------------------------------
    # Color gradients: the counter value is another valid name from the
    # registry (ColorGradientModule: Fire · Ocean · Neon · Rainbow · Sunset ·
    # Forest · Ice · Lava · Galaxy · Monochrome). `Monochrome` is the
    # clearest contrast to any colorful default — only a node that
    # itself defaulted to monochrome would need a different one.
    **{f"{t}.gradientPreset": "Monochrome"
       for t in ("domainWarp", "flame", "fractal2D", "fractal3D",
                 "fractalZoomer", "kleinian", "lyapunov", "reactionDiffusion",
                 "strangeAttractor", "superScope")},
    # Text node: the default is empty, so ANY text is the counter value.
    # The font needs a text, otherwise nothing is there (see BASE_CONFIG).
    "text.text": "LumiViz;Sonde",
    "text.fontFace": "Impact",
    # Lyapunov: the sequence is the pattern itself (A/B), default `AB`.
    "lyapunov.sequence": "AABAB",
    # Default 0 and no declared range — the distance rule has nothing to
    # hold on to. 0.05 rad/frame rotates visibly without
    # overdoing it.
    "fractalZoomer.rotationSpeed": 0.05,
    # (The pure note fields are now in NOT_CHECKABLE as well.)
}


TRI_POINTS = ("x1=-0.6;y1=-0.5; x2=0.6;y2=-0.5; x3=0;y3=0.6; "
              "green=0.6;blue=0")

# BACKGROUND PER TYPE: whatever draws only a fraction of the image per frame
# needs a background that clears only ONCE.
#
# Timescope draws a column ONE PIXEL wide per frame and moves it on by
# one (`rt.timescopeX`). The background paints over it again in the next frame
# — so the final image contains exactly ONE column out of 320. All eight fields
# were therefore below the SCHWACH threshold (MAE 0.0004..0.0009) although they
# visibly have an effect: the probe measured 1/320 of their effect (finding S55).
#
# With `onlyFirst` the columns accumulate over the whole run length. The
# bars and the diagonal are still drawn every frame — so they stay
# as orientation and cut out only their own rows.
BACKGROUND_PER_TYPE: dict[str, bool] = {
    "timescope": True,
}

# BASE CONFIGURATION: fields that can only have an effect in company.
#
# `mirror.slower` controls the step size of a RAMP — without `smooth` there is
# no ramp, and the field then rightly has no effect. A preset that changes only
# `slower` reports "STUMM" and looks like a finding, but is
# one about the test setup. The extra fields go into BOTH presets of the pair
# (default AND set), so that still only the one field differs.
BASE_CONFIG: dict[str, dict] = {
    "mirror.slower": {"smooth": True},
    # The same logic as with Movement, different nodes: without an expression the
    # effect is the identity, its other fields cannot show anything.
    # `bilinear` (intermediate values when sampling) only shows with a mapping
    # that hits between the pixels — a smooth compression does that.
    **{f"dynamicDistanceModifier.{f}": {"pixelCode": "d=d*0.63"}
       for f in ("subpixel", "blend")},
    # In a point node init/frame/beat can only have an effect via a SHARED
    # variable: the point code runs per pixel and overwrites `d`
    # anyway. So the slot under test sets `reg00`, and the point code reads
    # it. This way the probe really measures the slot and not the point code.
    **{f"dynamicDistanceModifier.{f}": {"pixelCode": "d=reg00"}
       for f in ("initCode", "frameCode", "beatCode")},
    "triangle.filled": {"pointCode": TRI_POINTS},
    # `lineWidth` draws only the OUTLINE — a filled triangle has none.
    "triangle.lineWidth": {"pointCode": TRI_POINTS, "filled": False},
    **{f"triangle.{f}": {"pointCode": TRI_POINTS + "; red=reg00"}
       for f in ("initCode", "frameCode", "beatCode")},
    # Color Modifier is a lookup table: without a curve no change.
    # `recompute` controls WHETHER it is recomputed every frame — that only shows
    # with a curve that changes over time. With a static one
    # both give the same image, and the probe rightly reports "mute".
    # `loadMode` determines when the init slot runs again — without init code
    # there is nothing to repeat. The expression must also depend on
    # time, otherwise every pass delivers the same value.
    "jherikoGlobal.loadMode": {"initCode": "reg00=0.2+0.7*sin(time)"},
    # The default is `mode = 0` (= off). Only as a writer (1) does the node
    # have any task at all in which buffer and delay show.
    **{f"multiDelay.{f}": {"mode": 1}
       for f in ("buffer", "delay", "useBeats", "initCode", "frameCode",
                 "beatCode")},
    "colorModifier.recompute": {"levelCode": "red=red*(0.5+0.5*sin(time)); "
                                             "green=green*0.5"},
    # The slot under test writes `reg00`, the curve reads it — otherwise the
    # probe measures the curve instead of the slot (S55, the same design as Triangle/DDM).
    **{f"colorModifier.{f}": {"levelCode": "red=reg00; green=green*0.5"}
       for f in ("initCode", "frameCode", "beatCode")},
    # Point nodes: without point code they draw nothing, and their init/frame/
    # beat slots can only have an effect via a shared variable.
    **{f"superScope.{f}": {"pointCode": "x=i*2-1; y=reg00*sin(i*6.283); "
                                        "red=1; green=1; blue=0.2"}
       for f in ("initCode", "frameCode", "beatCode")},
    **{f"dynamicMovement.{f}": {"pointCode": "d=d*reg00"}
       for f in ("initCode", "frameCode", "beatCode")},
    # Without text the node draws nothing, and then no font can have an effect.
    "text.fontFace": {"text": "LumiViz"},
    # Without a mapping Movement is the identity — border handling, arithmetic
    # and intermediate values cannot show anything then.
    # `wrap` only shows when something runs beyond the border — a
    # mapping INWARD (d*0.5) can never trigger it. And the expression must be
    # POLAR: without `rectCoords` Movement reads `d`/`r`, an `x=x+0.6`
    # moves nothing there (finding S54).
    "movement.wrap": {"code": "d=d*2.2"},
    "movement.rectCoords": {"code": "x=x+0.2; y=y*0.8"},
    "movement.subpixel": {"code": "d=d*0.97; r=r+0.05"},
    "movement.sourceMapped": {"code": "d=d*0.5"},
    "movement.blend": {"code": "d=d*0.5"},
    # Mosaic blends back only on a beat; without onBeat the ramp never runs.
    "mosaic.quality2": {"onBeat": True},
    "mosaic.durationFrames": {"onBeat": True},
    # Conversely: the switch itself only shows if the beat quality
    # DIFFERS from the normal one — otherwise it switches to the same value.
    "mosaic.onBeat": {"quality2": 4},
    # Without content the Text node draws nothing — then no font,
    # no alignment and no color can show anything (20 of 20 mute, S54).
    **{f"text.{f}": {"text": "LumiViz"}
       for f in ("blend", "color", "fontHeight", "fontWeight", "hAlign", "vAlign",
                 "italic", "insertBlank", "normalizeSize", "onBeat", "outline",
                 "outlineColor", "randomPos", "shadow", "shiftSpeed", "speed",
                 "wordWrap", "x", "y", "beatFrames", "fontFamily", "initCode",
                 "frameCode", "beatCode")},
    # Text fields that need a second ingredient: there is an outline only if it is
    # switched on; a shift is only seen with speed; a beat behavior
    # only when it is on; a random word only with several words.
    "text.outlineColor": {"text": "LumiViz", "outline": True},
    "text.outlineSize": {"text": "LumiViz", "outline": True},
    "text.underline": {"text": "LumiViz", "fontHeight": 40},
    # `shiftSpeed` and `normalizeSize` do NOT exist in this node — until S56 the
    # three entries stood here with an invented neighbor and thus
    # had no effect (finding of the table guard above). And where one word
    # is swapped for another, SEVERAL are needed: with only "LumiViz"
    # every word change shows the same word again.
    #
    # The separator is a SEMICOLON (`r_text.cpp`, see `TextParams::text`) —
    # "Lumi;Viz;Test;Wort" is ONE word with spaces, and the four
    # word change fields therefore rightly stayed mute (S56, second attempt).
    "text.xShift": {"text": "LumiViz"},
    "text.yShift": {"text": "LumiViz"},
    "text.onBeatSpeed": {"text": "Lumi;Viz;Test;Wort", "onBeat": True},
    "text.normSpeed": {"text": "Lumi;Viz;Test;Wort"},
    "text.randomWord": {"text": "Lumi;Viz;Test;Wort"},
    "text.onBeat": {"text": "Lumi;Viz;Test;Wort", "onBeatSpeed": 20},
    # Without a video the AVI node draws nothing, and then no control can have an effect.
    **{f"avi.{f}": {"filename": TEST_VIDEO, "resolvedPath": TEST_VIDEO}
       for f in ("adapt", "blend", "speedMs")},
    # `persist` is the LENGTH of the beat window, and this window is only
    # queried when `adapt` is on (`runAvi`: blend = adapt ? … : params.blend).
    # Without the switch the field rightly has no effect. Additionally it needs a
    # final frame without a beat — in the beat frame the window is ALWAYS open
    # (`m_frameBeat || aviPersistLeft > 0`), so see FRAMES_PER_FIELD.
    "avi.persist": {"filename": TEST_VIDEO, "resolvedPath": TEST_VIDEO,
                    "adapt": True},
    # The normal faders need NO base configuration but a
    # final frame without a beat — see FRAMES_PER_FIELD in the runner. The attempt
    # to close the beat window here with `onBeatFrames: 0` had
    # no effect: the validator raises every 0 to 1 (EffectChain.hpp:2255,
    # contract `>= 1`, panel range 1..200). The probe thus stood on
    # the same window as its comparison image and measured only the
    # BEAT faders in the beat frame — "STUMM" three times, which it was not (finding S55).
    # Bump: `depth2` and `durationFrames` describe the beat RAMP — without
    # `onBeat` it does not exist. And without a moving light source the image stays
    # the same over the frames, and then the ramp shows nothing either. Until S56 both were
    # missing here only because the struct carried demo frame code as its
    # default; that was dropped with the SSOT conversion (§1d), and the
    # probe must now bring it along itself.
    **{f"bump.{f}": {"onBeat": True,
                     "frameCode": "x=0.5+cos(t)*0.3; y=0.5+sin(t)*0.3; t=t+0.1;"}
       for f in ("depth2", "durationFrames")},
    # ---------------------------------------------------------------- S56
    # Effect List: the container draws nothing itself, its controls only
    # determine HOW the result of the children gets into the image. Each of them
    # presupposes a mode.
    "list.inAdjustAlpha": {"blendIn": 10},    # 10 = Adjustable
    "list.outAdjustAlpha": {"blendOut": 10},
    "list.bufferIn": {"blendIn": 12},         # 12 = Buffer
    "list.bufferInInvert": {"blendIn": 12},
    "list.bufferOut": {"blendOut": 12},
    "list.bufferOutInvert": {"blendOut": 12},
    "list.onBeatFrames": {"onBeatRender": True},
    # The EEL slots of the list only run with `useCode`; the frame slot switches
    # via `enabled`, the init slot can only have an effect via a shared variable
    # (the same design as Triangle/DDM).
    "list.useCode": {"frameCode": "enabled=0"},
    "list.frameCode": {"useCode": True},
    "list.initCode": {"useCode": True, "frameCode": "enabled=reg00"},
    # The beat window of the Effect List controls ONLY statically
    # disabled lists — that is what the renderer does and it is true to the reference
    # (`r_list enabled() = !bit1 || fake_enabled`; an enabled list
    # always renders, `beat_render` has no effect on it). Without
    # `enabled: false` both fields have no effect by design (S56).
    "list.onBeatRender": {"enabled": False},
    "list.onBeatFrames": {"enabled": False, "onBeatRender": True},
    # Interferences: the `*2` values are the BEAT targets, `speed` the duration of the
    # transition there — without `onBeat` the transition does not exist.
    **{f"interferences.{f}": {"onBeat": True}
       for f in ("alpha2", "distance2", "rotationInc2", "speed")},
    # Color Clip: `distance` is the hit radius of mode 3 ("near"); modes
    # 1/2 only compare against the threshold.
    **{f"colorClip.{f}": {"mode": 3}
       for f in ("distance", "initCode", "frameCode", "beatCode")},
    # Brightness: without a change to the channels the node changes nothing,
    # and then the exclusion cannot exclude anything either.
    "brightness.exclude": {"red": 2000},
    "brightness.color": {"exclude": True, "red": 2000},
    "brightness.distance": {"exclude": True, "red": 2000},
    # Convolution: with the identity kernel (default) the image stays the same —
    # magnitude, edge kind and double application cannot show anything then.
    **{f"convolution.{f}": {"kernel": [0]*16 + [0, -1, 0] + [0]*4 + [-1, 4, -1] + [0]*4 + [0, -1, 0] + [0]*16}
       for f in ("absolute", "twoPass")},
    # edgeMode ("wrap") = psubw instead of psubusw — has an effect ONLY at scale >= 2 (at
    # scale 1 the original JIT emits no division path and wrap has
    # no effect; measured on the APE in S60). The Laplace kernel supplies the
    # necessary NEGATIVE intermediate values, scale 2 the division path.
    "convolution.edgeMode": {"kernel": [0]*16 + [0, -1, 0] + [0]*4 +
                                       [-1, 4, -1] + [0]*4 + [0, -1, 0] + [0]*16,
                             "scale": 2},
    # 3D camera: the camera is on the z axis (`pz` = 3.73) and looks at
    # (0, 0, `tz`). The viewing direction is NORMALIZED — so for every tz < pz
    # it is exactly (0, 0, -1), the magnitude cancels out. The
    # depth of the look-at target only becomes an ANGLE when the target lies beside the
    # axis (S57: with tx = 0.6 then MAE 0.0345).
    "camera3d.tz": {"tx": 0.6},
    # Terrain 3D: the palette runs over the height (`colorLow` in the valley,
    # `colorHigh` at the summit). With the default `ringAmp` = 1 the
    # spectrum pushes the whole terrain upward — then ONLY the summit color is in
    # the image and the valley color cannot show anything. Without ring injection and with
    # a wide height span both are visible (S57: MAE 0.0580).
    "terrain3d.colorLow": {"ringAmp": 0.0, "baseAmp": 0.5},
    # Water Bump places the drop at a RANDOM position as long as
    # `randomDrop` is on — the fixed position is then not read at all.
    "waterBump.dropX": {"randomDrop": False},
    "waterBump.dropY": {"randomDrop": False},
    # Roto Blitter: 31 is the neutral value for zoom and rotation. A
    # beat jump to the same value is no jump, and a direction reversal
    # needs a direction.
    "rotoBlitter.zoomScale2": {"beatZoomJump": True},
    "rotoBlitter.beatZoomJump": {"zoomScale2": 12},
    "rotoBlitter.beatReverse": {"rotDir": 45},
    "rotoBlitter.beatReverseSpeed": {"rotDir": 45, "beatReverse": True},
    # Starfield / Moving Particle / Mosaic: the same design — a beat target value
    # without the beat jump switched on, and a beat jump to the same value.
    "starfield.beatSpeed": {"onBeat": True},
    "starfield.durationFrames": {"onBeat": True, "beatSpeed": 24.0},
    "movingParticle.size2": {"onBeatSize": True},
    "movingParticle.onBeatSize": {"size2": 24},
    # Set Render Mode / Buffer Save / Color Map: the adjustable alpha only has an effect
    # in the adjustable mode — and its NUMBER is different in every node,
    # because they are three different enumerations. Whoever guesses one of them
    # silently clamps to the wrong one: `lineBlend` is clamped to 0..9
    # (`runSetRenderMode`), so the guessed 10 became 9 = Minimum, and
    # `adjustAlpha` was considered mute for two full runs (S57).
    #   setRenderMode.lineBlend  panel list 0..9, Adjustable = 7
    #   bufferSave.blend         enum BlendMode,  Adjustable = 10
    #   colorMap.blendMode       own list,        Adjustable = 9
    "setRenderMode.adjustAlpha": {"lineBlend": 7},
    "setRenderMode.overrideBlend": {"lineBlend": 9},   # 9 = Minimum, clear
    "bufferSave.adjustAlpha": {"blend": 10},
    "colorMap.adjustBlend": {"blendMode": 9},
    # Color gradient stops: position and color are a PAIR. The node drops
    # one list without the other.
    "colorMap.stopPos": {"stopColor": [0xFF0000, 0x0000FF]},
    "colorMap.stopColor": {"stopPos": [0, 255]},
    # Host group: Adjustable likewise.
    "hostgroup.outAdjustAlpha": {"blendOut": 10},
    # SuperScope: the color table is only read in the table mode —
    # with `colorBlend = 0` (default) the color gradient wins.
    "superScope.colors": {"pointCode": "x=cos(i*6.28)*0.7; y=sin(i*6.28)*0.7",
                          "colorBlend": 1},
    "superScope.colorCycleFrames": {"pointCode": "x=cos(i*6.28)*0.7; y=sin(i*6.28)*0.7",
                                    "colorBlend": 1,
                                    "colors": [0xFF0000, 0x00FF00]},
    # SuperScope 3D draws nothing without point code.
    **{f"superScope3d.{f}": {"pointCode": "x=cos(i*6.28)*0.6; y=sin(i*6.28)*0.6; "
                                          "z=0; red=1; green=1; blue=1"}
       for f in ("pointCount", "audioChannel", "spectrumSource")},
    # Texer II: every other field needs an image and points, otherwise
    # the node draws nothing.
    **{f"texerII.{f}": {"imageData": TEST_IMAGE_B64,
                        "pointCode": "x=(i*2)-1; y=sin(i*6.28)*0.5; "
                                     "sizex=2; sizey=2; red=1; green=0.5; blue=0.2"}
       for f in ("colorFiltering", "resizing", "wrapAround")},
    "texerII.imageData": {"pointCode": "x=(i*2)-1; y=sin(i*6.28)*0.5"},
    "texerII.pointCode": {"imageData": TEST_IMAGE_B64},
    # Texer II draws one sprite per point — without point code no points.
    # Since S56 the point code is no longer a default in the struct (§1d),
    # so the probe brings it along itself.
    #
    # And it needs an `n`: unlike SuperScope, Texer II has NO
    # `pointCount` field — the number of sprites comes solely from the init slot.
    # Without it the point code runs zero times. Measured (S56): the node with
    # image and point code but without `n` is pixel for pixel the same image as
    # NO node at all (MAE 0.0000) — that is why all five fields were mute.
    **{f"texerII.{f}": {"imageData": TEST_IMAGE_B64,
                        "initCode": "n=48",
                        "pointCode": "x=(i*2)-1; y=sin(i*6.28)*0.5; "
                                     "sizex=2; sizey=2; "
                                     "red=1; green=0.5; blue=0.2"}
       for f in ("blend", "colorFiltering", "resizing", "wrapAround",
                 "frameCode", "beatCode")},
    # The init slot itself is checked — its `n` must then not already be in the
    # base; the frame slot brings the points along.
    "texerII.initCode": {"imageData": TEST_IMAGE_B64,
                         "frameCode": "n=48",
                         "pointCode": "x=(i*2)-1; y=sin(i*6.28)*0.5; "
                                      "sizex=2; sizey=2; red=reg00"},
    "texerII.imageData": {"initCode": "n=48",
                          "pointCode": "x=(i*2)-1; y=sin(i*6.28)*0.5; "
                                       "sizex=2; sizey=2"},
    "texerII.pointCode": {"imageData": TEST_IMAGE_B64, "initCode": "n=48"},
    # Blitter Feedback: `scale2` is the BEAT target value, `onBeat` the jump
    # there — a jump to the same value is no jump.
    "blitterFeedback.scale2": {"onBeat": True},
    "blitterFeedback.onBeat": {"scale2": 120},
    # Interleave jumps to x2/y2 only on a beat.
    "interleave.x2": {"onBeat": True},
    "interleave.y2": {"onBeat": True},
    "interleave.beatDuration": {"onBeat": True},
    # Timescope: the channel only has an effect once it is applied (S54).
    "timescope.channel": {"useChannel": True},
    # Fog is off as long as `fogStart >= fogEnd` (so says the header) — without an
    # end behind it neither start nor color can show anything.
    "camera3d.fogStart": {"fogEnd": 8.0},
    "camera3d.fogColor": {"fogStart": 2.0, "fogEnd": 5.0},
    # --- from the first full run (S54) ---
    # Julia seed and shape coefficients only count in the types that read them; with
    # the default (Mandelbrot or Mandelbulb) the shader does not read them.
    #
    # The key is called `ftype`, NOT `type` — in the node JSON `type` is
    # the NODE TYPE. Until S56 `{"type": 1}` stood here, and that turned the
    # Fractal node into the unknown type "1": the deserializer deliberately builds
    # a passthrough from it, both images of the pair stayed empty, and eight
    # probes reported STUMM. Exactly the pitfall the comment at
    # SUCCESSORS warns of — now guarded (see the check of BASE_CONFIG in main()).
    "fractal2D.juliaX": {"ftype": 1},     # 1 = Julia
    "fractal2D.juliaY": {"ftype": 1},
    "fractal2D.power": {"ftype": 4},      # 4 = Multibrot (exponent)
    "fractalZoomer.juliaX": {"ftype": 1},
    "fractalZoomer.juliaY": {"ftype": 1},
    "fractal3D.juliaX": {"ftype": 3},     # 3 = quaternion Julia, not 1
    "fractal3D.juliaY": {"ftype": 3},
    "fractal3D.juliaZ": {"ftype": 3},
    "fractal3D.juliaW": {"ftype": 3},
    "fractal3D.scale": {"ftype": 1},      # 1 = Mandelbox
    "fractal3D.fold": {"ftype": 1},
    # Vignette strength without the vignette switched on.
    "bloom.vignetteStrength": {"vignette": True},
    # SuperScope draws nothing without point code — color, point size and
    # drawing kind cannot show anything then.
    # `colorBlend = 0` (default) colors via the GRADIENT — the color table
    # is then not read at all, and table and cycling are rightly
    # mute. Only mode 1 (table) makes them measurable (S56).
    "superScope.colors": {"pointCode": "x=cos(i*6.28)*0.7; y=sin(i*6.28)*0.7", "colorBlend": 1},
    "superScope.dotSize": {"pointCode": "x=cos(i*6.28)*0.7; y=sin(i*6.28)*0.7",
                           "renderMode": 0},
    "superScope.renderMode": {"pointCode": "x=cos(i*6.28)*0.7; y=sin(i*6.28)*0.7", "lineWidth": 8},
    "superScope.colorCycleFrames": {"pointCode": "x=cos(i*6.28)*0.7; y=sin(i*6.28)*0.7",
                                    "colorBlend": 1,
                                    "colors": [0xFF0000, 0x00FF00]},
    "superScope.colorBlend": {"pointCode": "x=cos(i*6.28)*0.7; y=sin(i*6.28)*0.7"},
    # Image nodes: EVERY other field needs the image, otherwise the
    # node draws nothing and the control cannot show anything.
    **{f"{t}.{f}": {"imageData": TEST_IMAGE_B64}
       for t in ("picture", "pictureII", "texer")
       for f in ("blend", "keepAspect", "x", "y", "ratio", "adjustBlend",
                 "onBeatSizeChange", "onBeatSize", "colors", "particles",
                 "initCode", "frameCode", "beatCode", "pointCode", "sizex",
                 "sizey", "resizing", "wrapAround", "maskEnabled", "numParticles")},
    # Colorfade: the beat faders only count during the beat window — AND only
    # with `slowFade`. Without this bit the beat branch in the original cannot be
    # reached at all (`if (!(enabled&4)) … else if (isBeat) …`, r_colorfade.cpp:149),
    # the faders are then immediately at their normal value. Since the port
    # (S57) this applies to us as well, and so all four beat-related
    # fields need the bit in their base configuration.
    **{f"colorfade.{f}": {"slowFade": True}
       for f in ("beatFaderR", "beatFaderG", "beatFaderB")},
    "colorfade.onBeatRandom": {"slowFade": True},
    # The beat WINDOW (LumiViz extension) needs two things: `slowFade`,
    # otherwise there is no beat state to hold — and beat faders that DIFFER from
    # the target they are pulled toward. With the defaults they do not: the pulling
    # swaps green and blue (`faderpos[1]` follows `faders[2]`), and so
    # its target (8, -8, 8) happens to be exactly the beat fader assignment. After a beat
    # the state is thus already at the target, and the window length changes
    # no pixel (S57).
    # `beatFaderG`, not `beatFaderR`: Colorfade sorts the three faders per pixel
    # by the channel order, and the SECOND lands on the largest channel
    # (r_colorfade.cpp:176-186, rule S55). On our test bars the
    # smallest channel is 0 — a negative fader is clamped away there, and the
    # difference between the held and the pulled value was invisible.
    "colorfade.onBeatFrames": {"slowFade": True, "beatFaderG": -32},
    # A BEAT target value equal to the normal value is no target — and a
    # transition there is not visible. The same design in four nodes (S56).
    "interleave.onBeat": {"x2": 8, "y2": 8},
    "interleave.beatDuration": {"onBeat": True, "x2": 8, "y2": 8},
    "mosaic.durationFrames": {"onBeat": True, "quality2": 4},
    "interferences.alpha2": {"onBeat": True, "distance2": 40},
    "interferences.distance2": {"onBeat": True, "alpha2": 250},
    # Mirror: a RAMP needs a changing target, and the random choice
    # needs several axes to choose from (`mode` is a bit field).
    "mirror.smooth": {"onBeatRandom": True, "mode": 15},
    "mirror.onBeatRandom": {"mode": 15},
    # Custom BPM: the three modes are mutually exclusive, and each
    # reads ONLY its own value (r_bpm.cpp, finding S52).
    "customBpm.arbitraryMs": {"arbitrary": True},
    "customBpm.skipCount": {"skip": True},
    **{f"customBpm.{f}": {"skip": True}
       for f in ("initCode", "frameCode", "beatCode")},
    # Channel and source fields only have an effect if the script READS the audio value
    # at all — my first point code for SuperScope 3D did not use `v`
    # at all, so the source did not matter (S56).
    **{f"superScope3d.{f}": {"pointCode": "x=cos(i*6.28)*0.6; y=v*0.9; "
                                          "z=v*0.5; red=1; green=1; blue=1"}
       for f in ("audioChannel", "spectrumSource")},
    # With `source = 0` Osc Ring reads the WAVEFORM; our test signal is
    # the same in both channels there. Via the spectrum the channel is measurable
    # (`--stereo-spectrum`, see runner).
    "oscRing.channel": {"source": 1},
    # Strange Attractor: the fixed color is only read when coloring is NOT done via the
    # gradient (`useGradient`, default on).
    # And mode 0 is "replace" — there the shader reads ONLY
    # `b` (`if (uMode == 0) r = b;`). Buffer A thus cannot have any effect
    # by design; only a mode that combines both sources makes it
    # measurable (3 = 50/50).
    "bufferBlend.bufferA": {"mode": 3},
    "strangeAttractor.color": {"useGradient": False},
    # And `d` is the fourth formula coefficient — Lorenz (default, `ftype` 0) does not
    # use it at all, only Clifford/De Jong/Aizawa read it.
    "strangeAttractor.d": {"ftype": 1},
    # Dynamic Movement: the difference between polar and Cartesian only shows
    # with an expression that means something different in BOTH systems.
    # Without `rectCoords` the node reads `d`/`r`, an `x=x+0.3` moves
    # nothing there (the same pitfall as with `movement.rectCoords`, S54).
    "dynamicMovement.rectCoords": {"pointCode": "x=x+0.3; y=y*0.7"},
    # Texer II: the edge wrap only shows with sprites that extend beyond the
    # border.
    "texerII.wrapAround": {"imageData": TEST_IMAGE_B64,
                           "initCode": "n=24",
                           "pointCode": "x=(i*4)-2; y=sin(i*6.28)*1.4; "
                                        "sizex=3; sizey=3"},
    # Blur: the rounding bias shifts by at most one step per pixel —
    # at the weakest level (default) that vanishes. With `strength = 3`
    # the rounding adds up over more taps.
    "blur.roundUp": {"strength": 3},
}


# NOT CHECKABLE with the synthetic audio of the standalone — with the reason.
# The runner gives NO verdict here: a "STUMM" would be a false report
# about the app, although the limit lies in the measurement setup.
NOT_CHECKABLE: dict[str, str] = {
    **{f"passthrough.{f}":
       "Passthrough reicht das Bild unveraendert weiter — er SOLL nichts "
       "bewirken. Seine Felder sind Import-Notizen (welcher AVS-Effekt hier "
       "stand), keine Regler."
       for f in ("note", "sourceId")},
    # The same sort: text that nobody draws. Until S55 they were in the
    # remainder list "no counter value" and looked like work there — but they are
    # done, just not checkable, because by design they have no effect.
    "comment.text": "Reines Notizfeld am Kommentar-Knoten — es wird nirgends "
                    "gezeichnet und SOLL nichts bewirken.",
    "importNotes.text": "Reines Notizfeld (was der Import nicht abbilden "
                        "konnte) — es wird nirgends gezeichnet.",
    "camera3d.fogColor":
        "Der Nebel DAEMPFT Sprites nur, er faerbt sie nicht — so steht es am "
        "Feld (`fogColor`: '0x00RRGGBB (Sprites daempfen nur)'). Unser Zeuge "
        "ist ein SuperScope 3D, also ausschliesslich Sprites: die Farbe kann "
        "dort per Entwurf nichts bewirken, nur `fogStart`/`fogEnd` wirken. Ein "
        "STUMM waere eine Falschaussage ueber die App.",
    "rotatingStars.bandHi":
        "Die OBERE Grenze des ausgewerteten Spektralbereichs. Der Knoten nimmt "
        "aus dem Fenster nur die SPITZE (`peak = max(spec[lo..hi))`), und das "
        "Spektrum des Standalone-Testsignals faellt ab jeder Stelle monoton — "
        "das Maximum liegt also immer im ERSTEN Band des Fensters, unabhaengig "
        "davon, wo es endet. Gemessen mit sechs Fenstern ([0,·), [3,·), [4,·), "
        "[12,·), [40,·), [120,·)): jedes schmalste Fenster gab Pixel fuer Pixel "
        "dasselbe Bild wie das weite (S57). Dass die Grenzen ankommen, zeigt "
        "`bandLo` — fuenf einzelne Baender liefern fuenf verschiedene Bilder. "
        "Messbar waere `bandHi` nur mit einem Signal, dessen Spektrum irgendwo "
        "STEIGT.",
    "rotatingStars.bandLo":
        "Seit dem exakten r_rotstar-Port (S60) zaehlt ein Band nur noch als "
        "LOKALER Peak — es muss BEIDE Nachbarn um mehr als 4 uebersteigen "
        "(signed char). Das monoton fallende Standalone-Spektrum hat keinen "
        "einzigen solchen Peak, s ist in jedem Frame und jedem Fenster 0, und "
        "jede Fensterlage liefert dasselbe Bild. (Vor S60 nahm der Port das "
        "blanke Maximum — da zeigte `bandLo` fuenf verschiedene Bilder; diese "
        "Messung belegte, dass die Grenzen ankommen.) Messbar nur mit einem "
        "Signal, das einen lokalen Spektral-Peak > 4 traegt.",
    "rotatingStars.audioGain":
        "Skaliert den Audio-Anteil der Sterngroesse — also `s/255` aus der "
        "Lokal-Peak-Suche (s. `bandLo`). Auf dem Standalone-Signal ist s "
        "IMMER 0, der Faktor multipliziert eine Null und kein Wert kann etwas "
        "aendern. Dass die Groessenformel selbst wirkt, zeigt `baseRadius` "
        "(WIRKT); referenz-belegt ist der Audio-Zweig ueber die pixelgenaue "
        "Matrix-Zeile 13 gegen AvsRef (S60: Menge 0,00 / Deckung 1,00).",
    "customBpm.arbitraryMs":
        "Der Frei-Takt haengt an der WANDUHR (`steadyNowMs`), nicht am Frame. "
        "Ein Sondenlauf rendert 181 Frames in Millisekunden — in dieser Zeit "
        "loest weder die Vorgabe 500 ms noch der Gegenwert 5000 ms einen Takt "
        "aus, beide Bilder sind zwangslaeufig gleich. Messbar waere das nur "
        "mit einer Uhr, die der Sondenlauf stellt.",
    **{f"hostgroup.{f}":
       "Ein- und Ausgangskurve des Gruppenwechsels. Implementiert ist bisher "
       "NUR linear (der Header sagt es: '0 = linear, weitere Kurven mit HG2') "
       "— es gibt also keinen zweiten Wert, der etwas anderes taete. Und "
       "gemessen wird ein einzelner Knoten, nicht ein Gruppenwechsel."
       for f in ("curveIn", "curveOut")},
    **{f"{t}.filename":
       "Herkunftsnotiz aus dem Preset. Das Bild selbst traegt `imageData`, "
       "geladen wird nie von diesem Pfad — das Feld kann also nichts bewirken."
       for t in ("picture", "pictureII", "texer", "texerII")},
    "milkdrop.preset":
        "Der uebersetzte .milk-Inhalt selbst (ganzes Dokument samt HLSL). Ein "
        "'Gegenwert' waere ein zweites vollstaendiges MilkDrop-Preset — das "
        "misst dann nicht mehr das Feld, sondern zwei verschiedene Presets.",
    "milkdrop.presetDir":
        "Suchbasis fuer Texturen. Unsere Test-Presets laden keine, also kann "
        "der Pfad nichts bewirken; mit Texturen waere es ein Datei-Test, kein "
        "Feld-Test.",
    # (`timescope.channel`/`useChannel` stood here until S55: the standalone
    # filled both spectrum channels equally, so left/right/center were
    # inevitably identical. Since `--stereo-spectrum` they are measurable —
    # see ARGS_PER_FIELD in the runner. Real material from TestAudio is not
    # needed, on the contrary: synthetic stays deterministic.)
}


# SUCCESSORS: nodes that belong AFTER the device under test in the chain.
#
# A state node draws nothing itself — it sets something for the
# FOLLOWING nodes. Without a successor nothing is visible in the image, however
# it is adjusted; in the first full run every field of 16 types was therefore
# mute (S54). The successor is in BOTH presets of the pair, it belongs
# to the setup and not to the difference.
_SCOPE = {"pointCode": "x=cos(i*6.28)*0.7; y=sin(i*6.28)*0.7; red=1; green=1; blue=1",
          "pointCount": 128, "colors": [0xFFFFFF]}
SUCCESSORS: dict[str, list[dict]] = {
    # Set Render Mode sets line width/blend for the drawers that follow.
    "setRenderMode": [L.node("superScope", "Zeuge", **_SCOPE)],
    # Global Variables sets reg registers; only visible when someone reads them.
    "jherikoGlobal": [L.node("superScope", "Zeuge",
                             pointCode="x=cos(i*6.28)*(0.3+reg00*0.5); "
                                       "y=sin(i*6.28)*(0.3+reg00*0.5); red=1;green=1;blue=1",
                             pointCount=128, colors=[0xFFFFFF])],
    # The 3D camera acts on 3D modules, not on the image — it draws
    # nothing itself, that is its job. It only becomes visible with a
    # 3D module after it. (The key is called `superScope3d` with a small d;
    # with `superScope3D` it silently became a passthrough — see the check of SUCCESSORS in main().)
    "camera3d": [L.node("superScope3d", "Zeuge",
                        pointCode="x=cos(i*6.28)*0.6; y=sin(i*6.28)*0.6; z=i*2-1; "
                                  "red=1; green=1; blue=1",
                        pointCount=128)],
    # Buffer Save only saves; it becomes visible on restoring.
    "bufferSave": [L.node("clear", "Leeren", color=0x000000, onlyFirst=False),
                   L.node("bufferSave", "Zurueck", dir=1)],
    # Custom BPM fakes the beat — a beat-reactive successor shows it.
    "customBpm": [L.node("onBeatClear", "Zeuge", everyNBeats=1)],
    # Multi Delay needs TWO nodes: one writes to the shared
    # buffer (mode 1), one reads it back (mode 2). The device under test is
    # the writing one, this one here the reading one — otherwise the buffer stays
    # unused and every field is mute (S54).
    "multiDelay": [L.node("multiDelay", "Zurueck", mode=2, buffer=0)],
}

# PRE_ROLL: nodes that stand BEFORE the device under test.
#
# A delay buffer shows an image from N frames ago. On our
# STATIC background that is the same image — the probe saw nothing although
# the effect was working (S54, `videoDelay`/`multiDelay` 5-7 fields mute each).
# This pointer rotates, so every frame differs from the previous one.
MOVED = L.node("superScope", "Bewegt",
                pointCode="x=cos(time*3)*i*0.8; y=sin(time*3)*i*0.8; "
                          "red=1; green=1; blue=0.2",
                pointCount=64, renderMode=1, lineWidth=6, colors=[0xFFFFFF],
                colorCycleFrames=0)
# Checked in S54 across ALL buffer and feedback nodes: the pre-roll is only
# needed by the two real delay buffers. Blitter Feedback
# (1/8 mute), Buffer Save (2/7) and Buffer Blend (2/6) combine in the SAME
# frame and show their difference on a static background too.
# A filled buffer: the slot and buffer controls of Effect List and Buffer
# Blend choose between storage slots. If all are empty, every one of them mixes
# against black, and the choice does not matter (S56).
# The buffer must contain something OTHER than the current image — otherwise
# a slot control chooses between two identical images (S56). So: invert,
# save, invert back.
_FILL_BUFFER = [L.node("invert", "kurz invertiert"),
                   L.node("bufferSave", "Puffer 0 fuellen", slot=0, dir=0),
                   L.node("invert", "und zurueck")]

PRE_ROLL: dict[str, list[dict]] = {
    "videoDelay": [MOVED],
    "multiDelay": [MOVED],
    "list": _FILL_BUFFER,
    "bufferBlend": _FILL_BUFFER,
}

# CHILDREN: containers draw nothing themselves. Their blend and buffer parameters
# control HOW the result of the children gets into the image — without a child there is no
# result and each of their controls has no effect (S54: `list` 12 of 14 mute).
CHILDREN: dict[str, list[dict]] = {
    # The child of the Effect List PULSATES, it does not stand still. The reason is
    # the same as for the pre-roll of the delay buffers: a child that draws the
    # same thing every frame cannot show any TIME-DEPENDENT property of the
    # list. `onBeatFrames` is the LENGTH of the beat window — with default 1
    # the list blends once after the beat, with 200 another two hundred times. With
    # a still child these are the same pixels, and the probe reported
    # STUMM although the run length (186, see runner) had long been ending
    # after the beat (S56/S57).
    "list": [L.node("superScope", "Kind",
                    pointCode="x=cos(i*6.28)*(0.25+0.25*sin(time*4)); "
                              "y=sin(i*6.28)*(0.25+0.25*sin(time*4)); "
                              "red=1; green=0.2; blue=0.2",
                    pointCount=128, colors=[0xFFFFFF])],
    "hostgroup": [L.node("superScope", "Kind",
                         pointCode="x=cos(i*6.28)*0.5; y=sin(i*6.28)*0.5; "
                                   "red=0.2; green=1; blue=0.2",
                         pointCount=128, colors=[0xFFFFFF])],
}

# PRE_ROLL PER FIELD: the same thing as PRE_ROLL, but for ONE field instead of a
# whole type. There are fields that need a different image content than their
# siblings — then the whole type must not be rebuilt, otherwise the
# measured values of all other probes change along with it.
#
# `convolution.edgeMode` chooses what the kernel reads BEYOND the image border
# (clamp or wrap). The background is 0x101010 everywhere at the border —
# bars and diagonal do not touch it. With a single-color border both
# kinds deliver the same, and exactly so: the probe was listed as "mute" with MAE 0.0000
# (S55/S56). Two wide diagonals from corner to corner make the border uneven,
# and then the field discriminates (S57: MAE 0.0014).
_FULL_TO_BORDER = [
    L.node("superScope", "Rand A", initCode="n=2",
           pointCode="x=i*2-1; y=i*2-1; red=1; green=0.2; blue=0",
           pointCount=2, renderMode=1, lineWidth=60, colors=[0xFFFFFF],
           spectrumSource=False, colorCycleFrames=0),
    L.node("superScope", "Rand B", initCode="n=2",
           pointCode="x=i*2-1; y=1-i*2; red=0; green=0.6; blue=1",
           pointCount=2, renderMode=1, lineWidth=60, colors=[0xFFFFFF],
           spectrumSource=False, colorCycleFrames=0),
]

PRE_ROLL_PER_FIELD: dict[str, list[dict]] = {
    "convolution.edgeMode": _FULL_TO_BORDER,
}

# BACKGROUND PER FIELD: like BACKGROUND_PER_TYPE, but for ONE field.
#
# `bloom.post` decides WHERE the glow arises: at present (default, the
# chain stays untouched) or in the chain itself. Both ways create
# the same glow from the same source — the difference comes solely from
# the next frame seeing it. On a background that clears every frame
# there is no "next frame sees it", and the probe reported STUMM
# (S55/S56). With `onlyFirst` the difference builds up (S57: MAE 0.7997).
#
# Only for this one field: with feedback the additive glow saturates over
# 181 frames (S48 finding), and on a saturated image `intensity`
# and `radius` in turn could no longer show anything.
BACKGROUND_PER_FIELD: dict[str, bool] = {
    "bloom.post": True,
}


def counter_value(field: dict, typkey: str, all_: dict[str, dict]):
    """The deviating value of a field — or None if it cannot be derived."""
    filled = f"{typkey}.{field['name']}"
    if filled in HANDCRAFTED:
        number_value = HANDCRAFTED[filled]
        return number_value if number_value != "" else None

    kind = field["art"]
    default_value = field["default"]
    panel = field.get("panel", "")

    if kind == "bool":
        return not default_value

    if kind == "zahl":
        if panel == "farbe":
            return 0xFF00FF
        if field.get("enumWerte"):
            # The most distant PERMISSIBLE entry of the selection list — plus the
            # offset, if the panel shifts index and field value.
            offset = int(field.get("enumVersatz", 0))
            last = int(field["enumWerte"]) - 1 + offset
            first = offset
            return first if default_value > (first + last) / 2 else last
        lo, hi = field.get("lo"), field.get("hi")
        # A panel range can be much wider than the USABLE one: `camera3d.pz`
        # may be -1000..1000, sensible is the region around 3.7 — the extreme value pushes
        # the camera out of the scene, both images become empty, the probe wrongly
        # reports "mute".
        #
        # The damping applies ONLY to a nonzero default, and that is from
        # experience: in the first version it also applied to default 0, and then
        # every range is "wide" (max(|0|,1) = 1). `brightness.red` (default 0,
        # range ±4096) thus got the counter value 1 — a brightness factor of
        # 1/256, invisible. The run lost nine effective fields that way (S54).
        # Where the default is 0, a usable counter value belongs in HANDCRAFTED.
        far_end = (lo is not None and hi is not None and default_value != 0
                and (hi - lo) > 100 * abs(default_value))
        if lo is not None and hi is not None and not far_end:
            number_value = hi if abs(hi - default_value) >= abs(default_value - lo) else lo
        else:
            number_value = 1 if default_value == 0 else default_value * 3
        # An integer stays an integer — a QSpinBox field with 2.5 is no test.
        if field.get("helfer") == "addInt" or isinstance(default_value, int):
            number_value = int(number_value)
        return number_value if number_value != default_value else None

    if kind == "liste":
        # A table of FIXED length is read at all positions. Two
        # colors filled only the first two — and Dot Plane read all five
        # nevertheless (`params.colors[t]`, t up to 4). Worse: the second color hit
        # the default (`0x00FFFF` is at position 1 there), so exactly
        # ONE of five color stops changed, and it lay in the segment that the
        # test signal does not hit. The probe reported STUMM for a field that
        # does indeed get through (S57: with five colors MAE 0.0160).
        #
        # Therefore: as many positions as the table has, and at each position a
        # value different from the default there. The palette is deliberately
        # highly saturated — it must stand out against ANY usual default.
        #
        # WHITE and grayscale do NOT belong in it, not even as a
        # fallback color: `0xFFFFFF` is the substitute value that several renderers
        # use for an EMPTY table (`cycleScopeColor`, `paletteRgb`).
        # So a table that contains white anywhere can hit exactly the
        # image of the default there — in the first version of this rule
        # `superScope.colors` (default: empty) therefore fell from WIRKT to STUMM, and
        # three more tables became weaker.
        PALETTE = [0xFF00FF, 0x00FF00, 0x0000FF, 0xFFFF00,
                   0xFF0000, 0x00FFFF, 0xFF8000, 0x8000FF]
        length = int(field.get("laenge") or 0)
        positions = length if length >= 2 and len(default_value or []) == length else 2
        parameter_table: list[int] = []
        for i in range(positions):
            old = default_value[i] if isinstance(default_value, list) and i < len(default_value) else None
            # The first palette color that changes something at THIS position.
            parameter_table.append(next(c for c in PALETTE[i:] + PALETTE if c != old))
        return parameter_table

    if kind == "text":
        vars_ = field.get("skriptvars") or []
        if not vars_:
            return None
        # Set ALL variables of the node, not just the first: if the
        # first were one of the 43 without effect (S54), the runner would report "mute"
        # for the whole script field, although another variable does indeed
        # get through. This way mute means: NONE has an effect.
        parts = []
        for target_path in vars_:
            # The range of the variable is that of the field of the same name —
            # the spellings differ (`fadelen` vs `fadeLen`).
            target_field = all_.get(target_path) or next(
                (v for k, v in all_.items() if k.lower() == target_path.lower()), None)
            number_value = counter_value(target_field, typkey, all_) if target_field else 1
            if number_value is None or isinstance(number_value, (list, str)):
                number_value = 1
            if isinstance(number_value, bool):
                number_value = 1 if number_value else 0
            parts.append(f"{target_path} = {number_value}")
        return "; ".join(parts)

    return None


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("typkeys", nargs="*", help="only these types (default: all)")
    ap.add_argument("--out", type=Path, default=OUT)
    args = ap.parse_args()

    if not DOCS.exists():
        print("ERROR: inventory_docs.json is missing — run harvest_field_docs.py first")
        return 2
    docs = json.loads(DOCS.read_text(encoding="utf-8"))

    # Otherwise a mistyped type key is NEVER noticed: the deserializer
    # deliberately turns unknown types into a passthrough (so that a newer
    # preset loads on an older build). Such a "witness" draws
    # nothing — and the probe reports the device under test as mute instead of showing the
    # typo (`superScope3D` instead of `superScope3d`, S54).
    known = {t["typkey"] for t in docs["typen"]}
    wrong_button = sorted({n["type"] for chain_items in SUCCESSORS.values() for n in chain_items}
                    - known)
    if wrong_button:
        print("ERROR: unknown type keys in SUCCESSORS: " + ", ".join(wrong_button))
        return 2

    # THE SAME pitfall one level deeper: a field name that does not exist ends up
    # as an additional JSON key in the node and is simply ignored on
    # loading — the probe then measures two identical images and reports STUMM.
    # Until S56 BASE_CONFIG had `{"type": 1}` for the Julia seed; but in the node
    # JSON `type` is the NODE TYPE (the fractal type is called `ftype`). The
    # entry turned the node into the unknown type "1" -> passthrough ->
    # eight probes mute, for two full runs.
    # Separated by the DAMAGE done, not by origin:
    #
    #   extra field (the inner key of a BASE_CONFIG) ends up as JSON in the
    #               created node. A wrong name does damage there
    #               — `type` hit the NODE TYPE. ERROR.
    #   field name  (the outer key) only selects WHEN a table
    #               applies. If it points nowhere, the entry is never
    #               looked up; the cross products below create such
    #               combinations on purpose ("this field, if the type
    #               has it"). Only a HINT with a number.
    # `enabled`/`name`/`description` are FRAME fields of the node: valid
    # JSON keys that `fieldNames()` deliberately leaves out. A
    # base configuration may set them (S56: according to r_list the beat window of the
    # Effect List applies ONLY to a statically disabled list).
    FRAME_FIELDS = {"enabled", "name", "description"}
    fields_per_type = {t["typkey"]: {f["name"] for f in t["felder"]} | FRAME_FIELDS
                     for t in docs["typen"]}
    worst: list[str] = []
    for filled, extra in BASE_CONFIG.items():
        typkey = filled.split(".")[0]
        if typkey not in fields_per_type:
            worst.append(f"GRUNDKONFIG {filled}: unbekannter Typ")
            continue
        for entry_key in extra:
            if entry_key not in fields_per_type[typkey]:
                worst.append(f"GRUNDKONFIG {filled}: Zusatzfeld "
                                f"'{entry_key}' gibt es bei {typkey} nicht")
    if worst:
        print("ERROR: a base configuration writes a field that does not "
              "exist — it ends up in the preset and is silently ignored:")
        for x in worst:
            print("   ", x)
        return 2

    dead = sorted(filled for table in (HANDCRAFTED, BASE_CONFIG, NOT_CHECKABLE)
                 for filled in table
                 if filled.split(".")[0] in fields_per_type
                 and filled.split(".", 1)[1] not in fields_per_type[filled.split(".")[0]])

    built = skipped = with_reason = 0
    orphaned: list[str] = []
    open_: list[str] = []
    not_checkable: list[str] = []
    for t in docs["typen"]:
        if args.typkeys and t["typkey"] not in args.typkeys:
            continue
        if not t["felder"]:
            continue
        typkey = t["typkey"]
        all_ = {f["name"]: f for f in t["felder"]}
        child_nodes = CHILDREN.get(typkey, [])
        node_under_test = L.node(typkey, t["name"], **({"children": child_nodes} if child_nodes else {}))

        successors = SUCCESSORS.get(typkey, [])
        pre_roll = PRE_ROLL.get(typkey, [])
        base_image = L.background(BACKGROUND_PER_TYPE.get(typkey, False))
        # Whatever this run no LONGER creates must go. Otherwise a probe
        # for a removed field keeps running along and keeps being judged —
        # `hostgroup.curveIn`/`curveOut` were still listed as "mute" in the report that way,
        # although they had long been declared not checkable (finding S56).
        created: set[str] = set()
        L.write(args.out / typkey / "_default.lvfx",
                L.chain(*base_image, *pre_roll, node_under_test, *successors))
        created.add("_default.lvfx")

        for f in t["felder"]:
            filled = f"{typkey}.{f['name']}"
            # Ask FIRST whether the field is checkable at all — otherwise
            # a field that has no effect by design ends up in the
            # remainder list "complete HANDCRAFTED" and looks like open work
            # there. Nine fields had been there for exactly this reason for years… well,
            # since S54 (S55).
            if filled in NOT_CHECKABLE:
                not_checkable.append(filled)
                continue
            number_value = counter_value(f, typkey, all_)
            if number_value is None:
                skipped += 1
                open_.append(f"{typkey}.{f['name']} ({f['art']})")
                continue
            reason = BASE_CONFIG.get(filled, {})
            # Setup PER FIELD: a different pre-roll or a different background
            # than for the rest of the type. Both force a separate
            # comparison base — otherwise the runner would hold the probe against
            # `_default`, and the comparison would carry TWO differences.
            f_pre_roll = pre_roll + PRE_ROLL_PER_FIELD.get(filled, [])
            f_base_image = (L.background(True) if BACKGROUND_PER_FIELD.get(filled, False)
                           else base_image)
            own_background = (bool(reason) or filled in PRE_ROLL_PER_FIELD
                             or filled in BACKGROUND_PER_FIELD)
            nodes = L.node(typkey, t["name"],
                            **({"children": child_nodes} if child_nodes else {}),
                            **{**reason, f["name"]: number_value})
            L.write(args.out / typkey / f"{f['name']}.lvfx",
                    L.chain(*f_base_image, *f_pre_roll, nodes, *successors))
            created.add(f"{f['name']}.lvfx")
            if own_background:
                # Separate comparison base: the neighbor is set here too,
                # otherwise the pair measures TWO differences instead of one. For
                # the same reason it carries the same pre-roll and the same
                # background as the probe.
                created.add(f"_grund_{f['name']}.lvfx")
                L.write(args.out / typkey / f"_grund_{f['name']}.lvfx",
                        L.chain(*f_base_image, *f_pre_roll,
                                L.node(typkey, t["name"],
                                       **({"children": child_nodes} if child_nodes else {}),
                                       **reason),
                                *successors))
                with_reason += 1
            built += 1
        for old_lvfx in sorted((args.out / typkey).glob("*.lvfx")):
            if old_lvfx.name not in created:
                old_lvfx.unlink()
                orphaned.append(f"{typkey}/{old_lvfx.name}")

    if orphaned:
        print(f"Orphaned probes deleted: {len(orphaned)} "
              f"({', '.join(orphaned[:6])}{' …' if len(orphaned) > 6 else ''})")
    if dead:
        print(f"Hint: {len(dead)} table entries point to a field "
              f"that their type does not have (harmless, but noise)")
    print(f"Field probes: {built} built ({with_reason} with their own "
          f"base configuration), {skipped} without a derivable counter-value, "
          f"{len(not_checkable)} not checkable with this test signal")
    for x in not_checkable:
        print(f"    not checkable: {x} — {NOT_CHECKABLE[x]}")
    if open_:
        print("\n-- no counter-value (complete HANDCRAFTED) --")
        for x in open_[:40]:
            print("   ", x)
        if len(open_) > 40:
            print(f"    … and {len(open_) - 40} more")
    return 0


if __name__ == "__main__":
    sys.exit(main())
