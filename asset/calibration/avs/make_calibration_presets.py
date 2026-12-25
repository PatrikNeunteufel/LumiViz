# -*- coding: utf-8 -*-
"""Creates the binary .avs calibration presets (format "Nullsoft AVS Preset 0.2").

Layout reference: projects/libs/AvsParser (1:1 transcription of the save/load_config
from ref/vis_avs) — container: 24-byte signature, root mode byte, then entries
[int32 id][int32 len][blob]. The files run in LumiViz AND in real
AVS/Winamp (side-by-side verdicts).

Usage: python make_calibration_presets.py   (writes into the subfolders)
"""
from pathlib import Path

# Shared building blocks (container + effect blobs) — in the lib since S47,
# shared with make_matrix_presets.py. Output byte-identical to the old state.
from avs_preset_lib import (dynamic_movement, effect_list, movement_user,
                            osc_star, preset, set_render_mode, superscope)

ROOT = Path(__file__).parent


def write(rel: str, data: bytes) -> None:
    path = ROOT / rel
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)
    print(f"  {rel} ({len(data)} B)")


# ---------------------------------------------------------------- building blocks

CIRCLE = superscope(
    point="x=0.5*cos(i*$PI*2); y=0.5*sin(i*$PI*2)",
    init="n=64",
    colors=(0x00FF80,))

BG_WAVES = superscope(
    point="x=2*i-1; y=0.5*sin(i*18.85+t)",
    frame="t=t+0.04",
    init="n=128; t=0",
    colors=(0x808080,))

DIAGONAL = superscope(point="x=2*i-1; y=2*i-1", init="n=2",
                      colors=(0xFFFFFF,))

V_SCOPE_COLORS = {0: 0x40FF40, 1: 0xFF4040, 2: 0xFFFFFF,
                  4: 0x40FF40, 5: 0xFF4040, 6: 0xFFFFFF}


def v_scope(which_ch: int) -> bytes:
    return superscope(point="x=2*i-1; y=-v*0.8", init="n=200",
                      which_ch=which_ch, colors=(V_SCOPE_COLORS[which_ch],))


print("Creating calibration presets ->", ROOT)

# --- s2_movement: d/r coordinate space (finding S2, r_dmove.cpp:307-329) --------
# Correct (pixel space): circle feedback stays CIRCULAR (800x600).
# NDC bug: ellipses/wobble, dependent on the aspect.
write("s2_movement/01_dmove_zoom_kreis.avs", preset(
    CIRCLE, dynamic_movement(point="d=d*0.95")))
write("s2_movement/02_movement_zoom_kreis.avs", preset(
    CIRCLE, movement_user("d=d*0.95")))
write("s2_movement/03_dmove_rotation_kreis.avs", preset(
    CIRCLE, dynamic_movement(point="r=r+0.05")))

# --- s3_srm: SRM reset per frame + save/restore around lists (finding S3) -------
# 01: the original resets the line blend every frame -> the BG scope draws
#     REPLACE every frame (static image). Bug: additive leak -> drift to white.
write("s3_srm/01_frame_reset.avs", preset(
    BG_WAVES,
    set_render_mode(mode=1),          # 1 = additive
    DIAGONAL))
# 02: the original preserves the mode across lists -> the scope AFTER the list draws
#     SUBTRACT (set before the list): black diagonal in the white
#     area. Bug: additive leaks out of the list -> diagonal invisible (white
#     on white).
write("s3_srm/02_liste_restore.avs", preset(
    set_render_mode(mode=4),          # 4 = Subtract dest-src (set outside)
    effect_list(
        set_render_mode(mode=1) + BG_WAVES,   # additive ONLY for the list
        blend_in=1, blend_out=1),
    DIAGONAL))

# --- s9_blend: full BLEND_LINE table, one preset per mode (finding S9) ----------
# Structure: clear every frame -> BG scope (gray, default REPLACE) -> SRM mode m ->
# white diagonal. For the expectation per mode see README.
S9_NAMES = ["replace", "add", "max", "avg5050", "sub_dest_minus_src",
            "sub_src_minus_dest", "mul", "adjustable", "xor", "min"]
for m, name in enumerate(S9_NAMES):
    write(f"s9_blend/{m + 1:02d}_{name}.avs", preset(
        BG_WAVES, set_render_mode(mode=m), DIAGONAL,
        clear_every_frame=True))

# --- s10_superscope: which_ch bit field (finding S10) ---------------------------
# Bits 0-1 channel (0 L, 1 R, 2 center), flag value 4 = spectrum instead of waveform.
# With TestAudio 10_stereo_wechsel_LR: left-only tone -> only the L variant is alive.
for name, ch in [("01_links_wave", 0), ("02_rechts_wave", 1),
                 ("03_center_wave", 2), ("04_links_spektrum", 4),
                 ("05_rechts_spektrum", 5), ("06_center_spektrum", 6)]:
    write(f"s10_superscope/{name}.avs", preset(
        v_scope(ch), clear_every_frame=True))

# --- s15_y_richtung: AVS y convention at the script boundary (finding A, S46) ---
# AVS: script y+ = BOTTOM of the screen (r_sscope y=(fy*h/2)+h/2). Gate against the
# GL mirroring: 01 static line at y=-0.8 -> lies at 10 % height (TOP);
# 02 DM y=y-0.3 (rect) -> the trail of the line drawn at the top grows
# DOWNWARD. Before the S46 fix LumiViz rendered both exactly mirrored vertically.
write("s15_y_richtung/01_linie_oben.avs", preset(
    superscope("x=2*i-1; y=-0.8", init="n=100")))
write("s15_y_richtung/02_dm_schweif_unten.avs", preset(
    superscope("x=2*i-1; y=-0.8", init="n=100"),
    dynamic_movement("y=y-0.3", rectcoords=1)))

# --- s7_listen: XOR/50-50 list family (verdict open, finding S7) ----------------
# Structural replica of the culprit in "don't make a mess": effect list with
# blendIn=Xor, blendOut=50/50, inside a movement zoom + OscStar.
write("s7_listen/01_xor_5050_liste.avs", preset(
    effect_list(
        movement_user("d=d*0.9") + osc_star(),
        blend_in=9, blend_out=2)))

print("Done.")
