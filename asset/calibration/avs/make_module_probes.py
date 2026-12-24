# -*- coding: utf-8 -*-
"""Module probes (S50): every module on its OWN against AvsRef, then assembled
step by step.

Complements the module matrix, which only checks builtins with DEFAULT parameters.
None of the five findings from session 50 lay there: they were in APEs
(Texer II), in script-controlled variants (linesize per point, n=0) and in the
COUPLING of two modules (reg registers, list EEL). Exactly these three classes
are covered by this file.

Structured in stages — deliberately such that a finding can ALWAYS be
attributed to exactly one module:
  1_render/  one drawer on a defined ground, nothing else
  2_trans/   one transformer on a CLEAR reference image, nothing else
  3_script/  the same module, but with the scriptable quantities varied
  4_kopplung/ two modules connected only via reg/buffer/list EEL
  5_vars/    PAIR probes: which variables does the host provide to the script?

Stage 5 works differently from the others: two probes each compute the same
result, one via a host variable (w, h), the other via the literal that
comes out at 320x240. If the REFERENCE images of the pair match, not only
the existence of the variable is proven but its VALUE.
That is why these probes are tied to the size 320x240 — the
"always two sizes" rule explicitly does NOT apply here.

Verdict: NOT by dMean alone. Thin foregrounds do not move the mean
— in session 50 the ladder reported "OK" four times while we visibly
drew nothing. run_module_probes.py therefore additionally compares the
number of drawn pixels and their centroid.
"""
from pathlib import Path

from avs_preset_lib import (blur, clear_screen, colorfade, convolution, custom_bpm,
                            dynamic_movement, effect_list, effect_list_ex,
                            invert, list_config, movement_user, preset,
                            set_render_mode, superscope, texer2, triangle)

ROOT = Path(__file__).parent
OUT = ROOT / "probes"

# --------------------------------------------------------------- reference image
# Deterministic, without rand and without audio: four color fields + diagonal.
# The color fields separate channel and mirroring errors, the diagonal shows warps.
BACKGROUND = clear_screen(color=0x101010)
FIELDS = set_render_mode(0, width=1) + b"".join(
    superscope(
        point=(f"x={x0}+i*0.3; y={y0};"
               f"red={r};green={g};blue={b};linesize=18;"),
        init="n=2", which_ch=2, colors=(0xFFFFFF,), drawmode=1)
    for x0, y0, r, g, b in (
        (-0.9, -0.6, 1, 0, 0), (-0.9, -0.2, 0, 1, 0),
        (-0.9, 0.2, 0, 0, 1), (-0.9, 0.6, 1, 1, 1)))
DIAGONAL = superscope(point="x=i*1.8-0.9; y=i*1.6-0.8; red=1;green=1;blue=0;linesize=2;",
                       init="n=40", which_ch=2, colors=(0xFFFFFF,), drawmode=1)
REF_IMAGE = BACKGROUND + FIELDS + DIAGONAL


def write(rel: str, data: bytes) -> None:
    p = OUT / rel
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_bytes(data)


def main() -> None:
    # ---------------------------------------------------- 1: drawers individually
    write("1_render/texer2_default.avs", preset(
        BACKGROUND, texer2(point="x=(i-0.5)*1.6; y=sin(i*6.28)*0.5;", init="n=12")))
    write("1_render/texer2_size.avs", preset(
        BACKGROUND, texer2(point="x=(i-0.5)*1.6; y=0; sizex=0.5+i*3; sizey=0.5+i*3;",
                      init="n=6")))
    write("1_render/texer2_n0.avs", preset(
        BACKGROUND, texer2(point="x=0;y=0;sizex=3;sizey=3;", init="n=0")))
    write("1_render/texer2_skip.avs", preset(
        BACKGROUND, texer2(point="x=(i-0.5)*1.6; y=0; skip=below(i,0.5);", init="n=10")))
    write("1_render/scope_linien.avs", preset(
        BACKGROUND, set_render_mode(0, width=2),
        superscope(point="x=cos(i*6.28)*0.7; y=sin(i*6.28)*0.7; red=1;green=1;blue=1;",
                   init="n=64", which_ch=2, colors=(0xFFFFFF,), drawmode=1)))
    write("1_render/scope_punkte.avs", preset(
        BACKGROUND, set_render_mode(0, width=2),
        superscope(point="x=cos(i*6.28)*0.7; y=sin(i*6.28)*0.7; red=1;green=1;blue=1;",
                   init="n=32", which_ch=2, colors=(0xFFFFFF,), drawmode=0)))

    # `skip` toggled per point (S58). In AVS it suppresses ONLY the
    # drawing — `lx/ly` are set anyway, the point remains an anchor point
    # (r_sscope:295-334). Expectation: every second segment stands as a separate
    # stroke. We discarded the point entirely and thereby drew NOTHING AT ALL.
    write("1_render/scope_skip_wechsel.avs", preset(
        BACKGROUND, set_render_mode(0, width=1),
        superscope(point="ip=bnot(ip);x=i*2-1;y=if(ip,-.5,.5);skip=ip;"
                         "red=1;green=1;blue=1;",
                   frame="ip=0;", init="n=16", which_ch=2, colors=(0xFFFFFF,),
                   drawmode=1)))

    # Guard for the LAST image column (S58/S59): `x=1-2/w` gives exactly column
    # w-1 in DOUBLE, w-2 when rounded via float — SuperscopePoint::x/y must
    # remain double. Pixel dots, so that the column position counts hard (a whole
    # column off would otherwise be below every threshold of the line metric).
    write("1_render/scope_randspalte.avs", preset(
        BACKGROUND,
        superscope(point="x=1-2/w; y=i*1.8-0.9; red=1;green=1;blue=1;",
                   init="n=120", which_ch=2, colors=(0xFFFFFF,), drawmode=0)))


    # -------------------------------------- 2: transformers on the reference image
    write("2_trans/refbild.avs", preset(REF_IMAGE))            # Null probe
    write("2_trans/movement_zoom.avs", preset(REF_IMAGE, movement_user("d=d*0.8")))
    write("2_trans/dmove_zoom.avs", preset(
        REF_IMAGE, dynamic_movement(point="d=d*0.8", rectcoords=0, xres=16, yres=16)))
    write("2_trans/blur.avs", preset(REF_IMAGE, blur()))
    write("2_trans/invert.avs", preset(REF_IMAGE, invert()))
    write("2_trans/convolution_id.avs", preset(REF_IMAGE, convolution()))
    write("2_trans/convolution_blur.avs", preset(
        REF_IMAGE, convolution(kernel=[1] * 49, scale=49)))
    # The Dynamic Movement from "Alien Alloy" VERBATIM on the reference image
    # (S51). In the preset it transports the content from the borders across the
    # whole area; with us it stuck to the border, while the standard probe
    # dmove_zoom is green. Difference: swirl in polar form with
    # aspect ratio, wrap=1, grid 25x25.
    AA_FRAME = ("vol=vol*0.9+getspec(0.5,1,0);"
                "swrlstr=0.02+min(1.5,vol)*0.08;"
                "sftstr=0.02+min(1.5,vol)*0.08;"
                "t=t-(0.005+vol*0.015);"
                "cx=cos(t*.97)*.5;"
                "cy=sin(t*.77)*cos(t*1.03)*.5;"
                "ro=ro+sin(t*0.71)*cos(t*0.453)*sin(cos(t*.391))*.1;"
                "xo=cos(ro)*.3;yo=sin(ro)*.3;"
                "asp1=h/w;asp2=1/asp1")
    AA_POINT = ("xx=x;yy=y;"
                "x1=x-cx-xo;y1=(y-cy-yo)*asp1;"
                "r1=atan2(y1,x1);d1=sqrt(sqr(x1)+sqr(y1));"
                "r1=r1+swrlstr/d1;x1=cos(r1)*d1+cx+cos(ro)*sftstr;"
                "y1=sin(r1)*d1*asp2+cy+sin(ro)*sftstr;"
                "x2=x-cx+xo;y2=(y-cy+yo)*asp1;"
                "r2=atan2(y2,x2);d2=sqrt(sqr(x2)+sqr(y2));"
                "r2=r2-swrlstr/d2;x2=cos(r2)*d2+cx-cos(ro)*sftstr;"
                "y2=sin(r2)*d2*asp2+cy-sin(ro)*sftstr;"
                "x=(x1+x2)*.506;y=(y1+y2)*.506;")
    write("2_trans/dmove_alienalloy.avs", preset(
        REF_IMAGE, dynamic_movement(point=AA_POINT, frame=AA_FRAME,
                                  init="t=rand(100)/50;", rectcoords=1,
                                  xres=25, yres=25, wrap=1)))
    # The same DM, but seeded as in the preset: ONE line at the bottom border, nothing
    # else, clear only in the first frame. Now the transport alone decides
    # how far the content travels into the image — the version on the reference image
    # says nothing about that, because it reseeds the whole area every frame.
    write("2_trans/dmove_transport_rand.avs", preset(
        clear_screen(color=0x000000, onlyfirst=1),
        dynamic_movement(point=AA_POINT, frame=AA_FRAME,
                         init="t=rand(100)/50;", rectcoords=1,
                         xres=25, yres=25, wrap=1),
        set_render_mode(0, width=6),
        superscope(point="x=i*1.9-0.95; y=0.95; red=1;green=1;blue=1;",
                   init="n=2", which_ch=2, colors=(0xFFFFFF,), drawmode=1)))

    # The same swirl, but STATIC: fixed strength, no passage of time, no
    # shift, no audio. The total rotation after N frames is thus a
    # pure function of the warp math — if it deviates, the cause is not the
    # state of the script but the grid or the sampling.
    # Like dmove_transport_rand, but t FIXED instead of t=rand(100)/50: separates the
    # initial value of the script from the warp math. If this version does not
    # deviate, the whole difference lies in the rand draw of the init slot.
    write("2_trans/dmove_transport_fix.avs", preset(
        clear_screen(color=0x000000, onlyfirst=1),
        dynamic_movement(point=AA_POINT, frame=AA_FRAME, init="t=1;",
                         rectcoords=1, xres=25, yres=25, wrap=1),
        set_render_mode(0, width=6),
        superscope(point="x=i*1.9-0.95; y=0.95; red=1;green=1;blue=1;",
                   init="n=2", which_ch=2, colors=(0xFFFFFF,), drawmode=1)))

    write("2_trans/dmove_swirl_statisch.avs", preset(
        clear_screen(color=0x000000, onlyfirst=1),
        dynamic_movement(point=("x1=x;y1=y*asp1;"
                                "r1=atan2(y1,x1);d1=sqrt(sqr(x1)+sqr(y1));"
                                "r1=r1+0.1/max(d1,0.05);"
                                "x=cos(r1)*d1;y=sin(r1)*d1*asp2;"),
                         frame="asp1=h/w;asp2=1/asp1",
                         rectcoords=1, xres=25, yres=25, wrap=1),
        set_render_mode(0, width=6),
        superscope(point="x=i*1.9-0.95; y=0.95; red=1;green=1;blue=1;",
                   init="n=2", which_ch=2, colors=(0xFFFFFF,), drawmode=1)))

    # Close the gap between the exact static swirl and the deviating
    # Alien Alloy version in three steps — first diverging stage =
    # culprit. All quantities constant, so that only the formula varies.
    SEED = (clear_screen(color=0x000000, onlyfirst=1),)
    LINE = (set_render_mode(0, width=6),
             superscope(point="x=i*1.9-0.95; y=0.95; red=1;green=1;blue=1;",
                        init="n=2", which_ch=2, colors=(0xFFFFFF,), drawmode=1))
    def velocity_level(name: str, point: str, frame: str = "asp1=h/w;asp2=1/asp1;s=0.1") -> None:
        write(f"2_trans/dmove_stufe_{name}.avs", preset(
            *SEED,
            dynamic_movement(point=point, frame=frame, rectcoords=1,
                             xres=25, yres=25, wrap=1),
            *LINE))

    # Stage A: COUNTER-ROTATING pair around the same center, averaged with *.506
    # (also checks the number literal without a leading zero).
    velocity_level("a_paar",
          "x1=x;y1=y*asp1;r1=atan2(y1,x1);d1=sqrt(sqr(x1)+sqr(y1));"
          "r1=r1+s/max(d1,0.05);x1=cos(r1)*d1;y1=sin(r1)*d1*asp2;"
          "x2=x;y2=y*asp1;r2=atan2(y2,x2);d2=sqrt(sqr(x2)+sqr(y2));"
          "r2=r2-s/max(d2,0.05);x2=cos(r2)*d2;y2=sin(r2)*d2*asp2;"
          "x=(x1+x2)*.506;y=(y1+y2)*.506;")
    # Stage B: two DIFFERENT centers (xo constant), otherwise like A.
    velocity_level("b_zwei_zentren",
          "x1=x-xo;y1=y*asp1;r1=atan2(y1,x1);d1=sqrt(sqr(x1)+sqr(y1));"
          "r1=r1+s/max(d1,0.05);x1=cos(r1)*d1+xo;y1=sin(r1)*d1*asp2;"
          "x2=x+xo;y2=y*asp1;r2=atan2(y2,x2);d2=sqrt(sqr(x2)+sqr(y2));"
          "r2=r2-s/max(d2,0.05);x2=cos(r2)*d2-xo;y2=sin(r2)*d2*asp2;"
          "x=(x1+x2)*.506;y=(y1+y2)*.506;",
          frame="asp1=h/w;asp2=1/asp1;s=0.1;xo=0.3")
    # Stage C: like B, but s/d WITHOUT the max() guard — division by 0 at the center.
    velocity_level("c_ohne_schutz",
          "x1=x-xo;y1=y*asp1;r1=atan2(y1,x1);d1=sqrt(sqr(x1)+sqr(y1));"
          "r1=r1+s/d1;x1=cos(r1)*d1+xo;y1=sin(r1)*d1*asp2;"
          "x2=x+xo;y2=y*asp1;r2=atan2(y2,x2);d2=sqrt(sqr(x2)+sqr(y2));"
          "r2=r2-s/d2;x2=cos(r2)*d2-xo;y2=sin(r2)*d2*asp2;"
          "x=(x1+x2)*.506;y=(y1+y2)*.506;",
          frame="asp1=h/w;asp2=1/asp1;s=0.1;xo=0.3")

    # The accumulating state of the Alien Alloy frame code as a row position:
    # the DM computes (point code identity, so it does not warp) and stores
    # t, vol and ro in reg, a scope draws them. This makes it readable whether
    # the state runs identically over the frames — the formulas themselves are
    # proven from stage C on.
    write("4_kopplung/dmove_zustand.avs", preset(
        BACKGROUND,
        dynamic_movement(point="x=x;y=y;", frame=AA_FRAME + ";reg00=t*0.5;"
                                                 "reg01=vol*0.5;reg02=ro*0.5",
                         init="t=1;", rectcoords=1, xres=8, yres=8),
        set_render_mode(0, width=1),
        *[superscope(point=f"x={x0}+i*0.5; y=reg{k:02d};"
                           "red=1;green=1;blue=1;linesize=3;",
                     init="n=2", which_ch=2, colors=(0xFFFFFF,), drawmode=1)
          for k, x0 in ((0, -0.9), (1, -0.25), (2, 0.4))]))

    # Colorfade with ASYMMETRIC values as in "Alien Alloy" (+16/+11/-25).
    # The matrix checks only the default (8/-8/-8). Suspicion (S51): in the
    # reference Colorfade also lifts almost-black pixels above the threshold and
    # thereby creates the area we are missing (reference 75126 drawn pixels
    # versus our 4685 at the same peak brightness).
    write("2_trans/colorfade_asymmetrisch.avs", preset(
        REF_IMAGE, colorfade(r=16, g=11, b=-25)))
    # The same in the operative range: almost black ground, a few bright points.
    write("2_trans/colorfade_fastschwarz.avs", preset(
        clear_screen(color=0x080808, onlyfirst=1),
        set_render_mode(0, width=4),
        superscope(point="x=i*1.6-0.8;y=0;red=1;green=1;blue=1;", init="n=2",
                   which_ch=2, colors=(0xFFFFFF,), drawmode=0),
        colorfade(r=16, g=11, b=-25)))

    write("2_trans/convolution_kante.avs", preset(
        REF_IMAGE, convolution(kernel=[0] * 24 + [8] + [0] * 24, scale=1,
                             edge_mode=1)))

    # The arithmetic of the APE (S58, noticed with Alternate Reality). All four
    # probes gave a DIFFERENT image with the old implementation:
    #   bias counts in 256ths (we added bias/255), scale divides as an INTEGER,
    #   `absolute` returns 255 for a negative result (not the magnitude), and
    #   `twoPass` doubles instead of convolving twice.
    KERNEL_CENTER = [0] * 24 + [1] + [0] * 24
    write("2_trans/convolution_bias_plus.avs", preset(
        REF_IMAGE, convolution(kernel=KERNEL_CENTER, scale=2, bias=1)))   # (v+256)/2
    # 2v-256: the bright stays, the dark drops out. A plain bias=-1 would be
    # a BLACK reference image — the probe cannot measure anything on that (EMPTY).
    write("2_trans/convolution_bias_minus.avs", preset(
        REF_IMAGE, convolution(kernel=[0] * 24 + [2] + [0] * 24, scale=1, bias=-1)))
    write("2_trans/convolution_scale3.avs", preset(
        REF_IMAGE, convolution(kernel=KERNEL_CENTER, scale=3)))           # truncated
    write("2_trans/convolution_absolut.avs", preset(                 # -> 255, not |v|
        REF_IMAGE, convolution(kernel=[0] * 24 + [-1] + [0] * 24, scale=1, absolute=1)))
    write("2_trans/convolution_zweipass.avs", preset(                # v/2, not v/16
        REF_IMAGE, convolution(kernel=KERNEL_CENTER, scale=4, two_pass=1)))
    # "wrap" = psubw instead of psubusw (S59, JIT source): the NEGATIVE accounting
    # overflows in the 16-bit lanes instead of saturating. Mixed kernel
    # (+1 neighbor, -2 center): where 2*center > neighbor, pos-neg becomes negative —
    # saturated that would be BLACK, wrapped it is 65536-x (mostly white after the pack).
    # scale=256 exposes the wrap CURVE: (65536-x)/256 = 256-x/256 falls with
    # the difference — saturated it would be 0, absolute a hard 255 (S60).
    KERNEL_WRAP = [0] * 23 + [1, -2] + [0] * 24
    write("2_trans/convolution_wrap_neg.avs", preset(
        REF_IMAGE, convolution(kernel=KERNEL_WRAP, scale=1, edge_mode=1)))
    write("2_trans/convolution_wrap_scale.avs", preset(
        REF_IMAGE, convolution(kernel=KERNEL_WRAP, scale=256, edge_mode=1)))

    # ------------------------------------------ 3: scriptable quantities varied
    write("3_script/linesize_keil.avs", preset(
        BACKGROUND, set_render_mode(0, width=1),
        superscope(point="x=i*1.8-0.9;y=0;linesize=1+i*10;red=1;green=1;blue=1;",
                   init="n=40", which_ch=2, colors=(0xFFFFFF,), drawmode=1)))
    write("3_script/drawmode_wechsel.avs", preset(
        BACKGROUND, set_render_mode(0, width=3),
        superscope(point="x=i*1.8-0.9;y=sin(i*9)*0.5;drawmode=below(i,0.5);"
                         "red=1;green=1;blue=1;",
                   init="n=30", which_ch=2, colors=(0xFFFFFF,), drawmode=1)))
    write("3_script/skip.avs", preset(
        BACKGROUND, set_render_mode(0, width=3),
        superscope(point="x=i*1.8-0.9;y=0;skip=band(floor(i*8),1);"
                         "red=1;green=1;blue=1;",
                   init="n=40", which_ch=2, colors=(0xFFFFFF,), drawmode=1)))
    write("3_script/n_aus_skript.avs", preset(
        BACKGROUND, set_render_mode(0, width=3),
        superscope(point="x=i*1.8-0.9;y=i*0.4-0.2;red=1;green=1;blue=1;",
                   init="n=7", which_ch=2, colors=(0xFFFFFF,), drawmode=0)))

    # ------------------------------------------------------------ 4: coupling
    # reg: Dynamic Movement computes, SuperScope reads — the pattern on which the
    # complete foreground of "Mister Santa" depends.
    write("4_kopplung/reg_dm_zu_scope.avs", preset(
        BACKGROUND,
        dynamic_movement(point="", init="", frame="reg00=0.5; reg01=-0.4;",
                         rectcoords=1, xres=8, yres=8),
        set_render_mode(0, width=3),
        superscope(point="x=reg00; y=reg01+i*0.8; red=1;green=1;blue=1;",
                   init="n=2", which_ch=2, colors=(0xFFFFFF,), drawmode=1)))
    # reg in the opposite direction: scope writes, Texer reads.
    write("4_kopplung/reg_scope_zu_texer.avs", preset(
        BACKGROUND, set_render_mode(0, width=1),
        superscope(point="reg05=0.6; x=-2; y=-2;", init="n=2",
                   which_ch=2, colors=(0xFFFFFF,), drawmode=1),
        texer2(point="x=reg05; y=(i-0.5)*1.2; sizex=2; sizey=2;", init="n=4")))
    # One-shot idiom: a list that is switched off switches itself on via EEL and
    # fills a buffer that a later node reads.
    write("4_kopplung/liste_einmal.avs", preset(
        BACKGROUND,
        effect_list_ex(list_config(init="lw=-1;lh=-1;",
                                   frame="enabled=bnot(equal(lw,w)*equal(lh,h));"
                                         "lw=w;lh=h;")
                       + clear_screen(color=0xFFFFFF),
                       enabled=False, blend_out=1),
        set_render_mode(0, width=3),
        superscope(point="x=i*1.8-0.9;y=0;red=1;green=0;blue=0;", init="n=2",
                   which_ch=2, colors=(0xFF0000,), drawmode=1)))
    # List with output blend Maximum over the reference image.
    write("4_kopplung/liste_blendout_max.avs", preset(
        REF_IMAGE,
        effect_list(set_render_mode(0, width=20)
                    + superscope(point="x=i*1.4-0.7;y=0.4;red=0;green=0.6;blue=0;",
                                 init="n=2", which_ch=2, colors=(0xFFFFFF,),
                                 drawmode=1),
                    clear=True, blend_in=0, blend_out=3)))

    # ------------------------------------------- 5: host variables (pair probes)
    # Reason (S51): "Alien Alloy" sets its sprite count to n=w*0.1 and the sprite
    # size to reg00=h/280 in the FRAME slot. If the Texer host got no
    # w/h, n was 0 -> all four Texers drew nothing and the preset stayed
    # black. Texer II and Triangle are APEs without source code, so we measure.
    # At 320x240: w*0.1 = 32, h/120 = 2.
    TX_PT = "x=(i-0.5)*1.6; y=(i-0.5)*1.2;"
    write("5_vars/texer2_n_aus_w.avs", preset(
        BACKGROUND, texer2(point=TX_PT, frame="n=w*0.1")))
    write("5_vars/texer2_n_literal.avs", preset(
        BACKGROUND, texer2(point=TX_PT, frame="n=32")))
    TX_SZ = "x=(i-0.5)*1.4; y=0;"
    write("5_vars/texer2_size_aus_h.avs", preset(
        BACKGROUND, texer2(point=TX_SZ, frame="n=6; sizex=h/120; sizey=h/120")))
    write("5_vars/texer2_size_literal.avs", preset(
        BACKGROUND, texer2(point=TX_SZ, frame="n=6; sizex=2; sizey=2")))
    # n in INIT instead of in the frame: separates "variable missing" from "slot order
    # wrong". If n is in init, w is already needed there.
    write("5_vars/texer2_n_aus_w_init.avs", preset(
        BACKGROUND, texer2(point=TX_PT, init="n=w*0.1")))
    # Size set only in INIT: does it hold across the frames? Decides whether
    # the neutral preset sizex=sizey=1 belongs in every frame or only once
    # at init. If the reference draws as large here as with size_literal,
    # it must NOT be reset every frame.
    write("5_vars/texer2_size_aus_init.avs", preset(
        BACKGROUND, texer2(point=TX_SZ, init="n=6; sizex=2; sizey=2")))
    # --- Alien Alloy residual gap (S52): AMOUNT is missing, not transport ----
    # The preset text says what it can depend on. All four Texers compute
    #     n = w*0.1  and  sizex = reg00*0.75 ,
    # but ONLY the first sets  reg00 = h/280  — the other three READ it.
    # `reg00..reg99` is global in AVS (S50), so two things are needed here:
    # that reg00 carries from one Texer to the next, and that our
    # sizex->pixel contract is right at exactly this value (at 240 lines
    # reg00 = 0.857142 and thus sizex = 0.642857 — that is, SMALLER than 1, a
    # range the pairs above with sizex=2 do not cover).
    ALLOY_PT = "x=(i-0.5)*1.6; y=0;"
    ALLOY_N = "n=8"
    # (a) Giver + taker as in the original: Texer 1 sets reg00, Texer 2 reads it.
    #     If both draw the same amount, reg00 carries across the node boundary.
    write("6_alloy/reg00_geber_nehmer.avs", preset(
        BACKGROUND,
        texer2(point=ALLOY_PT, frame=f"{ALLOY_N}; reg00=h/280; "
                                     "sizex=reg00*0.75; sizey=sizex"),
        texer2(point="x=(i-0.5)*1.6; y=0.5;",
               frame=f"{ALLOY_N}; sizex=reg00*0.75; sizey=sizex")))
    # (b) The same image, but the second Texer computes WITHOUT reg00 — the literal
    #     that comes out at 240 lines. If the REFERENCE images of (a) and
    #     (b) match, reg00 has demonstrably been carried over.
    write("6_alloy/reg00_literal.avs", preset(
        BACKGROUND,
        texer2(point=ALLOY_PT, frame=f"{ALLOY_N}; reg00=h/280; "
                                     "sizex=reg00*0.75; sizey=sizex"),
        texer2(point="x=(i-0.5)*1.6; y=0.5;",
               frame=f"{ALLOY_N}; sizex=0.642857; sizey=sizex")))
    # (c) The sizex contract alone, without reg00: ONE Texer, size as a literal.
    #     Separates "reg00 does not arrive" from "sizex converts wrongly to pixels".
    write("6_alloy/size_klein_literal.avs", preset(
        BACKGROUND, texer2(point=ALLOY_PT, frame=f"{ALLOY_N}; "
                                            "sizex=0.642857; sizey=sizex")))
    # (d) Cross-check with sizex=1 (neutral) — the reference quantity for (c).
    #     (c)/(d) yields the area factor that sizex causes.
    write("6_alloy/size_eins.avs", preset(
        BACKGROUND, texer2(point=ALLOY_PT, frame=f"{ALLOY_N}; sizex=1; sizey=1")))
    # (e) Sprite geometry at the BORDER: the original sets y=0.98 (and -0.98), i.e.
    #     just outside half the sprite height. Is it clamped there,
    #     cut off or not drawn at all? Three rows for comparison.
    write("6_alloy/rand_y098.avs", preset(
        BACKGROUND,
        texer2(point="x=(i-0.5)*1.6; y=0.98;", frame=f"{ALLOY_N}; sizex=2; sizey=2"),
        texer2(point="x=(i-0.5)*1.6; y=-0.98;", frame=f"{ALLOY_N}; sizex=2; sizey=2"),
        texer2(point="x=(i-0.5)*1.6; y=0;", frame=f"{ALLOY_N}; sizex=2; sizey=2")))

    # (f) The actual finding (S52): in "Alien Alloy" it is NOT that too little is
    #     drawn — our image is BLACK except for the sprites, while the
    #     reference shows the full swirl field. The bisection says it exactly:
    #     stage l05 (up to and including Dynamic Movement) is 0.000, l06
    #     (+ ONE Texer) tips over, and if the DM is left out of l06, it is
    #     good again. So a drawer AFTER a Dynamic Movement erases the
    #     background. These three probes separate "it is the Texer" from "it is
    #     any drawer after a DM".
    DM_ZOOM = "d=d*0.98"
    write("6_alloy/dm_dann_texer.avs", preset(
        REF_IMAGE, dynamic_movement(point=DM_ZOOM),
        texer2(point=ALLOY_PT, frame=f"{ALLOY_N}; sizex=1; sizey=1")))
    write("6_alloy/dm_dann_scope.avs", preset(
        REF_IMAGE, dynamic_movement(point=DM_ZOOM),
        superscope(point="x=(i-0.5)*1.6; y=0; red=1;green=1;blue=1;linesize=4;",
                   init="n=8", which_ch=2, colors=(0xFFFFFF,), drawmode=1)))
    write("6_alloy/dm_allein.avs", preset(REF_IMAGE, dynamic_movement(point=DM_ZOOM)))
    write("6_alloy/texer_ohne_dm.avs", preset(
        REF_IMAGE, texer2(point=ALLOY_PT, frame=f"{ALLOY_N}; sizex=1; sizey=1")))
    # (g) With the FLAGS of the real DM from "Alien Alloy": rectCoords=1, wrap=1,
    #     grid 25x25 (default 16x12). One of them makes the difference — the
    #     probe (f) with the defaults is clean, the chain is not.
    ALLOY_DM = dict(rectcoords=1, wrap=1, xres=25, yres=25, subpixel=1)
    write("6_alloy/dmflags_dann_texer.avs", preset(
        REF_IMAGE, dynamic_movement(point=DM_ZOOM, **ALLOY_DM),
        texer2(point=ALLOY_PT, frame=f"{ALLOY_N}; sizex=1; sizey=1")))
    write("6_alloy/dmflags_allein.avs", preset(
        REF_IMAGE, dynamic_movement(point=DM_ZOOM, **ALLOY_DM)))
    # Each flag individually, so that the culprit is named and not just narrowed down.
    write("6_alloy/dmrect_dann_texer.avs", preset(
        REF_IMAGE, dynamic_movement(point=DM_ZOOM, rectcoords=1),
        texer2(point=ALLOY_PT, frame=f"{ALLOY_N}; sizex=1; sizey=1")))
    write("6_alloy/dmwrap_dann_texer.avs", preset(
        REF_IMAGE, dynamic_movement(point=DM_ZOOM, wrap=1),
        texer2(point=ALLOY_PT, frame=f"{ALLOY_N}; sizex=1; sizey=1")))
    write("6_alloy/dmgitter_dann_texer.avs", preset(
        REF_IMAGE, dynamic_movement(point=DM_ZOOM, xres=25, yres=25),
        texer2(point=ALLOY_PT, frame=f"{ALLOY_N}; sizex=1; sizey=1")))
    # (h) The remaining difference from the chain: there, a Set Render Mode with
    #     BLEND_LINE mode 2 (MAX) stands BEFORE the Texers. The probes above all
    #     ran in the default mode REPLACE. Since the divergence GROWS over the
    #     frames (frame 1: 0.010, frame 120: 0.568), the drawer must leave
    #     something in the buffer that the DM's readback picks up in the next
    #     frame — exactly there the blend mode is the set screw. A pair
    #     that differs only in that.
    for mode, tag in ((2, "max"), (0, "replace"), (1, "additiv")):
        write(f"6_alloy/srm{mode}_{tag}_dm_texer.avs", preset(
            REF_IMAGE, set_render_mode(mode, width=1),
            dynamic_movement(point=DM_ZOOM, **ALLOY_DM),
            texer2(point=ALLOY_PT, frame=f"{ALLOY_N}; sizex=1; sizey=1")))

    # (i) The minimal case from the bisection: ONLY the real Dynamic Movement and
    #     the real Texer from "Alien Alloy" already deviate (0.120 over 240
    #     frames). Important — and the reason why the probes (f)-(h) are
    #     clean: with REF_IMAGE they reseed the whole area EVERY frame and are
    #     thus blind to losses in the feedback (rule S51). Here the
    #     sprites at the border are the ONLY energy source, everything else is
    #     built up by the swirl over the frames. Four versions that differ in
    #     exactly one ingredient.
    DM_INIT = "t=rand(100)/50;"
    DM_FRAME = (
        "vol=vol*0.9+getspec(0.5,1,0) ;\n"
        "swrlstr=0.02+min(1.5,vol)*0.08 ;\n"
        "sftstr=0.02+min(1.5,vol)*0.08 ;\n"
        "t=t-(0.005+vol*0.015) ;\n"
        "cx=cos(t*.97)*.5;\n"
        "cy=sin(t*.77)*cos(t*1.03)*.5;\n"
        "ro=ro+sin(t*0.71)*cos(t*0.453)*sin(cos(t*.391))*.1;\n"
        "xo=cos(ro)*.3;yo=sin(ro)*.3;\n"
        "asp1=h/w ;\nasp2=1/asp1")
    DM_POINT = (
        "xx=x;yy=y;\n"
        "x1=x-cx-xo;y1=(y-cy-yo)*asp1;\n"
        "r1=atan2(y1,x1);d1=sqrt(sqr(x1)+sqr(y1));\n"
        "r1=r1+swrlstr/d1;x1=cos(r1)*d1+cx+cos(ro)*sftstr;"
        "y1=sin(r1)*d1*asp2+cy+sin(ro)*sftstr;\n"
        "x2=x-cx+xo;y2=(y-cy+yo)*asp1;\n"
        "r2=atan2(y2,x2);d2=sqrt(sqr(x2)+sqr(y2));\n"
        "r2=r2-swrlstr/d2;x2=cos(r2)*d2+cx-cos(ro)*sftstr;"
        "y2=sin(r2)*d2*asp2+cy-sin(ro)*sftstr;\n"
        "x=(x1+x2)*.506;y=(y1+y2)*.506;")
    TX_FRAME = ("n=w*0.1 ;\nct=ct+cts ;\n"
                "red=sin(ct+2.07)*0.5+0.5 ;\ngreen=sin(ct+4.18)*0.5+0.5 ;\n"
                "blue=sin(ct)*0.5+0.5 ;\nreg00=h/280 ;\n"
                "sizex=reg00*0.75 ;\nsizey=sizex")
    TX_BEAT = "cts=(rand(51)-25)*0.01"
    TX_POINT = ("x=sin(i*$pi*2+ct*0.713)*2-1 ;\n"
                "y=0.98-sqr(getosc(v,0,2))*0.2")

    def alloy_pair(name: str, dm_init: str = DM_INIT, dm_frame: str = DM_FRAME,
                   tx_frame: str = TX_FRAME, tx_beat: str = TX_BEAT) -> None:
        write(f"6_alloy/{name}.avs", preset(
            dynamic_movement(point=DM_POINT, init=dm_init, frame=dm_frame,
                             **ALLOY_DM),
            texer2(point=TX_POINT, frame=tx_frame, beat=tx_beat)))

    # (j) The proof, isolated: the same color set once in the FRAME slot, once in
    #     the POINT slot. If the REFERENCE images match, the frame color survives
    #     the point loop — then our neutral preset must not run per point
    #     (counterpart to sizex/sizey from S51).
    COLOR_PT = "x=(i-0.5)*1.6; y=0;"
    write("6_alloy/texer_farbe_frame.avs", preset(
        BACKGROUND, texer2(point=COLOR_PT,
                      frame="n=8; sizex=2; sizey=2; red=1; green=0.25; blue=0")))
    write("6_alloy/texer_farbe_point.avs", preset(
        BACKGROUND, texer2(point=COLOR_PT + " red=1; green=0.25; blue=0;",
                      frame="n=8; sizex=2; sizey=2")))

    alloy_pair("paar_original")
    # The proof that it is the RANDOM START PHASE and not the physics:
    # the same chain with a FIXED `t` is right (amount 0.02 / position 0.5 and 1.5),
    # only `paar_original` with `t=rand(100)/50` deviates. With the same
    # initial value both sides thus compute the same — our rand() is merely at a
    # different point here than that of the reference (S57).
    alloy_pair("paar_t_fest_082", dm_init="t=0.82;")
    alloy_pair("paar_t_fest_2", dm_init="t=2;")
    # Without the rand draw in init: if the swirl starts in the same phase on both
    # sides, a random alignment is ruled out as the cause.
    alloy_pair("paar_fest_t", dm_init="t=1;")
    # Without audio dependence: `vol` drives swirl strength AND time step.
    alloy_pair("paar_fest_vol",
               dm_frame=DM_FRAME.replace("vol=vol*0.9+getspec(0.5,1,0) ;",
                                         "vol=0.5 ;"))
    # Without the color/time accumulation of the Texer (ct, cts and their rand).
    alloy_pair("paar_fixfarbe",
               tx_frame=("n=w*0.1 ;\nred=1 ;\ngreen=1 ;\nblue=1 ;\n"
                         "reg00=h/280 ;\nsizex=reg00*0.75 ;\nsizey=sizex"),
               tx_beat="")

    # --------------------------------- 8: adjustable blend, ASYMMETRIC
    # Finding S52 ("Deep Red Sea"): in BLEND_LINE mode 7 `v` weights the
    # FRAMEBUFFER and `255-v` the new color (r_defs.h:250-257,
    # `blendtable[fb][v] + blendtable[color][255-v]`, table i*j/255). Our
    # GL factors were swapped. The existing guard `s9_blend/08` could
    # NOT see that: it uses the preset v=128, and there the swap is
    # symmetric (128 vs. 127). These probes therefore deliberately take
    # asymmetric values — a blend guard with 50:50 guards
    # only half.
    for adj in (32, 181, 224):
        write(f"8_blend/adjustable_{adj:03d}.avs", preset(
            clear_screen(color=0x203040),
            set_render_mode(0, width=1),
            superscope(point="x=-0.9+i*1.8; y=-0.4; red=1;green=1;blue=1;linesize=40;",
                       init="n=2", which_ch=2, colors=(0xFFFFFF,), drawmode=1),
            set_render_mode(7, width=1, adjustable=adj),
            superscope(point="x=-0.9+i*1.8; y=0.0; red=1;green=0.2;blue=0;linesize=40;",
                       init="n=2", which_ch=2, colors=(0xFFFFFF,), drawmode=1),
            clear_every_frame=True))

    # ------------------------------------------- 7: rand stream (row position)
    # Reason (S52): Inhaler, Deep Red Sea and Alternate Reality all draw a
    # random value in INIT as the start phase (`dt=rand(100)/40`). Whether our stream
    # matches that of the reference has so far only been judged INDIRECTLY
    # — via the preset image, which has a dozen other influences.
    # These probes make the drawn value ITSELF visible: the row in
    # which the segment lies IS the value. If the position is right, the stream is
    # aligned; if not, the distance says by how much.
    def border_row(expr: str, x0: float, x1: float) -> bytes:
        return superscope(
            point=f"x={x0}+i*{x1 - x0}; y={expr}*1.6-0.8;"
                  "red=1;green=1;blue=1;linesize=3;",
            init=f"n=2; {expr.split('=')[0]}=0" if "=" in expr else "n=2",
            which_ch=2, colors=(0xFFFFFF,), drawmode=1)

    # First draw: ONE rand(100) in init, shown as a row.
    write("7_rand/erster_zug.avs", preset(
        BACKGROUND, set_render_mode(0, width=1),
        superscope(point="x=-0.9+i*1.8; y=r1/100*1.6-0.8;"
                         "red=1;green=1;blue=1;linesize=3;",
                   init="n=2; r1=rand(100)", which_ch=2, colors=(0xFFFFFF,),
                   drawmode=1)))
    # The first THREE draws of the same stream as three rows: shows not only
    # the initial value but the order — an offset by one draw is thus
    # noticed (our row 2 then lies on row 1 of the reference).
    write("7_rand/drei_zuege.avs", preset(
        BACKGROUND, set_render_mode(0, width=1),
        superscope(point="x=-0.9+i*0.5; y=r1/100*1.6-0.8;"
                         "red=1;green=0;blue=0;linesize=3;",
                   init="n=2; r1=rand(100); r2=rand(100); r3=rand(100)",
                   which_ch=2, colors=(0xFFFFFF,), drawmode=1),
        superscope(point="x=-0.3+i*0.5; y=r2/100*1.6-0.8;"
                         "red=0;green=1;blue=0;linesize=3;",
                   init="n=2", which_ch=2, colors=(0xFFFFFF,), drawmode=1),
        superscope(point="x=0.3+i*0.5; y=r3/100*1.6-0.8;"
                         "red=0;green=0;blue=1;linesize=3;",
                   init="n=2", which_ch=2, colors=(0xFFFFFF,), drawmode=1)))
    # Two SEPARATE script carriers that each draw one value: do they share
    # the stream (AVS: yes, ONE stream per preset — finding S49)?
    write("7_rand/zwei_traeger.avs", preset(
        BACKGROUND, set_render_mode(0, width=1),
        superscope(point="x=-0.9+i*0.8; y=ra/100*1.6-0.8;"
                         "red=1;green=1;blue=0;linesize=3;",
                   init="n=2; ra=rand(100)", which_ch=2, colors=(0xFFFFFF,),
                   drawmode=1),
        superscope(point="x=0.1+i*0.8; y=rb/100*1.6-0.8;"
                         "red=0;green=1;blue=1;linesize=3;",
                   init="n=2; rb=rand(100)", which_ch=2, colors=(0xFFFFFF,),
                   drawmode=1)))
    # rand in the FRAME slot instead of init: draws anew every frame — the row must
    # JITTER identically in both renderers, not just start identically.
    write("7_rand/je_frame.avs", preset(
        BACKGROUND, set_render_mode(0, width=1),
        superscope(point="x=-0.9+i*1.8; y=rf/100*1.6-0.8;"
                         "red=1;green=1;blue=1;linesize=3;",
                   init="n=2", frame="rf=rand(100)", which_ch=2,
                   colors=(0xFFFFFF,), drawmode=1)))

    # The scope from "Inhaler" that tips over in the bisection (stage p05), as a
    # SINGLE NODE. Finding S52: with us the ring is cyan, in the reference
    # white-gray — we lack red. `red` depends on `hx` via `hu`, and `hx`
    # grows by 0.015 per frame AND by rand(100)/50 per beat. The color thus
    # stands on two legs: frame count and BEAT count.
    INH_INIT = "n=800;bo=0;fpi=acos(-1)*4;hu=rand(100)/10;"
    INH_FRAME = ("t=t-0.05;hx=hx+0.015;hu=sin(hx)*.5-2;\n"
                 "cvd=cvd*.95+(getspec(0,.1,2)+getspec(.4,.1,1))*.125;\n"
                 "cv=min(1,cvd);")
    INH_BEAT = "bo=bo+rand(100)/100;hx=hx+rand(100)/50"
    INH_POINT = ("d=v*0.2+.9+sin(t+bo)*.3; r=t+i*fpi;"
                 "x=sin(cos(r)*d*2); y=sin(sin(r)*d*2);\n"
                 "red=sin(hu)*.5+.5;green=sin(hu+2.09+i)*.5+.6;"
                 "blue=sin(hu+4.09+i)*.5+.5;\n"
                 "red=red*cv;green=green*cv;blue=blue*cv;")

    def inhaler_scope(name: str, init=INH_INIT, frame=INH_FRAME,
                      beat=INH_BEAT) -> None:
        write(f"7_rand/{name}.avs", preset(
            BACKGROUND, superscope(point=INH_POINT, init=init, frame=frame, beat=beat,
                              which_ch=2, colors=(0xFFFFFF,), drawmode=1)))

    # The PAIR from the chain: before it the point scope, which takes 40 draws from
    # the stream EVERY FRAME (n=20, two rand per point). If both carriers share the
    # stream — as in AVS, one global generator (S49) — this shifts the
    # beat draw of the second scope by 40 positions per frame. If with us each
    # carrier has its own stream, exactly that is lost.
    POINTS_SCOPE = superscope(
        point="x=rand(200)*.01-1;\ny=rand(200)*.01-1;\n"
              "red=.5;green=red*.7;blue=red*.4;",
        init="n=20", which_ch=2, colors=(0xFFFFFF,), drawmode=1)
    write("7_rand/inhaler_paar.avs", preset(
        BACKGROUND, POINTS_SCOPE,
        superscope(point=INH_POINT, init=INH_INIT, frame=INH_FRAME,
                   beat=INH_BEAT, which_ch=2, colors=(0xFFFFFF,), drawmode=1)))
    # Cross-check: the same predecessor, but WITHOUT rand — if it draws nothing,
    # nothing may change in the second scope.
    write("7_rand/inhaler_paar_ohne_rand.avs", preset(
        BACKGROUND,
        superscope(point="x=i*2-1;\ny=0;\nred=.5;green=red*.7;blue=red*.4;",
                   init="n=20", which_ch=2, colors=(0xFFFFFF,), drawmode=1),
        superscope(point=INH_POINT, init=INH_INIT, frame=INH_FRAME,
                   beat=INH_BEAT, which_ch=2, colors=(0xFFFFFF,), drawmode=1)))

    # The last missing node of the chain: Custom BPM with skip=3 — a
    # BEAT FILTER. Only every fourth beat gets through, and exactly on that depends
    # the beat slot of the second scope (`hx=hx+rand(100)/50` colors the ring).
    # The same node type is also in "Alien Alloy" between SRM and the Texers.
    write("7_rand/inhaler_bpm_paar.avs", preset(
        BACKGROUND, set_render_mode(1, width=1), custom_bpm(skip=1, skipval=3),
        POINTS_SCOPE,
        superscope(point=INH_POINT, init=INH_INIT, frame=INH_FRAME,
                   beat=INH_BEAT, which_ch=2, colors=(0xFFFFFF,), drawmode=1)))
    # Cross-check without the filter: what remains is only the difference the filter makes.
    write("7_rand/inhaler_bpm_aus.avs", preset(
        BACKGROUND, set_render_mode(1, width=1),
        POINTS_SCOPE,
        superscope(point=INH_POINT, init=INH_INIT, frame=INH_FRAME,
                   beat=INH_BEAT, which_ch=2, colors=(0xFFFFFF,), drawmode=1)))
    # And the filter alone on a scope whose beat slot ONLY counts: the
    # row position then IS the number of beats let through.
    write("7_rand/bpm_zaehler_skip3.avs", preset(
        BACKGROUND, set_render_mode(0, width=1), custom_bpm(skip=1, skipval=3),
        superscope(point="x=-0.9+i*1.8; y=bc*0.05*1.6-0.8;"
                         "red=1;green=1;blue=1;linesize=3;",
                   init="n=2; bc=0", beat="bc=bc+1", which_ch=2,
                   colors=(0xFFFFFF,), drawmode=1)))
    write("7_rand/bpm_zaehler_aus.avs", preset(
        BACKGROUND, set_render_mode(0, width=1),
        superscope(point="x=-0.9+i*1.8; y=bc*0.05*1.6-0.8;"
                         "red=1;green=1;blue=1;linesize=3;",
                   init="n=2; bc=0", beat="bc=bc+1", which_ch=2,
                   colors=(0xFFFFFF,), drawmode=1)))

    inhaler_scope("inhaler_scope")
    # Without a beat slot: `hx` stays purely frame-driven. If it converges with that,
    # the BEAT count is the culprit (and not the rand stream, which is proven
    # aligned by the 7_rand probes anyway).
    inhaler_scope("inhaler_scope_ohne_beat", beat="")
    # Without audio in `cv`: separates brightness (cv scales all three channels)
    # from hue (hu).
    inhaler_scope("inhaler_scope_cv1",
                  frame="t=t-0.05;hx=hx+0.015;hu=sin(hx)*.5-2;\ncv=1;")

    # Audio values as a row position: the row in which the segment lies IS the
    # value. Reason (S51): "Alien Alloy" derives swirl strength AND time step from
    # vol=getspec(0.5,1,0) — if the value differs between the renderers,
    # the Dynamic Movement transports by different distances.
    AUDIO_PROBES = (("getspec(0.5,1,0)", -0.9, -0.5),
                    ("getspec(0,1,0)", -0.3, 0.1),
                    ("getosc(0,0,0)", 0.5, 0.9))
    write("5_vars/audio_werte.avs", preset(
        BACKGROUND, set_render_mode(0, width=1),
        *[superscope(point=f"x={x0}+i*{x1 - x0}; y={expr}*1.6-0.8;"
                           "red=1;green=1;blue=1;linesize=3;",
                     init="n=2", which_ch=2, colors=(0xFFFFFF,), drawmode=1)
          for expr, x0, x1 in AUDIO_PROBES]))

    TRI_PT = ("x1=(i-0.5)*1.6; y1=-0.5; x2=(i-0.5)*1.6+0.1; y2=0.5;"
              "x3=(i-0.5)*1.6-0.1; y3=0.5; red=1;green=1;blue=1;")
    write("5_vars/triangle_n_aus_w.avs", preset(
        BACKGROUND, set_render_mode(0, width=1),
        triangle(point=TRI_PT, frame="n=w*0.05")))
    write("5_vars/triangle_n_literal.avs", preset(
        BACKGROUND, set_render_mode(0, width=1),
        triangle(point=TRI_PT, frame="n=16")))

    n = len(list(OUT.rglob("*.avs")))
    print(f"{n} probes to {OUT}")


if __name__ == "__main__":
    main()
