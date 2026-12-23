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
    "${CMAKE_CURRENT_LIST_DIR}/FluegelSchicht.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/HoerlisteAblage.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/HoerlistePegel.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/LangSnapshot.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/LoopOhneEngine.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/ModellMessung.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/Modellton.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/PaketBestand.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/PappAufnahme.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/PappTon.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/SaitenMessung.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/Schwebungsstufe.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/Suche.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/Suchkurven.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/TestFenster.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/TestPfade.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/TonhoehenOrdner.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/VorlageOhneDatei.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/ZupfInstrument.hpp"
)

list(APPEND ${TARGET_NAME}_INCLUDES
    "${CMAKE_CURRENT_LIST_DIR}"
)
