# ==============================================================================
# Source.cmake for projects/libs/InstrumentCore/src/
# CMake Architecture V2 - LumiViz
# ==============================================================================
# InstrumentCore (Instrumente_IC_Konzept.md KN1 a, stage 34c): the Qt-free
# library of the cores. STATIC, switches per E1 a in Solution.json
# (compile_options, PRIVATE) — that is why the computing is done in the .cpp files here,
# not in the headers. Private headers belong under _local_headers, otherwise
# they are missing from the source package (package_instrumentcore); the public ones are
# listed there for overview and go to include/.
# ==============================================================================

dbg(DBG_OFTEN
    "${CMAKE_CURRENT_LIST_DIR}/Source.cmake
          =============================================\n" ID INCLUDE_MSG)

set(_local_sources
    "${CMAKE_CURRENT_LIST_DIR}/Strike.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/LeastSquares.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/EigenDecomposition.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Fft.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/HandPath.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Curve.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Modal.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ParameterTable.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Pool.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Checksum.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Bridge.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ToneJob.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ToneCore.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Resampler.cpp"
)
set(_local_headers
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentCore/Strike.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentCore/LeastSquares.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentCore/EigenDecomposition.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentCore/Fft.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentCore/HandPath.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentCore/Curve.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentCore/Modal.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentCore/ParameterTable.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentCore/Pool.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentCore/Checksum.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentCore/Bridge.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentCore/ToneJob.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentCore/ToneCore.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentCore/Resampler.hpp"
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
