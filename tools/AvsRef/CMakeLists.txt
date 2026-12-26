# AvsRef — reference renderer around the original vis_avs core (Session 46).
# Standalone 32-bit MSVC project (EEL JIT + MMX inline asm are x86),
# deliberately NOT part of the CMakeCraft solution (which builds x64).
#
# Configure:  cmake -S . -B build -G "Visual Studio 18 2026" -A Win32
# Build:      cmake --build build --config Release
cmake_minimum_required(VERSION 3.21)
project(AvsRef C CXX)

if(NOT MSVC)
    message(FATAL_ERROR "AvsRef needs MSVC (SEH, __asm, old Win32 C++).")
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "AvsRef must be built as 32-bit: -A Win32 (EEL-JIT/MMX).")
endif()

# Reference source tree: ../ref-2026-08-07 next to the LumiViz repo (repo map)
set(AVS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../ref-2026-08-07/vis_avs/avs")
if(NOT EXISTS "${AVS_ROOT}/vis_avs/r_list.cpp")
    message(FATAL_ERROR "ref/vis_avs not found under ${AVS_ROOT}")
endif()

set(VIS "${AVS_ROOT}/vis_avs")
set(NSEEL "${AVS_ROOT}/ns-eel")

# Render core: effects + list + registry + EEL — WITHOUT main/wnd/draw/cfgwin/
# render/undo/r_transition (Winamp, DDraw, UI, transitions)
set(AVS_SOURCES
    # r_avi: patched copy — AVI advance optionally on the virtual
    # frame clock (--tick-hz), otherwise wall clock and thus not comparable (S60)
    patched/r_avi.cpp
    ${VIS}/r_blit.cpp
    ${VIS}/r_blur.cpp
    ${VIS}/r_bpm.cpp
    ${VIS}/r_bright.cpp
    ${VIS}/r_bspin.cpp
    ${VIS}/r_bump.cpp
    ${VIS}/r_chanshift.cpp
    ${VIS}/r_clear.cpp
    ${VIS}/r_colorfade.cpp
    ${VIS}/r_colorreduction.cpp
    ${VIS}/r_comment.cpp
    ${VIS}/r_contrast.cpp
    ${VIS}/r_dcolormod.cpp
    ${VIS}/r_ddm.cpp
    ${VIS}/r_dmove.cpp
    ${VIS}/r_dotfnt.cpp
    ${VIS}/r_dotgrid.cpp
    ${VIS}/r_dotpln.cpp
    ${VIS}/r_fadeout.cpp
    ${VIS}/r_fastbright.cpp
    ${VIS}/r_grain.cpp
    ${VIS}/r_interf.cpp
    ${VIS}/r_interleave.cpp
    ${VIS}/r_invert.cpp
    ${VIS}/r_linemode.cpp
    # r_list: UNCHANGED copy in patched/ — only so that the quote include
    # finds the patched rlib.h there (via the render.h copy)
    patched/r_list.cpp
    ${VIS}/r_mirror.cpp
    ${VIS}/r_mosaic.cpp
    ${VIS}/r_multidelay.cpp
    ${VIS}/r_multiplier.cpp
    ${VIS}/r_nfclr.cpp
    ${VIS}/r_onetone.cpp
    ${VIS}/r_oscring.cpp
    ${VIS}/r_oscstar.cpp
    ${VIS}/r_parts.cpp
    ${VIS}/r_picture.cpp
    ${VIS}/r_rotblit.cpp
    ${VIS}/r_rotstar.cpp
    ${VIS}/r_scat.cpp
    ${VIS}/r_shift.cpp
    ${VIS}/r_simple.cpp
    ${VIS}/r_sscope.cpp
    ${VIS}/r_stack.cpp
    ${VIS}/r_stars.cpp
    ${VIS}/r_svp.cpp
    ${VIS}/r_text.cpp
    ${VIS}/r_timescope.cpp
    ${VIS}/r_trans.cpp
    ${VIS}/r_unkn.cpp
    ${VIS}/r_videodelay.cpp
    ${VIS}/r_water.cpp
    ${VIS}/r_waterbump.cpp
    # rlib/bpm: minimally patched copies (modern MSVC, see patched/*)
    patched/rlib.cpp
    ${VIS}/linedraw.cpp
    ${VIS}/matrix.cpp
    ${VIS}/util.cpp
    patched/bpm.cpp
    ${VIS}/TIMING.C
    # avs_eelif: patched copy — gettime() optionally on the virtual frame clock
    # (--tick-hz), otherwise wall clock and thus not comparable (S59)
    patched/avs_eelif.cpp
    ${NSEEL}/megabuf.c
    ${NSEEL}/nseel-caltab.c
    patched/nseel-cfunc.c
    patched/nseel-compiler.c
    ${NSEEL}/nseel-eval.c
    ${NSEEL}/nseel-lextab.c
    ${NSEEL}/nseel-yylex.c
)

add_executable(AvsRef
    src/avsref_main.cpp
    src/avsref_stubs.cpp
    ${AVS_SOURCES}
)

# patched/ BEFORE the reference tree: the patched rlib.h wins for all TUs.
# projects/exec/common: the SHARED synthetic sound (SynthAudio.hpp, S74)
# — the same file that the two LumiViz standalones include. Comparability
# rests on exactly that; before, the formula here was a copy.
target_include_directories(AvsRef PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/patched ${VIS} ${NSEEL}
    ${CMAKE_CURRENT_SOURCE_DIR}/../../projects/exec/common
)
# Defines as in the original .dsp (without WA2_EMBED — no Winamp)
target_compile_definitions(AvsRef PRIVATE
    WIN32
    _MBCS
    NSEEL_LOOPFUNC_SUPPORT
    AVS_MEGABUF_SUPPORT
    _CRT_SECURE_NO_WARNINGS
    _CRT_NONSTDC_NO_DEPRECATE
)
# Legacy code: silence warnings so that real errors stay visible
target_compile_options(AvsRef PRIVATE /W1 /wd4996)

# ns-eel JIT: NO function COMDATs in nseel-cfunc.c (S74).
#
# The JIT copies machine code between `nseel_asm_<fn>` and
# `nseel_asm_<fn>_end` and determines the length as the address difference of two
# naked functions — so the contract presupposes SOURCE ORDER in
# memory. With /Gy (release default) each function gets its own COMDAT,
# and the linker may reorder. Exactly that happened: the empty
# `_end` marks of `atan` and `log` ended up AFTER the respective following
# function, so that their fragments became 128 instead of 48 and 80 instead of 32 bytes
# long and copied the neighbouring code along, including 0xCC fill bytes. Result:
# STATUS_BREAKPOINT in the JIT run, caught by the SEH in the preset — the effect
# renders black, without any message.
#
# /Gy- puts the functions into ONE section in source order. Proof:
# `AVSREF_EELTEST=1` prints the fragment sizes and checks 19 functions
# against the C library.
set_source_files_properties(patched/nseel-cfunc.c PROPERTIES COMPILE_OPTIONS "/Gy-")

target_link_libraries(AvsRef PRIVATE
    user32 gdi32 comctl32 comdlg32 shell32 ole32 vfw32 winmm
)

# EEL JIT contracts (ns-eel measures fragment sizes as function address
# differences and copies/patches x86 code at runtime):
#  - /OPT:NOICF: ICF folds the identical empty nseel_asm_*_end functions
#    together -> fragment sizes become garbage -> heap corruption
#  - /INCREMENTAL:NO: ILT thunks destroy the address arithmetic
#  - /NXCOMPAT:NO: the JIT code lives in GlobalAlloc memory (not
#    executable under DEP) — local tool, deliberately disabled
#  - /SAFESEH:NO: the old asm objects provide no SEH tables
target_link_options(AvsRef PRIVATE
    /INCREMENTAL:NO /OPT:NOICF /NXCOMPAT:NO /SAFESEH:NO
)
