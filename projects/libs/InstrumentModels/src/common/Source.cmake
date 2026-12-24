# ==============================================================================
# Source.cmake for projects/libs/InstrumentModels/src/gemeinsam/
# CMake Architecture V2 - LumiViz
# ==============================================================================
# Bausteine, die mehrere Kerne teilen (Stufe 34g-1): der Balken aus finiten
# Elementen (Klassen 4, 10) und die Reibung Bogen–Schwinger (Klassen 4, 3);
# seit 34h-1 die Moden kreisrunder Felle (Klasse 5); seit 34m-2 Rohr und
# Rohrschleife (Klasse 7, spaeter 8, 9); seit 34m-10d-1 Schwankung und Strahlrauschen.
# Namensraum lumi::kern.
# ==============================================================================

dbg(DBG_OFTEN
    "${CMAKE_CURRENT_LIST_DIR}/Source.cmake
          =============================================\n" ID INCLUDE_MSG)

set(_local_sources
    "${CMAKE_CURRENT_LIST_DIR}/Beam.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Friction.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Membrane.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/RoundTrip.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Tube.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/TubeLoop.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/WaveLoop.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ModalResonator.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Avx.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/DotProduct.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Polbank.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Dynamics.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Fluctuation.cpp"
)
set(_local_headers
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/common/Beam.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/common/Friction.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/common/Membrane.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/common/RoundTrip.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/common/Tube.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/common/TubeLoop.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/common/WaveLoop.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/common/ModalResonator.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/common/Avx.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/common/DotProduct.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/common/Polbank.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/common/Dynamics.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/common/Fluctuation.hpp"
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
