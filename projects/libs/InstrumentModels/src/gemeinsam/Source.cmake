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
    "${CMAKE_CURRENT_LIST_DIR}/Balken.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Reibung.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Membran.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Umlauf.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Rohr.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Rohrschleife.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Wellenschleife.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Modalresonator.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Avx.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Skalarprodukt.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Polbank.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Dynamik.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Schwankung.cpp"
)
set(_local_headers
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/gemeinsam/Balken.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/gemeinsam/Reibung.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/gemeinsam/Membran.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/gemeinsam/Umlauf.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/gemeinsam/Rohr.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/gemeinsam/Rohrschleife.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/gemeinsam/Wellenschleife.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/gemeinsam/Modalresonator.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/gemeinsam/Avx.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/gemeinsam/Skalarprodukt.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/gemeinsam/Polbank.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/gemeinsam/Dynamik.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/InstrumentModels/gemeinsam/Schwankung.hpp"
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
