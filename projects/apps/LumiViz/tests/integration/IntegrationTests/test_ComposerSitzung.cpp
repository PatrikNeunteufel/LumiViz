/**
 ****************************************************************************************
 * @file   test_ComposerSitzung.cpp
 * @brief  Composer, Stufe C2b: die Sitzung — geladen ist nicht an, Transport,
 *         das Ende, der Stand ueber den Neustart
 *         (docs/ui/Composer_Konzept.md §7, §8)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Alles ueber die echte Fassade (`VisualizerWidget` mit Render-Thread und
 * Fenster): nur so zeigt sich, ob das Bild wirklich von der Komposition bzw.
 * wieder von der Kette kommt. Die Einstellungen liegen in einem eigenen
 * QSettings-Bereich und werden am Ende geloescht.
 *
 * Rueckbau (Konzept §12): diese Datei loeschen, Zeile in Source.cmake nehmen.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestFenster.hpp"
#include "UI/panels/KaraokePanel.hpp"
#include "UI/widgets/VisualizerWidget.hpp"
#include "composer/AppConnection.hpp"
#include "composer/ImageSource.hpp"
#include "composer/Composition.hpp"
#include "composer/Session.hpp"
#include "services/EventBus.hpp"
#include "services/ServiceContainer.hpp"
#include "services/events/UIEvents.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"

#include <QApplication>
#include <QColor>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QImage>
#include <QMutexLocker>
#include <QSettings>
#include <QTemporaryDir>
#include <QThread>

#include <climits>
#include <functional>
#include <variant>

using namespace lumi::multieffect;
using namespace lumi::composer;

namespace
{

/// Eigener QSettings-Bereich fuer die Dauer des Tests, danach leer.
struct EigeneEinstellungen
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    EigeneEinstellungen()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("ComposerSitzung"));
        QSettings().clear();
    }
    ~EigeneEinstellungen()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

QString farbPreset(const QTemporaryDir& dir, const QString& name, uint32_t farbe)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    ClearParams cp;
    cp.color = farbe;
    clear.params = cp;
    root.children.push_back(std::move(clear));
    const QString pfad = dir.filePath(name);
    REQUIRE(saveChainToFile(root, pfad));
    return pfad;
}

QString kompositionsDatei(const QTemporaryDir& dir, const QString& name, const QString& preset,
                          std::int64_t laengeMs)
{
    VisualClip c;
    c.file = preset;
    c.startMs = 0;
    c.endMs = laengeMs;
    Channel k;
    k.art = ChannelKind::Visual;
    k.name = QStringLiteral("CH1");
    k.clips = {c};
    Composition komposition;
    komposition.channels.push_back(k);
    const QString pfad = dir.filePath(name);
    REQUIRE(saveComposition(komposition, pfad));
    return pfad;
}

bool warte(const std::function<bool()>& bedingung, int hoechstensMs = 8000)
{
    QElapsedTimer uhr;
    uhr.start();
    while (!bedingung())
    {
        if (uhr.elapsed() > hoechstensMs) return false;
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(2);
    }
    return true;
}

}  // namespace

TEST_SUITE("ComposerSitzung")
{
    TEST_CASE("C2b Sitzung: geladen ist nicht an — Composer on, Transport, Ende und Neustart ueber die Fassade")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString rot = farbPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString lang = kompositionsDatei(dir, QStringLiteral("lang.lvcomp"), rot, 60000);
        const QString kurz = kompositionsDatei(dir, QStringLiteral("kurz.lvcomp"), rot, 300);

        ServiceContainer dienste;
        VisualizerWidget widget(dienste);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testfenster::platziere(widget);
        widget.show();

        QImage aufnahme;
        int aufnahmen = 0;
        QObject::connect(&widget, &VisualizerWidget::frameCaptured, &app,
                         [&](const QImage& bild) {
                             aufnahme = bild;
                             ++aufnahmen;
                         });
        const auto nimmAuf = [&]() {
            const int vorher = aufnahmen;
            widget.requestScreenshot();
            return warte([&] { return aufnahmen > vorher; });
        };
        const auto mitte = [&]() {
            return aufnahme.pixelColor(aufnahme.width() / 2, aufnahme.height() / 2);
        };
        // sicher ein Bild NACH dem letzten Eingriff
        const auto bildJetzt = [&]() {
            REQUIRE(nimmAuf());
            REQUIRE(nimmAuf());
            return mitte();
        };
        if (!widget.hasVisualizer() || !nimmAuf())
        {
            MESSAGE("Kein Visualizer oder kein sichtbares Fenster (Headless?) — uebersprungen");
            return;
        }
        const QColor kRot(255, 0, 0);

        CHECK(Session::find(widget) == nullptr);
        Session& sitzung = Session::forWidget(widget);
        CHECK(Session::find(widget) == &sitzung);
        CHECK(&Session::forWidget(widget) == &sitzung);  // eine je Fenster
        int aenderungen = 0;
        QObject::connect(&sitzung, &Session::changed, &app, [&] { ++aenderungen; });

        SUBCASE("geladen ist nicht an; Composer on zeigt die gemerkte Stelle, angehalten")
        {
            // ohne Komposition tut nichts etwas
            sitzung.setAn(true);
            sitzung.play();
            CHECK_FALSE(sitzung.an());
            CHECK_FALSE(sitzung.loaded());
            CHECK(sitzung.lengthMs() == 0);

            REQUIRE(sitzung.load(lang));
            CHECK(aenderungen >= 1);
            CHECK(sitzung.loaded());
            CHECK_FALSE(sitzung.an());
            CHECK_FALSE(isCompositionRunning(widget));
            CHECK(sitzung.lengthMs() == 60000);
            CHECK(sitzung.composition().channels.size() == 1);
            CHECK(bildJetzt() != kRot);  // die Kette liefert das Bild

            // vorbereiten bei ausgeschaltetem Composer: die Stelle wird gemerkt
            sitzung.jumpTo(20000);
            CHECK(sitzung.positionMs() == 20000);
            sitzung.jumpTo(999999);
            CHECK(sitzung.positionMs() == 60000);  // geklemmt
            sitzung.jumpTo(20000);

            sitzung.setAn(true);
            REQUIRE(sitzung.an());
            CHECK(isCompositionRunning(widget));
            CHECK_FALSE(sitzung.running());
            CHECK(sitzung.positionMs() == 20000);
            CHECK(bildJetzt() == kRot);
            CHECK(sitzung.positionMs() == 20000);  // steht

            // Play, Pause, Sprung im Lauf, Stopp
            sitzung.play();
            CHECK(sitzung.running());  // sofort, nicht erst nach dem naechsten Bild
            REQUIRE(warte([&] { return sitzung.positionMs() > 20050; }));
            sitzung.pause();
            CHECK_FALSE(sitzung.running());
            const std::int64_t gehalten = sitzung.positionMs();
            REQUIRE(nimmAuf());
            CHECK(sitzung.positionMs() == gehalten);
            sitzung.play();
            sitzung.jumpTo(40000);
            CHECK(sitzung.running());
            CHECK(sitzung.positionMs() >= 40000);
            sitzung.stop();
            CHECK_FALSE(sitzung.running());
            CHECK(sitzung.positionMs() == 0);
            CHECK(sitzung.an());  // Stopp schaltet nicht aus

            // Composer aus: die Kette liefert wieder das Bild, die Stelle bleibt
            sitzung.jumpTo(31000);
            sitzung.setAn(false);
            CHECK_FALSE(sitzung.an());
            CHECK(sitzung.loaded());
            CHECK(sitzung.positionMs() == 31000);
            CHECK(bildJetzt() != kRot);

            // Play bei ausgeschaltetem Composer schaltet ihn ein
            sitzung.play();
            CHECK(sitzung.an());
            CHECK(sitzung.running());
            CHECK(sitzung.positionMs() >= 31000);

            sitzung.unload();
            CHECK_FALSE(sitzung.an());
            CHECK_FALSE(sitzung.loaded());
            CHECK(sitzung.file().isEmpty());
            sitzung.unload();  // zweimal schadet nicht
        }

        SUBCASE("C3a bearbeiten: die geaenderte Fassung laeuft an derselben Stelle weiter; gespeichert wird in die Datei")
        {
            // ohne Komposition gibt es nichts zu bearbeiten
            Composition leer;
            sitzung.applyComposition(leer);
            CHECK_FALSE(sitzung.loaded());
            CHECK_FALSE(sitzung.unsaved());
            CHECK_FALSE(sitzung.save());

            REQUIRE(sitzung.openFile(lang));
            const int ladung = sitzung.loadCount();
            sitzung.jumpTo(20000);
            REQUIRE(sitzung.running());
            int bearbeitet = 0;
            QObject::connect(&sitzung, &Session::compositionEdited, &app, [&] { ++bearbeitet; });

            // dieselbe Fassung noch einmal: nichts geschieht
            sitzung.applyComposition(sitzung.composition());
            CHECK(bearbeitet == 0);
            CHECK_FALSE(sitzung.unsaved());

            // der Clip endet frueher: laeuft weiter, die Stelle bleibt, die Laenge folgt
            Composition kuerzer = sitzung.composition();
            kuerzer.channels[0].clips[0].endMs = 40000;
            sitzung.applyComposition(kuerzer);
            CHECK(bearbeitet == 1);
            CHECK(sitzung.unsaved());
            CHECK(sitzung.an());
            CHECK(sitzung.running());
            CHECK(sitzung.lengthMs() == 40000);
            CHECK(sitzung.positionMs() >= 20000);
            CHECK(sitzung.positionMs() < 30000);
            CHECK(sitzung.loadCount() == ladung);  // bearbeitet ist nicht neu geladen
            CHECK(bildJetzt() == kRot);

            // kuerzer als die Stelle: die Uhr steht am neuen Ende
            kuerzer.channels[0].clips[0].endMs = 5000;
            sitzung.applyComposition(kuerzer);
            CHECK(sitzung.positionMs() == 5000);
            CHECK_FALSE(sitzung.running());

            // zurueck auf die Fassung der Datei: nichts mehr offen
            Composition wieLang;
            REQUIRE(loadComposition(lang, wieLang));
            sitzung.applyComposition(wieLang);
            CHECK_FALSE(sitzung.unsaved());

            // speichern unter anderem Namen: das ist danach die geladene Datei
            sitzung.applyComposition(kuerzer);
            const QString kopie = dir.filePath(QStringLiteral("kopie.lvcomp"));
            REQUIRE(sitzung.saveTo(kopie));
            CHECK_FALSE(sitzung.unsaved());
            CHECK(sitzung.file() == QFileInfo(kopie).absoluteFilePath());
            Composition gelesen;
            REQUIRE(loadComposition(kopie, gelesen));
            CHECK(gelesen.channels[0].clips[0].endMs == 5000);
            REQUIRE(loadComposition(lang, gelesen));
            CHECK(gelesen.channels[0].clips[0].endMs == 60000);  // die alte Datei blieb

            // bei ausgeschaltetem Composer: die gemerkte Stelle bleibt im Clip
            sitzung.setAn(false);
            sitzung.jumpTo(4000);
            kuerzer.channels[0].clips[0].endMs = 2000;
            sitzung.applyComposition(kuerzer);
            CHECK(sitzung.positionMs() == 2000);
            REQUIRE(sitzung.save());
            CHECK(sitzung.loadCount() == ladung);
        }

        SUBCASE("C3c Sync on Effect Chain: am angeklickten Clip, sonst in Ruhe — und nie an etwas, das es nicht mehr gibt")
        {
            // Der Bus der App: Effect Chain und Visualizer Config folgen diesem Ereignis.
            struct BusFuerDieDauer
            {
                EventBus bus;
                BusFuerDieDauer() { Session::setBus(&bus); }
                ~BusFuerDieDauer() { Session::setBus(nullptr); }
            } dienst;
            std::vector<void*> gemeldet;
            dienst.bus.subscribe<VisualizerChangedEvent>(
                [&](const VisualizerChangedEvent& e) { gemeldet.push_back(e.visualizerPtr); });
            void* const kette = static_cast<void*>(widget.visualizer());
            const auto alsMeldung = [](MultiEffectVisualizer* r) {
                return static_cast<void*>(static_cast<IVisualizer*>(r));
            };

            // CH1: Rot 0–30 s, Blau 30–60 s
            const QString blau = farbPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);
            Composition k;
            Channel kanal;
            kanal.name = QStringLiteral("CH1");
            VisualClip a;
            a.file = rot;
            a.startMs = 0;
            a.endMs = 30000;
            VisualClip b = a;
            b.file = blau;
            b.startMs = 30000;
            b.endMs = 60000;
            kanal.clips = {a, b};
            k.channels = {kanal};
            const QString zwei = dir.filePath(QStringLiteral("zwei.lvcomp"));
            REQUIRE(saveComposition(k, zwei));

            // geladen, Composer aus: Effect Chain bleibt an der Kette — nichts wird gemeldet
            REQUIRE(sitzung.load(zwei));
            CHECK(sitzung.slur() == Session::Slur::Chain);
            CHECK(gemeldet.empty());

            // Composer an, Sync aus: Effect Chain ruht (zuletzt gemeldet: nichts)
            CHECK_FALSE(sitzung.sync());
            sitzung.setAn(true);
            CHECK(sitzung.slur() == Session::Slur::Idle);
            REQUIRE(gemeldet.size() == 2);
            CHECK(gemeldet[0] == kette);  // erst die Kette — Visualizer Config uebergeht „nichts"
            CHECK(gemeldet[1] == nullptr);

            // Sync an, aber kein Clip angeklickt: ruht weiter
            sitzung.setSync(true);
            CHECK(QSettings().value(QStringLiteral("composer/syncEffectChain")).toBool());
            CHECK(sitzung.slur() == Session::Slur::Idle);

            // ein Clip angeklickt: Effect Chain haengt an seinem Renderer
            sitzung.selectClip(0, 0);
            REQUIRE(warte([&] { return sitzung.slur() == Session::Slur::Clip; }));
            MultiEffectVisualizer* const erster = sitzung.boundRenderer();
            REQUIRE(erster != nullptr);
            CHECK(gemeldet.back() == alsMeldung(erster));
            CHECK(gemeldet.back() != kette);
            CHECK(bildJetzt() == kRot);

            // seine Kette aendern, wie es Effect Chain tut: sofort im Bild — auch bei stehender Uhr
            CHECK_FALSE(sitzung.running());
            const QColor kGruen(0, 255, 0);
            {
                ChainNode wurzel;
                wurzel.params = ListParams{};
                ChainNode fuellen;
                ClearParams cp;
                cp.color = 0x00FF00;
                fuellen.params = cp;
                wurzel.children.push_back(std::move(fuellen));
                QMutexLocker halt(&widget.renderMutex());
                (void)erster->setChain(std::move(wurzel));
            }
            CHECK(bildJetzt() == kGruen);

            // die Komposition bearbeiten (der Clip wird kuerzer, der andere rueckt vor):
            // derselbe Renderer, die geaenderte Kette bleibt, nichts wird neu gemeldet
            const auto meldungen = gemeldet.size();
            Composition bearbeitet = sitzung.composition();
            bearbeitet.channels[0].clips[0].endMs = 20000;
            bearbeitet.channels[0].clips[1].startMs = 20000;
            sitzung.applyComposition(bearbeitet);
            REQUIRE(warte([&] { return sitzung.lengthMs() == 60000; }));
            for (int i = 0; i < 12; ++i) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            CHECK(bildJetzt() == kGruen);
            CHECK(sitzung.slur() == Session::Slur::Clip);
            CHECK(sitzung.boundRenderer() == erster);
            CHECK(gemeldet.size() == meldungen);

            // der Clip zieht an einen anderen Platz (hinter den zweiten): die Auswahl nennt ihn
            // unter seiner neuen Nummer — immer noch derselbe Renderer
            Composition vertauscht = sitzung.composition();
            vertauscht.channels[0].clips[0].startMs = 70000;
            vertauscht.channels[0].clips[0].endMs = 90000;
            sitzung.selectClip(0, 1);  // wie das Panel: erst die Auswahl,
            sitzung.applyComposition(vertauscht);  // dann die neue Fassung
            for (int i = 0; i < 12; ++i) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            REQUIRE(nimmAuf());
            CHECK(sitzung.composition().channels[0].clips[1].file == rot);
            CHECK(sitzung.slur() == Session::Slur::Clip);
            CHECK(sitzung.boundRenderer() == erster);
            CHECK(gemeldet.size() == meldungen);

            // ein anderer Clip angeklickt: erst zurueck an die Kette, dann an den neuen
            sitzung.selectClip(0, 0);  // Blau
            REQUIRE(warte([&] {
                return sitzung.slur() == Session::Slur::Clip && sitzung.boundRenderer() != erster;
            }));
            MultiEffectVisualizer* const zweiter = sitzung.boundRenderer();
            REQUIRE(zweiter != nullptr);
            REQUIRE(gemeldet.size() >= meldungen + 2);
            CHECK(gemeldet[gemeldet.size() - 2] == kette);
            CHECK(gemeldet.back() == alsMeldung(zweiter));

            // der angeklickte Clip wird geloescht: Effect Chain ruht — der Zeiger, den sie
            // bis dahin hielt, blieb gueltig (hier: der Lauf endet nicht in einem Absturz)
            Composition ohne = sitzung.composition();
            ohne.channels[0].clips.erase(ohne.channels[0].clips.begin());
            sitzung.selectClip(-1, -1);
            sitzung.applyComposition(ohne);
            REQUIRE(warte([&] { return sitzung.slur() == Session::Slur::Idle; }));
            CHECK(gemeldet.back() == nullptr);
            CHECK(gemeldet[gemeldet.size() - 2] == kette);

            // wieder der verbliebene Clip (Rot mit der geaenderten Kette — sie ging mit dem
            // Abwaehlen verloren: er laedt neu aus seiner Datei)
            sitzung.selectClip(0, 0);
            REQUIRE(warte([&] { return sitzung.slur() == Session::Slur::Clip; }));
            CHECK(sitzung.boundRenderer() != nullptr);

            // Sync aus: ruht; Composer aus: zurueck an die Kette der App
            sitzung.setSync(false);
            CHECK(sitzung.slur() == Session::Slur::Idle);
            CHECK(gemeldet.back() == nullptr);
            sitzung.setSync(true);
            REQUIRE(warte([&] { return sitzung.slur() == Session::Slur::Clip; }));
            sitzung.setAn(false);
            CHECK(sitzung.slur() == Session::Slur::Chain);
            CHECK(gemeldet.back() == kette);
            CHECK(bildJetzt() != kGruen);

            // ohne Bus (das Composer-Panel gab es nie): nichts wird gemeldet, nichts gebunden
            Session::setBus(nullptr);
            const auto vorher = gemeldet.size();
            sitzung.setAn(true);
            for (int i = 0; i < 6; ++i) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            CHECK(sitzung.slur() == Session::Slur::Chain);
            CHECK(gemeldet.size() == vorher);
            sitzung.unload();
        }

        SUBCASE("S101 Karaoke-Panel bei laufendem Composer (Befund Patrik): es bleibt an der Ebene der App — und der Composer zieht nach")
        {
            using lumi::multieffect::LyricsParams;
            MultiEffectVisualizer::setKaraokeAblage(dir.filePath(QStringLiteral("karaoke/current.lvkar")));
            MultiEffectVisualizer::setKaraokeEbene(false);
            struct Aufraeumen
            {
                ~Aufraeumen()
                {
                    Session::setBus(nullptr);
                    MultiEffectVisualizer::setKaraokeEbene(false);
                    MultiEffectVisualizer::setKaraokeAblage(QString());
                }
            } aufraeumen;

            // die Karaoke-Ebene gibt es nur am Multi Effect (das Fenster beginnt mit Pulsing)
            REQUIRE(widget.setVisualizer(QStringLiteral("multieffect")));
            REQUIRE(nimmAuf());
            auto* const kette = dynamic_cast<MultiEffectVisualizer*>(widget.visualizer());
            REQUIRE(kette != nullptr);
            const auto yShiftVon = [&](const MultiEffectVisualizer* r) {
                QMutexLocker halt(&widget.renderMutex());
                return std::get<LyricsParams>(r->karaokeKette().children[0].params).yShift;
            };
            const int vorgabe = yShiftVon(kette);
            // zwei Karaoke-Presets, am Feld „Y shift" zu unterscheiden
            const auto presetMit = [&](const QString& name, int yShift) {
                MultiEffectVisualizer v;
                std::get<LyricsParams>(v.karaokeKette().children[0].params).yShift = yShift;
                const QString pfad = dir.filePath(name);
                REQUIRE(v.speichereKaraokeDatei(pfad));
                return pfad;
            };
            const QString eins = presetMit(QStringLiteral("Eins.lvkar"), vorgabe - 20);
            const QString zwei = presetMit(QStringLiteral("Zwei.lvkar"), vorgabe - 40);

            // ein Bus fuer Panel und Composer, wie in der App
            ServiceContainer panelDienste;
            panelDienste.registerInstance<IEventBus>(std::make_unique<EventBus>());
            IEventBus* const bus = panelDienste.tryResolve<IEventBus>();
            Session::setBus(bus);
            KaraokePanel panel(panelDienste);
            panel.resize(520, 700);
            testfenster::platziere(panel);
            panel.show();
            bus->publish(VisualizerChangedEvent("multieffect", "Multi Effect", widget.visualizer(),
                                                &widget.renderMutex()));
            QCoreApplication::processEvents();

            // Composer aus: laden geht, wie immer
            REQUIRE(panel.loadFile(eins));
            CHECK(yShiftVon(kette) == vorgabe - 20);

            // Composer an, Sync aus: Effect Chain ruht — das Karaoke-Panel nicht
            REQUIRE(sitzung.load(lang));
            sitzung.setAn(true);
            CHECK(sitzung.slur() == Session::Slur::Idle);
            // die Ebene an: der Composer rechnet sie in einem eigenen Renderer
            // (dem Traeger) — er zeigt die Ebene der App
            MultiEffectVisualizer::setKaraokeEbene(true);
            const auto yShiftTraeger = [&]() {
                QMutexLocker halt(&widget.renderMutex());
                const auto* q = dynamic_cast<const ImageSource*>(widget.imageSource());
                const MultiEffectVisualizer* t = q != nullptr ? q->karaokeHolderViewOnly() : nullptr;
                return t != nullptr ? std::get<LyricsParams>(t->karaokeKette().children[0].params).yShift
                                    : INT_MIN;
            };
            REQUIRE(warte([&] { return yShiftTraeger() == vorgabe - 20; }));

            CHECK(panel.loadFile(zwei));
            CHECK(yShiftVon(kette) == vorgabe - 40);
            CHECK(warte([&] { return yShiftTraeger() == vorgabe - 40; }));  // der Composer zieht nach

            // eine Einstellung, wie sie der Editor des Panels macht — ohne Datei
            {
                QMutexLocker halt(&widget.renderMutex());
                std::get<LyricsParams>(kette->karaokeKette().children[0].params).yShift = vorgabe - 60;
                (void)kette->recompileKaraoke();
                kette->merkeKaraokeStand();  // sonst fragt das naechste Laden nach dem Ungespeicherten
            }
            CHECK(warte([&] { return yShiftTraeger() == vorgabe - 60; }));

            // Sync an einem Clip: Effect Chain haengt an seinem Renderer — das
            // Karaoke-Panel weiter an der Ebene der App
            sitzung.setSync(true);
            sitzung.selectClip(0, 0);
            REQUIRE(warte([&] { return sitzung.slur() == Session::Slur::Clip; }));
            CHECK(panel.loadFile(eins));
            CHECK(yShiftVon(kette) == vorgabe - 20);
            CHECK(warte([&] { return yShiftTraeger() == vorgabe - 20; }));

            // Ebene aus und wieder an: der neue Traeger beginnt mit der Ebene
            // der App, nicht mit dem Stand der Ablage
            {
                QMutexLocker halt(&widget.renderMutex());
                std::get<LyricsParams>(kette->karaokeKette().children[0].params).yShift = vorgabe - 80;
                (void)kette->recompileKaraoke();
            }
            MultiEffectVisualizer::setKaraokeEbene(false);
            REQUIRE(warte([&] { return yShiftTraeger() == INT_MIN; }));
            MultiEffectVisualizer::setKaraokeEbene(true);
            CHECK(warte([&] { return yShiftTraeger() == vorgabe - 80; }));

            sitzung.setSync(false);
            sitzung.setAn(false);
            sitzung.unload();
        }

        SUBCASE("C3c Speichern: die Kette eines Clips geht unter neuem Namen weg — das Original bleibt, gewaehlte Clips wechseln mit")
        {
            struct BusFuerDieDauer
            {
                EventBus bus;
                BusFuerDieDauer() { Session::setBus(&bus); }
                ~BusFuerDieDauer() { Session::setBus(nullptr); }
            } dienst;
            int gemeldet = 0;
            dienst.bus.subscribe<VisualizerChangedEvent>([&](const VisualizerChangedEvent&) { ++gemeldet; });

            // dreimal dasselbe Preset: CH1 0–10 s und 20–30 s, CH2 0–10 s
            Composition k;
            Channel eins;
            eins.name = QStringLiteral("CH1");
            VisualClip a;
            a.file = rot;
            a.startMs = 0;
            a.endMs = 10000;
            VisualClip b = a;
            b.startMs = 20000;
            b.endMs = 30000;
            eins.clips = {a, b};
            Channel zwei;
            zwei.name = QStringLiteral("CH2");
            zwei.clips = {a};
            k.channels = {eins, zwei};
            const QString datei = dir.filePath(QStringLiteral("drei.lvcomp"));
            REQUIRE(saveComposition(k, datei));
            REQUIRE(sitzung.load(datei));

            // ohne gebundenen Clip gibt es nichts zu speichern
            const QString gruenDatei = dir.filePath(QStringLiteral("Gruen.lvfx"));
            CHECK(sitzung.boundFile().isEmpty());
            CHECK(sitzung.otherClipsWithFile().empty());
            CHECK_FALSE(sitzung.saveClipChain(gruenDatei));
            CHECK_FALSE(isClipChainBound(widget));

            sitzung.setSync(true);
            sitzung.setAn(true);
            sitzung.selectClip(0, 0);
            REQUIRE(warte([&] { return sitzung.slur() == Session::Slur::Clip; }));
            CHECK(isClipChainBound(widget));
            MultiEffectVisualizer* const renderer = sitzung.boundRenderer();
            CHECK(QFileInfo(sitzung.boundFile()) == QFileInfo(rot));
            CHECK_FALSE(sitzung.boundChainHasHostGroup());
            const auto andere = sitzung.otherClipsWithFile();
            REQUIRE(andere.size() == 2);
            CHECK(andere[0] == std::pair<int, int>{0, 1});
            CHECK(andere[1] == std::pair<int, int>{1, 0});

            // die Kette gruen machen (wie in Effect Chain)
            {
                ChainNode wurzel;
                wurzel.params = ListParams{};
                ChainNode fuellen;
                ClearParams cp;
                cp.color = 0x00FF00;
                fuellen.params = cp;
                wurzel.children.push_back(std::move(fuellen));
                QMutexLocker halt(&widget.renderMutex());
                (void)renderer->setChain(std::move(wurzel));
                // (`setChain` merkt den Stand selbst als gespeichert — ob die
                // Kette als geaendert gilt, prueft dieser Test darum nicht)
            }

            // ueber das Original geht es nicht
            CHECK_FALSE(sitzung.saveClipChain(rot));
            CHECK(QFileInfo(sitzung.boundFile()) == QFileInfo(rot));

            // unter neuem Namen: dieser Clip und der in CH2 wechseln, der zweite in CH1 nicht
            const int meldungen = gemeldet;
            REQUIRE(sitzung.saveClipChain(gruenDatei, {{1, 0}}));
            const auto& kanaele = sitzung.composition().channels;
            CHECK(QFileInfo(kanaele[0].clips[0].file) == QFileInfo(gruenDatei));
            CHECK(QFileInfo(kanaele[1].clips[0].file) == QFileInfo(gruenDatei));
            CHECK(QFileInfo(kanaele[0].clips[1].file) == QFileInfo(rot));
            CHECK(sitzung.unsaved());  // die Komposition verweist jetzt anders
            {
                QMutexLocker halt(&widget.renderMutex());
                CHECK_FALSE(renderer->ketteGeaendert());  // die Kette gilt als gespeichert
            }
            // die neue Datei traegt die geaenderte Kette, das Original die alte
            ChainNode gelesen;
            QStringList bericht;
            REQUIRE(loadChainFromFile(gruenDatei, gelesen, &bericht));
            REQUIRE(gelesen.children.size() == 1);
            CHECK(std::get<ClearParams>(gelesen.children[0].params).color == 0x00FF00);
            REQUIRE(loadChainFromFile(rot, gelesen, &bericht));
            CHECK(std::get<ClearParams>(gelesen.children[0].params).color == 0xFF0000);

            // Effect Chain haengt weiter am selben Renderer — nichts wurde neu gemeldet
            for (int i = 0; i < 12; ++i) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            CHECK(sitzung.slur() == Session::Slur::Clip);
            CHECK(sitzung.boundRenderer() == renderer);
            CHECK(gemeldet == meldungen);
            CHECK(sitzung.otherClipsWithFile().size() == 1);  // jetzt: der Clip in CH2
            // im Bild: CH1 gruen, darueber CH2 — auch gruen, neu geladen aus der neuen Datei
            CHECK(bildJetzt() == QColor(0, 255, 0));
            // an der Stelle des zweiten CH1-Clips laeuft weiter das Original
            sitzung.jumpTo(25000);
            CHECK(bildJetzt() == kRot);
            sitzung.unload();
        }

        SUBCASE("Oeffnen von Hand: spielt sofort — oder haelt am Anfang (Einstellung)")
        {
            CHECK_FALSE(Session::openHolds());
            REQUIRE(sitzung.openFile(lang));
            CHECK(sitzung.an());
            CHECK(sitzung.running());

            Session::setOpenHolds(true);
            REQUIRE(sitzung.openFile(lang));
            CHECK(sitzung.an());
            CHECK_FALSE(sitzung.running());
            CHECK(sitzung.positionMs() == 0);
            CHECK(bildJetzt() == kRot);

            // keine Komposition: es bleibt alles, wie es war
            CHECK_FALSE(sitzung.openFile(rot));
            CHECK(sitzung.an());
            CHECK(sitzung.file() == QFileInfo(lang).absoluteFilePath());
        }

        SUBCASE("das Ende: halten, an den Anfang, Composer aus — und die Schleife")
        {
            CHECK(Session::atEnd() == AtEnd::Hold);
            REQUIRE(sitzung.openFile(kurz));
            REQUIRE(warte([&] { return !sitzung.running(); }));
            CHECK(sitzung.an());
            CHECK(sitzung.positionMs() == 300);
            REQUIRE(nimmAuf());
            CHECK(sitzung.an());  // bleibt an
            sitzung.play();     // am Ende: von vorn
            CHECK(sitzung.running());
            CHECK(sitzung.positionMs() < 300);

            Session::setAtEnd(AtEnd::ToStart);
            CHECK(Session::atEnd() == AtEnd::ToStart);
            REQUIRE(warte([&] { return !sitzung.running() && sitzung.positionMs() == 0; }));
            CHECK(sitzung.an());

            Session::setAtEnd(AtEnd::ComposerOff);
            sitzung.play();
            REQUIRE(warte([&] { return !sitzung.an(); }));
            CHECK(sitzung.loaded());  // die Komposition bleibt im Panel
            CHECK(sitzung.positionMs() == 0);
            CHECK(bildJetzt() != kRot);

            // Schleife: laeuft ueber das Ende hinweg weiter, auch bei „Composer aus"
            sitzung.setLoop(true);
            CHECK(QSettings().value(QStringLiteral("composer/loop")).toBool());
            sitzung.play();
            QElapsedTimer uhr;
            uhr.start();
            REQUIRE(warte([&] { return uhr.elapsed() > 800; }));
            CHECK(sitzung.an());
            CHECK(sitzung.running());
            CHECK(sitzung.positionMs() < 300);
            // Schleife aus im Lauf: haelt wieder am Ende — hier: Composer aus
            sitzung.setLoop(false);
            REQUIRE(warte([&] { return !sitzung.an(); }));
        }

        SUBCASE("der Neustart: ohne Resume ins Panel, Composer aus — mit Resume der Stand vom Beenden")
        {
            CHECK_FALSE(Session::resumeAn());
            CHECK_FALSE(sitzung.redo());  // es gab nie eine

            REQUIRE(sitzung.openFile(lang));
            sitzung.jumpTo(25000);
            sitzung.saveState();  // wie bei aboutToQuit
            sitzung.unload();       // „neu gestartet"

            // Resume aus: die Komposition liegt im Panel, die Kette laeuft
            REQUIRE(sitzung.redo());
            CHECK(sitzung.loaded());
            CHECK(sitzung.file() == QFileInfo(lang).absoluteFilePath());
            CHECK_FALSE(sitzung.an());
            CHECK(sitzung.positionMs() == 0);
            CHECK(bildJetzt() != kRot);

            // Resume an: lief sie, laeuft sie von der Stelle an weiter
            Session::setResume(true);
            sitzung.unload();
            REQUIRE(sitzung.redo());
            CHECK(sitzung.an());
            CHECK(sitzung.running());
            CHECK(sitzung.positionMs() >= 25000);
            CHECK(sitzung.positionMs() < 40000);
            CHECK(bildJetzt() == kRot);

            // angehalten beendet: an der Stelle, angehalten
            sitzung.pause();
            sitzung.jumpTo(12000);
            sitzung.saveState();
            sitzung.unload();
            REQUIRE(sitzung.redo());
            CHECK(sitzung.an());
            CHECK_FALSE(sitzung.running());
            CHECK(sitzung.positionMs() == 12000);

            // Composer aus beendet: geladen, aus, die Stelle gemerkt
            sitzung.setAn(false);
            sitzung.saveState();
            sitzung.unload();
            REQUIRE(sitzung.redo());
            CHECK_FALSE(sitzung.an());
            CHECK(sitzung.positionMs() == 12000);

            // ohne Komposition beendet: der fruehere Stand bleibt nicht stehen
            sitzung.unload();
            sitzung.saveState();
            CHECK_FALSE(sitzung.redo());

            // der Weg des Starts (Naht N4) ueber die Fassade
            REQUIRE(sitzung.openFile(lang));
            sitzung.saveState();
            sitzung.unload();
            CHECK(restoreComposition(widget));
            CHECK(isCompositionRunning(widget));
        }
    }
}
