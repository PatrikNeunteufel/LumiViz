/**
 ****************************************************************************************
 * @file   test_LoopInstrumentEditor.cpp
 * @brief  Loop, Stufe 9b: der Instrument-Editor — das Raster der Noten ueber
 *         der Klaviatur und das Fenster darum
 *         (docs/audio/Loop_Konzept.md §4f)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne Fenster: Raster und Editor werden nicht gezeigt, die Maus
 * kommt als Ereignis. `LUMIVIZ_INSTRUMENT_EDITOR_BILD=<datei.png>` legt ein
 * Bild des Editors mit dem Beispiel `asset/loop/instrument_demo.lvloop` ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "PappAufnahme.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "loop/RecordingWindow.hpp"
#include "loop/Editing.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/CoreView.hpp"
#include "loop/Loop.hpp"
#include "InstrumentModels/Cores.hpp"
#include "loop/Sample.hpp"
#include "loop/SignalPath.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QElapsedTimer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLineF>
#include <QListWidget>
#include <QMouseEvent>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QToolButton>
#include <QWheelEvent>
#include <QSlider>
#include <QStringList>
#include <QTemporaryDir>
#include <QDialog>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <tuple>
#include <type_traits>
#include <variant>
#include <vector>

using namespace lumi::loop;

namespace
{

// Die Gruppen des Creators lassen sich einklappen, und das Programm merkt die Stellung
// (S116). In den Tests wird sie weder gelesen noch gemerkt — sonst hinge ihr Ausgang an dem,
// was jemand im Programm eingeklappt hat. Gilt fuer die ganze Test-Exe, auch fuer Creator,
// die Editoren in anderen Dateien anlegen.
const bool kGruppenNichtMerken = (InstrumentCreator::setRememberGroups(false), true);

void maus(QWidget& ziel, QEvent::Type art, QPoint ort, Qt::MouseButton taste, Qt::MouseButtons tasten)
{
    QMouseEvent ereignis(art, QPointF(ort), QPointF(ziel.mapToGlobal(ort)), taste, tasten, Qt::NoModifier);
    QCoreApplication::sendEvent(&ziel, &ereignis);
}

void klick(QWidget& ziel, QPoint ort)
{
    maus(ziel, QEvent::MouseButtonPress, ort, Qt::LeftButton, Qt::LeftButton);
    maus(ziel, QEvent::MouseButtonRelease, ort, Qt::LeftButton, Qt::NoButton);
}

/// Ein Klick mit gedrueckter Shift-Taste (in der Zeile der Takte: die Einfuegemarke, B4 b).
void shiftKlick(QWidget& ziel, QPoint ort)
{
    for (const auto& [art, tasten] : {std::pair{QEvent::MouseButtonPress, Qt::MouseButtons(Qt::LeftButton)},
                                      std::pair{QEvent::MouseButtonRelease, Qt::MouseButtons(Qt::NoButton)}})
    {
        QMouseEvent ereignis(art, QPointF(ort), QPointF(ziel.mapToGlobal(ort)), Qt::LeftButton, tasten, Qt::ShiftModifier);
        QCoreApplication::sendEvent(&ziel, &ereignis);
    }
}

void ziehe(QWidget& ziel, QPoint von, QPoint nach)
{
    maus(ziel, QEvent::MouseButtonPress, von, Qt::LeftButton, Qt::LeftButton);
    maus(ziel, QEvent::MouseMove, nach, Qt::NoButton, Qt::LeftButton);
    maus(ziel, QEvent::MouseButtonRelease, nach, Qt::LeftButton, Qt::NoButton);
}

/// Ein Loop mit einem Instrument-Muster „Mel" (vier Takte) und einem Drumkit „D".
Loop probe()
{
    Loop loop;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.art = PatternKind::Instrument;
    mel.instrument = QStringLiteral("piano");
    Pattern drums;
    drums.name = QStringLiteral("D");
    loop.pattern = {mel, drums};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}, {QStringLiteral("Mel"), 8, 1}}},
                    {QStringLiteral("Drums"), true, {{QStringLiteral("D"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

/// Die Groesse, bei der 64 Schritte und 20 Tonhoehen zu sehen sind.
constexpr int kBreite = NoteGrid::kKeyboardWidth + 64 * NoteGrid::kStepWidth;
constexpr int kHoehe = NoteGrid::kHeaderHeight + 20 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight;

template <class Art>
bool ist(const LayerEffectBlock& baustein)
{
    return std::holds_alternative<Art>(baustein);
}

/// Den ersten Baustein dieser Art in der Zeile Signal path waehlen — seine Regler stehen dann
/// unter der Zeile (Stufe 16c). Fehlt ein Filter oder ein Drive, kommt er dazu.
template <class Art>
void waehleBaustein(InstrumentCreator& creator)
{
    const std::vector<LayerEffectBlock>& reihe = creator.layer().series;
    for (std::size_t i = 0; i < reihe.size(); ++i)
        if (std::holds_alternative<Art>(reihe[i]))
        {
            creator.selectPosition(static_cast<int>(i));
            return;
        }
    if constexpr (std::is_same_v<Art, LayerFilter>)
        REQUIRE(creator.insertFilter());
    else if constexpr (std::is_same_v<Art, LayerDrive>)
        REQUIRE(creator.insertDrive());
}

}  // namespace

TEST_SUITE("LoopInstrumentEditor")
{
    TEST_CASE("Noten-Raster: Klick setzt — Ziehen verlaengert und verschiebt — Rechtsklick und Entf loeschen")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        NoteGrid raster;  // nicht gezeigt: kein Fenster
        raster.resize(kBreite, kHoehe);
        Pattern muster = probe().pattern[0];
        raster.setPattern(muster, 4, 4);
        QStringList gemeldet;
        QObject::connect(&raster, &NoteGrid::changed, &raster, [&](const Pattern& neu, const QString& was) {
            gemeldet << was;
            // wie der Editor: die Fassung gilt, sortiert
            Loop loop;
            loop.pattern = {neu};
            loop.sanitize();
            muster = loop.pattern[0];
            raster.setPattern(muster, 4, 4);
        });
        std::vector<int> toene;
        QObject::connect(&raster, &NoteGrid::toneRequested, &raster, [&](int hoehe) { toene.push_back(hoehe); });

        // --- Rollen und Geometrie: sechs Oktaven, 20 Zeilen sind zu sehen
        CHECK(raster.rollXMax() == 0);
        CHECK(raster.rollYMax() == (kPitchMax - kPitchMin + 1 - 20) * NoteGrid::kRowHeight);
        raster.setScroll(-5, 99999);
        CHECK(raster.rollX() == 0);
        CHECK(raster.rollY() == raster.rollYMax());
        CHECK(raster.pitchAt(raster.loudnessTop() - 1) == kPitchMin);  // ganz unten: C1
        raster.showPitch(60);
        const auto ort = [&](int schritt, int hoehe) {
            return QPoint(raster.xFromStep(schritt) + 4, raster.yOfPitch(hoehe) + 5);
        };
        CHECK(raster.pitchAt(ort(0, 60).y()) == 60);
        CHECK(raster.pitchAt(ort(0, 69).y()) == 69);
        CHECK(raster.stepAt(ort(5, 60).x()) == 5);
        CHECK(raster.stepAt(10) == -1);                      // die Klaviatur
        CHECK(raster.pitchAt(5) == -1);                         // der Kopf
        CHECK(raster.pitchAt(raster.loudnessTop() + 5) == -1);     // die Zeile der Lautstaerken
        CHECK(raster.noteAt(ort(4, 60)) == -1);
        // der Griff am Ende einer Note: ein Drittel von ihr, mindestens 5 und hoechstens 9 Pixel
        CHECK(raster.atEdge(Note{4, 1, 60, 1.0}, raster.xFromStep(5) - 5));
        CHECK_FALSE(raster.atEdge(Note{4, 1, 60, 1.0}, raster.xFromStep(5) - 6));
        CHECK(raster.atEdge(Note{8, 4, 64, 1.0}, raster.xFromStep(12) - 9));
        CHECK_FALSE(raster.atEdge(Note{8, 4, 64, 1.0}, raster.xFromStep(12) - 10));

        // --- ein Klick auf eine freie Stelle: eine Note von einem Schritt, sie ist gewaehlt
        klick(raster, ort(4, 60));
        REQUIRE(gemeldet == QStringList{QStringLiteral("Add note")});
        REQUIRE(muster.notes.size() == 1);
        CHECK(muster.notes[0] == Note{4, 1, 60, 1.0});
        CHECK(raster.selection() == 0);
        CHECK(raster.noteAt(ort(4, 60)) == 0);

        // --- beim Setzen weitergezogen: die Note wird laenger
        ziehe(raster, ort(8, 64), ort(11, 64));
        REQUIRE(gemeldet.size() == 2);
        CHECK(gemeldet.last() == QStringLiteral("Add note"));
        REQUIRE(muster.notes.size() == 2);
        CHECK(muster.notes[1] == Note{8, 4, 64, 1.0});

        // --- die rechte Kante ziehen: laenger und kuerzer, in ganzen Schritten
        ziehe(raster, QPoint(raster.xFromStep(5) - 2, ort(4, 60).y()), ort(7, 60));
        CHECK(gemeldet.last() == QStringLiteral("Change note length"));
        CHECK(muster.notes[0] == Note{4, 4, 60, 1.0});
        ziehe(raster, QPoint(raster.xFromStep(8) - 2, ort(4, 60).y()), ort(5, 60));
        CHECK(muster.notes[0] == Note{4, 2, 60, 1.0});
        // nicht ueber das Ende des Musters
        ziehe(raster, QPoint(raster.xFromStep(12) - 2, ort(8, 64).y()), QPoint(kBreite + 400, ort(8, 64).y()));
        CHECK(muster.notes[1] == Note{8, 56, 64, 1.0});
        ziehe(raster, QPoint(raster.xFromStep(64) - 2, ort(8, 64).y()), ort(11, 64));
        CHECK(muster.notes[1] == Note{8, 4, 64, 1.0});

        // --- die Note selbst ziehen: in Zeit und Tonhoehe, der Griff bleibt unter der Maus
        ziehe(raster, ort(9, 64), ort(13, 67));
        CHECK(gemeldet.last() == QStringLiteral("Move note"));
        REQUIRE(muster.notes.size() == 2);
        CHECK(muster.notes[1] == Note{12, 4, 67, 1.0});
        CHECK(raster.selection() == 1);
        // auf den Einsatz einer anderen Note derselben Tonhoehe geht es nicht
        klick(raster, ort(20, 67));
        REQUIRE(muster.notes.size() == 3);
        const int vorher = static_cast<int>(gemeldet.size());
        ziehe(raster, ort(20, 67), ort(12, 67));
        CHECK(gemeldet.size() == vorher);
        CHECK(muster.notes[2] == Note{20, 1, 67, 1.0});
        // ein Klick auf eine Note waehlt sie nur
        klick(raster, ort(4, 60));
        CHECK(gemeldet.size() == vorher);
        CHECK(raster.selection() == 0);

        // --- unten: die Lautstaerke der Note, die an dem Schritt beginnt
        const int mitte = raster.loudnessTop() + 3 + (NoteGrid::kLoudnessHeight - 6) / 2;
        klick(raster, QPoint(raster.xFromStep(12) + 3, mitte));
        CHECK(gemeldet.last() == QStringLiteral("Change note volume"));
        CHECK(muster.notes[1].loudness == doctest::Approx(0.5));
        CHECK(muster.notes[0].loudness == doctest::Approx(1.0));
        // ganz unten bleibt ein Rest: ohne Lautstaerke gaebe es die Note nicht
        klick(raster, QPoint(raster.xFromStep(12) + 3, raster.height() - 1));
        CHECK(muster.notes[1].loudness == doctest::Approx(0.05));
        REQUIRE(muster.notes.size() == 3);

        // --- eine Taste der Klaviatur verlangt ihren Ton
        klick(raster, QPoint(10, raster.yOfPitch(62) + 5));
        CHECK(toene == std::vector<int>{62});

        // --- Rechtsklick loescht die Note darunter, Entf die gewaehlte.
        // Seit S113 nur mit dem Haken „Right-click deletes": ohne ihn markiert
        // der Rechtsklick die Note (das Menue hat dann „Delete") und loescht nicht.
        const auto vorRechtsklick = gemeldet.size();
        CHECK_FALSE(raster.rightClickDeletes());
        maus(raster, QEvent::MouseButtonPress, ort(13, 67), Qt::RightButton, Qt::RightButton);
        CHECK(gemeldet.size() == vorRechtsklick);
        REQUIRE(muster.notes.size() == 3);
        CHECK(raster.marked().size() == 1u);
        raster.setRightClickDeletes(true);
        maus(raster, QEvent::MouseButtonPress, ort(13, 67), Qt::RightButton, Qt::RightButton);
        CHECK(gemeldet.last() == QStringLiteral("Delete note"));
        REQUIRE(muster.notes.size() == 2);
        CHECK(muster.notes[1] == Note{20, 1, 67, 1.0});
        klick(raster, ort(4, 60));
        QKeyEvent entf(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
        QCoreApplication::sendEvent(&raster, &entf);
        REQUIRE(muster.notes.size() == 1);
        CHECK(muster.notes[0] == Note{20, 1, 67, 1.0});
        CHECK(raster.selection() == -1);
        CHECK_FALSE(raster.deleteSelection());
    }

    TEST_CASE("Instrument-Creator: Regler stellen die Kopie — Save as schreibt die Datei — eine Taste spielt an")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        QStringList gespeichert;
        QObject::connect(&creator, &InstrumentCreator::saved, &creator,
                         [&](const QString& pfad) { gespeichert << pfad; });
        QStringList toene;
        // seit Stufe 24d ein Signal mit den Noten; ohne Repeat note ist klingtMs 0
        QObject::connect(&creator, &InstrumentCreator::previewRequested, &creator,
                         [&](const QString& nennung, const Pattern& noten, int klingtMs) {
                             if (klingtMs == 0) toene << QStringLiteral("%1 %2").arg(noten.notes.front().height).arg(nennung);
                         });
        const auto schieber = [&](const char* kennung) {
            auto* s = creator.findChild<QSlider*>(QString::fromLatin1(kennung));
            REQUIRE(s != nullptr);
            return s;
        };

        // --- ein mitgeliefertes Instrument: eine Kopie; ohne Aenderung ist Save aus
        const Instrument* strings = findInstrument(QStringLiteral("strings"));
        REQUIRE(strings != nullptr);
        creator.openInstrument(*strings);
        CHECK(creator.windowTitle() == QStringLiteral("Instrument: Strings"));
        CHECK(creator.instrument() == *strings);
        CHECK_FALSE(creator.changed());
        CHECK(creator.file().isEmpty());
        CHECK(creator.findChild<QLabel*>(QStringLiteral("creatorBasedOn"))->text() == QStringLiteral("based on Strings"));
        auto* save = creator.findChild<QPushButton*>(QStringLiteral("creatorSave"));
        auto* reset = creator.findChild<QPushButton*>(QStringLiteral("creatorReset"));
        REQUIRE(save != nullptr);
        REQUIRE(reset != nullptr);
        CHECK_FALSE(save->isEnabled());
        CHECK_FALSE(reset->isEnabled());
        CHECK_FALSE(creator.save());
        // die Regler zeigen das Instrument
        CHECK(schieber("creatorVoices")->value() == 3);
        CHECK(schieber("creatorDetune")->value() == 9);
        CHECK(schieber("creatorAttack")->value() == 160);
        // seit Stufe 16c zeigen Cutoff und Drive den Baustein, der in der Zeile Signal path gewaehlt ist
        CHECK(schieber("creatorCutoff")->value() == 0);
        waehleBaustein<LayerFilter>(creator);
        CHECK(schieber("creatorCutoff")->value() == 60);  // das Sechsfache des Grundtons
        creator.selectPosition(InstrumentCreator::kPositionSource);
        CHECK_FALSE(creator.changed());  // einen Kasten waehlen aendert nichts
        // die Bilder: eine Schwingung und die Huellkurve einer Note
        auto* welle = creator.findChild<CurveImage*>(QStringLiteral("creatorCycle"));
        auto* huelle = creator.findChild<CurveImage*>(QStringLiteral("creatorEnvelope"));
        REQUIRE(welle != nullptr);
        REQUIRE(huelle != nullptr);
        CHECK(welle->values().size() > 300);  // C3 an 44100 Hz: 337 Abtastwerte
        CHECK(huelle->values().size() == 160);
        CHECK(huelle->values().front() < 0.2f);  // weicher Einsatz
        CHECK(huelle->values().back() < 0.05f);  // der Klang endet bei null
        CHECK_FALSE(creator.findChild<QLabel*>(QStringLiteral("creatorPeak"))->text().isEmpty());

        // --- ein Regler stellt die Kopie; der Titel traegt einen Stern; Reset nimmt es zurueck
        schieber("creatorAttack")->setValue(300);
        CHECK(creator.layer().attackMs == doctest::Approx(300.0));
        CHECK(creator.changed());
        CHECK(creator.windowTitle() == QStringLiteral("Instrument: Strings *"));
        CHECK(reset->isEnabled());
        // seit 14b (S114): Save ist auch ohne eigene Datei waehlbar, sobald etwas
        // geaendert ist — der Knopf fragt dann nach dem Namen der eigenen Kopie
        CHECK(save->isEnabled());
        CHECK(creator.file().isEmpty());
        const std::vector<float> weich = huelle->values();
        schieber("creatorAttack")->setValue(0);
        CHECK(huelle->values() != weich);  // das Bild zieht nach
        reset->click();
        CHECK(creator.instrument() == *strings);
        CHECK_FALSE(creator.changed());
        // ein Regler, an dem niemand zieht, rundet nichts: die Violine hat 5,6 Hz Vibrato
        creator.openInstrument(*findInstrument(QStringLiteral("violin")));
        schieber("creatorLevel")->setValue(50);
        CHECK(creator.layer().vibratoHz == doctest::Approx(5.6));
        CHECK(creator.layer().loudness == doctest::Approx(0.5));
        CHECK(creator.instrument().loudness == doctest::Approx(findInstrument(QStringLiteral("violin"))->loudness));  // das ganze Instrument hat seinen eigenen Regler

        // --- die Schwingung bestimmt, welche Regler es gibt
        creator.openInstrument(*strings);
        CHECK_FALSE(schieber("creatorVoices")->isHidden());
        CHECK(schieber("creatorHarmonic2")->isHidden());
        CHECK(schieber("creatorDamping")->isHidden());
        creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sinus; });
        CHECK_FALSE(schieber("creatorHarmonic2")->isHidden());
        schieber("creatorHarmonic3")->setValue(40);
        REQUIRE(creator.layer().overtones.size() == 2);
        CHECK(creator.layer().overtones[1] == doctest::Approx(0.4));
        creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::String; });
        CHECK(schieber("creatorVoices")->isHidden());
        CHECK(schieber("creatorCutoff")->isHidden());
        CHECK(schieber("creatorHarmonic2")->isHidden());
        CHECK_FALSE(schieber("creatorDamping")->isHidden());
        // seit Stufe 16c ist die Envelope ein Baustein der Zeile: ihre Regler stehen da, wenn sie gewaehlt ist
        CHECK(schieber("creatorAttack")->isHidden());
        waehleBaustein<LayerEnvelope>(creator);
        CHECK_FALSE(schieber("creatorAttack")->isHidden());
        CHECK(schieber("creatorDecay")->isHidden());  // die Saite klingt von selbst aus
        CHECK(schieber("creatorDamping")->isHidden());  // gehoert zu Source
        creator.selectPosition(InstrumentCreator::kPositionSource);
        auto* wellenWahl = creator.findChild<QComboBox*>(QStringLiteral("creatorWaveform"));
        REQUIRE(wellenWahl != nullptr);
        CHECK(wellenWahl->currentText() == QStringLiteral("Plucked string"));
        CHECK(wellenWahl->count() == 8);  // seit S115 dazu Sample, seit S116 Noise, seit S121 Shape

        // --- Stufe 11d: Pitch sweep und Sweep time; die Schwingung Noise
        {
            const auto steht = [&creator](const QString& text) {
                for (const QLabel* feld : creator.findChildren<QLabel*>())
                    if (!feld->isHidden() && feld->text() == text) return true;
                return false;
            };
            CHECK(schieber("creatorPitchSweep")->isHidden());  // die Saite kennt ihn nicht
            CHECK(schieber("creatorSweepTime")->isHidden());
            creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sinus; });
            QSlider* weg = schieber("creatorPitchSweep");
            QSlider* zeit = schieber("creatorSweepTime");
            CHECK_FALSE(weg->isHidden());
            CHECK(weg->minimum() == -24);
            CHECK(weg->maximum() == 48);
            CHECK(weg->value() == 0);
            CHECK(steht(QStringLiteral("off")));
            CHECK_FALSE(zeit->isEnabled());  // ohne Weg keine Zeit
            weg->setValue(22);
            CHECK(creator.layer().pitchStartHt == 22.0);
            CHECK(steht(QString::fromUtf8("↓ 22 st")));  // sie faellt
            CHECK(zeit->isEnabled());
            CHECK(zeit->value() == 20);  // vorbelegt 100 ms
            zeit->setValue(21);
            CHECK(creator.layer().pitchTimeMs == doctest::Approx(105.0));
            CHECK(steht(QStringLiteral("105 ms")));
            weg->setValue(-12);
            CHECK(creator.layer().pitchStartHt == -12.0);
            CHECK(steht(QString::fromUtf8("↑ 12 st")));  // sie steigt
            // auch eine Sample-Schicht hat ihn (N2 a)
            creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sample; });
            CHECK_FALSE(weg->isHidden());
            CHECK(schieber("creatorVoices")->isHidden());
            // Noise: keine Tonhoehe — Voices, Detune, Harmonics, Vibrato und Pitch sweep fehlen
            creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::WhiteNoise; });
            CHECK(wellenWahl->currentText() == QStringLiteral("Noise"));
            for (const char* weg2 : {"creatorPitchSweep", "creatorSweepTime", "creatorVoices", "creatorDetune", "creatorHarmonic2",
                                     "creatorVibratoRate", "creatorDamping", "creatorFineTune"})
            {
                CAPTURE(weg2);
                CHECK(schieber(weg2)->isHidden());
            }
            // Envelope, Filter und Drive sind Bausteine der Zeile: jeder zeigt seine Regler, wenn er gewaehlt ist
            waehleBaustein<LayerEnvelope>(creator);
            for (const char* da : {"creatorAttack", "creatorDecay", "creatorSustain", "creatorRelease"})
            {
                CAPTURE(da);
                CHECK_FALSE(schieber(da)->isHidden());
            }
            CHECK(schieber("creatorCutoff")->isHidden());
            CHECK(schieber("creatorDrive")->isHidden());
            waehleBaustein<LayerDrive>(creator);
            CHECK_FALSE(schieber("creatorDrive")->isHidden());
            CHECK(schieber("creatorAttack")->isHidden());
            waehleBaustein<LayerFilter>(creator);
            CHECK_FALSE(schieber("creatorCutoff")->isHidden());
            CHECK(schieber("creatorDrive")->isHidden());
            CHECK(creator.findChild<QLabel*>(QStringLiteral("creatorCycleTitle"))->text() == QStringLiteral("Noise"));

            // --- Stufe 11e: Type und Resonance am Filter (er ist gewaehlt)
            auto* art = creator.findChild<QComboBox*>(QStringLiteral("creatorFilterType"));
            REQUIRE(art != nullptr);
            QSlider* resonanz = schieber("creatorResonance");
            CHECK(art->count() == 3);
            CHECK(art->currentText() == QStringLiteral("Low-pass"));  // jede Schicht von frueher
            CHECK_FALSE(art->isHidden());
            CHECK_FALSE(resonanz->isHidden());
            schieber("creatorCutoff")->setValue(0);  // „open": kein Filter, nichts zu stellen
            CHECK_FALSE(art->isEnabled());
            CHECK_FALSE(resonanz->isEnabled());
            schieber("creatorCutoff")->setValue(46);
            CHECK(art->isEnabled());
            CHECK(resonanz->isEnabled());
            art->setCurrentIndex(art->findText(QStringLiteral("Band-pass")));
            Q_EMIT art->activated(art->currentIndex());
            CHECK(creator.layer().filter().art == FilterArt::Bandpass);
            resonanz->setValue(15);
            CHECK(creator.layer().filter().resonance == doctest::Approx(0.15));
            CHECK(steht(QStringLiteral("15 %")));
            creator.changeLayer([](Layer& s) { s.holeFilter().art = FilterArt::HighPass; });
            CHECK(art->currentText() == QStringLiteral("High-pass"));  // die Auswahl folgt
            // die Saite hat keinen Filter
            creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::String; });
            CHECK(art->isHidden());
            CHECK(resonanz->isHidden());

            // --- Gruppen ein- und ausklappen (Wunsch Patrik S116): ein Klick auf die Ueberschrift.
            //     Seit Stufe 16c gibt es nur noch Oscillator und Vibrato, unter Source — Envelope und
            //     Filter sind Bausteine der Zeile Signal path
            CHECK(creator.findChild<QToolButton*>(QStringLiteral("creatorGroup_envelope")) == nullptr);
            CHECK(creator.findChild<QToolButton*>(QStringLiteral("creatorGroup_filter")) == nullptr);
            auto* schwinger = creator.findChild<QToolButton*>(QStringLiteral("creatorGroup_oscillator"));
            auto* vibrato = creator.findChild<QToolButton*>(QStringLiteral("creatorGroup_vibrato"));
            REQUIRE(schwinger != nullptr);
            REQUIRE(vibrato != nullptr);
            creator.selectPosition(InstrumentCreator::kPositionSource);
            CHECK(schwinger->text() == QStringLiteral("Oscillator"));
            CHECK_FALSE(creator.groupClosed(QStringLiteral("oscillator")));
            CHECK(schwinger->arrowType() == Qt::DownArrow);
            CHECK_FALSE(wellenWahl->isHidden());
            schwinger->click();
            CHECK(creator.groupClosed(QStringLiteral("oscillator")));
            CHECK(schwinger->arrowType() == Qt::RightArrow);
            CHECK_FALSE(schwinger->isHidden());  // die Ueberschrift bleibt
            CHECK(wellenWahl->isHidden());
            CHECK(schieber("creatorDamping")->isHidden());
            CHECK_FALSE(schieber("creatorTranspose")->isHidden());  // steht ueber der Gruppe
            // eine Aenderung an der Schicht klappt nichts auf
            creator.changeLayer([](Layer& s) { s.loudness = 0.6; });
            CHECK(wellenWahl->isHidden());
            // ein anderer Kasten und zurueck: die Gruppe bleibt zu
            waehleBaustein<LayerEnvelope>(creator);
            CHECK_FALSE(schieber("creatorAttack")->isHidden());
            CHECK(schwinger->isHidden());  // die Ueberschrift gehoert zu Source
            creator.selectPosition(InstrumentCreator::kPositionSource);
            CHECK_FALSE(schwinger->isHidden());
            CHECK(wellenWahl->isHidden());
            // wieder auf: es fehlt weiter, was die Saite nicht kennt
            schwinger->click();
            CHECK_FALSE(wellenWahl->isHidden());
            CHECK_FALSE(schieber("creatorDamping")->isHidden());
            CHECK(schieber("creatorVoices")->isHidden());
            CHECK(vibrato->isHidden());  // die Saite hat kein Vibrato: auch keine Ueberschrift
            // die Stellung wird gemerkt und gilt fuer das naechste Fenster (in eigenen Einstellungen)
            {
                const QString org = QCoreApplication::organizationName();
                const QString name = QCoreApplication::applicationName();
                QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
                QCoreApplication::setApplicationName(QStringLiteral("LoopCreatorGroups"));
                QSettings().clear();
                InstrumentCreator::setRememberGroups(true);
                {
                    InstrumentCreator erster;
                    erster.setGroupClosed(QStringLiteral("vibrato"), true);
                }
                {
                    InstrumentCreator zweiter;
                    CHECK(zweiter.groupClosed(QStringLiteral("vibrato")));
                    CHECK_FALSE(zweiter.groupClosed(QStringLiteral("oscillator")));
                    zweiter.openInstrument(*strings);
                    CHECK(zweiter.findChild<QSlider*>(QStringLiteral("creatorVibratoRate"))->isHidden());
                    CHECK_FALSE(zweiter.findChild<QSlider*>(QStringLiteral("creatorVoices"))->isHidden());
                }
                InstrumentCreator::setRememberGroups(false);
                QSettings().clear();
                QCoreApplication::setOrganizationName(org);
                QCoreApplication::setApplicationName(name);
            }
            // --- Befund Patrik S116: mit jeder aufgeklappten Gruppe wuchs das Fenster, bis ueber den
            //     Bildschirm. Die Regler der Schicht stehen jetzt in einem Feld, das rollt — das Fenster
            //     behaelt seine Groesse, gleich was auf- oder zugeklappt ist
            {
                auto* rollen = creator.findChild<QScrollArea*>(QStringLiteral("creatorLayerScroll"));
                REQUIRE(rollen != nullptr);
                creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sinus; });  // die meisten Zeilen
                CHECK(creator.minimumSizeHint().height() < 600);  // die Spalte bestimmt die Hoehe nicht mehr
                creator.setAttribute(Qt::WA_DontShowOnScreen);
                // 540 statt 500 (Stufe 23e): die Zeile Tuning braucht eine Zeile Hoehe mehr
                creator.resize(1000, 540);
                creator.show();
                QCoreApplication::processEvents();
                CHECK(creator.size() == QSize(1000, 540));
                CHECK(rollen->verticalScrollBar()->maximum() > 0);  // es passt nicht alles: der Rollbalken ist da
                const int weit = rollen->verticalScrollBar()->maximum();
                // die Zeilen sind nicht zusammengedrueckt: jede hat die Hoehe, die sie braucht — der
                // Inhalt (was zu rollen ist und was zu sehen ist) bleibt so hoch, gleich wie hoch das Fenster
                CHECK(weit + rollen->viewport()->height() > 530);
                CHECK(wellenWahl->height() >= wellenWahl->sizeHint().height());
                CHECK(schieber("creatorAttack")->height() >= schieber("creatorAttack")->sizeHint().height());
                for (const char* gruppe : {"oscillator", "vibrato"}) creator.setGroupClosed(QLatin1String(gruppe), true);
                QCoreApplication::processEvents();
                CHECK(creator.size() == QSize(1000, 540));
                CHECK(rollen->verticalScrollBar()->maximum() == 0);  // alles eingeklappt: nichts zu rollen
                for (const char* gruppe : {"oscillator", "vibrato"}) creator.setGroupClosed(QLatin1String(gruppe), false);
                QCoreApplication::processEvents();
                CHECK(creator.size() == QSize(1000, 540));  // wieder aufgeklappt: das Fenster ist nicht gewachsen
                CHECK(rollen->verticalScrollBar()->maximum() == weit);
                // das Mausrad ueber einem Regler rollt das Feld und verstellt ihn nicht
                QSlider* laut = schieber("creatorLevel");
                const int vorher = laut->value();
                QWheelEvent rad(QPointF(5, 5), laut->mapToGlobal(QPointF(5, 5)), QPoint(), QPoint(0, -120), Qt::NoButton,
                                Qt::NoModifier, Qt::NoScrollPhase, false);
                QCoreApplication::sendEvent(laut, &rad);
                CHECK(laut->value() == vorher);
                CHECK_FALSE(rad.isAccepted());  // er nimmt es nicht: ein echtes Rad-Ereignis geht damit ans Feld weiter
                // (dass das Feld dabei rollt, laesst sich hier nicht pruefen — Qt reicht nur ein Ereignis
                //  vom System an das umgebende Fenster weiter, kein von Hand geschicktes)
                creator.hide();
                creator.resize(1000, 680);
            }
            creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::WhiteNoise; });
            // `LUMIVIZ_INSTRUMENT_NOISE_BILD=<datei.png>` legt ein Bild des Creators mit einer Noise-Schicht ab,
            // eines mit eingeklappten Gruppen und eines mit Pitch sweep
            if (const QString bild = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_NOISE_BILD"); !bild.isEmpty())
            {
                CHECK(creator.grab().save(bild));
                creator.setGroupClosed(QStringLiteral("envelope"), true);
                creator.setGroupClosed(QStringLiteral("oscillator"), true);
                CHECK(creator.grab().save(bild + QStringLiteral(".zu.png")));
                creator.setGroupClosed(QStringLiteral("envelope"), false);
                creator.setGroupClosed(QStringLiteral("oscillator"), false);
                creator.changeLayer([](Layer& s) {
                    s.oscillation = Oscillation::Sinus;
                    s.pitchStartHt = 22.0;
                });
                CHECK(creator.grab().save(bild + QStringLiteral(".sweep.png")));
            }
        }

        // --- Save as: die Datei entsteht, sie ist jetzt die Datei des Creators
        creator.openInstrument(*strings);
        creator.change([](Instrument& i) {
            i.title = QStringLiteral("My strings");
            i.layers[0].detuneCent = 20.0;
        });
        const QString pfad = ordner.filePath(QStringLiteral("my_strings.lvinst"));
        const std::uint64_t fassung = instrumentRevision();
        REQUIRE(creator.saveAs(pfad));
        CHECK(gespeichert == QStringList{pfad});
        CHECK(creator.file() == pfad);
        CHECK_FALSE(creator.changed());
        CHECK(creator.windowTitle() == QStringLiteral("Instrument: My strings"));
        CHECK(instrumentRevision() > fassung);
        Instrument ausDatei;
        REQUIRE(loadInstrument(pfad, ausDatei));
        CHECK(ausDatei == creator.instrument());
        CHECK(ausDatei.layers[0].detuneCent == doctest::Approx(20.0));
        // das Original bleibt
        CHECK(findInstrument(QStringLiteral("strings"))->layers[0].detuneCent == doctest::Approx(9.0));

        // --- Save: in die eigene Datei — weicht der Pegel ab (27f), fragt der Creator: so lassen
        schieber("creatorSustain")->setValue(50);
        CHECK(save->isEnabled());
        lumi::ui::setzeDialogBeobachterFuerTests([](QDialog& d) {
            if (auto* lassen = d.findChild<QPushButton*>(QStringLiteral("creatorLevelKeep"))) lassen->click();
            return static_cast<int>(QDialog::Accepted);
        });
        save->click();
        lumi::ui::setzeDialogBeobachterFuerTests({});
        CHECK(gespeichert.size() == 2);
        CHECK_FALSE(creator.changed());
        REQUIRE(loadInstrument(pfad, ausDatei));
        CHECK(ausDatei.layers[0].hold == doctest::Approx(0.5));
        // eine eigene Datei oeffnen: Save geht gleich
        creator.openInstrument(ausDatei);
        CHECK(creator.file() == pfad);
        CHECK(creator.findChild<QLabel*>(QStringLiteral("creatorBasedOn"))->text() == QStringLiteral("my_strings.lvinst"));

        // --- anspielen: die Kopie — auch ungespeichert — steht in der Vorhoer-Datei
        schieber("creatorRelease")->setValue(7);  // 70 ms
        REQUIRE(creator.changed());
        REQUIRE(creator.audition(60));
        CHECK(toene == QStringList{QStringLiteral("60 ") + InstrumentCreator::previewFile()});
        Instrument vorgehoert;
        REQUIRE(holeInstrument(InstrumentCreator::previewFile(), vorgehoert));
        CHECK(vorgehoert.layers[0].releaseMs == doctest::Approx(70.0));
        REQUIRE(loadInstrument(pfad, ausDatei));
        CHECK(ausDatei.layers[0].releaseMs != doctest::Approx(70.0));  // die eigene Datei bleibt, bis Save
        // die Klaviatur: C3 bis C5, schwarze Tasten liegen oben
        auto* tasten = creator.findChild<KeyStrip*>(QStringLiteral("creatorKeys"));
        REQUIRE(tasten != nullptr);
        tasten->resize(300, 48);
        for (const int hoehe : {48, 49, 60, 61, 71, 72}) CHECK(tasten->pitchAt(tasten->placeOf(hoehe)) == hoehe);
        CHECK(tasten->pitchAt(QPoint(-5, 10)) == -1);
        klick(*tasten, tasten->placeOf(61));
        CHECK(toene.last().startsWith(QStringLiteral("61 ")));

        // --- Repeat note (Wunsch Patrik S116): der angeklickte Ton spielt immer wieder, die Taste ist
        //     dabei hervorgehoben; „every n beats" stellt den Abstand — so lang darf der Ton klingen
        {
            auto* wiederholen = creator.findChild<QCheckBox*>(QStringLiteral("creatorRepeat"));
            auto* abstand = creator.findChild<QComboBox*>(QStringLiteral("creatorRepeatEvery"));
            REQUIRE(wiederholen != nullptr);
            REQUIRE(abstand != nullptr);
            QStringList lang;
            QObject::connect(&creator, &InstrumentCreator::previewRequested, &creator,
                             [&](const QString&, const Pattern& noten, int klingtMs) {
                                 if (klingtMs > 0) lang << QStringLiteral("%1 %2").arg(noten.notes.front().height).arg(klingtMs);
                             });
            CHECK_FALSE(creator.isRepeating());
            CHECK(tasten->selected() == -1);        // ohne Repeat ist keine Taste hervorgehoben
            CHECK(creator.repeatPitch() == 61);  // die zuletzt angeklickte
            CHECK(abstand->count() == 5);
            CHECK(abstand->currentText() == QStringLiteral("every 2 beats"));
            CHECK(creator.repeatMs() == 1000);   // zwei Schlaege bei 120 BPM
            creator.setBeatMs(100.0);           // ein schnelles Tempo, damit der Test nicht wartet
            CHECK(creator.repeatMs() == 250);    // nie dichter als 250 ms
            creator.setRepeatBeats(4);
            CHECK(abstand->currentText() == QStringLiteral("every 4 beats"));
            CHECK(creator.repeatMs() == 400);
            creator.setRepeatBeats(3);      // nennt die Auswahl nicht: bleibt
            CHECK(creator.repeatBeats() == 4);
            const int kurz = static_cast<int>(toene.size());

            wiederholen->setChecked(true);
            CHECK(creator.isRepeating());
            CHECK(tasten->selected() == 61);
            CHECK(lang == QStringList{QStringLiteral("61 400")});  // gleich, und mit der Zeit bis zum naechsten
            QElapsedTimer uhr;
            uhr.start();
            while (lang.size() < 3 && uhr.elapsed() < 3000) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            CHECK(lang.size() >= 3);
            CHECK(uhr.elapsed() >= 700);  // zwei weitere im Abstand von 400 ms
            // eine andere Taste: sie spielt sofort, ist hervorgehoben, und der Abstand zaehlt von ihr an
            klick(*tasten, tasten->placeOf(64));
            CHECK(lang.last() == QStringLiteral("64 400"));
            CHECK(tasten->selected() == 64);
            CHECK(creator.repeatPitch() == 64);
            // was ein Regler aendert, ist beim naechsten Ton zu hoeren: die Vorhoer-Datei traegt es
            schieber("creatorRelease")->setValue(9);
            const int davor = static_cast<int>(lang.size());
            uhr.restart();
            while (lang.size() == davor && uhr.elapsed() < 3000) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            REQUIRE(holeInstrument(InstrumentCreator::previewFile(), vorgehoert));
            CHECK(vorgehoert.layers[0].releaseMs == doctest::Approx(90.0));
            // ein anderer Abstand gilt gleich
            abstand->setCurrentIndex(abstand->findData(1));
            Q_EMIT abstand->activated(abstand->currentIndex());
            CHECK(creator.repeatMs() == 250);
            // aus: es endet, die Taste ist nicht mehr hervorgehoben, ein Klick spielt wieder kurz
            wiederholen->setChecked(false);
            CHECK_FALSE(creator.isRepeating());
            CHECK(tasten->selected() == -1);
            const int ende = static_cast<int>(lang.size());
            uhr.restart();
            while (uhr.elapsed() < 600) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            CHECK(lang.size() == ende);
            CHECK(toene.size() == kurz);  // waehrend Repeat ging nichts ueber den kurzen Weg
            klick(*tasten, tasten->placeOf(60));
            CHECK(toene.size() == kurz + 1);
            creator.setBeatMs(500.0);
        }
        creator.reset();  // nichts Ungespeichertes zurueckbleiben lassen
        QFile::remove(InstrumentCreator::previewFile());
    }

    TEST_CASE("Instrument-Creator: Schichten — anlegen und waehlen und ordnen — die Regler gelten der gewaehlten")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        const auto schieber = [&](const char* kennung) {
            auto* s = creator.findChild<QSlider*>(QString::fromLatin1(kennung));
            REQUIRE(s != nullptr);
            return s;
        };
        const auto knopf = [&](const char* kennung) {
            auto* k = creator.findChild<QPushButton*>(QString::fromLatin1(kennung));
            REQUIRE(k != nullptr);
            return k;
        };
        auto* liste = creator.findChild<QListWidget*>(QStringLiteral("creatorLayers"));
        auto* kopf = creator.findChild<QLabel*>(QStringLiteral("creatorLayerTitle"));
        auto* legende = creator.findChild<QLabel*>(QStringLiteral("creatorLegend"));
        auto* nurWahl = creator.findChild<QCheckBox*>(QStringLiteral("creatorSelectedOnly"));
        auto* welle = creator.findChild<CurveImage*>(QStringLiteral("creatorCycle"));
        auto* huelle = creator.findChild<CurveImage*>(QStringLiteral("creatorEnvelope"));
        auto* spitze = creator.findChild<QLabel*>(QStringLiteral("creatorPeak"));
        REQUIRE(liste != nullptr);
        REQUIRE(kopf != nullptr);
        REQUIRE(legende != nullptr);
        REQUIRE(nurWahl != nullptr);
        REQUIRE(welle != nullptr);
        REQUIRE(huelle != nullptr);

        // --- ein Instrument mit einer Schicht: wie bisher, nur mit der Liste
        const Instrument* organ = findInstrument(QStringLiteral("organ"));
        REQUIRE(organ != nullptr);
        creator.openInstrument(*organ);
        REQUIRE(liste->count() == 1);
        CHECK(liste->item(0)->text() == QStringLiteral("Layer 1 · Sine\nLevel %1 % · 0 st").arg(qRound(organ->layers[0].loudness * 100.0)));
        CHECK(liste->item(0)->checkState() == Qt::Checked);
        CHECK(liste->currentRow() == 0);
        CHECK(kopf->text() == QStringLiteral("Layer 1"));
        CHECK(legende->isHidden());
        CHECK_FALSE(nurWahl->isEnabled());
        CHECK_FALSE(knopf("creatorRemoveLayer")->isEnabled());
        CHECK_FALSE(knopf("creatorLayerUp")->isEnabled());
        CHECK_FALSE(knopf("creatorLayerDown")->isEnabled());
        CHECK(knopf("creatorAddLayer")->isEnabled());
        CHECK(welle->second().empty());  // eine Schicht: keine zweite Kurve
        CHECK_FALSE(creator.remove());
        CHECK_FALSE(creator.slide(1));
        // Zehntel-dB seit Stufe 27c — das Volume der Orgel auf dem Bezug
        CHECK(schieber("creatorMasterLevel")->value() == static_cast<int>(std::lround(200.0 * std::log10(organ->loudness))));
        const QString spitzeEine = spitze->text();

        // --- Add layer: Grundeinstellung, gewaehlt; die Regler zeigen jetzt sie
        knopf("creatorAddLayer")->click();
        REQUIRE(creator.instrument().layers.size() == 2);
        CHECK(creator.selected() == 1);
        CHECK(creator.layer() == Layer{});
        CHECK(creator.changed());
        CHECK(liste->count() == 2);
        CHECK(liste->currentRow() == 1);
        CHECK(kopf->text() == QStringLiteral("Layer 2"));
        CHECK_FALSE(legende->isHidden());
        CHECK(nurWahl->isEnabled());
        CHECK(knopf("creatorRemoveLayer")->isEnabled());
        CHECK(knopf("creatorLayerUp")->isEnabled());
        CHECK(schieber("creatorLevel")->value() == 100);
        CHECK(schieber("creatorTranspose")->value() == 0);
        CHECK(welle->second().size() == welle->values().size());  // die gewaehlte gestrichelt
        CHECK(huelle->second().size() == 160);
        CHECK(spitze->text() != spitzeEine);  // Peak gilt fuer die Summe

        // --- die Regler der Schicht: Transpose, Start offset, Drive, Level, Name
        schieber("creatorTranspose")->setValue(12);
        schieber("creatorStartOffset")->setValue(8);  // 40 ms
        REQUIRE(creator.insertDrive());  // seit Stufe 16c ein Baustein der Zeile: er kommt mit 30 % dazu
        schieber("creatorDrive")->setValue(30);
        schieber("creatorLevel")->setValue(35);
        // Pan je Schicht (Stufe 18): der Regler im Kasten Level; der Kasten nennt Pan nur neben der Mitte
        REQUIRE(creator.signalPath() != nullptr);
        CHECK(creator.signalPath()->boxes().back().value == QStringLiteral("35 %"));
        schieber("creatorPan")->setValue(-20);
        CHECK(creator.layer().pan == doctest::Approx(-0.2));
        CHECK(creator.signalPath()->boxes().back().value == QStringLiteral("35 % · Pan L 20"));
        schieber("creatorPan")->setValue(100);
        CHECK(creator.layer().pan == doctest::Approx(1.0));
        CHECK(creator.signalPath()->boxes().back().value == QStringLiteral("35 % · Pan R 100"));
        schieber("creatorPan")->setValue(0);
        CHECK(creator.layer().pan == 0.0);
        CHECK(creator.signalPath()->boxes().back().value == QStringLiteral("35 %"));
        creator.changeLayer([](Layer& s) { s.name = QStringLiteral("Shimmer"); });
        CHECK(creator.layer().offsetSemitones == 12);
        CHECK(creator.layer().onsetMs == doctest::Approx(40.0));
        CHECK(creator.layer().drive().value == doctest::Approx(0.3));
        CHECK(creator.layer().loudness == doctest::Approx(0.35));
        CHECK(liste->item(1)->text() == QStringLiteral("2 Shimmer · Sine\nLevel 35 % · +12 st"));
        CHECK(InstrumentCreator::layerTitle(creator.layer(), 1) == QStringLiteral("2 Shimmer"));
        CHECK(creator.instrument().layers[0] == organ->layers[0]);  // die erste blieb, wie sie war
        // der Regler des ganzen Instruments
        schieber("creatorMasterLevel")->setValue(-60);  // −6,0 dB
        CHECK(creator.instrument().loudness == doctest::Approx(std::pow(10.0, -0.3)));
        schieber("creatorMasterLevel")->setValue(60);  // +6,0 dB: ueber 1 (LL6 a)
        CHECK(creator.instrument().loudness == doctest::Approx(std::pow(10.0, 0.3)));
        schieber("creatorMasterLevel")->setValue(-600);  // ganz links: still
        CHECK(creator.instrument().loudness == 0.0);
        schieber("creatorMasterLevel")->setValue(-19);
        CHECK(creator.instrument().loudness == doctest::Approx(std::pow(10.0, -0.095)));
        CHECK(creator.layer().loudness == doctest::Approx(0.35));

        // --- waehlen: ein Klick in der Liste; die Mitte zeigt die andere Schicht
        liste->setCurrentRow(0);
        CHECK(creator.selected() == 0);
        CHECK(kopf->text() == QStringLiteral("Layer 1"));
        CHECK(schieber("creatorTranspose")->value() == 0);
        CHECK(schieber("creatorLevel")->value() == qRound(organ->layers[0].loudness * 100.0));
        CHECK(creator.instrument().layers[1].offsetSemitones == 12);  // nichts verstellt beim Wechseln
        CHECK_FALSE(knopf("creatorLayerUp")->isEnabled());
        CHECK(knopf("creatorLayerDown")->isEnabled());

        // --- der Haken schaltet stumm; Peak faellt auf die andere Schicht
        const QString spitzeBeide = spitze->text();
        liste->item(0)->setCheckState(Qt::Unchecked);
        CHECK_FALSE(creator.instrument().layers[0].an);
        CHECK(creator.instrument().layers[1].an);
        CHECK(spitze->text() != spitzeBeide);
        liste->item(0)->setCheckState(Qt::Checked);
        CHECK(creator.instrument().layers[0].an);

        // --- Add layer from instrument: kopiert, heisst wie das Instrument
        const Instrument* strings = findInstrument(QStringLiteral("strings"));
        REQUIRE(creator.layersFrom(*strings) == 1);
        REQUIRE(creator.instrument().layers.size() == 3);
        CHECK(creator.selected() == 2);
        CHECK(creator.layer().name == QStringLiteral("Strings"));
        CHECK(creator.layer().voices == 3);
        CHECK(schieber("creatorVoices")->value() == 3);
        CHECK(findInstrument(QStringLiteral("strings"))->layers[0].name.isEmpty());  // das Original bleibt

        // --- Duplicate, ordnen, Remove
        creator.select(1);
        knopf("creatorDuplicateLayer")->click();
        REQUIRE(creator.instrument().layers.size() == 4);
        CHECK(creator.selected() == 2);
        CHECK(creator.instrument().layers[2] == creator.instrument().layers[1]);
        CHECK(creator.instrument().layers[3].name == QStringLiteral("Strings"));
        // acht sind das Ende (bis Stufe 17 vier; Entscheid Patrik S120)
        CHECK(knopf("creatorAddLayer")->isEnabled());
        while (creator.instrument().layers.size() < 8) REQUIRE(creator.newLayer());
        CHECK(liste->count() == 8);
        CHECK(creator.selected() == 7);  // die neue ist gewaehlt
        CHECK_FALSE(knopf("creatorAddLayer")->isEnabled());
        CHECK_FALSE(knopf("creatorAddLayerFrom")->isEnabled());
        CHECK_FALSE(knopf("creatorDuplicateLayer")->isEnabled());
        CHECK_FALSE(creator.newLayer());
        CHECK_FALSE(creator.duplicate());
        CHECK(creator.layersFrom(*strings) == 0);
        CHECK(knopf("creatorAddLayer")->toolTip().contains(QStringLiteral("up to 8 layers")));
        // die vier neuen wieder weg: sie stehen am Ende
        while (creator.instrument().layers.size() > 4)
        {
            creator.select(static_cast<int>(creator.instrument().layers.size()) - 1);
            REQUIRE(creator.remove());
        }
        CHECK(creator.instrument().layers[3].name == QStringLiteral("Strings"));
        creator.select(3);
        knopf("creatorLayerUp")->click();
        CHECK(creator.selected() == 2);
        CHECK(creator.instrument().layers[2].name == QStringLiteral("Strings"));
        CHECK(creator.instrument().layers[3].name == QStringLiteral("Shimmer"));
        knopf("creatorLayerDown")->click();
        CHECK(creator.selected() == 3);
        CHECK(creator.instrument().layers[3].name == QStringLiteral("Strings"));
        CHECK_FALSE(creator.slide(1));
        knopf("creatorRemoveLayer")->click();
        REQUIRE(creator.instrument().layers.size() == 3);
        CHECK(creator.selected() == 2);  // die letzte ging: die davor ist gewaehlt
        CHECK(creator.layer().name == QStringLiteral("Shimmer"));
        CHECK(liste->count() == 3);
        CHECK(knopf("creatorAddLayer")->isEnabled());

        // --- anspielen: alle eingeschalteten — oder die gewaehlte allein, auch wenn sie stumm ist
        creator.changeLayer([](Layer& s) { s.an = false; });
        REQUIRE(creator.audition(60));
        Instrument vorgehoert;
        REQUIRE(holeInstrument(InstrumentCreator::previewFile(), vorgehoert));
        REQUIRE(vorgehoert.layers.size() == 3);
        CHECK_FALSE(vorgehoert.layers[2].an);
        nurWahl->setChecked(true);
        CHECK(creator.selectedOnly());
        REQUIRE(creator.audition(60));
        REQUIRE(holeInstrument(InstrumentCreator::previewFile(), vorgehoert));
        REQUIRE(vorgehoert.layers.size() == 1);
        CHECK(vorgehoert.layers[0].name == QStringLiteral("Shimmer"));
        CHECK(vorgehoert.layers[0].an);
        CHECK(vorgehoert.loudness == doctest::Approx(std::pow(10.0, -0.095)));
        creator.setSelectedOnly(false);
        CHECK_FALSE(nurWahl->isChecked());

        // --- Save as schreibt alle Schichten; Reset stellt sie wieder her
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        const QString pfad = ordner.filePath(QStringLiteral("layered.lvinst"));
        REQUIRE(creator.saveAs(pfad));
        Instrument ausDatei;
        REQUIRE(loadInstrument(pfad, ausDatei));
        CHECK(ausDatei == creator.instrument());
        CHECK(ausDatei.layers.size() == 3);
        REQUIRE(creator.remove());
        REQUIRE(creator.remove());
        CHECK(creator.instrument().layers.size() == 1);
        creator.reset();
        CHECK(creator.instrument().layers.size() == 3);
        CHECK(creator.selected() == 0);
        CHECK_FALSE(creator.changed());
        // ein anderes Instrument oeffnen: die Wahl steht wieder vorn
        creator.select(2);
        creator.openInstrument(*organ);
        CHECK(creator.selected() == 0);
        CHECK(liste->count() == 1);
        QFile::remove(InstrumentCreator::previewFile());
    }

    TEST_CASE("Instrument-Creator: Type und Genres und Description — Save legt eine eigene Kopie in den Benutzerordner")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Zurueck
        {
            ~Zurueck() { setOwnInstrumentFolderForTests(QString()); }
        } zurueck;

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        QStringList gespeichert;
        QObject::connect(&creator, &InstrumentCreator::saved, &creator,
                         [&](const QString& nennung) { gespeichert << nennung; });
        const Instrument mitgeliefert = *findInstrument(QStringLiteral("house_piano"));
        creator.openInstrument(mitgeliefert);

        auto* art = creator.findChild<QComboBox*>(QStringLiteral("creatorType"));
        auto* genres = creator.findChild<QLineEdit*>(QStringLiteral("creatorGenres"));
        auto* satz = creator.findChild<QLineEdit*>(QStringLiteral("creatorDescription"));
        auto* save = creator.findChild<QPushButton*>(QStringLiteral("creatorSave"));
        REQUIRE(art != nullptr);
        REQUIRE(genres != nullptr);
        REQUIRE(satz != nullptr);
        REQUIRE(save != nullptr);

        // --- die zweite Zeile zeigt, was das Instrument traegt
        CHECK(art->count() == 9);
        CHECK(art->itemText(3) == QStringLiteral("Pads and strings"));
        CHECK(art->currentData().toString() == QStringLiteral("keys"));
        CHECK(genres->text() == QStringLiteral("House"));
        CHECK(satz->text() == mitgeliefert.description);
        CHECK_FALSE(save->isEnabled());  // nichts geaendert

        // --- aendern: wie jede andere Aenderung — Stern, Reset, und Save ist auch
        //     bei einem mitgelieferten waehlbar (fragt dann nach dem Namen)
        art->setCurrentIndex(art->findData(QStringLiteral("bass")));
        Q_EMIT art->activated(art->currentIndex());
        CHECK(creator.instrument().art == QStringLiteral("bass"));
        CHECK(creator.changed());
        CHECK(creator.windowTitle().endsWith(QStringLiteral(" *")));
        CHECK(save->isEnabled());
        CHECK(creator.file().isEmpty());
        CHECK_FALSE(creator.save());  // ohne Namen keine Datei

        genres->setText(QStringLiteral(" Funk, disco ,Funk,, "));
        Q_EMIT genres->editingFinished();
        CHECK(creator.instrument().genres == QStringList{QStringLiteral("Funk"), QStringLiteral("disco")});
        CHECK(genres->text() == QStringLiteral("Funk, disco"));
        satz->setText(QStringLiteral("  My own sentence.  "));
        Q_EMIT satz->editingFinished();
        CHECK(creator.instrument().description == QStringLiteral("My own sentence."));
        CHECK(InstrumentCreator::genresFrom(QString()).isEmpty());
        CHECK(InstrumentCreator::genresFrom(QStringLiteral("House")) == QStringList{QStringLiteral("House")});

        creator.reset();
        CHECK(creator.instrument() == mitgeliefert);
        CHECK(art->currentData().toString() == QStringLiteral("keys"));
        CHECK(genres->text() == QStringLiteral("House"));

        // --- der vorgeschlagene Name: der Titel mit einer Zahl, solange er der der Vorlage ist
        CHECK(creator.suggestedTitle() == QStringLiteral("House Piano 2"));
        creator.change([](Instrument& i) {
            i.art = QStringLiteral("bass");
            i.genres = {QStringLiteral("Funk")};
        });

        // --- als eigenes speichern: in den Benutzerordner, es heisst danach user:<name>
        CHECK_FALSE(creator.saveAsOwn(QStringLiteral("???")));  // daraus wird kein Name
        CHECK(gespeichert.isEmpty());
        REQUIRE(creator.saveAsOwn(QStringLiteral(" House Piano 2 ")));
        CHECK(gespeichert == QStringList{QStringLiteral("user:house_piano_2")});
        CHECK(creator.soundRef() == QStringLiteral("user:house_piano_2"));
        CHECK(QFileInfo(creator.file()) == QFileInfo(ownFile(QStringLiteral("house_piano_2"))));
        CHECK(QFileInfo::exists(creator.file()));
        CHECK(creator.instrument().title == QStringLiteral("House Piano 2"));
        CHECK(creator.instrument().name == QStringLiteral("user:house_piano_2"));
        CHECK_FALSE(creator.changed());
        CHECK(creator.windowTitle() == QStringLiteral("Instrument: House Piano 2"));
        CHECK(creator.findChild<QLabel*>(QStringLiteral("creatorBasedOn"))->text() ==
              QStringLiteral("My files: house_piano_2.lvinst"));
        Instrument geholt;
        REQUIRE(holeInstrument(QStringLiteral("user:house_piano_2"), geholt));
        CHECK(geholt.art == QStringLiteral("bass"));
        CHECK(geholt.genres == QStringList{QStringLiteral("Funk")});
        CHECK(geholt.layers == mitgeliefert.layers);
        // das mitgelieferte bleibt, wie es ist
        CHECK(*findInstrument(QStringLiteral("house_piano")) == mitgeliefert);

        // --- Save schreibt jetzt ohne Frage an seinen Platz; es bleibt user:<name>
        creator.change([](Instrument& i) { i.loudness = 0.5; });
        CHECK(save->isEnabled());
        REQUIRE(creator.save());
        CHECK(gespeichert.size() == 2);
        CHECK(gespeichert.back() == QStringLiteral("user:house_piano_2"));
        CHECK(creator.instrument().name == QStringLiteral("user:house_piano_2"));
        REQUIRE(holeInstrument(QStringLiteral("user:house_piano_2"), geholt));
        CHECK(geholt.loudness == doctest::Approx(0.5));

        // --- ein eigenes oeffnen: Save kennt seinen Platz
        creator.openInstrument(geholt);
        CHECK(creator.soundRef() == QStringLiteral("user:house_piano_2"));
        CHECK_FALSE(creator.file().isEmpty());
        creator.change([](Instrument& i) { i.description = QStringLiteral("Changed."); });
        REQUIRE(creator.save());
        REQUIRE(holeInstrument(QStringLiteral("user:house_piano_2"), geholt));
        CHECK(geholt.description == QStringLiteral("Changed."));

        // --- Save as... bei einem eigenen (Entscheid E1 a, S117): kein Dateidialog — der Dialog mit dem
        //     Namen, und eine Kopie daneben im Benutzerordner; das erste bleibt
        auto* saveAs = creator.findChild<QPushButton*>(QStringLiteral("creatorSaveAs"));
        REQUIRE(saveAs != nullptr);
        CHECK(saveAs->toolTip() == QStringLiteral("Save a copy to My files under a new name"));
        CHECK(creator.copySentence().startsWith(QStringLiteral("A copy is saved to My files")));
        CHECK(creator.copySentence().contains(QStringLiteral("house_piano_2.lvinst stays as it is")));
        CHECK(creator.suggestedTitle() == QStringLiteral("House Piano 2 2"));
        REQUIRE(creator.saveAsOwn(QStringLiteral("Zweites Klavier")));
        CHECK(creator.soundRef() == QStringLiteral("user:zweites_klavier"));
        CHECK(gespeichert.back() == QStringLiteral("user:zweites_klavier"));
        CHECK(QFileInfo(creator.file()).absolutePath() == QFileInfo(ownInstrumentFolder()).absoluteFilePath());
        CHECK(QFileInfo::exists(ownFile(QStringLiteral("house_piano_2"))));
        REQUIRE(holeInstrument(QStringLiteral("user:house_piano_2"), geholt));
        CHECK(geholt.title == QStringLiteral("House Piano 2"));

        // --- der Vorschlag weicht einem vergebenen Namen aus; ein eigener, freier Titel gilt, wie er ist
        creator.openInstrument(mitgeliefert);
        CHECK(creator.copySentence().startsWith(QStringLiteral("House Piano is an original LumiViz instrument. Originals are not overwritten")));
        CHECK(creator.suggestedTitle() == QStringLiteral("House Piano 3"));
        creator.change([](Instrument& i) { i.title = QStringLiteral("Mein Klavier"); });
        CHECK(creator.suggestedTitle() == QStringLiteral("Mein Klavier"));
        creator.change([](Instrument& i) { i.title = QStringLiteral("House Piano 2"); });
        CHECK(creator.suggestedTitle() == QStringLiteral("House Piano 2 2"));

        // --- eine Datei an freiem Ort (kein Knopf fuehrt mehr dorthin, eine geladene gibt es weiter):
        //     dann heisst es wie seine Datei
        const QString frei = QDir(tmp.path()).filePath(QStringLiteral("frei.lvinst"));
        REQUIRE(creator.saveAs(frei));
        CHECK(creator.soundRef() == frei);
        CHECK(gespeichert.back() == frei);
        CHECK(creator.instrument().name == frei);

        // --- Save as... von dort: die Kopie kommt in den Benutzerordner, die Datei bleibt
        CHECK(creator.copySentence().contains(QStringLiteral("frei.lvinst stays as it is")));
        REQUIRE(creator.saveAsOwn(QStringLiteral("Aus Datei")));
        CHECK(creator.soundRef() == QStringLiteral("user:aus_datei"));
        CHECK(QFileInfo::exists(ownFile(QStringLiteral("aus_datei"))));
        CHECK(QFileInfo::exists(frei));
    }

    TEST_CASE("Instrument-Creator: Sample als Schicht — File und Root note — Sample start und Sustain loop im Bild der Aufnahme")
    {
        // Stufe 11a, Schritt 2 (Skizze gebilligt, Patrik S115; Entscheide S1 a, S2 a). Ohne Engine:
        // was der Creator an Daten verlangt, gibt der Test heraus — zwei Sekunden Sinus.
        // `LUMIVIZ_INSTRUMENT_SAMPLE_BILD=<datei.png>` legt ein Bild des Creators mit einer Sample-Schicht ab.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const QString org = QCoreApplication::organizationName();
        const QString name = QCoreApplication::applicationName();
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopSampleCreator"));
        QSettings().clear();
        setOwnSampleFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("samples")));
        forgetSampleData();
        struct Zurueck
        {
            QString org;
            QString name;
            ~Zurueck()
            {
                QSettings().clear();
                QCoreApplication::setOrganizationName(org);
                QCoreApplication::setApplicationName(name);
                setOwnSampleFolderForTests(QString());
                forgetSampleData();
                QFile::remove(InstrumentCreator::previewFile());
            }
        } zurueck{org, name};
        const auto datei = [&tmp](const QString& rel, const QByteArray& inhalt) {
            const QString pfad = QDir(tmp.path()).filePath(rel);
            REQUIRE(QDir().mkpath(QFileInfo(pfad).absolutePath()));
            QFile f(pfad);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write(inhalt);
            return pfad;
        };

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        QStringList verlangt;
        QObject::connect(&creator, &InstrumentCreator::sampleRequested, &creator, [&](const QString& nennung) {
            verlangt << nennung;
            if (!QFileInfo::exists(sampleFile(nennung))) return;
            std::vector<float> daten(2 * 96000);  // zwei Sekunden in 48000
            for (std::size_t t = 0; t < 96000; ++t)
                daten[2 * t] = daten[2 * t + 1] = static_cast<float>(std::sin(2.0 * 3.14159265358979 * 220.0 * static_cast<double>(t) / 48000.0));
            rememberSampleData(nennung, 48000, std::move(daten));
        });
        const auto schieber = [&](const char* kennung) {
            auto* s = creator.findChild<QSlider*>(QString::fromLatin1(kennung));
            REQUIRE(s != nullptr);
            return s;
        };
        auto* welle = creator.findChild<QComboBox*>(QStringLiteral("creatorWaveform"));
        auto* dateiZeile = creator.findChild<QLabel*>(QStringLiteral("creatorSampleFile"));
        auto* wahl = creator.findChild<QPushButton*>(QStringLiteral("creatorSampleBrowse"));
        auto* grundton = creator.findChild<QComboBox*>(QStringLiteral("creatorRootNote"));
        auto* schleife = creator.findChild<QCheckBox*>(QStringLiteral("creatorSustainLoop"));
        auto* bild = creator.findChild<CurveImage*>(QStringLiteral("creatorCycle"));
        auto* bildTitel = creator.findChild<QLabel*>(QStringLiteral("creatorCycleTitle"));
        auto* hinweis = creator.findChild<QLabel*>(QStringLiteral("creatorSampleHint"));
        REQUIRE(welle != nullptr);
        REQUIRE(dateiZeile != nullptr);
        REQUIRE(wahl != nullptr);
        REQUIRE(grundton != nullptr);
        REQUIRE(schleife != nullptr);
        REQUIRE(bild != nullptr);
        REQUIRE(bildTitel != nullptr);
        REQUIRE(hinweis != nullptr);

        Instrument neu;
        neu.title = QStringLiteral("My Cello");
        creator.openInstrument(neu);

        // --- eine gerechnete Schicht: von den Zeilen der Aufnahme ist nichts zu sehen
        CHECK(dateiZeile->isHidden());
        CHECK(wahl->isHidden());
        CHECK(grundton->isHidden());
        CHECK(schleife->isHidden());
        CHECK(schieber("creatorFineTune")->isHidden());
        CHECK(schieber("creatorSampleStart")->isHidden());
        CHECK(schieber("creatorLoopFrom")->isHidden());
        CHECK_FALSE(schieber("creatorVoices")->isHidden());
        CHECK(bildTitel->text() == QStringLiteral("One cycle"));
        CHECK(hinweis->isHidden());
        CHECK(bild->grip(CurveImage::HandleStart) < 0.0);

        // --- Waveform: Sample — die Zeilen kommen, Voices, Detune und Vibrato gehen
        const int alsSample = welle->findData(static_cast<int>(Oscillation::Sample));
        REQUIRE(alsSample >= 0);
        CHECK(welle->itemText(alsSample) == QStringLiteral("Sample"));
        welle->setCurrentIndex(alsSample);
        Q_EMIT welle->activated(alsSample);
        CHECK(creator.layer().oscillation == Oscillation::Sample);
        CHECK(creator.layer().hold == 1.0);  // eine Aufnahme klingt zuerst, wie sie ist
        CHECK_FALSE(dateiZeile->isHidden());
        CHECK_FALSE(wahl->isHidden());
        CHECK_FALSE(grundton->isHidden());
        CHECK_FALSE(schleife->isHidden());
        CHECK_FALSE(schieber("creatorFineTune")->isHidden());
        CHECK_FALSE(schieber("creatorSampleStart")->isHidden());
        CHECK_FALSE(schieber("creatorLoopFrom")->isHidden());
        CHECK_FALSE(schieber("creatorLoopTo")->isHidden());
        for (const char* weg : {"creatorVoices", "creatorDetune", "creatorVibratoRate", "creatorVibratoDepth",
                                "creatorVibratoDelay", "creatorDamping", "creatorHarmonic2"})
        {
            CAPTURE(weg);
            CHECK(schieber(weg)->isHidden());
        }
        for (const char* bleibt : {"creatorTranspose", "creatorStartOffset"})
        {
            CAPTURE(bleibt);
            CHECK_FALSE(schieber(bleibt)->isHidden());
        }
        // Level und Envelope haben seit Stufe 16c ihren Kasten in der Zeile Signal path
        CHECK(schieber("creatorLevel")->isHidden());
        CHECK(schieber("creatorPan")->isHidden());  // Pan steht im Kasten Level (Stufe 18)
        creator.selectPosition(InstrumentCreator::kPositionLevel);
        CHECK_FALSE(schieber("creatorLevel")->isHidden());
        CHECK_FALSE(schieber("creatorPan")->isHidden());
        CHECK(schieber("creatorTranspose")->isHidden());
        waehleBaustein<LayerEnvelope>(creator);
        for (const char* bleibt : {"creatorAttack", "creatorDecay", "creatorSustain", "creatorRelease"})
        {
            CAPTURE(bleibt);
            CHECK_FALSE(schieber(bleibt)->isHidden());
        }
        creator.selectPosition(InstrumentCreator::kPositionSource);
        CHECK(dateiZeile->text() == QStringLiteral("(none)"));
        CHECK(bildTitel->text() == QStringLiteral("The sample — choose a file"));
        CHECK_FALSE(hinweis->isHidden());
        CHECK(bild->values().empty());
        CHECK_FALSE(schleife->isEnabled());
        CHECK_FALSE(schieber("creatorSampleStart")->isEnabled());
        CHECK(verlangt.isEmpty());  // nichts genannt: nichts zu laden
        CHECK(creator.sampleLengthMs() == 0.0);
        auto* liste = creator.findChild<QListWidget*>(QStringLiteral("creatorLayers"));
        REQUIRE(liste != nullptr);
        CHECK(liste->item(0)->text().startsWith(QStringLiteral("Layer 1 · Sample")));

        // --- File..., kopiert (S2 a): das Sample liegt bei den eigenen und heisst user:<name>
        const QString quelle = datei(QStringLiteral("quelle/Cello A3.wav"), "AAAA");
        REQUIRE(creator.takeSampleFile(quelle, true));
        CHECK(creator.layer().sample == QStringLiteral("user:cello_a3"));
        CHECK(QFileInfo::exists(QDir(tmp.path()).filePath(QStringLiteral("samples/cello_a3.wav"))));
        CHECK(verlangt == QStringList{QStringLiteral("user:cello_a3")});  // einmal verlangt, dann gemerkt
        CHECK(creator.sampleLengthMs() == doctest::Approx(2000.0));
        CHECK(dateiZeile->text() == QStringLiteral("cello_a3.wav · 2.0 s · My samples"));
        CHECK(bildTitel->text() == QStringLiteral("The sample"));
        CHECK(bild->values().size() == 400);
        CHECK(bild->grip(CurveImage::HandleStart) == doctest::Approx(0.0));
        CHECK(bild->grip(CurveImage::HandleFrom) < 0.0);  // noch kein Sustain loop
        CHECK(schieber("creatorSampleStart")->isEnabled());
        CHECK(schieber("creatorSampleStart")->maximum() == 2000);
        CHECK(schieber("creatorLoopTo")->maximum() == 2000);
        CHECK_FALSE(schieber("creatorLoopFrom")->isEnabled());  // erst mit dem Haken
        CHECK(schleife->isEnabled());
        CHECK(creator.changed());

        // --- Root note und Fine tune
        CHECK(grundton->currentData().toInt() == 60);
        CHECK(grundton->currentText() == QStringLiteral("C4"));
        const int a3 = grundton->findData(57);
        grundton->setCurrentIndex(a3);
        Q_EMIT grundton->activated(a3);
        CHECK(creator.layer().rootNote == 57);
        CHECK(grundton->currentText() == QStringLiteral("A3"));
        schieber("creatorFineTune")->setValue(12);
        CHECK(creator.layer().fineCent == doctest::Approx(12.0));

        // --- Detect (Schritt 3): messen und vorschlagen — uebernommen wird erst mit Apply
        auto* detect = creator.findChild<QPushButton*>(QStringLiteral("creatorDetect"));
        auto* gemessenText = creator.findChild<QLabel*>(QStringLiteral("creatorDetected"));
        auto* apply = creator.findChild<QPushButton*>(QStringLiteral("creatorDetectApply"));
        auto* referenz = creator.findChild<QCheckBox*>(QStringLiteral("creatorReferenceTone"));
        REQUIRE(detect != nullptr);
        REQUIRE(gemessenText != nullptr);
        REQUIRE(apply != nullptr);
        REQUIRE(referenz != nullptr);
        CHECK_FALSE(detect->isHidden());
        CHECK(detect->isEnabled());
        CHECK(gemessenText->isHidden());  // noch nichts gemessen
        CHECK(apply->isHidden());
        CHECK_FALSE(creator.measured().found);
        CHECK_FALSE(creator.applyMeasured());
        creator.changeLayer([](Layer& s) { s.rootNote = 60; });  // absichtlich falsch gestellt
        detect->click();
        REQUIRE(creator.measured().found);
        CHECK(creator.measured().height == 57);  // die Aufnahme des Tests: 220 Hz
        CHECK_FALSE(gemessenText->isHidden());
        CHECK(gemessenText->text() == QStringLiteral("Detected: A3"));
        CHECK_FALSE(apply->isHidden());
        CHECK(creator.layer().rootNote == 60);  // gemessen ist noch nicht uebernommen
        CHECK(creator.layer().fineCent == doctest::Approx(12.0));
        apply->click();
        CHECK(creator.layer().rootNote == 57);
        CHECK(creator.layer().fineCent == doctest::Approx(0.0));
        CHECK(grundton->currentText() == QStringLiteral("A3"));
        CHECK(schieber("creatorFineTune")->value() == 0);
        CHECK(gemessenText->text() == QStringLiteral("Detected: A3"));  // das Ergebnis bleibt stehen

        // --- Sample start: am Regler und im Bild (der rote Griff)
        schieber("creatorSampleStart")->setValue(500);
        CHECK(creator.layer().sampleStartMs == doctest::Approx(500.0));
        CHECK(bild->grip(CurveImage::HandleStart) == doctest::Approx(0.25));
        bild->resize(260, 96);
        CHECK(bild->handleAt(bild->xOf(0.25)) == CurveImage::HandleStart);
        CHECK(bild->handleAt(bild->xOf(0.25) + CurveImage::kHandleReach) == CurveImage::HandleStart);
        CHECK(bild->handleAt(bild->xOf(0.25) + CurveImage::kHandleReach + 2) == CurveImage::NoHandle);
        ziehe(*bild, QPoint(bild->xOf(0.25), 40), QPoint(bild->xOf(0.5), 40));
        CHECK(creator.layer().sampleStartMs == doctest::Approx(1000.0).epsilon(0.02));
        CHECK(schieber("creatorSampleStart")->value() == static_cast<int>(creator.layer().sampleStartMs));
        // daneben gegriffen: nichts geschieht
        ziehe(*bild, QPoint(bild->xOf(0.9), 40), QPoint(bild->xOf(0.1), 40));
        CHECK(creator.layer().sampleStartMs == doctest::Approx(1000.0).epsilon(0.02));

        // --- Sustain loop: beim ersten Einschalten der mittlere Teil; von bleibt unter bis
        schleife->setChecked(true);
        CHECK(creator.layer().loop);
        CHECK(creator.layer().loopFromMs == doctest::Approx(500.0));
        CHECK(creator.layer().loopToMs == doctest::Approx(1500.0));
        CHECK(schieber("creatorLoopFrom")->isEnabled());
        CHECK(bild->grip(CurveImage::HandleFrom) == doctest::Approx(0.25));
        CHECK(bild->grip(CurveImage::HandleTo) == doctest::Approx(0.75));
        schieber("creatorLoopFrom")->setValue(1800);
        CHECK(creator.layer().loopFromMs == doctest::Approx(1499.0));
        CHECK(schieber("creatorLoopFrom")->value() == 1499);
        schieber("creatorLoopFrom")->setValue(400);
        schieber("creatorLoopTo")->setValue(100);
        CHECK(creator.layer().loopToMs == doctest::Approx(401.0));
        schieber("creatorLoopTo")->setValue(1500);
        // der blaue Griff rechts, im Bild gezogen
        ziehe(*bild, QPoint(bild->xOf(0.75), 40), QPoint(bild->xOf(0.9), 40));
        CHECK(creator.layer().loopToMs == doctest::Approx(1800.0).epsilon(0.02));
        CHECK(creator.layer().loopFromMs == doctest::Approx(400.0));
        // aus und wieder an: die Stellen bleiben
        schleife->setChecked(false);
        CHECK_FALSE(creator.layer().loop);
        CHECK(bild->grip(CurveImage::HandleFrom) < 0.0);
        schleife->setChecked(true);
        CHECK(creator.layer().loopFromMs == doctest::Approx(400.0));

        // --- Anspielen: die Vorhoer-Datei traegt die Schicht, wie sie steht
        QStringList toene;
        QObject::connect(&creator, &InstrumentCreator::previewRequested, &creator, [&](const QString& nennung, const Pattern& noten, int) {
            toene << QStringLiteral("%1 %2").arg(noten.notes.front().height).arg(nennung);
        });
        REQUIRE(creator.audition(57));
        Instrument vorgehoert;
        REQUIRE(holeInstrument(InstrumentCreator::previewFile(), vorgehoert));
        CHECK(vorgehoert.layers[0] == creator.layer());

        // --- Reference tone: die Sample-Schicht allein, dazu ein Sinus derselben Note
        CHECK_FALSE(referenz->isHidden());
        CHECK_FALSE(creator.referenceTone());
        creator.change([](Instrument& i) { i.layers.push_back(Layer{}); });  // eine zweite Schicht: sie spielt nicht mit
        creator.changeLayer([](Layer& s) { s.offsetSemitones = 12; });
        referenz->setChecked(true);
        CHECK(creator.referenceTone());
        REQUIRE(creator.audition(57));
        REQUIRE(holeInstrument(InstrumentCreator::previewFile(), vorgehoert));
        REQUIRE(vorgehoert.layers.size() == 2);
        CHECK(vorgehoert.layers[0] == creator.layer());
        CHECK(vorgehoert.layers[1].name == QStringLiteral("Reference tone"));
        CHECK(vorgehoert.layers[1].oscillation == Oscillation::Sinus);
        CHECK(vorgehoert.layers[1].offsetSemitones == 12);  // die Note, die die Schicht spielen soll
        CHECK(vorgehoert.layers[1].overtones.empty());
        // bei einer gerechneten Schicht gibt es ihn nicht: der Haken ist weg und gilt nicht
        creator.select(1);
        CHECK(referenz->isHidden());
        CHECK(detect->isHidden());
        CHECK(gemessenText->isHidden());
        REQUIRE(creator.audition(57));
        REQUIRE(holeInstrument(InstrumentCreator::previewFile(), vorgehoert));
        CHECK(vorgehoert.layers.size() == 2);
        CHECK(vorgehoert.layers[1].name.isEmpty());  // das Instrument, wie es ist
        creator.select(0);
        CHECK_FALSE(gemessenText->isHidden());  // zurueck bei der Schicht, an der gemessen wurde
        creator.setReferenceTone(false);
        CHECK_FALSE(referenz->isChecked());
        creator.change([](Instrument& i) { i.layers.resize(1); });  // die zweite Schicht wieder weg
        creator.changeLayer([](Layer& s) { s.offsetSemitones = 0; });
        REQUIRE(creator.instrument().layers.size() == 1);
        REQUIRE(creator.layer().oscillation == Oscillation::Sample);

        // --- gespeichert und wieder geoeffnet: alles ist noch da
        const QString pfad = QDir(tmp.path()).filePath(QStringLiteral("cello.lvinst"));
        REQUIRE(creator.saveAs(pfad));
        Instrument gelesen;
        REQUIRE(loadInstrument(pfad, gelesen));
        CHECK(gelesen.layers[0] == creator.layer());
        creator.openInstrument(gelesen);
        CHECK(dateiZeile->text() == QStringLiteral("cello_a3.wav · 2.0 s · My samples"));
        CHECK(grundton->currentText() == QStringLiteral("A3"));
        CHECK(schleife->isChecked());

        // --- File..., am Ort gelassen: die Schicht nennt den Pfad; eine andere Aufnahme beginnt von vorn
        const QString andere = datei(QStringLiteral("quelle/andere.wav"), "BBBBBB");
        REQUIRE(creator.takeSampleFile(andere, false));
        CHECK(creator.layer().sample == andere);
        CHECK(creator.layer().sampleStartMs == 0.0);
        CHECK_FALSE(creator.layer().loop);
        CHECK(creator.layer().rootNote == 57);  // der Grundton bleibt, bis man ihn stellt
        CHECK(dateiZeile->text() == QStringLiteral("andere.wav · 2.0 s"));
        CHECK(QDir(tmp.path()).filePath(QStringLiteral("samples")) == ownSampleFolder());
        CHECK(QDir(ownSampleFolder()).entryList(QDir::Files).size() == 1);  // nichts dazukopiert
        // was sich nicht kopieren laesst
        CHECK_FALSE(creator.takeSampleFile(QDir(tmp.path()).filePath(QStringLiteral("fehlt.wav")), true));
        CHECK(creator.layer().sample == andere);
        // was an der vorigen Aufnahme gemessen wurde, gilt fuer diese nicht
        CHECK(gemessenText->isHidden());
        CHECK(apply->isHidden());
        CHECK_FALSE(creator.measured().found);

        // --- Detect ohne klaren Ton: Rauschen — es steht da, zu uebernehmen gibt es nichts
        const QString rausch = datei(QStringLiteral("quelle/rauschen.wav"), "CC");
        {
            std::vector<float> daten(2 * 48000);
            std::uint32_t x = 4711u;
            for (std::size_t t = 0; t < 48000; ++t)
            {
                x = x * 1664525u + 1013904223u;
                daten[2 * t] = daten[2 * t + 1] = static_cast<float>(0.8 * (static_cast<double>(x >> 8) / 8388608.0 - 1.0));
            }
            rememberSampleData(rausch, 48000, std::move(daten));
        }
        REQUIRE(creator.takeSampleFile(rausch, false));
        CHECK_FALSE(creator.measure());
        CHECK_FALSE(gemessenText->isHidden());
        CHECK(gemessenText->text() == QStringLiteral("No clear pitch found"));
        CHECK(apply->isHidden());
        CHECK_FALSE(creator.applyMeasured());
        CHECK(creator.layer().rootNote == 57);
        REQUIRE(creator.takeSampleFile(andere, false));

        // --- Record... (Stufe 11b): das Fenster „Record sample" — Save and use setzt die Aufnahme in die Schicht
        auto* recordKnopf = creator.findChild<QPushButton*>(QStringLiteral("creatorSampleRecord"));
        REQUIRE(recordKnopf != nullptr);
        CHECK_FALSE(recordKnopf->isHidden());
        CHECK(creator.recordingWindow() == nullptr);
        // ohne Engine: das Fenster oeffnet sich und sagt, dass es nicht aufnehmen kann
        REQUIRE(creator.openRecording(false));
        RecordingWindow* aufnahme = creator.recordingWindow();
        REQUIRE(aufnahme != nullptr);
        CHECK(aufnahme->findChild<QLabel*>(QStringLiteral("recordState"))->text() ==
              QStringLiteral("No audio engine — recording is not available"));
        // mit Engine: gefragt wird beim Oeffnen
        papp::AufnahmeEngine aufnahmeEngine;
        aufnahmeEngine.eingaenge = {papp::eingang(0, QStringLiteral("Default"), true)};
        creator.setEngineProvider([&aufnahmeEngine]() -> IAudioEngine* { return &aufnahmeEngine; });
        REQUIRE(creator.openRecording(false));
        CHECK(creator.recordingWindow() == aufnahme);  // dasselbe Fenster, kein zweites
        CHECK(aufnahme->findChild<QPushButton*>(QStringLiteral("recordStart"))->isEnabled());
        CHECK(aufnahme->suggestedTitle() == QStringLiteral("Recording"));
        {
            std::vector<float> ton(2 * 48000);  // eine Sekunde
            for (std::size_t t = 0; t < 48000; ++t)
                ton[2 * t] = ton[2 * t + 1] = static_cast<float>(0.5 * std::sin(2.0 * 3.14159265358979 * 220.0 * static_cast<double>(t) / 48000.0));
            aufnahme->setRecording(std::move(ton), 48000);
        }
        verlangt.clear();
        creator.changeLayer([](Layer& s) { s.sampleStartMs = 100.0; });
        CHECK(aufnahme->saveAs(QStringLiteral("Mein Ton")) == QStringLiteral("user:mein_ton"));
        CHECK(creator.layer().sample == QStringLiteral("user:mein_ton"));
        CHECK(creator.layer().sampleStartMs == 0.0);  // eine andere Aufnahme beginnt von vorn
        CHECK(QFileInfo(QDir(ownSampleFolder()).filePath(QStringLiteral("mein_ton.wav"))).size() == 44 + 4 * 48000);
        CHECK(verlangt == QStringList{QStringLiteral("user:mein_ton")});  // das Bild verlangt die neue Aufnahme
        CHECK(dateiZeile->text().startsWith(QStringLiteral("mein_ton.wav · ")));
        CHECK(dateiZeile->text().endsWith(QStringLiteral(" · My samples")));
        CHECK(gemessenText->isHidden());  // was gemessen war, galt der Aufnahme davor
        // Record... noch einmal: von vorn, mit dem naechsten freien Namen
        REQUIRE(creator.openRecording(false));
        CHECK(aufnahme->frames() == 0);
        CHECK(aufnahme->suggestedTitle() == QStringLiteral("Recording"));
        // dasselbe Sample neu aufgenommen (seit Stufe 17 ueber Save an einem geoeffneten):
        // die Schicht nennt dasselbe, die Daten werden neu verlangt
        aufnahme->edit(QStringLiteral("user:mein_ton"), std::vector<float>(2 * 48000, 0.1f), 48000);
        aufnahme->setRecording(std::vector<float>(2 * 24000, 0.25f), 48000);
        verlangt.clear();
        CHECK(aufnahme->save() == QStringLiteral("user:mein_ton"));
        CHECK(creator.layer().sample == QStringLiteral("user:mein_ton"));
        CHECK(verlangt == QStringList{QStringLiteral("user:mein_ton")});

        // --- Edit... (Stufe 17b; M1 a, M3 a, M4 a): was die Schicht spielt, im selben Fenster zuschneiden
        auto* editKnopf = creator.findChild<QPushButton*>(QStringLiteral("creatorSampleEdit"));
        REQUIRE(editKnopf != nullptr);
        CHECK(editKnopf->text() == QStringLiteral("Edit..."));
        CHECK_FALSE(editKnopf->isHidden());
        CHECK(editKnopf->isEnabled());
        CHECK(creator.editObstacle().isEmpty());
        REQUIRE(creator.openEditing(false));
        CHECK(creator.recordingWindow() == aufnahme);  // dasselbe Fenster wie bei Record...
        CHECK(aufnahme->soundRef() == QStringLiteral("user:mein_ton"));
        CHECK(aufnahme->windowTitle() == QStringLiteral("Edit sample – mein_ton"));
        CHECK(aufnahme->frames() == 96000);  // die zwei Sekunden, die der Test herausgibt
        CHECK(aufnahme->excerpt() == Excerpt{0, 96000});
        CHECK(aufnahme->findChild<QPushButton*>(QStringLiteral("recordSave"))->isEnabled());
        // Save, vorn 250 ms weg: Sample start und die Schleife ruecken mit, die Daten werden neu verlangt
        creator.changeLayer([](Layer& s) {
            s.sampleStartMs = 400.0;
            s.loop = true;
            s.loopFromMs = 600.0;
            s.loopToMs = 1200.0;
        });
        aufnahme->setExcerpt({12000, 72000});
        verlangt.clear();
        CHECK(aufnahme->save() == QStringLiteral("user:mein_ton"));
        CHECK(creator.layer().sample == QStringLiteral("user:mein_ton"));
        CHECK(creator.layer().sampleStartMs == doctest::Approx(150.0));
        CHECK(creator.layer().loop);
        CHECK(creator.layer().loopFromMs == doctest::Approx(350.0));
        CHECK(creator.layer().loopToMs == doctest::Approx(950.0));
        CHECK(verlangt == QStringList{QStringLiteral("user:mein_ton")});
        CHECK(QFileInfo(QDir(ownSampleFolder()).filePath(QStringLiteral("mein_ton.wav"))).size() == 44 + 4 * 60000);
        // Save as..., weiter vorn geschnitten als der Einsatz: er bleibt bei null; die Schicht spielt die Kopie
        REQUIRE(creator.openEditing(false));
        aufnahme->setExcerpt({24000, 96000});
        CHECK(aufnahme->suggestedTitle() == QStringLiteral("mein_ton 2"));
        CHECK(aufnahme->saveAs(aufnahme->suggestedTitle()) == QStringLiteral("user:mein_ton_2"));
        CHECK(creator.layer().sample == QStringLiteral("user:mein_ton_2"));
        CHECK(creator.layer().sampleStartMs == 0.0);
        CHECK(creator.layer().loopFromMs == 0.0);
        CHECK(creator.layer().loopToMs == doctest::Approx(450.0));
        CHECK(creator.layer().loop);
        CHECK(QFileInfo(QDir(ownSampleFolder()).filePath(QStringLiteral("mein_ton.wav"))).size() == 44 + 4 * 60000);  // unberuehrt
        CHECK(dateiZeile->text().startsWith(QStringLiteral("mein_ton_2.wav · ")));
        // die Schleife ganz weggeschnitten: sie ist aus
        REQUIRE(creator.openEditing(false));
        aufnahme->setExcerpt({48000, 96000});
        CHECK(aufnahme->save() == QStringLiteral("user:mein_ton_2"));
        CHECK_FALSE(creator.layer().loop);
        // ein Klang des Kits: schreibgeschuetzt — Save ist grau, Save as... legt ihn zu den eigenen
        creator.setSample(QStringLiteral("kit:kick"));
        REQUIRE(QFileInfo::exists(sampleFile(QStringLiteral("kit:kick"))));
        CHECK(editKnopf->isEnabled());
        REQUIRE(creator.openEditing(false));
        CHECK(aufnahme->windowTitle() == QStringLiteral("Edit sample – kick"));
        CHECK(aufnahme->origin() == RecordingWindow::Origin::Bundled);
        CHECK_FALSE(aufnahme->findChild<QPushButton*>(QStringLiteral("recordSave"))->isEnabled());
        CHECK(aufnahme->save().isEmpty());
        aufnahme->setExcerpt({0, 24000});
        CHECK(aufnahme->saveAs(QStringLiteral("Mein Kick")) == QStringLiteral("user:mein_kick"));
        CHECK(creator.layer().sample == QStringLiteral("user:mein_kick"));
        // Record... nach Edit...: wieder von vorn, ohne Sample
        REQUIRE(creator.openRecording(false));
        CHECK(aufnahme->soundRef().isEmpty());
        CHECK(aufnahme->windowTitle() == QStringLiteral("Record sample"));
        // laenger als 30 Sekunden: Edit... oeffnet es nicht und sagt, warum
        const QString lang = datei(QStringLiteral("quelle/lang.wav"), "DD");
        rememberSampleData(lang, 48000, std::vector<float>(2 * 48000 * 31, 0.1f));
        REQUIRE(creator.takeSampleFile(lang, false));
        CHECK(editKnopf->isEnabled());
        CHECK_FALSE(creator.openEditing(false));
        CHECK(creator.editObstacle() == QStringLiteral("This sample is longer than 30 s. Edit... works on samples up to 30 s."));
        // ohne Sample: grau, nichts zu oeffnen
        creator.setSample(QString());
        CHECK_FALSE(editKnopf->isEnabled());
        CHECK_FALSE(creator.openEditing(false));
        CHECK(creator.editObstacle().isEmpty());
        creator.setSample(QStringLiteral("user:mein_ton"));

        // --- ein Sample, das es nicht gibt: die Zeile sagt es, gefragt wird einmal
        verlangt.clear();
        creator.setSample(QStringLiteral("user:gibt_es_nicht"));
        CHECK(dateiZeile->text() == QStringLiteral("gibt_es_nicht (not found)"));
        CHECK(bildTitel->text() == QStringLiteral("The sample (not found)"));
        CHECK(bild->values().empty());
        CHECK_FALSE(schleife->isEnabled());
        CHECK_FALSE(detect->isEnabled());  // ohne Aufnahme nichts zu messen
        CHECK_FALSE(creator.measure());
        CHECK(creator.sampleLengthMs() == 0.0);
        schieber("creatorFineTune")->setValue(-5);  // ein Zug an einem Regler fragt nicht wieder
        CHECK(verlangt == QStringList{QStringLiteral("user:gibt_es_nicht")});

        // --- die Wahl aus S2 a wird gemerkt und laesst sich zuruecknehmen
        CHECK(sampleCopyChoice() == SampleCopy::Ask);
        setSampleCopyChoice(SampleCopy::Copy);
        CHECK(sampleCopyChoice() == SampleCopy::Copy);
        setSampleCopyChoice(SampleCopy::InPlace);
        CHECK(sampleCopyChoice() == SampleCopy::InPlace);
        setSampleCopyChoice(SampleCopy::Ask);
        CHECK(sampleCopyChoice() == SampleCopy::Ask);

        // --- zurueck zu einer gerechneten Schicht: die Zeilen gehen wieder
        const int alsSinus = welle->findData(static_cast<int>(Oscillation::Sinus));
        welle->setCurrentIndex(alsSinus);
        Q_EMIT welle->activated(alsSinus);
        CHECK(dateiZeile->isHidden());
        CHECK_FALSE(schieber("creatorVoices")->isHidden());
        CHECK(bildTitel->text() == QStringLiteral("One cycle"));
        CHECK(bild->grip(CurveImage::HandleStart) < 0.0);
        CHECK(bild->values().size() > 300);
        CHECK(recordKnopf->isHidden());
        CHECK_FALSE(creator.openRecording(false));  // Record... gibt es nur bei einer Sample-Schicht

        if (const QString ziel = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_SAMPLE_BILD"); !ziel.isEmpty())
        {
            // wie in der Skizze: eine Sample-Schicht mit Sustain loop, darunter ein Sinus
            forgetSampleData();  // fuer das Bild eine Aufnahme, die ausklingt
            InstrumentCreator gezeigt;
            QObject::connect(&gezeigt, &InstrumentCreator::sampleRequested, &gezeigt, [](const QString& nennung) {
                std::vector<float> daten(2 * 115200);  // 2,4 Sekunden, klingt aus
                for (std::size_t t = 0; t < 115200; ++t)
                    daten[2 * t] = daten[2 * t + 1] =
                        static_cast<float>(std::sin(2.0 * 3.14159265358979 * 220.0 * static_cast<double>(t) / 48000.0) *
                                           std::exp(-static_cast<double>(t) / 60000.0) * std::min(1.0, static_cast<double>(t) / 2400.0));
                rememberSampleData(nennung, 48000, std::move(daten));
            });
            Instrument cello;
            cello.title = QStringLiteral("My Cello");
            cello.art = QStringLiteral("strings");
            cello.genres = {QStringLiteral("Ambient")};
            cello.description = QStringLiteral("One recorded cello note");
            Layer& s = cello.layers[0];
            s.name = QStringLiteral("Cello");
            s.oscillation = Oscillation::Sample;
            s.sample = QStringLiteral("user:cello_a3");
            s.rootNote = 57;
            s.fineCent = 12.0;
            s.sampleStartMs = 20.0;
            s.loop = true;
            s.loopFromMs = 1100.0;
            s.loopToMs = 1850.0;
            s.hold = 1.0;
            s.releaseMs = 300.0;
            Layer koerper;
            koerper.name = QStringLiteral("Body");
            cello.layers.push_back(koerper);
            gezeigt.openInstrument(cello);
            (void)gezeigt.measure();  // damit das Ergebnis von Detect im Bild steht
            gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
            gezeigt.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
            QCoreApplication::processEvents();
            CHECK(gezeigt.grab().save(ziel));
        }
    }

    TEST_CASE("Instrument-Creator: die Zeile Signal path — Kaesten waehlen, Add, Move, Remove und ziehen")
    {
        // Stufe 16c (S118); Skizze gebilligt, Entscheid Patrik S1 a. Ohne gezeigtes Fenster.
        // `LUMIVIZ_CREATOR_PATH_BILD=<datei.png>` legt zwei Bilder ab: die Schicht aus der Skizze mit
        // gewaehltem Filter, und (mit `_8` im Namen) dieselbe mit acht Bausteinen.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        const auto schieber = [&](const char* kennung) {
            auto* s = creator.findChild<QSlider*>(QString::fromLatin1(kennung));
            REQUIRE(s != nullptr);
            return s;
        };
        const auto knopf = [&](const char* kennung) {
            auto* k = creator.findChild<QPushButton*>(QString::fromLatin1(kennung));
            REQUIRE(k != nullptr);
            return k;
        };
        SignalPath* weg = creator.signalPath();
        REQUIRE(weg != nullptr);
        weg->resize(1400, 40);  // breit genug fuer eine Zeile: die Kaesten stehen nebeneinander
        auto* titel = creator.findChild<QLabel*>(QStringLiteral("creatorPathTitle"));
        auto* kasten = creator.findChild<QLabel*>(QStringLiteral("creatorBlockTitle"));
        auto* welle = creator.findChild<QComboBox*>(QStringLiteral("creatorWaveform"));
        auto* art = creator.findChild<QComboBox*>(QStringLiteral("creatorFilterType"));
        REQUIRE(titel != nullptr);
        REQUIRE(kasten != nullptr);
        REQUIRE(welle != nullptr);
        REQUIRE(art != nullptr);
        CHECK(creator.findChild<QLabel*>(QStringLiteral("creatorPathHint")) != nullptr);  // sagt, dass man klicken und ziehen kann
        const auto namen = [&] {
            QStringList alle;
            for (const PathBox& einer : weg->boxes()) alle << einer.title;
            return alle;
        };
        const auto reihe = [&]() -> const std::vector<LayerEffectBlock>& { return creator.layer().series; };

        // --- ein neues Instrument: Source, Envelope, Level — Source ist gewaehlt und zeigt den Oscillator
        Instrument frisch;
        frisch.title = QStringLiteral("Fresh");
        creator.openInstrument(frisch);
        CHECK(namen() == QStringList{QStringLiteral("Source"), QStringLiteral("Envelope"), QStringLiteral("Level")});
        CHECK(creator.position() == InstrumentCreator::kPositionSource);
        CHECK(weg->selected() == 0);
        CHECK(titel->text() == QString::fromUtf8("Signal path — Layer 1"));
        CHECK(kasten->text() == QStringLiteral("Source"));
        CHECK(weg->boxes()[0].value == QStringLiteral("Sine"));
        CHECK(weg->boxes()[1].dashed);  // die Envelope gibt es genau einmal
        CHECK(weg->boxes()[1].value == QStringLiteral("Decay 200 ms"));
        CHECK(weg->boxes()[2].value == QStringLiteral("100 %"));
        CHECK(weg->addPossible());
        CHECK(weg->addText() == QStringLiteral("+ Add"));
        CHECK_FALSE(welle->isHidden());
        CHECK_FALSE(schieber("creatorTranspose")->isHidden());
        CHECK(schieber("creatorAttack")->isHidden());
        CHECK(schieber("creatorLevel")->isHidden());
        CHECK(knopf("creatorBlockLeft")->isHidden());  // Source laesst sich weder schieben noch entfernen
        CHECK(knopf("creatorBlockRemove")->isHidden());
        CHECK_FALSE(weg->draggable(0));
        CHECK(weg->draggable(1));
        CHECK_FALSE(weg->draggable(2));

        // --- ein Klick auf Level: nur sein Regler
        klick(*weg, weg->boxRect(2).center());
        CHECK(creator.position() == InstrumentCreator::kPositionLevel);
        CHECK(kasten->text() == QStringLiteral("Level"));
        CHECK_FALSE(schieber("creatorLevel")->isHidden());
        CHECK(welle->isHidden());
        CHECK(knopf("creatorBlockRemove")->isHidden());
        schieber("creatorLevel")->setValue(80);
        CHECK(weg->boxes()[2].value == QStringLiteral("80 %"));

        // --- ein Klick auf Envelope: Attack bis Release; sie laesst sich nicht entfernen
        klick(*weg, weg->boxRect(1).center());
        CHECK(creator.position() == 0);
        CHECK(kasten->text() == QStringLiteral("Envelope"));
        CHECK_FALSE(schieber("creatorAttack")->isHidden());
        CHECK_FALSE(schieber("creatorRelease")->isHidden());
        CHECK(schieber("creatorLevel")->isHidden());
        CHECK_FALSE(knopf("creatorBlockRemove")->isHidden());
        CHECK_FALSE(knopf("creatorBlockRemove")->isEnabled());
        CHECK_FALSE(knopf("creatorBlockLeft")->isEnabled());  // der einzige Baustein
        CHECK_FALSE(knopf("creatorBlockRight")->isEnabled());
        CHECK_FALSE(creator.removeEffectBlock());
        schieber("creatorDecay")->setValue(21);
        CHECK(weg->boxes()[1].value == QStringLiteral("Decay 210 ms"));

        // --- Add: ein Filter kommt hinter den gewaehlten und ist gewaehlt
        REQUIRE(creator.insertFilter());
        CHECK(namen() == QStringList{QStringLiteral("Source"), QStringLiteral("Envelope"), QStringLiteral("Filter"), QStringLiteral("Level")});
        CHECK(creator.position() == 1);
        CHECK(weg->selected() == 2);
        CHECK(kasten->text() == QStringLiteral("Filter"));
        CHECK(ist<LayerEnvelope>(reihe()[0]));
        CHECK(std::get<LayerFilter>(reihe()[1]) == LayerFilter{FilterArt::LowPass, 4.0, 0.0, 0.0});  // zu hoeren, nicht offen
        CHECK(weg->boxes()[2].value == QString::fromUtf8("Low-pass ×4.0"));
        CHECK_FALSE(schieber("creatorCutoff")->isHidden());
        CHECK(schieber("creatorCutoff")->value() == 40);
        CHECK(schieber("creatorAttack")->isHidden());
        schieber("creatorCutoff")->setValue(23);
        art->setCurrentIndex(art->findText(QStringLiteral("High-pass")));
        Q_EMIT art->activated(art->currentIndex());
        CHECK(std::get<LayerFilter>(reihe()[1]) == LayerFilter{FilterArt::HighPass, 2.3, 0.0, 0.0});
        CHECK(weg->boxes()[2].value == QString::fromUtf8("High-pass ×2.3"));

        // --- ← Move: der Filter rueckt vor die Envelope
        CHECK(knopf("creatorBlockLeft")->isEnabled());
        CHECK_FALSE(knopf("creatorBlockRight")->isEnabled());
        knopf("creatorBlockLeft")->click();
        CHECK(namen() == QStringList{QStringLiteral("Source"), QStringLiteral("Filter"), QStringLiteral("Envelope"), QStringLiteral("Level")});
        CHECK(creator.position() == 0);  // er bleibt gewaehlt
        CHECK_FALSE(knopf("creatorBlockLeft")->isEnabled());
        CHECK(knopf("creatorBlockRight")->isEnabled());

        // --- Add bei gewaehltem Source: vorn
        klick(*weg, weg->boxRect(0).center());
        REQUIRE(creator.insertDrive());
        CHECK(namen() == QStringList{QStringLiteral("Source"), QStringLiteral("Drive"), QStringLiteral("Filter"), QStringLiteral("Envelope"),
                                     QStringLiteral("Level")});
        CHECK(creator.position() == 0);
        CHECK(schieber("creatorDrive")->value() == 30);
        CHECK_FALSE(schieber("creatorDrive")->isHidden());
        schieber("creatorDrive")->setValue(40);
        CHECK(weg->boxes()[1].value == QStringLiteral("40 %"));
        CHECK(std::get<LayerDrive>(reihe()[0]).value == doctest::Approx(0.4));

        // --- ziehen: Drive hinter die Envelope (der Kick aus §4h) — er ist danach gewaehlt
        ziehe(*weg, weg->boxRect(1).center(), weg->boxRect(3).center());
        CHECK(namen() == QStringList{QStringLiteral("Source"), QStringLiteral("Filter"), QStringLiteral("Envelope"), QStringLiteral("Drive"),
                                     QStringLiteral("Level")});
        CHECK(creator.position() == 2);
        CHECK(ist<LayerDrive>(reihe()[2]));
        // die Envelope laesst sich auch ziehen; ein fester Kasten nicht
        ziehe(*weg, weg->boxRect(2).center(), weg->boxRect(1).center());
        CHECK(ist<LayerEnvelope>(reihe()[0]));
        CHECK(creator.position() == 0);
        const std::vector<LayerEffectBlock> vorher = reihe();
        ziehe(*weg, weg->boxRect(0).center(), weg->boxRect(2).center());
        CHECK(reihe() == vorher);
        CHECK(creator.position() == InstrumentCreator::kPositionSource);  // der Klick hat ihn nur gewaehlt
        // ein Klick ohne Zug verschiebt nichts
        klick(*weg, weg->boxRect(3).center());
        CHECK(reihe() == vorher);
        CHECK(creator.position() == 2);

        // --- Remove: der gewaehlte Baustein geht, gewaehlt ist danach sein Nachbar
        CHECK(knopf("creatorBlockRemove")->isEnabled());
        knopf("creatorBlockRemove")->click();
        CHECK(namen() == QStringList{QStringLiteral("Source"), QStringLiteral("Envelope"), QStringLiteral("Filter"), QStringLiteral("Level")});
        CHECK(creator.position() == 1);

        // --- zwei Filter: jeder hat seine Werte, die Regler stellen den gewaehlten
        REQUIRE(creator.insertFilter());
        CHECK(creator.position() == 2);
        schieber("creatorCutoff")->setValue(80);
        CHECK(std::get<LayerFilter>(reihe()[2]).partial == doctest::Approx(8.0));
        CHECK(std::get<LayerFilter>(reihe()[1]).partial == doctest::Approx(2.3));
        CHECK(std::get<LayerFilter>(reihe()[1]).art == FilterArt::HighPass);
        klick(*weg, weg->boxRect(2).center());  // der erste Filter
        CHECK(schieber("creatorCutoff")->value() == 23);
        CHECK(art->currentText() == QStringLiteral("High-pass"));
        klick(*weg, weg->boxRect(3).center());  // der zweite
        CHECK(schieber("creatorCutoff")->value() == 80);
        CHECK(art->currentText() == QStringLiteral("Low-pass"));
        // „open": der Kasten steht matt da — der Filter bleibt in der Reihe
        schieber("creatorCutoff")->setValue(0);
        CHECK(weg->boxes()[3].value == QStringLiteral("open"));
        CHECK(weg->boxes()[3].matt);
        CHECK(reihe().size() == 3);
        schieber("creatorCutoff")->setValue(80);

        // --- der Titel traegt den Namen der Schicht; Source nennt die Schwingung und den Weg der Tonhoehe
        creator.changeLayer([](Layer& s) {
            s.name = QStringLiteral("Body");
            s.pitchStartHt = 22.0;
        });
        CHECK(titel->text() == QString::fromUtf8("Signal path — Layer 1 \"Body\""));
        CHECK(weg->boxes()[0].value == QString::fromUtf8("Sine ↓ 22 st"));
        // die Saite hat keinen Filter: der Kasten sagt es
        creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::String; });
        CHECK(weg->boxes()[2].value == QStringLiteral("skipped"));
        CHECK(weg->boxes()[2].matt);
        CHECK(weg->boxes()[0].value == QString::fromUtf8("Plucked string · Classic"));  // nennt das Verfahren (Stufe 23e)
        creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sinus; });

        // --- hoechstens acht (K4 a): danach ist Add grau, und nichts kommt mehr dazu
        while (reihe().size() < static_cast<std::size_t>(kEffectBlocksMax)) REQUIRE(creator.insertDrive());
        CHECK_FALSE(creator.insertDrive());
        CHECK_FALSE(creator.insertFilter());
        CHECK(reihe().size() == 8);
        CHECK(weg->boxes().size() == 10);
        CHECK_FALSE(weg->addPossible());
        CHECK(weg->addText() == QStringLiteral("8 of 8"));
        CHECK(std::count_if(reihe().begin(), reihe().end(), ist<LayerEnvelope>) == 1);
        // in schmaler Breite bricht die Reihe um
        // ein nicht gezeigtes Widget erfaehrt von seiner Groesse erst beim Zeigen: hier von Hand
        const auto breite = [&](int b) {
            weg->resize(b, 40);
            QResizeEvent ereignis(weg->size(), QSize());
            QCoreApplication::sendEvent(weg, &ereignis);
        };
        CHECK(weg->rows() == 1);
        breite(420);
        CHECK(weg->rows() >= 2);
        CHECK(weg->boxRect(9).top() > weg->boxRect(0).top());
        breite(1400);
        // was die Zeile zeigt, ist was gespeichert wird
        Instrument gelesen;
        REQUIRE(fromJson(alsJson(creator.instrument()), gelesen));
        CHECK(gelesen.layers[0].series == reihe());

        // --- eine andere Schicht beginnt bei Source
        klick(*weg, weg->boxRect(4).center());
        CHECK(creator.position() == 3);
        REQUIRE(creator.newLayer());
        CHECK(creator.position() == InstrumentCreator::kPositionSource);
        CHECK(namen() == QStringList{QStringLiteral("Source"), QStringLiteral("Envelope"), QStringLiteral("Level")});
        CHECK(titel->text() == QString::fromUtf8("Signal path — Layer 2"));
        creator.select(0);
        CHECK(creator.position() == InstrumentCreator::kPositionSource);
        CHECK(weg->boxes().size() == 10);

        // --- ein altes Instrument oeffnet als Filter, Drive, Envelope — nur was es hat
        const Instrument* bass = findInstrument(QStringLiteral("acid_bass"));
        REQUIRE(bass != nullptr);
        creator.openInstrument(*bass);
        CHECK(namen().first() == QStringLiteral("Source"));
        CHECK(namen().contains(QStringLiteral("Filter")));
        CHECK(namen().last() == QStringLiteral("Level"));
        CHECK_FALSE(creator.changed());  // ansehen und Kaesten waehlen aendert nichts
        klick(*weg, weg->boxRect(1).center());
        CHECK_FALSE(creator.changed());

        if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CREATOR_PATH_BILD"); !ziel.isEmpty())
        {
            // wie in der Skizze: Sine, die faellt, durch High-pass, Drive und Envelope
            Instrument skizze;
            skizze.title = QStringLiteral("Sketch");
            Layer& s = skizze.layers[0];
            s.name = QStringLiteral("Body");
            s.pitchStartHt = 22.0;
            s.decayMs = 210.0;
            s.series = {LayerFilter{FilterArt::HighPass, 2.3, 0.0, 0.15}, LayerDrive{0.4}, LayerEnvelope{}};
            InstrumentCreator gezeigt;
            gezeigt.openInstrument(skizze);
            gezeigt.selectPosition(0);
            gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
            gezeigt.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
            QCoreApplication::processEvents();
            CHECK(gezeigt.grab().save(ziel));
            gezeigt.selectPosition(InstrumentCreator::kPositionSource);
            while (gezeigt.insertDrive()) {}
            QCoreApplication::processEvents();
            QFileInfo info(ziel);
            CHECK(gezeigt.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_8.") + info.suffix())));
        }
    }

    TEST_CASE("Instrument-Creator 34d: eine Kern-Schicht — Core, Body, Level, die Tafel zum Ansehen, Save as Bit fuer Bit")
    {
        // FU3 a (Patrik S175), Skizze §6a (CK1 a): der mitgelieferte Fluegel im Creator. Ohne gezeigtes Fenster.
        // `LUMIVIZ_CREATOR_CORE_BILD=<datei.png>` legt zwei Bilder ab: Core gewaehlt und (mit `_body`) Body.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Zurueck
        {
            ~Zurueck() { setOwnInstrumentFolderForTests(QString()); }
        } zurueck;

        const Instrument* gefunden = findInstrument(QStringLiteral("grand_piano"));
        REQUIRE_MESSAGE(gefunden != nullptr, "grand_piano nicht gefunden — aus dem Projekt-Root starten");
        const Instrument fluegel = *gefunden;
        REQUIRE(fluegel.layers.size() == 1);
        REQUIRE(isCoreLayer(fluegel.layers[0]));
        const lumi::core_models::ParameterTable& tafel = lumi::core_models::cores().type("hammerString")->table;

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        creator.openInstrument(fluegel);
        SignalPath* weg = creator.signalPath();
        REQUIRE(weg != nullptr);
        weg->resize(1400, 40);
        QStringList namen;
        for (const PathBox& einer : weg->boxes()) namen << einer.title;

        // --- die Zeile: Core statt Source, Body, Level; kein Envelope, + Add grau
        CHECK(namen == QStringList{QStringLiteral("Core"), QStringLiteral("Body"), QStringLiteral("Level")});
        CHECK(weg->boxes()[0].value == QStringLiteral("Hammer string"));
        CHECK(weg->boxes()[1].value == QStringLiteral("steinway_d"));
        CHECK_FALSE(weg->addPossible());
        CHECK(creator.position() == InstrumentCreator::kPositionSource);
        CHECK_FALSE(creator.insertFilter());
        CHECK_FALSE(creator.insertDrive());
        CHECK_FALSE(creator.moveEffectBlock(0, 0));
        auto* liste = creator.findChild<QListWidget*>(QStringLiteral("creatorLayers"));
        REQUIRE(liste != nullptr);
        CHECK(liste->item(0)->text().contains(QStringLiteral("Core Hammer string")));
        auto* marke = creator.findChild<QLabel*>(QStringLiteral("creatorUnmeasured"));
        REQUIRE(marke != nullptr);
        CHECK_FALSE(marke->isHidden());  // die Pedale sind offen, die Kurven aus Quellen: ungemessen (Z2 a)

        // --- Core: der Kopf, die Gruppen der Tafel, je Wert eine Zeile mit Belegkraft
        CoreView* ansicht = creator.coreView();
        REQUIRE(ansicht != nullptr);
        auto* regler = creator.findChild<QScrollArea*>(QStringLiteral("creatorLayerScroll"));
        REQUIRE(regler != nullptr);
        CHECK_FALSE(ansicht->isHidden());
        CHECK(regler->isHidden());
        CHECK(ansicht->header() == QStringLiteral("Core · Hammer string"));
        CHECK_FALSE(ansicht->unmeasuredMarker());  // sie steht einmal, neben Type (§6a 2)
        auto* stellenTitel = creator.findChild<QLabel*>(QStringLiteral("creatorBlockTitle"));
        REQUIRE(stellenTitel != nullptr);
        CHECK(stellenTitel->isHidden());  // die Ansicht traegt ihren eigenen Kopf
        auto* steife = ansicht->findChild<QLabel*>(QStringLiteral("creatorCoreValue_hammerStiffness"));
        REQUIRE(steife != nullptr);
        CAPTURE(steife->text().toStdString());
        CHECK(steife->text().contains(QStringLiteral("7961")));  // gerundet, nicht 7960.62 (HS-3 a, S187; vorher 9600)
        QStringList gruppen;
        for (const std::string& g : tafel.groups) gruppen << QString::fromStdString(g);
        CHECK(ansicht->groups() == gruppen);
        CHECK(ansicht->rows().size() == static_cast<qsizetype>(tafel.values.size()));
        CHECK(ansicht->rows().contains(QStringLiteral("Pedals / Undamped from: F6 (89) [Source]")));
        // eine Kurve als kleine Form: je Taste der Wert, wie der Kern ihn liest
        auto* abklingen = ansicht->findChild<CoreCurveImage*>(QStringLiteral("creatorCoreCurve_decay"));
        REQUIRE(abklingen != nullptr);
        const lumi::core_models::Curve& decay = fluegel.layers[0].coreValues.curve("decay");
        REQUIRE(abklingen->values().size() == static_cast<std::size_t>(tafel.noteMax - tafel.noteMin + 1));
        for (int note = tafel.noteMin; note <= tafel.noteMax; ++note)
            CHECK(abklingen->values()[static_cast<std::size_t>(note - tafel.noteMin)] ==
                  lumi::core_models::valueAtNote(decay, note, lumi::core_models::Scale::Logarithmic));
        auto* beleg = ansicht->findChild<QLabel*>(QStringLiteral("creatorCoreEvidence_decay"));
        REQUIRE(beleg != nullptr);
        CHECK(beleg->text() == CoreView::evidenceLevelTitle(decay.evidenceLevel));
        CHECK_FALSE(beleg->toolTip().isEmpty());  // die Herkunft
        // einklappen: die Zeilen bleiben gezaehlt, ihre Widgets sind weg
        ansicht->setGroupClosed(QStringLiteral("Hammer"), true);
        CHECK(ansicht->groupClosed(QStringLiteral("Hammer")));
        CHECK(ansicht->findChild<QLabel*>(QStringLiteral("creatorCoreValue_hammerMass")) == nullptr);
        CHECK(ansicht->findChild<QLabel*>(QStringLiteral("creatorCoreValue_decay")) != nullptr);
        ansicht->setGroupClosed(QStringLiteral("Hammer"), false);
        CHECK(ansicht->findChild<QLabel*>(QStringLiteral("creatorCoreValue_hammerMass")) != nullptr);

        // --- Body: ein Klick auf den Kasten; Level zeigt die Regler wie jede Schicht
        klick(*weg, weg->boxRect(1).center());
        CHECK(creator.position() == InstrumentCreator::kPositionBody);
        CHECK(ansicht->header() == QStringLiteral("Body"));
        CHECK(ansicht->rows() == QStringList{QStringLiteral("Body: lib:steinway_d")});
        klick(*weg, weg->boxRect(2).center());
        CHECK(creator.position() == InstrumentCreator::kPositionLevel);
        CHECK(ansicht->isHidden());
        CHECK_FALSE(regler->isHidden());
        klick(*weg, weg->boxRect(0).center());
        CHECK(creator.position() == InstrumentCreator::kPositionSource);
        CHECK_FALSE(creator.changed());  // ansehen aendert nichts

        // --- Save as: die Kopie traegt Kern, Werte und Koerper Bit fuer Bit, und klingt gleich
        REQUIRE(creator.saveAsOwn(QStringLiteral("Mein Fluegel")));
        QFile kopie(creator.file());
        REQUIRE(kopie.open(QIODevice::ReadOnly));
        const QJsonObject kopieJson = QJsonDocument::fromJson(kopie.readAll()).object();
        QFile vorlage(QStringLiteral("asset/loop/instruments/grand_piano.lvinst"));
        REQUIRE(vorlage.open(QIODevice::ReadOnly));
        const QJsonObject vorlageJson = QJsonDocument::fromJson(vorlage.readAll()).object();
        CHECK(kopieJson.value(QStringLiteral("layers")) == vorlageJson.value(QStringLiteral("layers")));
        CHECK(kopieJson.value(QStringLiteral("keyboard")) == vorlageJson.value(QStringLiteral("keyboard")));
        Instrument gelesen;
        REQUIRE(loadInstrument(creator.file(), gelesen));
        CHECK(gelesen.layers == fluegel.layers);
        CHECK(gelesen.keyboard == fluegel.keyboard);
        CHECK(gelesen.loudness == fluegel.loudness);
        CHECK(renderTone(gelesen, 60, 300.0, 48000).data == renderTone(fluegel, 60, 300.0, 48000).data);

        if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_BILD"); !ziel.isEmpty())
        {
            InstrumentCreator gezeigt;
            gezeigt.openInstrument(fluegel);
            gezeigt.resize(1500, 900);
            gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
            gezeigt.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
            QCoreApplication::processEvents();
            CHECK(gezeigt.grab().save(ziel));
            gezeigt.selectPosition(InstrumentCreator::kPositionBody);
            QCoreApplication::processEvents();
            QFileInfo info(ziel);
            CHECK(gezeigt.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_body.") + info.suffix())));
        }
    }

    TEST_CASE("Instrument-Creator 34g: das Vibraphon (Kern bar) — Core und Level ohne Body, Wahl und Haken, Umfang C3 bis F6, Save as")
    {
        // KS1 a (der Umfang des Instruments), CK1 a (Body nur, wo der Koerper ausserhalb des Kerns liegt — der Stab rechnet
        // seinen Partner selbst, IK2-10 a). `LUMIVIZ_CREATOR_CORE_BILD=<datei.png>` legt dazu ein Bild mit `_bar` ab.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Zurueck
        {
            ~Zurueck() { setOwnInstrumentFolderForTests(QString()); }
        } zurueck;

        const Instrument* gefunden = findInstrument(QStringLiteral("vibraphone"));
        REQUIRE_MESSAGE(gefunden != nullptr, "vibraphone nicht gefunden — aus dem Projekt-Root starten");
        const Instrument vib = *gefunden;
        REQUIRE(isCoreLayer(vib.layers[0]));
        CHECK(vib.layers[0].coreName == QStringLiteral("bar"));

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        creator.openInstrument(vib);
        SignalPath* weg = creator.signalPath();
        REQUIRE(weg != nullptr);
        weg->resize(1400, 40);
        QStringList namen;
        for (const PathBox& einer : weg->boxes()) namen << einer.title;
        CHECK(namen == QStringList{QStringLiteral("Core"), QStringLiteral("Level")});
        auto* marke = creator.findChild<QLabel*>(QStringLiteral("creatorUnmeasured"));
        REQUIRE(marke != nullptr);
        CHECK_FALSE(marke->isHidden());  // Z2 a: ungemessen
        // Level ist der zweite Kasten; Body gibt es nicht
        klick(*weg, weg->boxRect(1).center());
        CHECK(creator.position() == InstrumentCreator::kPositionLevel);
        creator.selectPosition(InstrumentCreator::kPositionBody);  // gibt es nicht: zurueck auf Source
        CHECK(creator.position() == InstrumentCreator::kPositionSource);
        klick(*weg, weg->boxRect(1).center());
        klick(*weg, weg->boxRect(0).center());
        CHECK(creator.position() == InstrumentCreator::kPositionSource);

        // die Tafel: Gruppen, Wahl, Haken, Ganzzahl mit Taste, Kurven ueber den Umfang des Instruments
        CoreView* ansicht = creator.coreView();
        REQUIRE(ansicht != nullptr);
        const lumi::core_models::ParameterTable& tafel = lumi::core_models::cores().type("bar")->table;
        QStringList gruppen;
        for (const std::string& g : tafel.groups) gruppen << QString::fromStdString(g);
        CHECK(ansicht->groups() == gruppen);
        CHECK(ansicht->rows().size() == static_cast<qsizetype>(tafel.values.size()));
        CHECK(ansicht->rows().contains(QStringLiteral("Partner / Partner: closedTube [Open]")));
        CHECK(ansicht->rows().contains(QStringLiteral("Motor / Motor: on [Open]")));
        CHECK(ansicht->rows().contains(QStringLiteral("Bow / Bowed from key: D#4 (63) [Computed]")));
        auto* t60 = ansicht->findChild<CoreCurveImage*>(QStringLiteral("creatorCoreCurve_t60"));
        REQUIRE(t60 != nullptr);
        CHECK(t60->values().size() == static_cast<std::size_t>(89 - 48 + 1));
        CHECK_FALSE(creator.changed());

        // Save as: Bit fuer Bit, klingt gleich
        REQUIRE(creator.saveAsOwn(QStringLiteral("Mein Vibraphon")));
        QFile kopie(creator.file());
        REQUIRE(kopie.open(QIODevice::ReadOnly));
        const QJsonObject kopieJson = QJsonDocument::fromJson(kopie.readAll()).object();
        QFile vorlage(QStringLiteral("asset/loop/instruments/vibraphone.lvinst"));
        REQUIRE(vorlage.open(QIODevice::ReadOnly));
        const QJsonObject vorlageJson = QJsonDocument::fromJson(vorlage.readAll()).object();
        CHECK(kopieJson.value(QStringLiteral("layers")) == vorlageJson.value(QStringLiteral("layers")));
        CHECK(kopieJson.value(QStringLiteral("keyboard")) == vorlageJson.value(QStringLiteral("keyboard")));
        Instrument gelesen;
        REQUIRE(loadInstrument(creator.file(), gelesen));
        CHECK(gelesen.layers == vib.layers);
        CHECK(renderTone(gelesen, 69, 300.0, 48000).data == renderTone(vib, 69, 300.0, 48000).data);

        if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_BILD"); !ziel.isEmpty())
        {
            InstrumentCreator gezeigt;
            gezeigt.openInstrument(vib);
            gezeigt.resize(1500, 900);
            gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
            gezeigt.show();
            QCoreApplication::processEvents();
            QFileInfo info(ziel);
            CHECK(gezeigt.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_bar.") + info.suffix())));
        }
    }

    TEST_CASE("Instrument-Creator 34i-6: Upright und CP-70 (Kern hammerString) — Core, Body, Level, Umfang aus der Tafel, Save as")
    {
        // KL4 a: der Umfang in der Tafel (Gruppe Keys), die Kurven der Ansicht ueber den Umfang des Instruments; KL4-1 a:
        // gespeichert Bit fuer Bit. `LUMIVIZ_CREATOR_CORE_BILD=<datei.png>` legt dazu ein Bild mit `_upright` ab.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Zurueck
        {
            ~Zurueck() { setOwnInstrumentFolderForTests(QString()); }
        } zurueck;

        const lumi::core_models::ParameterTable& tafel = lumi::core_models::cores().type("hammerString")->table;
        for (const auto& [name, tiefste, zahl] : {std::tuple{QStringLiteral("upright_piano"), QStringLiteral("Keys / Lowest key: A0 (21) [Open]"), 88},
                                                  std::tuple{QStringLiteral("electric_grand_piano"), QStringLiteral("Keys / Lowest key: E1 (28) [Open]"), 73}})
        {
            const std::string fall = name.toStdString();
            CAPTURE(fall);
            const Instrument* gefunden = findInstrument(name);
            REQUIRE_MESSAGE(gefunden != nullptr, "nicht gefunden — aus dem Projekt-Root starten");
            const Instrument inst = *gefunden;
            REQUIRE(isCoreLayer(inst.layers[0]));
            CHECK(inst.layers[0].coreName == QStringLiteral("hammerString"));

            InstrumentCreator creator;  // nicht gezeigt: kein Fenster
            creator.openInstrument(inst);
            SignalPath* weg = creator.signalPath();
            REQUIRE(weg != nullptr);
            weg->resize(1400, 40);
            QStringList namen;
            for (const PathBox& einer : weg->boxes()) namen << einer.title;
            CHECK(namen == QStringList{QStringLiteral("Core"), QStringLiteral("Body"), QStringLiteral("Level")});
            auto* marke = creator.findChild<QLabel*>(QStringLiteral("creatorUnmeasured"));
            REQUIRE(marke != nullptr);
            CHECK_FALSE(marke->isHidden());  // Z2 a: ungemessen

            CoreView* ansicht = creator.coreView();
            REQUIRE(ansicht != nullptr);
            QStringList gruppen;
            for (const std::string& g : tafel.groups) gruppen << QString::fromStdString(g);
            CHECK(ansicht->groups() == gruppen);
            CHECK(ansicht->rows().contains(tiefste));
            auto* b = ansicht->findChild<CoreCurveImage*>(QStringLiteral("creatorCoreCurve_inharmonicity"));
            REQUIRE(b != nullptr);
            CHECK(b->values().size() == static_cast<std::size_t>(zahl));
            CHECK_FALSE(creator.changed());

            REQUIRE(creator.saveAsOwn(QStringLiteral("Mein ") + inst.title));
            QFile kopie(creator.file());
            REQUIRE(kopie.open(QIODevice::ReadOnly));
            const QJsonObject kopieJson = QJsonDocument::fromJson(kopie.readAll()).object();
            QFile vorlage(QStringLiteral("asset/loop/instruments/") + name + QStringLiteral(".lvinst"));
            REQUIRE(vorlage.open(QIODevice::ReadOnly));
            const QJsonObject vorlageJson = QJsonDocument::fromJson(vorlage.readAll()).object();
            CHECK(kopieJson.value(QStringLiteral("layers")) == vorlageJson.value(QStringLiteral("layers")));
            CHECK(kopieJson.value(QStringLiteral("keyboard")) == vorlageJson.value(QStringLiteral("keyboard")));
            Instrument gelesen;
            REQUIRE(loadInstrument(creator.file(), gelesen));
            CHECK(gelesen.layers == inst.layers);
            CHECK(renderTone(gelesen, 60, 300.0, 48000).data == renderTone(inst, 60, 300.0, 48000).data);

            if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_BILD"); !ziel.isEmpty() && name == QStringLiteral("upright_piano"))
            {
                InstrumentCreator gezeigt;
                gezeigt.openInstrument(inst);
                gezeigt.resize(1500, 900);
                gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
                gezeigt.show();
                QCoreApplication::processEvents();
                QFileInfo info(ziel);
                CHECK(gezeigt.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_upright.") + info.suffix())));
            }
        }
    }

    TEST_CASE("Instrument-Creator 34j-9: das Akkordeon (Kern freeReed) — Core und Level, die Choere als Listen, die gestimmten Kurven, Save as")
    {
        // Die Choere (Musette, zwei Eintraege) und die Bass-Seite (8′ + 4′, ZV6 a) stehen als Listen in der Tafel, die
        // gestimmten Werte (Stimmer, ZV8 a, ZV10 a, ZV13 a) als Kurven ueber den Umfang F1–A6. `LUMIVIZ_CREATOR_CORE_BILD=<datei.png>`
        // legt dazu ein Bild mit `_accordion` ab (die Gruppen Ranks und Tunable aufgeklappt).
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Zurueck
        {
            ~Zurueck() { setOwnInstrumentFolderForTests(QString()); }
        } zurueck;

        const Instrument* gefunden = findInstrument(QStringLiteral("accordion"));
        REQUIRE_MESSAGE(gefunden != nullptr, "accordion nicht gefunden — aus dem Projekt-Root starten");
        const Instrument akk = *gefunden;
        REQUIRE(isCoreLayer(akk.layers[0]));
        CHECK(akk.layers[0].coreName == QStringLiteral("freeReed"));

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        creator.openInstrument(akk);
        SignalPath* weg = creator.signalPath();
        REQUIRE(weg != nullptr);
        weg->resize(1400, 40);
        QStringList namen;
        for (const PathBox& einer : weg->boxes()) namen << einer.title;
        CHECK(namen == QStringList{QStringLiteral("Core"), QStringLiteral("Level")});  // die Zunge rechnet Kanzelle und Gehaeuse selbst (CK1 a)
        auto* marke = creator.findChild<QLabel*>(QStringLiteral("creatorUnmeasured"));
        REQUIRE(marke != nullptr);
        CHECK_FALSE(marke->isHidden());  // Z2 a: ungemessen

        CoreView* ansicht = creator.coreView();
        REQUIRE(ansicht != nullptr);
        const lumi::core_models::ParameterTable& tafel = lumi::core_models::cores().type("freeReed")->table;
        QStringList gruppen;
        for (const std::string& g : tafel.groups) gruppen << QString::fromStdString(g);
        CHECK(ansicht->groups() == gruppen);
        CHECK(ansicht->rows().size() == static_cast<qsizetype>(tafel.values.size()));
        const auto zeileVon = [&](const char* name) {
            for (const lumi::core_models::ParameterSpec& a : tafel.values)
                if (a.name == name)
                {
                    const QString kopf = QString::fromStdString(a.group) + QStringLiteral(" / ") + QString::fromStdString(a.title) + QStringLiteral(": ");
                    for (const QString& z : ansicht->rows())
                        if (z.startsWith(kopf)) return z;
                }
            return QString();
        };
        // Musette: zwei Choere 8′ gegeneinander verstimmt (Hergert); die Bass-Seite 8′ + 4′ (ZV6 a)
        CHECK(zeileVon("ranks") == QStringLiteral("Ranks / Ranks: 2 entries [Source]"));
        CHECK(zeileVon("bassRanks") == QStringLiteral("Bass ranks / Bass ranks: 2 entries [Computed]"));
        CHECK(zeileVon("noteMin").contains(QStringLiteral("F1 (29)")));
        CHECK(zeileVon("noteMax").contains(QStringLiteral("A6 (93)")));
        CHECK(zeileVon("bassBelow").contains(QStringLiteral("F3 (53)")));
        // die gestimmten Werte (Gruppe Tunable): je Taste des Umfangs ein Wert, keiner fehlt. Unter der Dynamik einer Taste
        // ist die Staerke einer Stufe 0 (ZV10 a) — beim Akkordeon bei −18 und −20 dB an jeder Taste, bei −16 dB an 55 von 65
        // (werte/zunge_ic.txt); nicht nur 0 muessen die Stufe −2 dB, der Nachklang und die Grenze des Bends sein
        int gestimmt = 0;
        for (const lumi::core_models::ParameterSpec& a : tafel.values)
        {
            if (a.group != "Tunable") continue;
            CAPTURE(a.name);
            auto* bild = ansicht->findChild<CoreCurveImage*>(QStringLiteral("creatorCoreCurve_") + QString::fromStdString(a.name));
            REQUIRE(bild != nullptr);
            CHECK(bild->values().size() == static_cast<std::size_t>(93 - 29 + 1));
            CHECK_FALSE(zeileVon(a.name.c_str()).contains(QStringLiteral("missing")));
            if (a.name == "strengthAtLevel2" || a.name == "releaseTime" || a.name == "bendLimitCent" || a.name == "dynamicRange")
                CHECK(std::any_of(bild->values().begin(), bild->values().end(), [](double w) { return w != 0.0; }));
            ++gestimmt;
        }
        MESSAGE(gestimmt << " gestimmte Kurven in der Ansicht");
        CHECK(gestimmt == 22);  // f₀, sieben Stufen des Bends und die Grenze in Oeffnung und Cent (ZV8 a), zehn Stufen (ZV10 a),
                                // Dynamik (BD3 a, S272), Nachklang (ZV13 a)
        CHECK_FALSE(creator.changed());

        // Save as: Bit fuer Bit, klingt gleich
        REQUIRE(creator.saveAsOwn(QStringLiteral("Mein Akkordeon")));
        QFile kopie(creator.file());
        REQUIRE(kopie.open(QIODevice::ReadOnly));
        const QJsonObject kopieJson = QJsonDocument::fromJson(kopie.readAll()).object();
        QFile vorlage(QStringLiteral("asset/loop/instruments/accordion.lvinst"));
        REQUIRE(vorlage.open(QIODevice::ReadOnly));
        const QJsonObject vorlageJson = QJsonDocument::fromJson(vorlage.readAll()).object();
        CHECK(kopieJson.value(QStringLiteral("layers")) == vorlageJson.value(QStringLiteral("layers")));
        CHECK(kopieJson.value(QStringLiteral("keyboard")) == vorlageJson.value(QStringLiteral("keyboard")));
        Instrument gelesen;
        REQUIRE(loadInstrument(creator.file(), gelesen));
        CHECK(gelesen.layers == akk.layers);
        for (const int note : {41, 69})  // Bass-Seite und Diskant
            CHECK(renderTone(gelesen, note, 300.0, 48000).data == renderTone(akk, note, 300.0, 48000).data);

        if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_BILD"); !ziel.isEmpty())
        {
            InstrumentCreator gezeigt;
            gezeigt.openInstrument(akk);
            gezeigt.resize(1500, 1100);
            gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
            gezeigt.show();
            QCoreApplication::processEvents();
            QFileInfo info(ziel);
            CHECK(gezeigt.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_accordion.") + info.suffix())));
        }
    }

    TEST_CASE("Instrument-Creator 34m-10: die Posaune (Kern lipReed) — Core und Level, Tasten und Daempfer als Listen, die gestimmten Kurven, Save as")
    {
        // AL1 a (S273): der Creator-Fall der Klasse 7 an der Posaune (das Alphorn folgt nach LR11-1 a). Die spielbaren Tasten
        // (34 und 41–74, LR17 a) und die drei Daempfer stehen als Listen in der Tafel, der Kopf nennt die Zahl der spielbaren
        // (NT1 a), die Klaviatur schweigt in der Luecke. `LUMIVIZ_CREATOR_CORE_BILD=<datei.png>` legt ein Bild mit `_trombone` ab.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Zurueck
        {
            ~Zurueck() { setOwnInstrumentFolderForTests(QString()); }
        } zurueck;

        const Instrument* gefunden = findInstrument(QStringLiteral("trombone"));
        REQUIRE_MESSAGE(gefunden != nullptr, "trombone nicht gefunden — aus dem Projekt-Root starten");
        const Instrument pos = *gefunden;
        REQUIRE(isCoreLayer(pos.layers[0]));
        CHECK(pos.layers[0].coreName == QStringLiteral("lipReed"));

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        creator.openInstrument(pos);
        SignalPath* weg = creator.signalPath();
        REQUIRE(weg != nullptr);
        weg->resize(1400, 40);
        QStringList namen;
        for (const PathBox& einer : weg->boxes()) namen << einer.title;
        CHECK(namen == QStringList{QStringLiteral("Core"), QStringLiteral("Level")});  // Bohrung und Abstrahlung rechnet der Kern (CK1 a)

        CoreView* ansicht = creator.coreView();
        REQUIRE(ansicht != nullptr);
        CHECK(ansicht->subtitle() == QStringLiteral("Core lipReed · keys A#1 (34) to D5 (74) · 35 playable keys"));
        const lumi::core_models::ParameterTable& tafel = lumi::core_models::cores().type("lipReed")->table;
        QStringList gruppen;
        for (const std::string& g : tafel.groups) gruppen << QString::fromStdString(g);
        // 34m-10h-4 (XB2 a): die Gruppe zum Stellen steht oben, die uebrigen sind zuerst zu
        gruppen.move(gruppen.indexOf(QStringLiteral("Bound notes")), 0);
        CHECK(ansicht->groups() == gruppen);
        for (const QString& g : gruppen)
        {
            CHECK(ansicht->groupClosed(g) == (g != QStringLiteral("Bound notes")));
            ansicht->setGroupClosed(g, false);
        }
        CHECK(ansicht->rows().size() == static_cast<qsizetype>(tafel.values.size()));
        const auto zeileVon = [&](const char* name) {
            for (const lumi::core_models::ParameterSpec& a : tafel.values)
                if (a.name == name)
                {
                    const QString kopf = QString::fromStdString(a.group) + QStringLiteral(" / ") + QString::fromStdString(a.title) + QStringLiteral(": ");
                    for (const QString& z : ansicht->rows())
                        if (z.startsWith(kopf)) return z;
                }
            return QString();
        };
        CHECK(zeileVon("keys").contains(QStringLiteral("35 entries")));
        CHECK(zeileVon("mutes").contains(QStringLiteral("3 entries")));
        CHECK(zeileVon("noteMin").contains(QStringLiteral("A#1 (34)")));
        CHECK(zeileVon("noteMax").contains(QStringLiteral("D5 (74)")));
        // die gestimmten Werte (Gruppe Tunable): je Taste des Umfangs ein Wert, keiner fehlt
        int gestimmt = 0;
        for (const lumi::core_models::ParameterSpec& a : tafel.values)
        {
            if (!a.tuned) continue;
            CAPTURE(a.name);
            auto* bild = ansicht->findChild<CoreCurveImage*>(QStringLiteral("creatorCoreCurve_") + QString::fromStdString(a.name));
            REQUIRE(bild != nullptr);
            CHECK_FALSE(bild->values().empty());
            CHECK_FALSE(zeileVon(a.name.c_str()).contains(QStringLiteral("missing")));
            ++gestimmt;
        }
        MESSAGE(gestimmt << " gestimmte Kurven in der Ansicht");
        // Lippe pp / mf / ff, Zug, Schwelle, Ende, Oeffnung pp / mf / ff, Nachklang, zehn Stufen, Dynamik, Anteil der Lippe (ST1-2 a)
        CHECK(gestimmt == 22);
        CHECK_FALSE(creator.changed());

        // Save as: Bit fuer Bit, klingt gleich
        REQUIRE(creator.saveAsOwn(QStringLiteral("Meine Posaune")));
        QFile kopie(creator.file());
        REQUIRE(kopie.open(QIODevice::ReadOnly));
        const QJsonObject kopieJson = QJsonDocument::fromJson(kopie.readAll()).object();
        QFile vorlage(QStringLiteral("asset/loop/instruments/trombone.lvinst"));
        REQUIRE(vorlage.open(QIODevice::ReadOnly));
        const QJsonObject vorlageJson = QJsonDocument::fromJson(vorlage.readAll()).object();
        CHECK(kopieJson.value(QStringLiteral("layers")) == vorlageJson.value(QStringLiteral("layers")));
        Instrument gelesen;
        REQUIRE(loadInstrument(creator.file(), gelesen));
        CHECK(gelesen.layers == pos.layers);
        CHECK(renderTone(gelesen, 58, 300.0, 48000).data == renderTone(pos, 58, 300.0, 48000).data);

        if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_BILD"); !ziel.isEmpty())
        {
            InstrumentCreator gezeigt;
            gezeigt.openInstrument(pos);
            gezeigt.resize(1500, 1100);
            gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
            gezeigt.show();
            QCoreApplication::processEvents();
            QFileInfo info(ziel);
            CHECK(gezeigt.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_trombone.") + info.suffix())));
        }
    }

    TEST_CASE("Instrument-Creator 34k-10: die Laute (Kern pluckedString) — der Saitensatz als Liste, die gestimmte Tafel, Save as")
    {
        // Der Saitensatz (acht Choere, sieben doppelt: 15 Saiten) steht als Liste `stringSet` in der Tafel, die gestimmte
        // Tafel des Umlauf-Filters (UT1 a) als Liste `loopFilterTable` mit einem Eintrag je Chor und Saite (die Saiten eines
        // Einklangs teilen ihn: 11). Die Zeile Tuning zeigt den Satz des Kerns (8f-3, gebilligte Skizze; geprueft in
        // test_LoopZupfKern). `LUMIVIZ_CREATOR_CORE_BILD=<datei.png>` legt dazu ein Bild mit `_lute` ab.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Zurueck
        {
            ~Zurueck() { setOwnInstrumentFolderForTests(QString()); }
        } zurueck;

        const Instrument* gefunden = findInstrument(QStringLiteral("lute"));
        REQUIRE_MESSAGE(gefunden != nullptr, "lute nicht gefunden — aus dem Projekt-Root starten");
        const Instrument laute = *gefunden;
        REQUIRE(isCoreLayer(laute.layers[0]));
        CHECK(laute.layers[0].coreName == QStringLiteral("pluckedString"));
        CHECK(laute.layers[0].bodyRef == QStringLiteral("lib:lute"));
        CHECK(laute.strings.openNote == std::vector<int>{38, 41, 43, 48, 53, 57, 62, 67});  // der Satz des Kerns (34k-8e)

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        creator.openInstrument(laute);
        auto* marke = creator.findChild<QLabel*>(QStringLiteral("creatorUnmeasured"));
        REQUIRE(marke != nullptr);
        CHECK_FALSE(marke->isHidden());  // ungemessen

        CoreView* ansicht = creator.coreView();
        REQUIRE(ansicht != nullptr);
        const lumi::core_models::ParameterTable& tafel = lumi::core_models::cores().type("pluckedString")->table;
        QStringList gruppen;
        for (const std::string& g : tafel.groups) gruppen << QString::fromStdString(g);
        CHECK(ansicht->groups() == gruppen);
        CHECK(ansicht->rows().size() == static_cast<qsizetype>(tafel.values.size()));
        const auto zeileVon = [&](const char* name) {
            for (const lumi::core_models::ParameterSpec& a : tafel.values)
                if (a.name == name)
                {
                    const QString kopf = QString::fromStdString(a.group) + QStringLiteral(" / ") + QString::fromStdString(a.title) + QStringLiteral(": ");
                    for (const QString& z : ansicht->rows())
                        if (z.startsWith(kopf)) return z;
                }
            return QString();
        };
        MESSAGE(zeileVon("stringSet").toStdString() << " | " << zeileVon("loopFilterTable").toStdString());
        CHECK(zeileVon("stringSet").contains(QStringLiteral("15 entries")));
        CHECK(zeileVon("loopFilterTable").contains(QStringLiteral("11 entries")));
        CHECK_FALSE(zeileVon("loopFilterTable").contains(QStringLiteral("missing")));
        CHECK(zeileVon("noteMin").contains(QStringLiteral("D2 (38)")));
        CHECK(zeileVon("noteMax").contains(QStringLiteral("G5 (79)")));
        CHECK_FALSE(creator.changed());

        // Save as: Bit fuer Bit, klingt gleich
        REQUIRE(creator.saveAsOwn(QStringLiteral("Meine Laute")));
        QFile kopie(creator.file());
        REQUIRE(kopie.open(QIODevice::ReadOnly));
        const QJsonObject kopieJson = QJsonDocument::fromJson(kopie.readAll()).object();
        QFile vorlage(QStringLiteral("asset/loop/instruments/lute.lvinst"));
        REQUIRE(vorlage.open(QIODevice::ReadOnly));
        const QJsonObject vorlageJson = QJsonDocument::fromJson(vorlage.readAll()).object();
        CHECK(kopieJson.value(QStringLiteral("layers")) == vorlageJson.value(QStringLiteral("layers")));
        CHECK(kopieJson.value(QStringLiteral("strings")) == vorlageJson.value(QStringLiteral("strings")));
        Instrument gelesen;
        REQUIRE(loadInstrument(creator.file(), gelesen));
        CHECK(gelesen.layers == laute.layers);
        CHECK(gelesen.strings == laute.strings);
        for (const int note : {45, 64})
            CHECK(renderTone(gelesen, note, 300.0, 48000).data == renderTone(laute, note, 300.0, 48000).data);

        if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_BILD"); !ziel.isEmpty())
        {
            InstrumentCreator gezeigt;
            gezeigt.openInstrument(laute);
            gezeigt.resize(1500, 1100);
            gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
            gezeigt.show();
            QCoreApplication::processEvents();
            QFileInfo info(ziel);
            CHECK(gezeigt.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_lute.") + info.suffix())));
        }
    }

    TEST_CASE("Instrument-Editor: Edit instrument oeffnet den Creator — gespeichert nennt die Basis seine Datei")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());

        InstrumentEditor editor;  // nicht gezeigt: kein Fenster
        Loop loop = probe();
        QStringList gemeldet;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
            gemeldet << was;
            loop = neu;
            editor.setLoop(loop);
        });
        int gespeichert = 0;
        QObject::connect(&editor, &InstrumentEditor::instrumentSaved, &editor, [&] { ++gespeichert; });
        QStringList toene;
        // der Creator spielt seit Stufe 24d mit Noten an (Play as)
        QObject::connect(&editor, &InstrumentEditor::instrumentPreviewRequested, &editor,
                         [&](const QString& nennung, const Pattern& noten, int) {
                             toene << QStringLiteral("%1 %2").arg(noten.notes.front().height).arg(nennung);
                         });

        CHECK_FALSE(editor.openCreator(false));  // noch keine Basis
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        CHECK(editor.creator() == nullptr);
        REQUIRE(editor.openCreator(false));
        InstrumentCreator* creator = editor.creator();
        REQUIRE(creator != nullptr);
        CHECK(creator->instrument() == *findInstrument(QStringLiteral("piano")));

        // der Creator speichert eine eigene Datei: die Basis nennt sie jetzt
        creator->change([](Instrument& i) { i.title = QStringLiteral("My piano"); });
        const QString pfad = ordner.filePath(QStringLiteral("my_piano.lvinst"));
        REQUIRE(creator->saveAs(pfad));
        CHECK(gemeldet == QStringList{QStringLiteral("Change instrument")});
        CHECK(loop.pattern[0].instrument == pfad);
        CHECK(gespeichert == 1);
        // die Zeile nennt das Instrument als Text (seit 14c keine Dropdown-Liste mehr)
        auto* auswahl = editor.findChild<QLabel*>(QStringLiteral("instrumentSound"));
        REQUIRE(auswahl != nullptr);
        CHECK(auswahl->text() == QStringLiteral("My piano (my_piano.lvinst)"));
        CHECK(QDir::fromNativeSeparators(auswahl->toolTip()) == pfad);

        // noch einmal Save in dieselbe Datei: am Loop aendert sich nichts, gemeldet wird es trotzdem
        creator->changeLayer([](Layer& s) { s.hold = 0.3; });
        REQUIRE(creator->save());
        CHECK(gemeldet.size() == 1);
        CHECK(gespeichert == 2);

        // der Ton des Creators geht weiter
        REQUIRE(creator->audition(64));
        CHECK(toene == QStringList{QStringLiteral("64 ") + InstrumentCreator::previewFile()});

        // Edit instrument noch einmal: jetzt mit der eigenen Datei
        REQUIRE(editor.openCreator(false));
        CHECK(creator->file() == pfad);
        CHECK(creator->layer().hold == doctest::Approx(0.3));

        // ein Instrument, das es nicht gibt, laesst sich nicht bearbeiten
        editor.setInstrument(QStringLiteral("tuba"));
        CHECK_FALSE(editor.openCreator(false));
        QFile::remove(InstrumentCreator::previewFile());

        // `LUMIVIZ_INSTRUMENT_CREATOR_BILD=<datei.png>` legt ein Bild des Creators ab
        if (const QString bild = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_CREATOR_BILD"); !bild.isEmpty())
        {
            // drei Schichten, die dritte stumm: so sieht man Liste, Haken und beide Kurven
            InstrumentCreator gezeigt;
            gezeigt.openInstrument(*findInstrument(QStringLiteral("house_piano")));
            gezeigt.changeLayer([](Layer& s) { s.name = QStringLiteral("Body"); });
            (void)gezeigt.layersFrom(*findInstrument(QStringLiteral("strings")));
            gezeigt.changeLayer([](Layer& s) {
                s.name = QStringLiteral("Shimmer");
                s.loudness = 0.35;
                s.offsetSemitones = 12;
                s.onsetMs = 60.0;
            });
            (void)gezeigt.layersFrom(*findInstrument(QStringLiteral("guitar")));
            gezeigt.changeLayer([](Layer& s) { s.an = false; });
            gezeigt.select(1);
            gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
            gezeigt.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
            QCoreApplication::processEvents();
            CHECK(gezeigt.grab().save(bild));
            // ein zweites Bild (mit `_level` im Namen): der Kasten Level mit dem Regler Pan (Stufe 18)
            gezeigt.changeLayer([](Layer& s) { s.pan = -0.2; });
            gezeigt.selectPosition(InstrumentCreator::kPositionLevel);
            QCoreApplication::processEvents();
            const QFileInfo ort(bild);
            CHECK(gezeigt.grab().save(ort.dir().filePath(ort.completeBaseName() + QStringLiteral("_level.") + ort.suffix())));
        }
    }

    TEST_CASE("Instrument-Creator 34h-6: die Snare des Kerns membrane — Core und Level, ungemessen, die Felle als Liste, Save as")
    {
        // wie der Fall mit dem Vibraphon (34g): ein Kern ohne Kurven (ein Ton fuer das ganze Instrument, §6a 5), der Koerper
        // im Kern (kein Body, IK2-10 a), die Felle als Liste („2 entries“, bearbeitet mit 31g). `LUMIVIZ_CREATOR_CORE_BILD`
        // legt dazu ein Bild mit `_membrane` ab.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Zurueck
        {
            ~Zurueck() { setOwnInstrumentFolderForTests(QString()); }
        } zurueck;

        const Instrument* gefunden = findInstrument(QStringLiteral("snare_drum"));
        REQUIRE_MESSAGE(gefunden != nullptr, "snare_drum nicht gefunden — aus dem Projekt-Root starten");
        const Instrument snare = *gefunden;
        REQUIRE(isCoreLayer(snare.layers[0]));
        CHECK(snare.layers[0].coreName == QStringLiteral("membrane"));

        InstrumentCreator creator;
        creator.openInstrument(snare);
        SignalPath* weg = creator.signalPath();
        REQUIRE(weg != nullptr);
        weg->resize(1400, 40);
        QStringList namen;
        for (const PathBox& einer : weg->boxes()) namen << einer.title;
        CHECK(namen == QStringList{QStringLiteral("Core"), QStringLiteral("Level")});
        auto* marke = creator.findChild<QLabel*>(QStringLiteral("creatorUnmeasured"));
        REQUIRE(marke != nullptr);
        CHECK_FALSE(marke->isHidden());

        CoreView* ansicht = creator.coreView();
        REQUIRE(ansicht != nullptr);
        const lumi::core_models::ParameterTable& tafel = lumi::core_models::cores().type("membrane")->table;
        QStringList gruppen;
        for (const std::string& g : tafel.groups) gruppen << QString::fromStdString(g);
        CHECK(ansicht->groups() == gruppen);
        CHECK(ansicht->rows().size() == static_cast<qsizetype>(tafel.values.size()));
        CHECK(ansicht->rows().contains(QStringLiteral("Heads / Heads: 2 entries [Open]")));
        CHECK(ansicht->rows().contains(QStringLiteral("Snares / Snares: on [Open]")));
        CHECK(ansicht->rows().contains(QStringLiteral("Keys / Lowest key: D2 (38) [Open]")));
        CHECK(ansicht->findChildren<CoreCurveImage*>().isEmpty());  // keine Kurven
        CHECK_FALSE(creator.changed());

        REQUIRE(creator.saveAsOwn(QStringLiteral("Meine Snare")));
        Instrument gelesen;
        REQUIRE(loadInstrument(creator.file(), gelesen));
        CHECK(gelesen.layers == snare.layers);
        CHECK(renderTone(gelesen, 38, 250.0, 48000).data == renderTone(snare, 38, 250.0, 48000).data);

        if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_BILD"); !ziel.isEmpty())
        {
            InstrumentCreator gezeigt;
            gezeigt.openInstrument(snare);
            gezeigt.resize(1500, 900);
            gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
            gezeigt.show();
            QCoreApplication::processEvents();
            QFileInfo info(ziel);
            CHECK(gezeigt.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_membrane.") + info.suffix())));
        }
    }

    TEST_CASE("Instrument-Creator: eine Shape-Schicht — Form und Contour, die Regler, das Bild Shape as it plays")
    {
        // Stufe 19e (S121), Skizze Shape_Konzept §6. `LUMIVIZ_INSTRUMENT_SHAPE_BILD=<datei.png>` legt ein Bild ab.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        Instrument neu;
        neu.title = QStringLiteral("Shape test");
        creator.openInstrument(neu);
        const auto teil = [&creator](const char* kennung) {
            auto* w = creator.findChild<QWidget*>(QLatin1String(kennung));
            REQUIRE(w != nullptr);
            return w;
        };
        const auto schieber = [&creator](const char* kennung) {
            auto* s = creator.findChild<QSlider*>(QLatin1String(kennung));
            REQUIRE(s != nullptr);
            return s;
        };
        auto* welle = creator.findChild<QComboBox*>(QStringLiteral("creatorWaveform"));
        REQUIRE(welle != nullptr);
        const int alsForm = welle->findData(static_cast<int>(Oscillation::Form));
        REQUIRE(alsForm >= 0);
        CHECK(welle->itemText(alsForm) == QStringLiteral("Shape"));

        // --- ein Sinus: von der Form ist nichts zu sehen
        for (const char* kennung : {"creatorShapeName", "creatorShapeBrowse", "creatorShapeContour", "creatorShapeHarmonics",
                                    "creatorShapeHarmonicsEnvelope", "creatorShapeAngle", "creatorShapeStart",
                                    "creatorShapeStereoXY", "creatorShapeReverse", "creatorShapePicture", "creatorShapeLegend"})
        {
            CAPTURE(kennung);
            CHECK(teil(kennung)->isHidden());
        }

        // --- Waveform Shape: zum ersten Mal eine Form — eine mitgelieferte, damit gleich etwas klingt
        welle->setCurrentIndex(alsForm);
        emit welle->activated(alsForm);
        CHECK(creator.layer().oscillation == Oscillation::Form);
        CHECK(creator.layer().form == QStringLiteral("heart"));
        for (const char* kennung : {"creatorShapeName", "creatorShapeBrowse", "creatorShapeContour", "creatorShapeHarmonics",
                                    "creatorShapeHarmonicsEnvelope", "creatorShapeAngle", "creatorShapeStart",
                                    "creatorShapeStereoXY", "creatorShapeReverse", "creatorShapePicture", "creatorShapeLegend"})
        {
            CAPTURE(kennung);
            CHECK_FALSE(teil(kennung)->isHidden());
        }
        // Voices, Detune, Pitch sweep und Vibrato gelten wie bei Sinus und Saege; die Obertoene und die Aufnahme nicht
        CHECK_FALSE(schieber("creatorVoices")->isHidden());
        CHECK_FALSE(schieber("creatorPitchSweep")->isHidden());
        CHECK_FALSE(schieber("creatorVibratoRate")->isHidden());
        CHECK(schieber("creatorHarmonic2")->isHidden());
        CHECK(teil("creatorSampleFile")->isHidden());
        auto* name = creator.findChild<QLabel*>(QStringLiteral("creatorShapeName"));
        CHECK(name->text() == QStringLiteral("Heart"));
        // der Kasten Source nennt die Form
        CHECK(creator.signalPath()->boxes()[0].value == QString::fromUtf8("Shape · Heart"));
        auto* kontur = creator.findChild<QComboBox*>(QStringLiteral("creatorShapeContour"));
        REQUIRE(kontur->count() == 2);
        CHECK(kontur->itemText(0) == QStringLiteral("All, one path"));
        CHECK(kontur->itemText(1).startsWith(QStringLiteral("1 ")));
        CHECK(kontur->currentData().toInt() == 0);

        // --- die Regler schreiben in die Schicht
        schieber("creatorShapeHarmonics")->setValue(160);  // 40 Schritte je Verdopplung: 2 hoch 4
        CHECK(creator.layer().harmonics == doctest::Approx(16.0));
        schieber("creatorShapeHarmonics")->setValue(0);
        CHECK(creator.layer().harmonics == doctest::Approx(1.0));
        schieber("creatorShapeHarmonics")->setValue(360);
        CHECK(creator.layer().harmonics == doctest::Approx(512.0));
        schieber("creatorShapeHarmonics")->setValue(184);
        CHECK(creator.layer().harmonics == doctest::Approx(24.25).epsilon(0.01));
        schieber("creatorShapeHarmonicsEnvelope")->setValue(-20);
        CHECK(creator.layer().harmonicsEnvelope == doctest::Approx(-20.0));
        schieber("creatorShapeAngle")->setValue(90);
        CHECK(creator.layer().angleDegrees == doctest::Approx(90.0));
        schieber("creatorShapeStart")->setValue(25);
        CHECK(creator.layer().shapeStartPercent == doctest::Approx(25.0));
        auto* stereo = creator.findChild<QCheckBox*>(QStringLiteral("creatorShapeStereoXY"));
        auto* zurueck = creator.findChild<QCheckBox*>(QStringLiteral("creatorShapeReverse"));
        stereo->setChecked(true);
        zurueck->setChecked(true);
        CHECK(creator.layer().stereoXY);
        CHECK(creator.layer().backward);

        // --- das Bild: die Zeichnung gestrichelt, die Form mit den eingestellten Harmonischen, der Pfeil
        ShapeImage* bild = creator.shapeImage();
        REQUIRE(bild != nullptr);
        REQUIRE(bild->drawing().size() > 100);
        REQUIRE(bild->outline().size() == bild->drawing().size());
        CHECK(bild->angleDegrees() == doctest::Approx(90.0));
        const auto abweichung = [bild] {
            double groesste = 0.0;
            for (qsizetype n = 0; n < bild->outline().size(); ++n)
                groesste = std::max(groesste, QLineF(bild->outline()[n], bild->drawing()[n]).length());
            return groesste;
        };
        const double mit24 = abweichung();
        schieber("creatorShapeHarmonics")->setValue(0);
        const double mit1 = abweichung();
        schieber("creatorShapeHarmonics")->setValue(360);
        const double mit512 = abweichung();
        CHECK(mit1 > 0.2);     // eine Ellipse liegt weit neben dem Herz
        CHECK(mit24 < mit1);
        CHECK(mit512 < 1.0e-9);  // mit allen Teiltoenen ist es die Zeichnung
        auto* legende = creator.findChild<QLabel*>(QStringLiteral("creatorShapeLegend"));
        CHECK(legende->text().contains(QStringLiteral("512 harmonics")));
        schieber("creatorShapeHarmonics")->setValue(184);

        // --- eine andere Form: ihre Konturen stehen in der Zeile Contour, die Wahl faellt auf den ganzen Pfad
        creator.setShape(QStringLiteral("heart_and_star"));
        CHECK(creator.layer().form == QStringLiteral("heart_and_star"));
        CHECK(name->text() == QStringLiteral("Heart and star"));
        REQUIRE(kontur->count() == 3);
        CHECK(kontur->itemText(1) == QStringLiteral("1 Heart"));
        CHECK(kontur->itemText(2) == QStringLiteral("2 Star"));
        kontur->setCurrentIndex(2);
        emit kontur->activated(2);
        CHECK(creator.layer().shapeContour == 2);
        creator.setShape(QStringLiteral("star"));
        CHECK(creator.layer().shapeContour == 0);
        // eine Form, die es nicht gibt: es steht da, das Bild ist leer, nichts stuerzt
        creator.setShape(QStringLiteral("gibt_es_nicht"));
        CHECK(name->text() == QStringLiteral("gibt_es_nicht (not found)"));
        CHECK(bild->outline().isEmpty());
        creator.setShape(QStringLiteral("heart"));
        CHECK(bild->outline().size() > 100);

        // --- anspielen, speichern, wieder oeffnen
        QStringList toene;
        QObject::connect(&creator, &InstrumentCreator::previewRequested, &creator, [&](const QString& nennung, const Pattern& noten, int) {
            toene << QStringLiteral("%1 %2").arg(noten.notes.front().height).arg(nennung);
        });
        REQUIRE(creator.audition(60));
        CHECK(toene.size() == 1);
        Instrument vorhoer;
        REQUIRE(loadInstrument(InstrumentCreator::previewFile(), vorhoer));
        CHECK(vorhoer.layers[0].oscillation == Oscillation::Form);
        const Sound ton = renderTone(vorhoer, 60, 200.0, 44100);
        CHECK(std::any_of(ton.data.begin(), ton.data.end(), [](float w) { return std::abs(w) > 0.05f; }));
        QFile::remove(InstrumentCreator::previewFile());
        const QString pfad = ordner.filePath(QStringLiteral("shape_test.lvinst"));
        REQUIRE(creator.saveAs(pfad));
        Instrument gelesen;
        REQUIRE(loadInstrument(pfad, gelesen));
        CHECK(gelesen.layers[0].form == QStringLiteral("heart"));
        CHECK(gelesen.layers[0].angleDegrees == doctest::Approx(90.0));
        CHECK(gelesen.layers[0].stereoXY);
        InstrumentCreator zweiter;
        zweiter.openInstrument(gelesen);
        CHECK(zweiter.findChild<QComboBox*>(QStringLiteral("creatorWaveform"))->currentData().toInt() ==
              static_cast<int>(Oscillation::Form));
        CHECK(zweiter.findChild<QLabel*>(QStringLiteral("creatorShapeName"))->text() == QStringLiteral("Heart"));

        if (const QString ziel = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_SHAPE_BILD"); !ziel.isEmpty())
        {
            InstrumentCreator gezeigt;
            Instrument zeig;
            zeig.title = QStringLiteral("Heart lead");
            zeig.layers[0].oscillation = Oscillation::Form;
            zeig.layers[0].form = QStringLiteral("heart");
            zeig.layers[0].harmonics = 12.0;
            zeig.layers[0].harmonicsEnvelope = 20.0;
            zeig.layers[0].angleDegrees = 35.0;
            gezeigt.openInstrument(zeig);
            gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
            gezeigt.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
            QCoreApplication::processEvents();
            CHECK(gezeigt.grab().save(ziel));
        }
    }

    TEST_CASE("Instrument-Editor: mehrere Noten markieren — kopieren und einfuegen — ziehen und versetzen und drehen")
    {
        // Stufe 13c (S113), Skizze §4i; Entscheid V3 a und das Drehen im Kreis.
        // Die Noten: C4 ab 0 (2 lang), E4 ab 2 (1), G4 ab 4 (4), C5 ab 60 (4, bis ans Ende der 64 Schritte)
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        InstrumentEditor editor;  // nicht gezeigt: kein Fenster
        Loop loop = probe();
        loop.pattern[0].notes = {{0, 2, 60, 1.0}, {2, 1, 64, 0.5}, {4, 4, 67, 0.8}, {60, 4, 72, 1.0}};
        loop.sanitize();
        QStringList gemeldet;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
            gemeldet << was;
            loop = neu;
            editor.setLoop(loop);  // wie das Panel: die Fassung gilt
        });
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        NoteGrid& raster = *editor.grid();
        raster.resize(kBreite, kHoehe);
        raster.showPitch(66);  // C4 bis C5 liegen im Ausschnitt
        auto* zeile = editor.findChild<QLabel*>(QStringLiteral("instrumentSelection"));
        REQUIRE(zeile != nullptr);
        // der Haken „Right-click deletes" steht im Editor; seine Stellung merkt die App —
        // hier gilt, was der Fall selbst setzt (der Haken selbst wird im Drum-Editor geprueft)
        CHECK(editor.findChild<QCheckBox*>(QStringLiteral("instrumentRightClickDeletes")) != nullptr);
        raster.setRightClickDeletes(false);

        const auto note = [&loop](int schritt, int hoehe) -> const Note* {
            const int platz = findNote(loop.pattern[0], {schritt, hoehe});
            return platz < 0 ? nullptr : &loop.pattern[0].notes[static_cast<std::size_t>(platz)];
        };
        const auto auf = [&raster](int schritt, int hoehe) {
            return QPoint(raster.xFromStep(schritt) + 4, raster.yOfPitch(hoehe) + 7);
        };
        const auto mausMit = [&raster](QEvent::Type art, QPoint wo, Qt::MouseButtons tasten, Qt::KeyboardModifiers dazu) {
            QMouseEvent ereignis(art, QPointF(wo), QPointF(raster.mapToGlobal(wo)),
                                 art == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, tasten, dazu);
            QCoreApplication::sendEvent(&raster, &ereignis);
        };
        const auto taste = [&raster](int key, Qt::KeyboardModifiers dazu = Qt::NoModifier) {
            QKeyEvent ereignis(QEvent::KeyPress, key, dazu);
            QCoreApplication::sendEvent(&raster, &ereignis);
        };
        const auto ctrlKlick = [&](QPoint wo) {
            mausMit(QEvent::MouseButtonPress, wo, Qt::LeftButton, Qt::ControlModifier);
            mausMit(QEvent::MouseButtonRelease, wo, Qt::NoButton, Qt::ControlModifier);
        };

        CHECK(zeile->text().startsWith(QStringLiteral("Shift+drag selects notes")));
        CHECK(raster.insertMarker() == 0);

        SUBCASE("Shift+Ziehen zieht einen Rahmen, Ctrl+Klick nimmt eine Note dazu oder heraus")
        {
            // von links oben (in der Zeile von G4) bis rechts unten (C4, Schritt 7)
            mausMit(QEvent::MouseButtonPress, QPoint(raster.xFromStep(0) + 2, raster.yOfPitch(67) + 2), Qt::LeftButton,
                    Qt::ShiftModifier);
            mausMit(QEvent::MouseMove, QPoint(raster.xFromStep(7) + 8, raster.yOfPitch(60) + 10), Qt::LeftButton,
                    Qt::ShiftModifier);
            CHECK(raster.marked().size() == 3u);  // im Zug schon zu sehen
            mausMit(QEvent::MouseButtonRelease, QPoint(raster.xFromStep(7) + 8, raster.yOfPitch(60) + 10), Qt::NoButton,
                    Qt::ShiftModifier);
            CHECK(raster.marked().size() == 3u);
            CHECK(gemeldet.isEmpty());  // markieren setzt keine Note und aendert nichts
            CHECK(loop.pattern[0].notes.size() == 4u);
            CHECK(zeile->text().startsWith(QStringLiteral("3 notes selected")));

            ctrlKlick(auf(60, 72));
            CHECK(raster.marked().size() == 4u);
            ctrlKlick(auf(2, 64));
            CHECK(raster.marked().size() == 3u);
            CHECK_FALSE(raster.isMarked(*note(2, 64)));
            ctrlKlick(QPoint(raster.xFromStep(20) + 4, raster.yOfPitch(62) + 7));  // ins Leere: nichts
            CHECK(loop.pattern[0].notes.size() == 4u);

            // ein Klick auf eine von mehreren markierten: beim Druck bleiben alle, beim Loslassen nur sie
            maus(raster, QEvent::MouseButtonPress, auf(4, 67), Qt::LeftButton, Qt::LeftButton);
            CHECK(raster.marked().size() == 3u);
            maus(raster, QEvent::MouseButtonRelease, auf(4, 67), Qt::LeftButton, Qt::NoButton);
            CHECK(raster.marked() == std::vector<NotePlace>{{4, 67}});
            CHECK(zeile->text().startsWith(QStringLiteral("1 note selected")));
            taste(Qt::Key_Escape);
            CHECK(raster.marked().empty());
            taste(Qt::Key_A, Qt::ControlModifier);
            CHECK(raster.marked().size() == 4u);
            CHECK(gemeldet.isEmpty());
        }
        SUBCASE("Ctrl+C und Ctrl+V: die Noten kommen an der Einfuegemarke dazu, die Marke rueckt weiter")
        {
            raster.mark({{0, 60}, {2, 64}});
            taste(Qt::Key_C, Qt::ControlModifier);
            CHECK(raster.hasCopy());
            shiftKlick(raster, QPoint(raster.xFromStep(16) + 1, 5));  // Shift+Klick in die Zeile der Takte (B4 b)
            CHECK(raster.insertMarker() == 16);
            taste(Qt::Key_V, Qt::ControlModifier);
            CHECK(gemeldet.last() == QStringLiteral("Paste notes"));
            REQUIRE(note(16, 60) != nullptr);
            CHECK(note(16, 60)->length == 2);  // dieselbe Tonhoehe, dieselbe Laenge
            REQUIRE(note(18, 64) != nullptr);
            CHECK(note(18, 64)->loudness == doctest::Approx(0.5));  // die Lautstaerke geht mit
            CHECK(loop.pattern[0].notes.size() == 6u);
            CHECK(raster.insertMarker() == 19);  // drei Schritte lang war die Kopie
            CHECK(raster.marked() == std::vector<NotePlace>{{16, 60}, {18, 64}});

            // am Ende: was hinter dem Muster begaenne, bleibt weg — und der Editor sagt es
            raster.setInsertMarker(62);
            taste(Qt::Key_V, Qt::ControlModifier);
            CHECK(note(62, 60) != nullptr);
            CHECK(raster.message() == QStringLiteral("1 note(s) did not fit into the pattern"));
            CHECK(zeile->text().startsWith(QStringLiteral("1 note(s) did not fit into the pattern")));
            raster.setInsertMarker(63);
            taste(Qt::Key_V, Qt::ControlModifier);
            REQUIRE(note(63, 60) != nullptr);
            CHECK(note(63, 60)->length == 1);
            CHECK(raster.message() == QStringLiteral("1 note(s) did not fit into the pattern, 1 note(s) shortened at the "
                                                     "end of the pattern"));
        }
        SUBCASE("eine von mehreren markierten ziehen: alle gehen in Zeit und Tonhoehe mit")
        {
            raster.mark({{0, 60}, {2, 64}});
            maus(raster, QEvent::MouseButtonPress, auf(0, 60), Qt::LeftButton, Qt::LeftButton);
            maus(raster, QEvent::MouseMove, auf(4, 62), Qt::NoButton, Qt::LeftButton);
            maus(raster, QEvent::MouseButtonRelease, auf(4, 62), Qt::LeftButton, Qt::NoButton);
            CHECK(gemeldet.last() == QStringLiteral("Move notes"));
            CHECK(note(4, 62) != nullptr);
            CHECK(note(6, 66) != nullptr);
            CHECK(note(0, 60) == nullptr);
            CHECK(note(4, 67) != nullptr);  // die nicht markierte G4 bleibt
            CHECK(raster.marked() == std::vector<NotePlace>{{4, 62}, {6, 66}});

            // zurueck und ueber den Anfang hinaus: die Gruppe bleibt, wo zuletzt Platz war
            maus(raster, QEvent::MouseButtonPress, auf(4, 62), Qt::LeftButton, Qt::LeftButton);
            maus(raster, QEvent::MouseMove, auf(0, 62), Qt::NoButton, Qt::LeftButton);
            maus(raster, QEvent::MouseMove, QPoint(NoteGrid::kKeyboardWidth - 40, raster.yOfPitch(62) + 7), Qt::NoButton,
                 Qt::LeftButton);
            maus(raster, QEvent::MouseButtonRelease, QPoint(NoteGrid::kKeyboardWidth - 40, raster.yOfPitch(62) + 7),
                 Qt::LeftButton, Qt::NoButton);
            CHECK(note(0, 62) != nullptr);
            CHECK(note(2, 66) != nullptr);
            CHECK(loop.pattern[0].notes.size() == 4u);
        }
        SUBCASE("die Pfeiltasten versetzen — was unterwegs ueberdeckt wird, bleibt; am Rand ist Schluss; Alt dreht")
        {
            raster.mark({{0, 60}});
            for (int i = 0; i < 4; ++i) taste(Qt::Key_Up);
            CHECK(gemeldet.last() == QStringLiteral("Move notes"));
            CHECK(note(0, 64) != nullptr);
            taste(Qt::Key_Right);
            taste(Qt::Key_Right);
            REQUIRE(note(2, 64) != nullptr);
            CHECK(note(2, 64)->length == 2);  // liegt jetzt auf der E4 und ersetzt sie
            taste(Qt::Key_Right);
            REQUIRE(note(2, 64) != nullptr);
            CHECK(note(2, 64)->length == 1);  // die ueberdeckte E4 ist wieder da
            CHECK(note(3, 64) != nullptr);
            taste(Qt::Key_Up, Qt::ShiftModifier);
            CHECK(note(3, 76) != nullptr);  // eine Oktave
            CHECK(loop.pattern[0].notes.size() == 4u);

            // am Rand (V3 a): C5 reicht schon bis ans Ende
            raster.mark({{60, 72}});
            const auto vorher = gemeldet.size();
            taste(Qt::Key_Right);
            CHECK(gemeldet.size() == vorher);
            CHECK(note(60, 72) != nullptr);
            // Alt+Pfeil dreht im Kreis: die Note wird am Ende gekuerzt — und bekommt zurueckgedreht ihre Laenge wieder
            taste(Qt::Key_Right, Qt::AltModifier);
            CHECK(gemeldet.last() == QStringLiteral("Rotate notes"));
            REQUIRE(note(61, 72) != nullptr);
            CHECK(note(61, 72)->length == 3);
            CHECK(raster.message() == QStringLiteral("1 note(s) shortened at the end of the pattern"));
            taste(Qt::Key_Left, Qt::AltModifier);
            REQUIRE(note(60, 72) != nullptr);
            CHECK(note(60, 72)->length == 4);
            CHECK(raster.message().isEmpty());
        }
        SUBCASE("Ctrl+D haengt die Auswahl an, Entf loescht alle markierten, der Rechtsklick loescht weiter eine Note")
        {
            raster.mark({{0, 60}, {2, 64}});
            taste(Qt::Key_D, Qt::ControlModifier);
            CHECK(gemeldet.last() == QStringLiteral("Duplicate notes"));
            CHECK(note(3, 60) != nullptr);
            CHECK(note(5, 64) != nullptr);
            CHECK(loop.pattern[0].notes.size() == 6u);
            CHECK(raster.marked() == std::vector<NotePlace>{{3, 60}, {5, 64}});
            taste(Qt::Key_Delete);
            CHECK(gemeldet.last() == QStringLiteral("Delete notes"));
            CHECK(loop.pattern[0].notes.size() == 4u);
            CHECK(raster.marked().empty());

            raster.mark({{4, 67}});
            taste(Qt::Key_X, Qt::ControlModifier);
            CHECK(raster.hasCopy());
            CHECK(note(4, 67) == nullptr);
            // ohne den Haken „Right-click deletes" markiert der Rechtsklick die Note nur
            // (das Menue hat „Delete"); mit ihm loescht er sie sofort
            const auto vorRechtsklick = gemeldet.size();
            maus(raster, QEvent::MouseButtonPress, auf(0, 60), Qt::RightButton, Qt::RightButton);
            CHECK(gemeldet.size() == vorRechtsklick);
            CHECK(note(0, 60) != nullptr);
            CHECK(raster.marked() == std::vector<NotePlace>{{0, 60}});
            raster.setRightClickDeletes(true);
            maus(raster, QEvent::MouseButtonPress, auf(0, 60), Qt::RightButton, Qt::RightButton);
            CHECK(gemeldet.last() == QStringLiteral("Delete note"));
            CHECK(note(0, 60) == nullptr);
            CHECK(loop.pattern[0].notes.size() == 2u);
            // auf eine von mehreren markierten loescht er nicht (dort oeffnet sich das Menue)
            raster.markAll();
            const auto vorher = gemeldet.size();
            maus(raster, QEvent::MouseButtonPress, auf(2, 64), Qt::RightButton, Qt::RightButton);
            CHECK(gemeldet.size() == vorher);
            CHECK(loop.pattern[0].notes.size() == 2u);
        }
        SUBCASE("das Bild: markierte Noten tragen einen Rand, die Einfuegemarke steht im Kopf")
        {
            raster.mark({{0, 60}, {2, 64}, {4, 67}});
            raster.setInsertMarker(16);
            const QImage bild = raster.grab().toImage();
            CHECK_FALSE(bild.isNull());
            if (const QString datei = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_MARKEN_BILD"); !datei.isEmpty())
                CHECK(bild.save(datei));
        }
    }

    TEST_CASE("Instrument-Editor: Load instrument — die Datei kommt zu den eigenen oder bleibt am Ort")
    {
        // Entscheid E3 a (Patrik S117). Die Rueckfrage selbst (ein QMessageBox) wird nicht gezeigt:
        // geprueft ist, was nach ihrer Antwort geschieht. Der Benutzerordner ist ein Wegwerf-Ordner.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Zurueck
        {
            ~Zurueck() { setOwnInstrumentFolderForTests(QString()); }
        } zurueck;

        // zwei fremde Dateien mit demselben Namen an zwei Orten, mit verschiedenem Inhalt
        REQUIRE(QDir(tmp.path()).mkpath(QStringLiteral("a")));
        REQUIRE(QDir(tmp.path()).mkpath(QStringLiteral("b")));
        const QString fremd = QDir(tmp.path()).filePath(QStringLiteral("a/Fremd Klang.lvinst"));
        const QString anders = QDir(tmp.path()).filePath(QStringLiteral("b/Fremd Klang.lvinst"));
        Instrument eins = *findInstrument(QStringLiteral("strings"));
        eins.title = QStringLiteral("Fremder Klang");
        REQUIRE(saveInstrument(eins, fremd));
        Instrument zwei = *findInstrument(QStringLiteral("organ"));
        zwei.title = QStringLiteral("Anderer Klang");
        REQUIRE(saveInstrument(zwei, anders));

        InstrumentEditor editor;  // nicht gezeigt: kein Fenster
        Loop loop = probe();
        QStringList gemeldet;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
            gemeldet << was;
            loop = neu;
            editor.setLoop(loop);
        });
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        auto* auswahl = editor.findChild<QLabel*>(QStringLiteral("instrumentSound"));
        REQUIRE(auswahl != nullptr);

        // --- kopieren: der Ordner entsteht, die Datei heisst nach ihrer Datei, das Muster nennt user:<name>
        CHECK_FALSE(QFileInfo::exists(ownInstrumentFolder()));
        REQUIRE(editor.takeInstrumentFile(fremd, true));
        CHECK(loop.pattern[0].instrument == QStringLiteral("user:fremd_klang"));
        CHECK(gemeldet == QStringList{QStringLiteral("Change instrument")});
        CHECK(QFileInfo::exists(ownFile(QStringLiteral("fremd_klang"))));
        CHECK(QFileInfo::exists(fremd));  // das Original bleibt
        CHECK(auswahl->text().startsWith(QStringLiteral("Fremder Klang")));
        Instrument geholt;
        REQUIRE(holeInstrument(QStringLiteral("user:fremd_klang"), geholt));
        CHECK(geholt.layers == eins.layers);

        // --- dieselbe Datei noch einmal: keine zweite Kopie, nichts aendert sich
        REQUIRE(editor.takeInstrumentFile(fremd, true));
        CHECK(gemeldet.size() == 1);
        CHECK_FALSE(QFileInfo::exists(ownFile(QStringLiteral("fremd_klang_2"))));
        // ... auch aus dem Ordner der eigenen selbst gewaehlt
        CHECK(addToOwnInstruments(ownFile(QStringLiteral("fremd_klang"))) == QStringLiteral("user:fremd_klang"));

        // --- eine andere Datei mit demselben Namen: sie bekommt eine Zahl, die erste bleibt
        REQUIRE(editor.takeInstrumentFile(anders, true));
        CHECK(loop.pattern[0].instrument == QStringLiteral("user:fremd_klang_2"));
        REQUIRE(holeInstrument(QStringLiteral("user:fremd_klang"), geholt));
        CHECK(geholt.title == QStringLiteral("Fremder Klang"));
        REQUIRE(holeInstrument(QStringLiteral("user:fremd_klang_2"), geholt));
        CHECK(geholt.title == QStringLiteral("Anderer Klang"));
        CHECK(ownInstruments().size() == 2);

        // --- am Ort lassen: im Muster steht der Pfad, kopiert wird nichts
        REQUIRE(editor.takeInstrumentFile(fremd, false));
        CHECK(loop.pattern[0].instrument == fremd);
        CHECK(ownInstruments().size() == 2);

        // --- was kein Instrument ist, wird nicht kopiert, und das Muster bleibt
        const QString unsinn = QDir(tmp.path()).filePath(QStringLiteral("unsinn.lvinst"));
        {
            QFile datei(unsinn);
            REQUIRE(datei.open(QIODevice::WriteOnly));
            datei.write("kein Instrument");
        }
        const int vorher = static_cast<int>(gemeldet.size());
        CHECK_FALSE(editor.takeInstrumentFile(unsinn, true));
        CHECK_FALSE(editor.takeInstrumentFile(QDir(tmp.path()).filePath(QStringLiteral("fehlt.lvinst")), true));
        CHECK(gemeldet.size() == vorher);
        CHECK(loop.pattern[0].instrument == fremd);
        CHECK(ownInstruments().size() == 2);
    }

    TEST_CASE("Instrument-Editor: zeigt eine Basis — jede Aenderung ist eine neue Fassung des Loops")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        InstrumentEditor editor;  // nicht gezeigt: kein Fenster
        Loop loop = probe();
        QStringList gemeldet;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
            gemeldet << was;
            loop = neu;
            editor.setLoop(loop);  // wie das Panel: die Fassung gilt
        });

        CHECK_FALSE(editor.showState(loop, QStringLiteral("gibt es nicht")));
        CHECK_FALSE(editor.showState(loop, QStringLiteral("D")));  // ein Drumkit: nicht hier
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        CHECK(editor.windowTitle() == QStringLiteral("Instrument pattern: Mel"));
        CHECK(editor.findChild<QLabel*>(QStringLiteral("instrumentUsers"))->text() == QStringLiteral("· used by 2 clips"));
        // das Instrument steht als Text in der Zeile, daneben Browse... (seit 14c)
        auto* auswahl = editor.findChild<QLabel*>(QStringLiteral("instrumentSound"));
        REQUIRE(auswahl != nullptr);
        CHECK(auswahl->text() == QStringLiteral("Piano"));
        // davor das Datei-Icon der Instrumente (S120)
        auto* soundIcon = editor.findChild<QLabel*>(QStringLiteral("instrumentSoundIcon"));
        REQUIRE(soundIcon != nullptr);
        CHECK_FALSE(soundIcon->pixmap().isNull());
        CHECK(editor.findChild<QComboBox*>(QStringLiteral("instrumentSound")) == nullptr);
        REQUIRE(editor.findChild<QPushButton*>(QStringLiteral("instrumentBrowse")) != nullptr);

        // --- Instrument, Lautstaerke, Panorama, Stumm, Takte
        editor.setInstrument(QStringLiteral("strings"));
        CHECK(gemeldet.last() == QStringLiteral("Change instrument"));
        CHECK(loop.pattern[0].instrument == QStringLiteral("strings"));
        CHECK(auswahl->text() == QStringLiteral("Strings"));
        // was sich nicht finden laesst, bleibt stehen und sagt es
        CHECK(InstrumentEditor::instrumentDisplay(QStringLiteral("tuba")) == QStringLiteral("tuba (not found)"));
        CHECK(InstrumentEditor::instrumentDisplay(QStringLiteral("user:gibt_es_nicht")) ==
              QStringLiteral("user:gibt_es_nicht (not found)"));
        editor.setInstrument(QStringLiteral("strings"));  // dasselbe noch einmal: nichts
        CHECK(gemeldet.size() == 1);
        editor.setLoudness(0.5);
        CHECK(gemeldet.last() == QStringLiteral("Change pattern volume"));
        CHECK(loop.pattern[0].loudness == doctest::Approx(0.5));
        editor.setPan(-2.0);
        CHECK(loop.pattern[0].pan == doctest::Approx(-1.0));
        editor.setMuted(true);
        CHECK(gemeldet.last() == QStringLiteral("Mute pattern"));
        CHECK(loop.pattern[0].muted);
        editor.setMuted(false);
        editor.setBars(8);
        CHECK(gemeldet.last() == QStringLiteral("Change pattern length"));
        CHECK(loop.pattern[0].bars == 8);
        CHECK(editor.grid()->pattern().bars == 8);
        // beide Clips der Basis sind mitgewachsen: der zweite beginnt, wo der erste jetzt endet
        CHECK(loop.channels[0].clips[1].startBar == 8);
        CHECK(loop.passBars() == 16);

        // --- eine Note im Raster: die neue Fassung traegt sie, sortiert
        NoteGrid* raster = editor.grid();
        raster->resize(kBreite, kHoehe);
        raster->showPitch(60);
        const auto ort = [&](int schritt, int hoehe) {
            return QPoint(raster->xFromStep(schritt) + 4, raster->yOfPitch(hoehe) + 5);
        };
        klick(*raster, ort(8, 62));
        klick(*raster, ort(2, 60));
        CHECK(gemeldet.last() == QStringLiteral("Add note"));
        REQUIRE(loop.pattern[0].notes.size() == 2);
        CHECK(loop.pattern[0].notes[0] == Note{2, 1, 60, 1.0});
        CHECK(loop.pattern[0].notes[1] == Note{8, 1, 62, 1.0});
        CHECK(raster->pattern().notes == loop.pattern[0].notes);
        CHECK(raster->selection() == 0);  // die zuletzt gesetzte bleibt gewaehlt, auch nach dem Sortieren

        // --- Play pattern und eine Taste der Klaviatur gehen ans Panel
        QStringList verlangt;
        QObject::connect(&editor, &InstrumentEditor::playRequested, &editor,
                         [&](bool an) { verlangt << (an ? QStringLiteral("an") : QStringLiteral("aus")); });
        QObject::connect(&editor, &InstrumentEditor::toneRequested, &editor,
                         [&](int hoehe) { verlangt << QString::number(hoehe); });
        auto* play = editor.findChild<QPushButton*>(QStringLiteral("instrumentPlay"));
        REQUIRE(play != nullptr);
        play->click();
        editor.setPlaying(true, 3.5);
        CHECK(play->text() == QStringLiteral("Stop"));
        play->click();
        editor.setPlaying(false, 0.0);
        CHECK(play->text() == QStringLiteral("Play pattern"));
        klick(*raster, QPoint(10, raster->yOfPitch(64) + 5));
        CHECK(verlangt == QStringList{QStringLiteral("an"), QStringLiteral("aus"), QStringLiteral("64")});
        // der Hinweis, warum die Tasten stumm bleiben
        auto* hinweis = editor.findChild<QLabel*>(QStringLiteral("instrumentHint"));
        REQUIRE(hinweis != nullptr);
        CHECK(hinweis->text().isEmpty());
        editor.setHint(QStringLiteral("Keys are silent while the loop plays"));
        CHECK(hinweis->text() == QStringLiteral("Keys are silent while the loop plays"));
        editor.setHint(QString());
        // die Spitze: ohne Wiedergabe ein Strich
        auto* spitze = editor.findChild<QLabel*>(QStringLiteral("instrumentPeak"));
        editor.setPeak(0.42);
        CHECK(spitze->text() == QStringLiteral("0.42"));
        editor.setPeak(-1.0);
        CHECK(spitze->text() == QStringLiteral("–"));

        // --- ein Instrument, das dieses Programm nicht kennt, bleibt in der Zeile stehen
        Loop fremd = loop;
        patternIn(fremd, QStringLiteral("Mel"))->instrument = QStringLiteral("tuba");
        editor.setLoop(fremd);
        CHECK(auswahl->text() == QStringLiteral("tuba (not found)"));
        editor.setLoop(loop);
        CHECK(auswahl->text() == InstrumentEditor::instrumentDisplay(loop.pattern[0].instrument));
        CHECK_FALSE(auswahl->text().contains(QStringLiteral("not found")));

        // --- die Basis wird umbenannt: der Editor folgt; es gibt sie nicht mehr: er ist leer
        Loop umbenannt = loop;
        REQUIRE(renameBase(umbenannt, QStringLiteral("Mel"), QStringLiteral("Tune")));
        CHECK(followBase(loop, QStringLiteral("Mel"), umbenannt) == QStringLiteral("Tune"));
        editor.setLoop(umbenannt);
        CHECK(editor.pattern() == QStringLiteral("Tune"));
        CHECK(editor.windowTitle() == QStringLiteral("Instrument pattern: Tune"));
        Loop ohne = umbenannt;
        REQUIRE(deleteClip(ohne, 0, 1));
        REQUIRE(deleteClip(ohne, 0, 0));
        CHECK(followBase(umbenannt, QStringLiteral("Tune"), ohne).isEmpty());
        editor.setLoop(ohne);
        CHECK(editor.pattern().isEmpty());

        // `LUMIVIZ_INSTRUMENT_EDITOR_BILD=<datei.png>` legt ein Bild des Editors mit dem Beispiel ab
        if (const QString bild = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_EDITOR_BILD"); !bild.isEmpty())
        {
            QDir wurzel = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
            for (int i = 0; i < 6; ++i) wurzel.cdUp();
            Loop beispiel;
            REQUIRE(loadLoop(wurzel.filePath(QStringLiteral("asset/loop/instrument_demo.lvloop")), beispiel));
            InstrumentEditor gezeigt;
            REQUIRE(gezeigt.showState(beispiel, QStringLiteral("Melody")));
            gezeigt.resize(1100, 560);
            gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
            gezeigt.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
            QCoreApplication::processEvents();
            gezeigt.setPlaying(true, 21.5);
            gezeigt.setPeak(0.62);
            CHECK(gezeigt.grab().save(bild));
        }
    }
}
