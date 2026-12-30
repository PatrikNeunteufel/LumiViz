# ==============================================================================
# Source.cmake for projects/libs/InstrumentModels/src/
# CMake Architecture V2 - LumiViz
# ==============================================================================
# InstrumentModels (Instrumente_IC_Konzept.md BK1 a, stage 34d): the computing cores
# of the instrument families on top of InstrumentCore — one subfolder per family with
# its own Source.cmake (hammer/: the grand piano). STATIC, switches after E1 a in
# Solution.json (PRIVATE): the computing happens in the .cpp files.
# ==============================================================================

dbg(DBG_OFTEN
    "${CMAKE_CURRENT_LIST_DIR}/Source.cmake
          =============================================\n" ID INCLUDE_MSG)

set(_local_sources
    "${CMAKE_CURRENT_LIST_DIR}/Cores.cpp"
)
set(_local_headers
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentModels/Cores.hpp"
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

# shared building blocks, then one subfolder per family
include("${CMAKE_CURRENT_LIST_DIR}/common/Source.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/bow/Source.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/brass/Source.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/hammer/Source.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/struckstring/Source.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/tonebar/Source.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/drum/Source.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/reed/Source.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/pluck/Source.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/woodwind/Source.cmake")
