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
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopWerte.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopTonThreads.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsHammerPedal.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsMitschwingen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopHammerTon.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopLeiserAnschlag.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModels.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsStab.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsMembran.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsKlasse1.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsZunge.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsBlech.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsBlechBausteine.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsBlechBindung.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentMeasureAnblasschwelle.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsZupf.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentMeasureUmlauf.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsZupfBezug.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopZupfInstrumente.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopStab.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopTrommel.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKlasse1.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopZunge.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopModelled.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopDehnerPruefstein.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentStimmen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamander.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderStruktur.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderSetzen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderProbe.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderZiel.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderSuche.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderHoerproben.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperKlang.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperLoch.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperLuftraum.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperMobilitaet.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperPlatte.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperPruefstein.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopPegel.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopDurchlauf.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopInstrumentToene.cpp"
)

include("${CMAKE_CURRENT_LIST_DIR}/../../common/TestSupport/Source.cmake")
