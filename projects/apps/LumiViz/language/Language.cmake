# ==============================================================================
# Language.cmake – the German interface (Englische_Codebasis_Plan.md §4)
# ==============================================================================
#
# lumiviz_de.ts  --lrelease-->  lumiviz_de.qm  --rcc-->  resource of LumiViz.Core
# qtbase_de.qm (the texts of Qt itself) goes into the same resource.
#
# English needs no file: it is the language of the source. Without lrelease or the file of Qt
# the build stops, because the program would otherwise be English although German is chosen.
# ------------------------------------------------------------------------------

if(NOT TARGET LumiViz.Core)
    return()
endif()

get_filename_component(_lumi_qt_prefix "${Qt6_DIR}/../../.." ABSOLUTE)
set(_lumi_qt_hints "${_lumi_qt_prefix}" "$ENV{QT_ROOT}" "$ENV{QT_ROOT_DIR}" ${CMAKE_PREFIX_PATH})

find_program(LUMI_LRELEASE NAMES lrelease HINTS ${_lumi_qt_hints} PATH_SUFFIXES bin lib/qt6/bin libexec)
find_program(LUMI_RCC NAMES rcc HINTS ${_lumi_qt_hints} PATH_SUFFIXES bin libexec lib/qt6 lib/qt6/bin lib/qt6/libexec)
find_file(LUMI_QTBASE_DE NAMES qtbase_de.qm HINTS ${_lumi_qt_hints}
          PATH_SUFFIXES translations share/qt6/translations NO_DEFAULT_PATH)

foreach(_lumi_part IN ITEMS LUMI_LRELEASE LUMI_RCC LUMI_QTBASE_DE)
    if(NOT ${_lumi_part})
        message(FATAL_ERROR
            "[Language] ${_lumi_part} not found below ${_lumi_qt_hints}. The German interface needs lrelease, rcc and "
            "translations/qtbase_de.qm from Qt; they come with every installation of Qt that includes qttranslations.")
    endif()
endforeach()

set(_lumi_ts "${CMAKE_CURRENT_LIST_DIR}/lumiviz_de.ts")
set(_lumi_language_dir "${CMAKE_BINARY_DIR}/language")
file(MAKE_DIRECTORY "${_lumi_language_dir}")
configure_file("${LUMI_QTBASE_DE}" "${_lumi_language_dir}/qtbase_de.qm" COPYONLY)
file(CONFIGURE OUTPUT "${_lumi_language_dir}/language.qrc" @ONLY CONTENT
"<RCC>
  <qresource prefix=\"/language\">
    <file>lumiviz_de.qm</file>
    <file>qtbase_de.qm</file>
  </qresource>
</RCC>
")

add_custom_command(
    OUTPUT "${_lumi_language_dir}/lumiviz_de.qm"
    COMMAND "${LUMI_LRELEASE}" -silent -nounfinished "${_lumi_ts}" -qm "${_lumi_language_dir}/lumiviz_de.qm"
    DEPENDS "${_lumi_ts}"
    COMMENT "[Language] lumiviz_de.ts -> lumiviz_de.qm"
    VERBATIM)
add_custom_command(
    OUTPUT "${_lumi_language_dir}/qrc_language.cpp"
    COMMAND "${LUMI_RCC}" --name language -o "${_lumi_language_dir}/qrc_language.cpp" "${_lumi_language_dir}/language.qrc"
    DEPENDS "${_lumi_language_dir}/lumiviz_de.qm" "${_lumi_language_dir}/qtbase_de.qm" "${_lumi_language_dir}/language.qrc"
    WORKING_DIRECTORY "${_lumi_language_dir}"
    COMMENT "[Language] resource"
    VERBATIM)
set_source_files_properties("${_lumi_language_dir}/qrc_language.cpp" PROPERTIES SKIP_AUTOGEN ON SKIP_PRECOMPILE_HEADERS ON)
target_sources(LumiViz.Core PRIVATE "${_lumi_language_dir}/qrc_language.cpp")
message(STATUS "[Language] German interface: ${_lumi_ts}")
