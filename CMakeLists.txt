# ==============================================================================
# CMakeLists.txt – LumiViz (consumer of CMakeCraft)
# ==============================================================================
#
# The build system (CMakeCraft) is NO longer in the repo: during configure it is
# fetched into .externals/ in the pinned version (cmakecraft.pin). What gets
# built is defined solely by Solution.json.
#
#   Switch version:              edit cmakecraft.pin
#   Develop the build system:    -DCMAKECRAFT_LOCAL_DIR=../CMakeCraft
#   Docs:                        CMakeCraft/docs/de/guide/userguides/Neues_Projekt_Guide.md
#
# ==============================================================================

cmake_minimum_required(VERSION 3.25)

# Mandatory since CMakeCraft v0.13.0 (TC1 a, S149): without a written-out project()
# CMake itself puts project(Project) before cmake_minimum_required, the old rule
# CMP0091 applies, and the Testing configuration builds with /MT instead of /MD under MSVC.
# Name and version still come from Solution.json (CMakeCraft calls project() there).
project(LumiViz LANGUAGES NONE)

include("${CMAKE_CURRENT_LIST_DIR}/CMakeCraftBootstrap.cmake")

# ==============================================================================
# Pass name and version on to the code (S73)
# ==============================================================================
#
# The SSOT is Solution.json. Until S73 both values existed in THREE places: there,
# hard-coded in Application.cpp and as the literal "Version 0.1.0" in the About
# dialog — which had accordingly been wrong for years.
#
# They are read directly from the file here, not through CMakeCraft internals:
# CMakeCraft does set the version as a target property, but generates no header
# file (no configure_file in the whole build system). The direct way makes
# Solution.json unmistakably the only source.
# ------------------------------------------------------------------------------

file(READ "${CMAKE_CURRENT_LIST_DIR}/Solution.json" _lumi_solution_json)
string(JSON _lumi_app_name  GET "${_lumi_solution_json}" "apps" 0 "name")
string(JSON _lumi_app_ver   GET "${_lumi_solution_json}" "apps" 0 "version")

if(_lumi_app_name STREQUAL "" OR _lumi_app_ver STREQUAL "")
    message(FATAL_ERROR
        "[AppInfo] Name or version is missing in Solution.json (apps[0]) — "
        "without them the code cannot display them.")
endif()

message(STATUS "[AppInfo] ${_lumi_app_name} ${_lumi_app_ver} (from Solution.json)")

foreach(_t IN ITEMS "${_lumi_app_name}" "${_lumi_app_name}.Core")
    if(TARGET "${_t}")
        target_compile_definitions("${_t}" PRIVATE
            LUMI_APP_NAME="${_lumi_app_name}"
            LUMI_APP_VERSION="${_lumi_app_ver}")
    endif()
endforeach()

# ==============================================================================
# The German interface
# ==============================================================================

include("${CMAKE_CURRENT_LIST_DIR}/projects/apps/LumiViz/language/Language.cmake")

# ==============================================================================
# Bundled files next to the exe (S73 presets; all areas since S114)
# ==============================================================================
#
# WHAT goes next to the exe is listed in asset/Asset.cmake — add entries there,
# not here. Governing document: projects/apps/LumiViz/docs/core-services/
# Datenablage_Konzept.md (decisions Patrik S114).
#
# The target LumiViz_Assets synchronizes on EVERY build of LumiViz (copies what
# has changed, removes from the target what no longer belongs). Until S114 the
# copy of asset/presets ran as a post-build step — that is, only when the exe was
# relinked.
#
# Only our OWN works are bundled (THIRD_PARTY_NOTICES.md,
# "Nicht enthaltene Inhalte").
#
# Why a build target and not install(): the usual way is to start from the build
# folder; install() would never run there.
# ------------------------------------------------------------------------------

set(_lumi_asset_list "${CMAKE_CURRENT_LIST_DIR}/asset/Asset.cmake")

if(TARGET LumiViz AND EXISTS "${_lumi_asset_list}")
    add_custom_target(LumiViz_Assets
        COMMAND ${CMAKE_COMMAND}
                "-DLUMI_ASSET_SOURCE=${CMAKE_CURRENT_LIST_DIR}/asset"
                "-DLUMI_ASSET_TARGET=$<TARGET_FILE_DIR:LumiViz>"
                -P "${CMAKE_CURRENT_LIST_DIR}/asset/AssetSync.cmake"
        COMMENT "[Asset] asset/Asset.cmake -> $<TARGET_FILE_DIR:LumiViz>"
        VERBATIM)
    add_dependencies(LumiViz LumiViz_Assets)
    message(STATUS "[Asset] Bundled files are synchronized at every build of LumiViz (asset/Asset.cmake)")

    # --------------------------------------------------------------------------
    # User documentation next to the exe (S73)
    # --------------------------------------------------------------------------
    # The SSOT remains projects/apps/LumiViz/docs/ — only COPIES are created here.
    # Whoever passes on the build passes on the guides too; whoever deletes `out/`
    # loses nothing.
    #
    # Deliberately ONLY what suits users: the tool guide is aimed at developers
    # (debug builds, reference renderers) and is therefore left out.
    set(_lumi_doc_src "${CMAKE_CURRENT_LIST_DIR}/projects/apps/LumiViz/docs")
    set(_lumi_docs
        "Benutzerhandbuch.md"
        "Preset_Quickstart.md"
        "Preset_Anleitung.md")

    foreach(_d IN LISTS _lumi_docs)
        if(NOT EXISTS "${_lumi_doc_src}/${_d}")
            message(WARNING "[Docs] ${_d} is missing — it is NOT copied")
            continue()
        endif()
        add_custom_command(TARGET LumiViz POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${_lumi_doc_src}/${_d}"
                    "$<TARGET_FILE_DIR:LumiViz>/docs/${_d}"
            COMMENT "[Docs] ${_d}"
            VERBATIM)
    endforeach()
    message(STATUS "[Docs] User documentation is copied after the build")

    # --------------------------------------------------------------------------
    # Licences next to the exe (S73) — MANDATORY when distributing binaries
    # --------------------------------------------------------------------------
    # Whoever passes on the build folder as a ZIP distributes a binary program.
    # That triggers obligations which did not apply to the source code alone:
    #
    #   - Nullsoft BSD-3 (ported AVS/MilkDrop code is in the exe):
    #     "Redistributions in binary form must reproduce the above copyright
    #     notice ... in the documentation and/or other materials provided with
    #     the distribution." So the notice MUST be shipped along.
    #   - Qt and the FFmpeg libraries shipped with Qt (LGPL):
    #     include the licence text, name the sources, allow relinking.
    #   - BASS (un4seen): distributing the DLL with the application is covered
    #     as long as the use remains non-commercial.
    #
    # That is why these four files are ALWAYS next to the exe from now on — not
    # as an extra, but so that a ZIP of the build folder is complete.
    set(_lumi_licenses
        "LICENSE"
        "LICENSE-MIT"
        "LICENSE-APACHE"
        "THIRD_PARTY_NOTICES.md")

    foreach(_l IN LISTS _lumi_licenses)
        if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/${_l}")
            message(WARNING "[License] ${_l} is missing — the binary package would be incomplete")
            continue()
        endif()
        add_custom_command(TARGET LumiViz POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${CMAKE_CURRENT_LIST_DIR}/${_l}"
                    "$<TARGET_FILE_DIR:LumiViz>/${_l}"
            COMMENT "[Lizenz] ${_l}"
            VERBATIM)
    endforeach()
    message(STATUS "[License] License files are copied after the build")
elseif(NOT TARGET LumiViz)
    message(WARNING "[Asset] Target LumiViz not found — bundled files are NOT copied")
else()
    message(WARNING "[Asset] ${_lumi_asset_list} is missing — bundled files are NOT copied")
endif()

# ------------------------------------------------------------------------------
# Start menu and guide next to the standalones
# ------------------------------------------------------------------------------
# Start_<name>.bat asks for presets, mode and audio, <name>.md lists all options.
# Sources: projects/exec/<name>/. A target of its own instead of a post-build
# step: a changed guide has to arrive without relinking the exe.
# ------------------------------------------------------------------------------

foreach(_s IN ITEMS AvsStandalone MilkdropStandalone)
    if(TARGET ${_s})
        add_custom_target(${_s}_StartFiles
            COMMAND ${CMAKE_COMMAND}
                    "-DNAME=${_s}"
                    "-DSOURCE=${CMAKE_CURRENT_LIST_DIR}/projects/exec/${_s}"
                    "-DTARGET=$<TARGET_FILE_DIR:${_s}>"
                    -P "${CMAKE_CURRENT_LIST_DIR}/projects/exec/common/StandaloneFiles.cmake"
            COMMENT "[StartFiles] ${_s}"
            VERBATIM)
        add_dependencies(${_s} ${_s}_StartFiles)
    endif()
endforeach()

# ------------------------------------------------------------------------------
# Shortcut "LumiViz.exe - Testing" next to the exe
# ------------------------------------------------------------------------------
# Composer seam N25 (projects/apps/LumiViz/docs/ui/Composer_Konzept.md §12.2;
# S105, requested by Patrik): after every build of the exe there is a shortcut
# next to it that starts LumiViz with `--testing` — that is, with the Sichttest
# control that the tester Sichttest.exe brings along. It is created anew in every
# build folder and points to the exe of its folder.
#
# Windows only (a .lnk exists only there; so does the package of the control).
# If creating it fails, the script warns and the build continues.
# ------------------------------------------------------------------------------

set(_lumi_testing_lnk "${CMAKE_CURRENT_LIST_DIR}/tools/sichttest/TestingShortcut.ps1")

if(WIN32 AND TARGET LumiViz AND EXISTS "${_lumi_testing_lnk}")
    add_custom_command(TARGET LumiViz POST_BUILD
        COMMAND powershell -NoProfile -ExecutionPolicy Bypass
                -File "${_lumi_testing_lnk}"
                -Exe "$<TARGET_FILE:LumiViz>"
        COMMENT "[Sichttest] LumiViz.exe - Testing.lnk"
        VERBATIM)
    message(STATUS "[Sichttest] Shortcut 'LumiViz.exe - Testing' is created after the build")
endif()
