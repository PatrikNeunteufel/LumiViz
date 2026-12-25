# ==============================================================================
# StandaloneFiles.cmake — start menu and guide next to the exe of a standalone
# ==============================================================================
#
# Called by the targets <name>_StartFiles (CMakeLists.txt in the project root):
#
#   cmake -DNAME=<name> -DSOURCE=<projects/exec/name> -DTARGET=<exe folder>
#         -P StandaloneFiles.cmake
#
# Copies Start_<name>.bat and the README.md as <name>.md. The relative links of
# the guide are bent so that they still lead into the repository from there.
# ==============================================================================

foreach(_v IN ITEMS NAME SOURCE TARGET)
    if(NOT DEFINED ${_v})
        message(FATAL_ERROR "[StartFiles] ${_v} is missing")
    endif()
endforeach()

file(MAKE_DIRECTORY "${TARGET}")
file(COPY_FILE "${SOURCE}/Start_${NAME}.bat" "${TARGET}/Start_${NAME}.bat" ONLY_IF_DIFFERENT)

file(READ "${SOURCE}/README.md" _guide)
file(RELATIVE_PATH _back "${TARGET}" "${SOURCE}")
string(REPLACE "](../" "](${_back}/../" _guide "${_guide}")

set(_old "")
if(EXISTS "${TARGET}/${NAME}.md")
    file(READ "${TARGET}/${NAME}.md" _old)
endif()
if(NOT _old STREQUAL _guide)
    file(WRITE "${TARGET}/${NAME}.md" "${_guide}")
endif()
