/**
 * @file test_LoopEditorLage.cpp
 * @brief Drum- und Instrument-Editor merken Groesse und Lage (S125, Offene_Punkte §6
 *        Loop) — in eigenen Einstellungen (`LumiVizTest` / `LoopEditorLage`), ohne
 *        gezeigtes Fenster.
 *
 * Fuer die uebrigen Tests ist das Merken abgeschaltet (die Zeile unten gilt fuer
 * die ganze Test-Exe): sonst hinge ihr Ausgang daran, wo die Editoren im Programm
 * zuletzt standen.
 */

#include <doctest.h>

#include "loop/DrumEditor.hpp"
#include "loop/InstrumentEditor.hpp"

#include <QApplication>
#include <QSettings>

using namespace lumi::loop;

namespace
{

const bool kDoNotRememberPlacement = (DrumEditor::setGeometryRemembered(false), InstrumentEditor::setGeometryRemembered(false), true);

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopEditorLage"));
        QSettings().clear();
        DrumEditor::setGeometryRemembered(true);
        InstrumentEditor::setGeometryRemembered(true);
    }
    ~OwnSettings()
    {
        DrumEditor::setGeometryRemembered(false);
        InstrumentEditor::setGeometryRemembered(false);
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

}  // namespace

TEST_SUITE("Loop editors")
{
    TEST_CASE("Loop editors: drum and instrument editor remember size and placement — each on its own")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        CHECK(kDoNotRememberPlacement);
        OwnSettings settings;

        {
            DrumEditor firstOpened;  // nichts gemerkt: die Vorgabe
            CHECK(firstOpened.size() == QSize(944, 330));
            InstrumentEditor alsoFirstOpened;
            CHECK(alsoFirstOpened.size() == QSize(1100, 560));
        }
        {
            DrumEditor drum;
            drum.resize(720, 410);
            drum.rememberGeometry();
            InstrumentEditor notes;
            notes.resize(980, 600);
            notes.rememberGeometry();
        }
        DrumEditor drum;
        CHECK(drum.size() == QSize(720, 410));
        InstrumentEditor notes;
        CHECK(notes.size() == QSize(980, 600));

        // abgeschaltet: weder gelesen noch gemerkt
        DrumEditor::setGeometryRemembered(false);
        DrumEditor without;
        CHECK(without.size() == QSize(944, 330));
        without.resize(500, 300);
        without.rememberGeometry();
        DrumEditor::setGeometryRemembered(true);
        DrumEditor again;
        CHECK(again.size() == QSize(720, 410));
    }
}
