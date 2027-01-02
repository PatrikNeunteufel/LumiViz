# ==============================================================================
# Source.cmake for tests/reference/ (TA1 a, S304)
# ==============================================================================
#
# Reference tests: computed sounds and bodies against recorded values, checks over all shipped
# instruments and loops, measuring cases. Long: run the cases that read what changed
# Shared helpers, reference values and test_main.cpp: tests/common/TestSupport
#
# ==============================================================================

list(APPEND ${TARGET_NAME}_SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopValues.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopToneThreads.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsHammerPedal.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsSympatheticResonance.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopHammerTone.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSoftStrike.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModels.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsToneBar.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsMembrane.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsFamily1.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsReed.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsReedBreath.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentMeasureJetPipe.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentMeasureReedPipe.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsBow.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsBrass.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsBrassParts.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsBrassSlur.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentMeasureBlowingThreshold.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsPluck.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentMeasureRoundTrip.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsPluckReference.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopPluckInstruments.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopToneBar.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopDrum.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopFamily1.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopReed.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopModelled.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopTimeStretcherBenchmark.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentTuning.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamander.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderStructure.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderFitting.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderProbe.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderTarget.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderSearch.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderListeningSamples.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopBodySound.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopBodyHole.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopBodyAirCavity.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopBodyMobility.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopBodyPlate.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopBodyBenchmark.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopLevel.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopPass.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopInstrumentTones.cpp"
)

include("${CMAKE_CURRENT_LIST_DIR}/../../common/TestSupport/Source.cmake")
