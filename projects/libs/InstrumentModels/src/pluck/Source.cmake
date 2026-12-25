# ==============================================================================
# Source.cmake for projects/libs/InstrumentModels/src/pluck/
# CMake Architecture V2 - LumiViz
# ==============================================================================
# The core `pluckedString` (family 2, plucked string; stage 34k): tone, clip and
# pedals from IC, the five defaults, adapter with table. Namespace lumi::core::pluck.
# ==============================================================================

dbg(DBG_OFTEN
    "${CMAKE_CURRENT_LIST_DIR}/Source.cmake
          =============================================\n" ID INCLUDE_MSG)

set(_local_sources
    "${CMAKE_CURRENT_LIST_DIR}/Pluck.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/PluckCore.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Defaults.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Pedals.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Strings.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/RoundTripTable.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Loop.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ModeStep.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Flageolet.cpp"
)
set(_local_headers
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/pluck/Pluck.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/pluck/PluckCore.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/pluck/Strings.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/pluck/RoundTripTable.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/pluck/Loop.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/pluck/ModeStep.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/pluck/Pedals.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/pluck/Flageolet.hpp"
)
set(_local_templates
    # (templates - *.t; *.tpp)
)
set(_local_inlines
    # (inlines - *.inl)
)
set(_local_impl
    # (impl - *.impl)
)
set(_local_modules
    # (modules - *.ixx; *.cppm)
)
set(_local_includes
    # (no extra include paths)
)

dbg(DBG_NORMAL "Found sources  : ${_local_sources}" ID DEB_FOUND_MSG)
dbg(DBG_NORMAL "Found headers  : ${_local_headers}" ID DEB_FOUND_MSG)
dbg(DBG_NORMAL "Found templates: ${_local_templates}" ID DEB_FOUND_MSG)
dbg(DBG_NORMAL "Found inlines  : ${_local_inlines}" ID DEB_FOUND_MSG)
dbg(DBG_NORMAL "Found impl     : ${_local_impl}" ID DEB_FOUND_MSG)
dbg(DBG_NORMAL "Found modules  : ${_local_modules}" ID DEB_FOUND_MSG)
dbg(DBG_NORMAL "Found includes : ${_local_includes}" ID DEB_FOUND_MSG)

list(APPEND ${TARGET_NAME}_SOURCES ${_local_sources})
list(APPEND ${TARGET_NAME}_HEADERS ${_local_headers})
list(APPEND ${TARGET_NAME}_TEMPLATES ${_local_templates})
list(APPEND ${TARGET_NAME}_INLINES ${_local_inlines})
list(APPEND ${TARGET_NAME}_IMPL ${_local_impl})
list(APPEND ${TARGET_NAME}_MODULES ${_local_modules})
list(APPEND ${TARGET_NAME}_INCLUDES ${_local_includes})

unset(_local_sources)
unset(_local_headers)
unset(_local_templates)
unset(_local_inlines)
unset(_local_impl)
unset(_local_modules)
unset(_local_includes)
