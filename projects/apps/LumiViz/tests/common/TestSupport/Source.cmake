# ==============================================================================
# Source.cmake for tests/common/TestSupport (TA1 a, S304)
# ==============================================================================
#
# Shared by UnitTests, IntegrationTests and ReferenceTests; included at the end of their
# Source.cmake (TARGET_NAME is the program that includes it).
#
# ==============================================================================

list(APPEND ${TARGET_NAME}_SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test_main.cpp"
)

list(APPEND ${TARGET_NAME}_HEADERS
    "${CMAKE_CURRENT_LIST_DIR}/CorpusFolder.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/GrandPianoLayer.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/ListeningListStore.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/ListeningListWriter.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/ListeningListLevel.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/LangSnapshot.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/LoopWithoutEngine.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/ModelMeasurement.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/ModelTone.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/PackageInventory.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/FakeRecording.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/FakeTone.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/StringMeasurement.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/BeatingStep.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/Search.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/SearchCurves.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/TestWindow.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/TestPaths.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/PitchFolder.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/TemplateWithoutFile.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/PluckInstrument.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/BowInstrument.hpp"
)

list(APPEND ${TARGET_NAME}_INCLUDES
    "${CMAKE_CURRENT_LIST_DIR}"
)
