# ==============================================================================
# Source.cmake for projects/libs/InstrumentMeasure/src/
# CMake Architecture V2 - LumiViz
# ==============================================================================
# InstrumentMeasure (Instrumente_IC_Konzept.md KN1 a, IK2-2 a, stage 34e): the
# Qt-free measurement chain and the fitting on top of InstrumentCore. STATIC,
# switches of E1 a in Solution.json (compile_options, PRIVATE) — that is why the
# calculation happens in the .cpp files here, not in the headers. Private headers
# belong under _local_headers, otherwise they are missing from the source package
# (package_instrumentmeasure).
# ==============================================================================

dbg(DBG_OFTEN
    "${CMAKE_CURRENT_LIST_DIR}/Source.cmake
          =============================================\n" ID INCLUDE_MSG)

set(_local_sources
    "${CMAKE_CURRENT_LIST_DIR}/Cancellation.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/BuildingBlocks.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/GrandPianoMeasurement.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/HearingThresholds.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/CurveDistance.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/LevenbergMarquardt.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/NelderMead.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Probe.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Samples.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Fitting.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/BowTuning.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ToneBarTuning.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Tuning.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/StructureMeasurement.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/PartialMeasurement.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/RoundTripDesign.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/TargetSum.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ReedTuning.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/JetPipeTuning.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/PipeTone.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ReedPipeTuning.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/PluckTuning.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/BrassTuning.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/BrassMeasurement.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Fundamental.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/BlowingThreshold.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Dynamics.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/SustainedTone.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Slur.cpp"
)
set(_local_headers
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/Cancellation.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/BuildingBlocks.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/GrandPianoMeasurement.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/HearingThresholds.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/CurveDistance.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/LevenbergMarquardt.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/NelderMead.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/Probe.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/Samples.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/Fitting.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/ToneBarTuning.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/BowTuning.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/Tuning.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/StructureMeasurement.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/PartialMeasurement.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/RoundTripDesign.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/TargetSum.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/ReedTuning.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/JetPipeTuning.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/PipeTone.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/ReedPipeTuning.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/PluckTuning.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/BrassTuning.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/BrassMeasurement.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/Fundamental.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/BlowingThreshold.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/Dynamics.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/SustainedTone.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../include/InstrumentMeasure/Slur.hpp"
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
