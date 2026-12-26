# MilkdropRef — reference renderer around the original MilkDrop3 core (Session 63).
# Standalone 32-bit MSVC project modelled on AvsRef (the original project
# plugin.vcxproj builds Win32; ns-eel2 uses an x86 JIT), deliberately NOT part of the
# CMakeCraft solution.
#
# Configure:  cmake -S tools/MilkdropRef -B tools/MilkdropRef/build -G "Visual Studio 18 2026" -A Win32
# Build:      cmake --build tools/MilkdropRef/build --config Release
#
# d3dx9 comes from the NuGet package Microsoft.DXSDK.D3DX (third_party/dxsdk-d3dx,
# unpacked locally, untracked) — no system installation needed.
cmake_minimum_required(VERSION 3.21)
project(MilkdropRef CXX C)

if(NOT MSVC)
    message(FATAL_ERROR "MilkdropRef needs MSVC (Win32 C++, D3D9).")
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "MilkdropRef must be built as 32-bit: -A Win32 (ns-eel2 JIT).")
endif()

# Reference source tree: ../ref-2026-08-07 next to the LumiViz repo (repo map)
set(MD3_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../ref-2026-08-07/MilkDrop3/code")
if(NOT EXISTS "${MD3_ROOT}/vis_milk2/plugin.cpp")
    message(FATAL_ERROR "ref/MilkDrop3 not found under ${MD3_ROOT}")
endif()

set(VIS "${MD3_ROOT}/vis_milk2")
set(NSEEL "${MD3_ROOT}/ns-eel2")
set(DXSDK "${CMAKE_CURRENT_SOURCE_DIR}/third_party/dxsdk-d3dx/build/native")
if(NOT EXISTS "${DXSDK}/include/d3dx9.h")
    message(FATAL_ERROR "d3dx9 is missing: unpack NuGet Microsoft.DXSDK.D3DX to third_party/dxsdk-d3dx (SETUP in README.md)")
endif()

# Render core as in plugin.vcxproj — WITHOUT Milkdrop2PcmVisualizer (replaced by
# src/milkdropref_main.cpp) and WITHOUT audio/* (WASAPI loopback; we feed
# synthetic PCM, byte-identical to the LumiViz side)
set(MD3_SOURCES
    ${VIS}/dxcontext.cpp
    ${VIS}/fft.cpp
    ${VIS}/menu.cpp
    ${VIS}/milkdropfs.cpp
    ${VIS}/plugin.cpp
    ${VIS}/pluginshell.cpp
    ${VIS}/state.cpp
    ${VIS}/support.cpp
    ${VIS}/texmgr.cpp
    ${VIS}/textmgr.cpp
    ${VIS}/utility.cpp
    ${VIS}/wasabi.cpp
    ${NSEEL}/nseel-caltab.c
    # nseel-cfunc: measurement copy (S80) — counts/logs the rand() draws, same behaviour
    patched/nseel-cfunc.c
    # nseel-compiler: patched copy — __floor intrinsic collision (see patched/)
    patched/nseel-compiler.c
    ${NSEEL}/nseel-eval.c
    ${NSEEL}/nseel-lextab.c
    ${NSEEL}/nseel-ram.c
    ${NSEEL}/nseel-yylex.c
)

add_executable(MilkdropRef
    src/milkdropref_main.cpp
    ${MD3_SOURCES}
    ${VIS}/plugin.rc
)

# patched/ BEFORE the reference tree, in case copies become necessary (AvsRef pattern).
# projects/exec/common: the SHARED synthetic sound (SynthAudio.hpp, S74)
# — the same file that MilkdropStandalone includes. Comparability rests on
# exactly that; before, the formula here was a copy.
# Plus the SHARED cold start seed (ColdStartSeed.hpp, S75) from the
# app include tree: only if both sides scatter the same seed do they begin
# in the same start state — otherwise we draw and the reference stays
# black (proven on Starfield/Helix/Beauty).
target_include_directories(MilkdropRef PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/patched ${VIS} ${NSEEL} ${DXSDK}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../projects/exec/common
    ${CMAKE_CURRENT_SOURCE_DIR}/../../projects/apps/LumiViz/include
)
# Defines as in plugin.vcxproj Release|Win32
target_compile_definitions(MilkdropRef PRIVATE
    WIN32
    _WINDOWS
    USE_VIS_HDR_HWND
    STRSAFE_NO_DEPRECATE
    NSEEL_REENTRANT_EXECUTION
    _CRT_SECURE_NO_WARNINGS
    _CRT_NON_CONFORMING_SWPRINTFS
    _CRT_NONSTDC_NO_DEPRECATE
)
# Legacy code: silence warnings so that real errors stay visible;
# /Zc:forScope-: VC6 loop scope (i lives on after the for loop);
# /FI ref_msgbox.h: MessageBox → stderr (S67) — error dialogs blocked
# batch runs (e.g. "Unable to read the data file" with a wrong preset base)
target_compile_options(MilkdropRef PRIVATE /W1 /wd4996 /Zc:forScope-
    "/FI${CMAKE_CURRENT_SOURCE_DIR}/patched/ref_msgbox.h")
# Only our own host needs C++17 (std::filesystem) — the reference tree
# stays on the MSVC default, as plugin.vcxproj built it
set_source_files_properties(src/milkdropref_main.cpp PROPERTIES
    COMPILE_OPTIONS "/std:c++17"
)

target_link_libraries(MilkdropRef PRIVATE
    d3d9
    "${DXSDK}/release/lib/x86/d3dx9.lib"
    Shlwapi user32 gdi32 comctl32 comdlg32 shell32 ole32 winmm dwmapi
)

# Console app (CLI batch), but WinMain-free — the entry point is main()
set_target_properties(MilkdropRef PROPERTIES WIN32_EXECUTABLE FALSE)

# ns-eel2 JIT contracts (fragment sizes as function address differences,
# code is copied/patched at runtime) — lessons from AvsRef:
target_link_options(MilkdropRef PRIVATE
    /INCREMENTAL:NO /OPT:NOICF /NXCOMPAT:NO /SAFESEH:NO
)

# d3dx9_43.dll next to the exe (NuGet runtime, x86)
add_custom_command(TARGET MilkdropRef POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${DXSDK}/release/bin/x86/D3DX9_43.dll"
        "$<TARGET_FILE_DIR:MilkdropRef>/D3DX9_43.dll"
)
