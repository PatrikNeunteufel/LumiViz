# ==============================================================================
# Source.cmake for projects/libs/InstrumentModels/src/woodwind/
# CMake Architecture V2 - LumiViz
# ==============================================================================
# Family 8, reed and tube (stage 37): the surveyed bores with tone holes and
# fingerings, the tube in the time domain, reed, core `reedPipe`. Family 9, air jet and tube (stage 38):
# the flutes, core `jetPipe`. Namespace lumi::core_models::woodwind.
# ==============================================================================

dbg(DBG_OFTEN
    "${CMAKE_CURRENT_LIST_DIR}/Source.cmake
          =============================================\n" ID INCLUDE_MSG)

set(_local_sources
    "${CMAKE_CURRENT_LIST_DIR}/AirJet.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Bores.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/FlutePipe.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Flutes.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/JetPipe.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/JetPipeCore.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/JetPipeGoals.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Pipe.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Reed.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ReedPipe.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ReedPipeCore.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ReedPipeGoals.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/TableTools.cpp"
)
set(_local_headers
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/woodwind/AirJet.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/woodwind/Bores.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/woodwind/FlutePipe.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/woodwind/Flutes.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/woodwind/JetPipe.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/woodwind/JetPipeCore.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/woodwind/Pipe.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/woodwind/PlayerValues.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/woodwind/Reed.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/woodwind/ReedPipe.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/woodwind/ReedPipeCore.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/JetPipeGoals.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/PipeFilterTools.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/PlayerChain.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/PlayerTools.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/ReedPipeGoals.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/TableTools.hpp"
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
