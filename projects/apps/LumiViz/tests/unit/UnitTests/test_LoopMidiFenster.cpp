/**
 ****************************************************************************************
 * @file   test_LoopMidiFenster.cpp
 * @brief  Loop, Stufe 35d: das Fenster *Import MIDI*, ueber *Load...* und ueber die
 *         Taktachse (docs/audio/Loop_Konzept.md §4r; MI1 a bis MI4 a, SK-MI1 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Durch das Panel wie im Programm: Knopf bzw. Rechtsklick, Dateiwahl (ersetzt), das Fenster
 * (ueber den Dialogbeobachter), Undo ueber den CommandBus. Ohne Ton, gegen eine Engine aus
 * Pappe; kein Fenster erscheint. `LUMIVIZ_MIDI_FENSTER_BILD=<datei.png>` legt zwei Bilder ab
 * (das zweite mit `_tracks`), `LUMIVIZ_MIDI_FENSTER_DATEI=<datei.mid>` ein drittes (`_file`)
 * mit dieser Datei.
 ****************************************************************************************
 */

#include <doctest.h>

#include "PappTon.hpp"
#include "UI/widgets/Bedienhilfe.hpp"
#include "loop/InstrumentPalette.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/MidiFenster.hpp"
#include "loop/Taktachse.hpp"
#include "loop/Tonspeicher.hpp"
#include "services/CommandBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QFile>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QToolButton>
#include <QWheelEvent>

#include <algorithm>
#include <climits>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace lumi::loop;

namespace
{

// --- eine Datei Byte fuer Byte ---------------------------------------------------------

using Ereignis = std::pair<int, std::string>;  ///< Tick, Bytes

std::string b(std::initializer_list<int> werte)
{
    std::string aus;
    for (const int wert : werte) aus += static_cast<char>(wert);
    return aus;
}

std::string gross(std::uint32_t wert, int laenge)
{
    std::string aus;
    for (int i = laenge - 1; i >= 0; --i) aus += static_cast<char>((wert >> (8 * i)) & 0xFF);
    return aus;
}

std::string abstand(int ticks)
{
    std::string aus(1, static_cast<char>(ticks & 0x7F));
    for (ticks >>= 7; ticks > 0; ticks >>= 7) aus.insert(aus.begin(), static_cast<char>((ticks & 0x7F) | 0x80));
    return aus;
}

std::string spur(const std::string& name, std::vector<Ereignis> ereignisse)
{
    std::stable_sort(ereignisse.begin(), ereignisse.end(), [](const Ereignis& x, const Ereignis& y) { return x.first < y.first; });
    std::string inhalt = b({0x00, 0xFF, 0x03, static_cast<int>(name.size())}) + name;
    int jetzt = 0;
    for (const auto& [tick, bytes] : ereignisse)
    {
        inhalt += abstand(tick - jetzt) + bytes;
        jetzt = tick;
    }
    inhalt += b({0x00, 0xFF, 0x2F, 0x00});
    return "MTrk" + gross(static_cast<std::uint32_t>(inhalt.size()), 4) + inhalt;
}

void note(std::vector<Ereignis>& ziel, int kanal, int anfang, int ende, int hoehe, int staerke = 100)
{
    ziel.emplace_back(anfang, b({0x90 | kanal, hoehe, staerke}));
    ziel.emplace_back(ende, b({0x80 | kanal, hoehe, 0}));
}

constexpr int kViertel = 480;
constexpr int kTakt = 4 * kViertel;

/// Zehn Takte: *Lead* ab Takt 3 mit Pedal, *Bass* ab Takt 1 (eine Note zu tief), Schlagzeug auf Kanal 10 (ein Schlag
/// neben dem Raster); Tempo 120, ab Takt 3 90; 4/4, ab Takt 9 3/4.
std::string band()
{
    std::vector<Ereignis> dirigent{{0, b({0xFF, 0x51, 0x03, 0x07, 0xA1, 0x20})},
                                   {0, b({0xFF, 0x58, 0x04, 0x04, 0x02, 0x18, 0x08})},
                                   {2 * kTakt, b({0xFF, 0x51, 0x03, 0x0A, 0x2C, 0x2B})},
                                   {8 * kTakt, b({0xFF, 0x58, 0x04, 0x03, 0x02, 0x18, 0x08})}};
    std::vector<Ereignis> lead{{0, b({0xC0, 80})}, {2 * kTakt, b({0xB0, 64, 127})}, {3 * kTakt, b({0xB0, 64, 0})}};
    for (int i = 0; i < 32; ++i) note(lead, 0, 2 * kTakt + i * kViertel, 2 * kTakt + i * kViertel + 400, 60 + i % 12);
    std::vector<Ereignis> bass{{0, b({0xC1, 33})}};
    note(bass, 1, 0, kViertel, 10);
    for (int i = 0; i < 10; ++i) note(bass, 1, i * kTakt, i * kTakt + kViertel, 36);
    std::vector<Ereignis> drums;
    for (int i = 0; i < 40; ++i) note(drums, 9, i * kViertel, i * kViertel + 60, i % 2 == 0 ? 36 : 38);
    note(drums, 9, 50, 110, 42);
    return "MThd" + gross(6, 4) + gross(1, 2) + gross(4, 2) + gross(kViertel, 2) + spur("Band", dirigent) + spur("Lead", lead) +
           spur("Bass", bass) + spur("Drums", drums);
}

QString lege(const QTemporaryDir& ordner, const QString& name, const std::string& inhalt)
{
    const QString pfad = ordner.filePath(name);
    QFile datei(pfad);
    REQUIRE(datei.open(QIODevice::WriteOnly));
    datei.write(inhalt.data(), static_cast<qint64>(inhalt.size()));
    return pfad;
}

// --- das Programm aus Pappe -------------------------------------------------------------

class MidiPappEngine : public papp::PappMischEngine
{
public:
    [[nodiscard]] AudioStreamHandle mixerAddGenerator(AudioStreamHandle, IAudioGenerator*) override
    {
        Stream s;
        s.datei = QStringLiteral("<generator>");
        s.dauer = INT_MAX;
        s.haelt = true;
        m_streams.push_back(s);
        return letzter();
    }
    [[nodiscard]] std::vector<float> decodeStereo(const QString&, int, double) override { return std::vector<float>(200, 0.5f); }
};

/// Dienste, eigene Einstellungen, Dateiwahl, Dialoge und Menues, solange er lebt.
struct Buehne
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    ServiceContainer dienste;
    QString antwort;                             ///< was die Dateiwahl zurueckgibt
    QString filter;                              ///< womit sie gefragt wurde
    std::function<int(MidiFenster&)> imFenster;  ///< bedient das Fenster
    int fenster = 0;                             ///< so oft erschien es
    QStringList meldungen;

    Buehne()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopMidiFenster"));
        QSettings().clear();
        dienste.registerSingleton<IAudioEngine>([](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new MidiPappEngine); });
        dienste.registerSingleton<IAudioPlayer>([](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new papp::PappPlayer); });
        dienste.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        Taktachse::setzeDateiwahlFuerTests([this](bool, const QString&, const QString&, const QString& f) {
            filter = f;
            return antwort;
        });
        lumi::ui::setzeDialogBeobachterFuerTests([this](QDialog& dialog) {
            if (auto* box = qobject_cast<QMessageBox*>(&dialog)) meldungen << box->text();
            auto* f = qobject_cast<MidiFenster*>(&dialog);
            if (f == nullptr) return static_cast<int>(QDialog::Rejected);
            ++fenster;
            return imFenster ? imFenster(*f) : static_cast<int>(QDialog::Rejected);
        });
        lumi::ui::setzeMenueBeobachterFuerTests([](QMenu& menue) -> QAction* {
            for (QAction* a : menue.actions())
                if (a->objectName() == QLatin1String("loopImportMidi")) return a;
            return nullptr;
        });
    }
    ~Buehne()
    {
        Taktachse::setzeDateiwahlFuerTests({});
        lumi::ui::setzeDialogBeobachterFuerTests({});
        lumi::ui::setzeMenueBeobachterFuerTests({});
        tonspeicher().leere();
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

template <typename T>
T& teil(QWidget& in, const char* name)
{
    T* gefunden = in.findChild<T*>(QString::fromLatin1(name));
    INFO(name);
    REQUIRE(gefunden != nullptr);
    return *gefunden;
}

/// Einen Eintrag waehlen, wie ein Klick in die Liste.
void waehle(QComboBox& liste, const QString& nennung)
{
    const int index = liste.findData(nennung);
    INFO(nennung.toStdString());
    REQUIRE(index >= 0);
    liste.setCurrentIndex(index);
    Q_EMIT liste.activated(index);
}

void lege(QWidget& fenster, const QString& zusatz)
{
    QString bild = qEnvironmentVariable("LUMIVIZ_MIDI_FENSTER_BILD");
    if (bild.isEmpty()) return;
    bild.insert(bild.lastIndexOf(QLatin1Char('.')), zusatz);
    CHECK(fenster.grab().save(bild));
}

}  // namespace

TEST_CASE("Loop MIDI 35d: der Ausschnitt zum Anspielen beginnt, wo die Stimme beginnt")
{
    const auto datei = midi::liesMidi(band());
    REQUIRE(datei);
    REQUIRE(datei->stimmen.size() == 3);
    midi::MidiOptionen o = midi::vorschlag(*datei);
    CHECK(o.schritteJeSchlag == 4);
    o.stimmen[0].an = false;  // auch eine abgewaehlte laesst sich anhoeren

    const midi::MidiVorschau lead = midi::vorschau(*datei, o, 0, 4);
    CHECK(lead.startSchritt == 2 * 16);
    CHECK(lead.dauerMs == doctest::Approx(16 * 60000.0 / 90.0 + 600.0));  // im Tempo ab Takt 3
    REQUIRE(lead.loop.kanaele.size() == 2);
    const Muster* muster = lead.loop.findeMuster(QStringLiteral("Lead"));
    REQUIRE(muster != nullptr);
    CHECK(muster->instrument == QStringLiteral("lead"));
    CHECK(muster->noten.size() == 16);  // vier Takte Viertel
    CHECK(std::all_of(muster->noten.begin(), muster->noten.end(), [](const Note& n) { return n.schritt >= 32 && n.schritt < 96; }));
    CHECK(lead.loop.durchlaufTakte() == 12);  // zehn Takte und zwei stille

    // im offenen Loop: dessen Tempo, ohne Wechsel
    const midi::MidiVorschau langsam = midi::vorschau(*datei, o, 0, 4, 60.0);
    CHECK(langsam.dauerMs == doctest::Approx(16 * 1000.0 + 600.0));
    CHECK(langsam.loop.tempo.empty());

    const midi::MidiVorschau drums = midi::vorschau(*datei, o, 2, 2);
    CHECK(drums.startSchritt == 0);
    const Muster* schlag = drums.loop.findeMuster(QStringLiteral("Drums"));
    REQUIRE(schlag != nullptr);
    int schlaege = 0;
    for (const std::vector<double>& zeile : schlag->zeilen)
        for (std::size_t s = 0; s < zeile.size(); ++s)
            if (zeile[s] > 0.0)
            {
                ++schlaege;
                CHECK(s < 32);
            }
    CHECK(schlaege == 9);

    CHECK(midi::vorschau(*datei, o, 7, 4).loop.kanaele.empty());
}

TEST_CASE("Loop MIDI 35e: das mitgelieferte Beispiel band_demo.mid")
{
    // vom Arbeitsordner aus, wie die uebrigen mitgelieferten Dateien ohne Qt-Anwendung
    QString meldung;
    const auto datei = liesMidiDatei(QStringLiteral("asset/loop/midi/band_demo.mid"), &meldung);
    INFO(meldung.toStdString());
    REQUIRE(datei);
    CHECK_FALSE(datei->beschaedigt);
    CHECK(datei->ohneEnde == 0);
    CHECK(midi::stimmenNamen(*datei) == QStringList{QStringLiteral("E-Piano"), QStringLiteral("Bass"), QStringLiteral("Saxophone"),
                                                    QStringLiteral("Strings"), QStringLiteral("Drums")});
    const midi::MidiOptionen o = midi::vorschlag(*datei);
    CHECK(o.schritteJeSchlag == 4);
    CHECK(midi::rasterAnteil(*datei, 4) < 0.5);  // gespielt, nicht notiert
    CHECK(o.stimmen[0].instrument == QStringLiteral("tine_electric_piano"));
    CHECK(o.stimmen[1].instrument == QStringLiteral("finger_bass"));
    CHECK(o.stimmen[2].instrument == QStringLiteral("sax"));
    CHECK(o.stimmen[3].instrument == QStringLiteral("strings"));

    // was der Import nicht so uebernimmt: der letzte Takt im 2/4 und zwei Schlaege der Triole — sonst nichts
    const auto [loop, m] = midi::alsLoop(*datei, o);
    midi::MidiMeldungen erwartet;
    erwartet.taktwechsel = 1;
    erwartet.schlaegeVerschoben = 2;
    CHECK(m == erwartet);
    CHECK(loop.durchlaufTakte() == 16);
    CHECK(loop.tempo.size() == 10);  // fuenf Spruenge des Ritardandos
    REQUIRE(loop.kanaele.size() == 5);
    CHECK(loop.kanaele[2].gainDb == 0.0);  // die Melodie steht vorn
    const Muster* sax = loop.findeMuster(QStringLiteral("Saxophone"));
    REQUIRE(sax != nullptr);
    CHECK_FALSE(sax->zeitspuren.von(Steuerspur::Pitch).empty());
    CHECK_FALSE(sax->zeitspuren.von(Steuerspur::Expression).empty());
    CHECK_FALSE(loop.findeMuster(QStringLiteral("E-Piano"))->zeitspuren.von(Steuerspur::Sustain).empty());
}

TEST_CASE("Loop MIDI 35d: Load... macht aus einer .mid einen neuen Loop")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    Buehne buehne;
    LoopPanel panel(buehne.dienste);  // nicht gezeigt
    CHECK_FALSE(panel.geladen());
    auto& laden = teil<QPushButton>(panel, "loopLoad");

    // --- Cancel: es bleibt alles, wie es war
    buehne.antwort = lege(ordner, QStringLiteral("band.mid"), band());
    laden.click();
    CHECK(buehne.fenster == 1);
    CHECK(buehne.filter.contains(QStringLiteral("*.mid")));
    CHECK_FALSE(panel.geladen());

    // --- das Fenster, bedient wie von Hand
    buehne.imFenster = [&](MidiFenster& f) {
        CHECK(f.windowTitle() == QStringLiteral("Import MIDI as new loop"));
        CHECK(teil<QLabel>(f, "midiFile").text() == QStringLiteral("band.mid"));
        // zwei Takte zu 2 s, acht zu 2,667 s
        CHECK(teil<QLabel>(f, "midiInfo").text() == QStringLiteral("10 bars (0:25), 4/4, 120 BPM with 1 tempo change"));
        CHECK(teil<QLabel>(f, "midiTrackName0").text() == QStringLiteral("Lead"));
        CHECK(teil<QLabel>(f, "midiTrackExtra0").text() == QStringLiteral("with Sustain"));
        {
            // die kleine Zeile muss zu lesen sein: sie hebt sich vom Grund ab
            auto& klein = teil<QLabel>(f, "midiTrackExtra0");
            const QColor schrift = klein.palette().color(klein.foregroundRole());
            const QColor grund = f.QWidget::palette().color(QPalette::Window);
            const double deckung = schrift.alphaF();
            CHECK(deckung * std::abs(schrift.lightnessF() - grund.lightnessF()) > 0.25);
        }
        CHECK(f.findChild<QLabel*>(QStringLiteral("midiTrackExtra1")) == nullptr);
        CHECK(teil<QLabel>(f, "midiTrackExtra2").text() == QStringLiteral("channel 10"));
        CHECK(teil<QComboBox>(f, "midiTrackSound0").currentData().toString() == QStringLiteral("lead"));
        CHECK(teil<QComboBox>(f, "midiTrackSound1").currentData().toString() == QStringLiteral("finger_bass"));
        CHECK(teil<QComboBox>(f, "midiTrackSound2").currentText().startsWith(QStringLiteral("Kit: ")));
        CHECK(teil<QComboBox>(f, "midiSteps").currentText() == QStringLiteral("4"));
        CHECK(teil<QLabel>(f, "midiGrid").text() == QStringLiteral("All notes lie on this grid."));
        CHECK(teil<QLabel>(f, "midiCount").text() == QStringLiteral("3 of 3 tracks"));
        CHECK(f.findChild<QSpinBox*>(QStringLiteral("midiStart")) == nullptr);
        // die Meldungen stehen vor dem Import da
        INFO(f.meldungen().join(QLatin1Char('\n')).toStdString());
        CHECK(f.meldungen().contains(QStringLiteral("1 time signature change: bar lines follow the first (4/4)")));
        CHECK(f.meldungen().contains(QStringLiteral("1 note outside A0 to C8 is left out")));
        CHECK(f.meldungen().contains(QStringLiteral("1 drum hit moves to the nearest step")));
        CHECK(f.meldungen().size() == 3);
        lege(f, QString());

        // --- Anspielen: ▶ wird ■, die andere Stimme loest ab, ■ haelt an
        auto& leadSpiel = teil<QToolButton>(f, "midiTrackPlay0");
        auto& bassSpiel = teil<QToolButton>(f, "midiTrackPlay1");
        leadSpiel.click();
        CHECK(panel.hoertVor());
        CHECK(panel.spieler().loop().findeMuster(QStringLiteral("Lead")) != nullptr);
        CHECK(leadSpiel.text() == QStringLiteral("■"));
        bassSpiel.click();
        CHECK(panel.hoertVor());
        CHECK(panel.spieler().loop().findeMuster(QStringLiteral("Bass")) != nullptr);
        CHECK(leadSpiel.text() == QStringLiteral("▶"));
        CHECK(bassSpiel.text() == QStringLiteral("■"));
        bassSpiel.click();
        CHECK_FALSE(panel.hoertVor());
        CHECK(bassSpiel.text() == QStringLiteral("▶"));

        // --- das Raster und das Einrasten gelten sofort
        teil<QComboBox>(f, "midiSteps").setCurrentIndex(teil<QComboBox>(f, "midiSteps").findData(3));
        CHECK(f.umsetzung().loop.schritteJeSchlag == 3);
        teil<QComboBox>(f, "midiSteps").setCurrentIndex(teil<QComboBox>(f, "midiSteps").findData(4));
        teil<QRadioButton>(f, "midiSnap").click();
        CHECK(f.optionen().einrasten);
        teil<QRadioButton>(f, "midiAsPlayed").click();
        CHECK_FALSE(f.optionen().einrasten);

        // --- das Instrument: aus der Liste, ueber Browse... (Use), nicht mit dem Mausrad
        auto& klang = teil<QComboBox>(f, "midiTrackSound0");
        waehle(klang, QStringLiteral("flute"));
        CHECK(f.optionen().stimmen[0].instrument == QStringLiteral("flute"));
        QWheelEvent rad(QPointF(5, 5), QPointF(5, 5), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(&klang, &rad);
        CHECK(klang.currentData().toString() == QStringLiteral("flute"));
        f.waehleInstrument(0, false);
        REQUIRE(f.palette() != nullptr);
        CHECK(f.palette()->gewaehlt() == QStringLiteral("flute"));
        REQUIRE(f.palette()->waehle(QStringLiteral("violin")));
        REQUIRE(f.palette()->spieleAn());  // ein Ton, auch ohne geladenen Loop
        CHECK(panel.hoertVor());
        CHECK(leadSpiel.text() == QStringLiteral("▶"));
        REQUIRE(f.palette()->verwende());
        CHECK(klang.currentData().toString() == QStringLiteral("violin"));
        CHECK_FALSE(f.setzeKlang(0, QStringLiteral("gibt_es_nicht")));
        CHECK_FALSE(f.setzeKlang(9, QStringLiteral("violin")));

        // --- abwaehlen: ohne Spur kein Import
        for (const char* name : {"midiTrackOn0", "midiTrackOn1", "midiTrackOn2"}) teil<QCheckBox>(f, name).click();
        CHECK_FALSE(teil<QPushButton>(f, "midiImport").isEnabled());
        CHECK(teil<QLabel>(f, "midiCount").text() == QStringLiteral("0 of 3 tracks"));
        for (const char* name : {"midiTrackOn0", "midiTrackOn2"}) teil<QCheckBox>(f, name).click();
        CHECK(teil<QLabel>(f, "midiCount").text() == QStringLiteral("2 of 3 tracks"));
        teil<QPushButton>(f, "midiImport").click();
        return f.result();
    };
    laden.click();
    CHECK(buehne.fenster == 2);
    CHECK_FALSE(panel.hoertVor());  // mit dem Fenster endet das Anspielen
    REQUIRE(panel.geladen());
    CHECK(panel.datei().isEmpty());
    CHECK(panel.ungespeichert());
    const Loop& loop = panel.loop();
    REQUIRE(loop.kanaele.size() == 2);
    CHECK(loop.kanaele[0].name == QStringLiteral("Lead"));
    CHECK(loop.kanaele[1].name == QStringLiteral("Drums"));
    CHECK(loop.findeMuster(QStringLiteral("Lead"))->instrument == QStringLiteral("violin"));
    CHECK(loop.bpm == 120.0);
    CHECK(loop.tempo.size() == 2);
    CHECK(loop.tags.titel == QStringLiteral("Band"));
    CHECK(panel.taktachse()->loop() == loop);

    // --- keine MIDI-Datei: eine Meldung, der Loop bleibt
    const Loop vorher = loop;
    CHECK_FALSE(panel.ladeMidi(lege(ordner, QStringLiteral("falsch.mid"), "kein MIDI")));
    CHECK(teil<QLabel>(panel, "loopReport").text().contains(QStringLiteral("falsch.mid is not a MIDI file.")));
    CHECK(panel.loop() == vorher);
    CHECK(buehne.fenster == 2);

    if (const QString echte = qEnvironmentVariable("LUMIVIZ_MIDI_FENSTER_DATEI"); !echte.isEmpty())
    {
        buehne.imFenster = [&](MidiFenster& f) {
            lege(f, QStringLiteral("_file"));
            return static_cast<int>(QDialog::Rejected);
        };
        CHECK_FALSE(panel.ladeMidi(echte));
    }
}

TEST_CASE("Loop MIDI 35d: Import MIDI tracks... setzt Spuren in den offenen Loop, ein Schritt fuer Undo")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    Buehne buehne;
    LoopPanel panel(buehne.dienste);
    panel.neu();
    Loop basis = panel.loop();
    basis.bpm = 100.0;
    basis.schlaegeJeTakt = 3;
    basis.richte();
    panel.setzeLoop(basis);
    Taktachse* achse = panel.taktachse();
    achse->resize(1200, 300);
    ICommandBus* bus = buehne.dienste.tryResolve<ICommandBus>();
    REQUIRE(bus != nullptr);

    const auto rechtsAufTakt = [&](int takt) {
        const QPoint ort(achse->xVonTakt(takt) + 3, achse->height() - 5);  // unter den Kanaelen
        QContextMenuEvent ereignis(QContextMenuEvent::Mouse, ort, achse->mapToGlobal(ort));
        QCoreApplication::sendEvent(achse, &ereignis);
    };

    // --- keine MIDI-Datei: eine Meldung, kein Fenster
    buehne.antwort = lege(ordner, QStringLiteral("falsch.mid"), "kein MIDI");
    rechtsAufTakt(2);
    CHECK(buehne.meldungen == QStringList{QStringLiteral("falsch.mid is not a MIDI file.")});
    CHECK(buehne.fenster == 0);

    buehne.antwort = lege(ordner, QStringLiteral("band.mid"), band());
    buehne.imFenster = [&](MidiFenster& f) {
        CHECK(f.windowTitle() == QStringLiteral("Import MIDI tracks into this loop"));
        // der Kopf beschreibt die Datei, nicht das Raster des Loops
        CHECK(teil<QLabel>(f, "midiInfo").text().startsWith(QStringLiteral("10 bars (0:25), 4/4, 120 BPM")));
        CHECK_FALSE(teil<QComboBox>(f, "midiSteps").isEnabled());
        CHECK(teil<QSpinBox>(f, "midiStart").value() == 3);  // der Takt unter der Maus
        CHECK(teil<QLabel>(f, "midiTempoStays").text().contains(QStringLiteral("100 BPM")));
        INFO(f.meldungen().join(QLatin1Char('\n')).toStdString());
        CHECK(f.meldungen().contains(QStringLiteral("The file is in 4/4, this loop has 3 beats per bar: bar lines follow this loop")));
        CHECK(f.meldungen().contains(QStringLiteral("The tempo changes of the file are left out")));
        CHECK(f.meldungen().size() == 4);  // der Wechsel der Taktart steht nicht noch einmal da
        lege(f, QStringLiteral("_tracks"));
        teil<QToolButton>(f, "midiTrackPlay0").click();
        CHECK(panel.hoertVor());
        CHECK(panel.spieler().loop().bpm == 100.0);
        teil<QCheckBox>(f, "midiTrackOn2").click();
        teil<QSpinBox>(f, "midiStart").setValue(5);
        return static_cast<int>(QDialog::Accepted);
    };
    rechtsAufTakt(2);
    CHECK(buehne.fenster == 1);
    CHECK_FALSE(panel.hoertVor());
    REQUIRE(panel.loop().kanaele.size() == basis.kanaele.size() + 2);
    CHECK(panel.loop().bpm == 100.0);
    CHECK(panel.loop().tempo.empty());
    CHECK(panel.loop().schlaegeJeTakt == 3);
    const Kanal& bass = panel.loop().kanaele.back();
    CHECK(bass.name == QStringLiteral("Bass"));
    REQUIRE(bass.clips.size() == 1);
    CHECK(bass.clips[0].startTakt == 4);

    // --- ein Schritt fuer Undo, auch wieder vor
    const Loop danach = panel.loop();
    REQUIRE(bus->undo());
    CHECK(panel.loop() == basis);
    REQUIRE(bus->redo());
    CHECK(panel.loop() == danach);
}
