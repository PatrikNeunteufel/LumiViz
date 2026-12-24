/**
 ****************************************************************************************
 * @file   test_MovementScheiben.cpp
 * @brief  Movement-Tabelle in Scheiben (S94): dieselbe Tabelle, ueber mehrere
 *         Bilder verteilt gebaut, dazu der gemeinsame Tabellen-Speicher
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Der Knoten Movement wertet sein Skript je Pixel aus (r_trans). In einem
 * Stueck steht das Bild dafuer in Full HD rund eine halbe Sekunde. Belegt wird:
 *  - Die in Scheiben gebaute Tabelle ist Eintrag fuer Eintrag die Tabelle aus
 *    einem Stueck — auch bei einem Skript, das Zustand von Pixel zu Pixel traegt.
 *  - Im Renderer: Vorgabe „sofort" wie immer; im Scheiben-Betrieb ist das Bild
 *    nach dem Bau bitgleich mit dem Bild aus dem Sofort-Betrieb; der zweite
 *    Renderer nimmt die fertige Tabelle aus dem Speicher; ein Skript, das den
 *    gemeinsamen Zustand liest, baut auch in Scheiben, teilt seine Tabelle
 *    aber nicht (Entscheid Patrik S94).
 ****************************************************************************************
 */

#include <doctest.h>

#include "composer/Mixer.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/modules/scripting/ScriptGridModule.hpp"
#include "visualizers/multieffect/EffectChain.hpp"

#include <QGuiApplication>
#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QSurfaceFormat>

#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

using namespace lumi::multieffect;
using lumi::modules::ScriptGridModule;

namespace
{

/// Tabelle in Scheiben mit kleinstem Budget (eine Zeile je Aufruf).
std::vector<int> inSlices(ScriptGridModule& grid, int w, int h, bool wrap, bool subpixel,
                            int* calls)
{
    REQUIRE(grid.beginTransTable(w, h, wrap, subpixel));
    int n = 0;
    ScriptGridModule::TransBuild status = ScriptGridModule::TransBuild::Running;
    while (status == ScriptGridModule::TransBuild::Running)
    {
        CHECK(grid.transTableBuilding());
        status = grid.continueTransTable(1.0e-9);
        ++n;
        REQUIRE(n <= h + 1);
    }
    REQUIRE(status == ScriptGridModule::TransBuild::Done);
    if (calls != nullptr) *calls = n;
    std::vector<int> tab = grid.takeTransTable();
    CHECK_FALSE(grid.transTableBuilding());
    return tab;
}

ChainNode movementChain(const std::string& code, bool rect)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    clear.params = ClearParams{};
    ChainNode beam;
    beam.params = DebugBarsParams{0x40C0FF, -2.5f};
    ChainNode move;
    MovementParams mp;
    mp.code = code;
    mp.rectCoords = rect;
    move.params = mp;
    root.children = {clear, beam, move};
    return root;
}

int different(const QImage& a, const QImage& b)
{
    if (a.size() != b.size()) return -1;
    int n = 0;
    for (int y = 0; y < a.height(); ++y)
        for (int x = 0; x < a.width(); ++x)
            if (a.pixel(x, y) != b.pixel(x, y)) ++n;
    return n;
}

/// Stellt die prozessweite Vorgabe am Ende wieder her — auch nach einem REQUIRE.
struct SliceGuard
{
    ~SliceGuard()
    {
        MultiEffectVisualizer::setMovementSliceMs(0.0);
        MultiEffectVisualizer::clearMovementCache();
    }
};

}  // namespace

TEST_SUITE("MovementSlices")
{
    // Kein Test im engeren Sinn: laeuft nur mit LUMIVIZ_MOVEMENT_PROBE=<preset>
    // und rendert das Preset einmal sofort und einmal in Scheiben, je
    // LUMIVIZ_MOVEMENT_PROBE_BILDER Bilder (Vorgabe 300) bei 1280 x 720, ohne
    // Audio und mit festem Takt. Schreibt `sofort.png` und `scheiben.png` nach
    // LUMIVIZ_MOVEMENT_PROBE_AUS und nennt den Unterschied der Endbilder —
    // fuer Befunde wie „sieht in der App anders aus" (Sichttest S94, F7).
    TEST_CASE("Probe: a preset at once against in slices (only with LUMIVIZ_MOVEMENT_PROBE)")
    {
        const QString preset = qEnvironmentVariable("LUMIVIZ_MOVEMENT_PROBE");
        if (preset.isEmpty()) return;
        const QString out = qEnvironmentVariable("LUMIVIZ_MOVEMENT_PROBE_AUS");
        int images = qEnvironmentVariableIntValue("LUMIVIZ_MOVEMENT_PROBE_BILDER");
        if (images <= 0) images = 300;

        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QGuiApplication app{argc, argv};
        QOpenGLContext ctx;
        QSurfaceFormat fmt;
        fmt.setVersion(3, 3);
        fmt.setProfile(QSurfaceFormat::CoreProfile);
        ctx.setFormat(fmt);
        QOffscreenSurface surface;
        REQUIRE(ctx.create());
        surface.setFormat(ctx.format());
        surface.create();
        REQUIRE(ctx.makeCurrent(&surface));
        SliceGuard guard;

        const QSize size(1280, 720);
        QImage end[2];
        int doneFrom[2] = {-1, -1};
        for (int mode = 0; mode < 2; ++mode)
        {
            MultiEffectVisualizer::clearMovementCache();
            MultiEffectVisualizer::setMovementSliceMs(mode == 0 ? 0.0 : 4.0);
            MultiEffectVisualizer vis;
            const QString extension = preset.section(QLatin1Char('.'), -1).toLower();
            const bool loaded = extension == QLatin1String("avs")    ? vis.loadAvsFile(preset)
                                 : extension == QLatin1String("milk") ? vis.loadMilkFile(preset)
                                                                   : vis.loadChainFile(preset);
            REQUIRE(loaded);
            // fester Beat und kuenstliche Audiodaten, in beiden Laeufen dieselben —
            // ohne sie arbeiten viele Presets gar nicht (Listen „on beat")
            vis.setBeatPeriodOverride(30);
            vis.initialize();
            vis.resize(size);
            lumi::composer::Canvas image;
            std::vector<float> spectrum(256), waveform(576);
            for (int i = 0; i < images; ++i)
            {
                const double t = i / 60.0;
                const double strike = std::exp(-8.0 * std::fmod(t, 0.5));
                for (size_t n = 0; n < waveform.size(); ++n)
                    waveform[n] = static_cast<float>((0.3 + 0.6 * strike) *
                                                  std::sin(0.05 * static_cast<double>(n) + 6.0 * t));
                for (size_t n = 0; n < spectrum.size(); ++n)
                    spectrum[n] = static_cast<float>((0.2 + 0.8 * strike) *
                                                     std::exp(-static_cast<double>(n) / 40.0));
                vis.updateSpectrum(spectrum.data(), static_cast<int>(spectrum.size()));
                vis.updateWaveform(waveform.data(), static_cast<int>(waveform.size()));
                image.render(vis, 1.0f / 60.0f, size);
                if (vis.movementTableBuilding()) doneFrom[mode] = i + 1;  // letztes Bau-Bild + 1
            }
            end[mode] = image.image().convertToFormat(QImage::Format_RGB32);
            if (!out.isEmpty())
                end[mode].save(out + (mode == 0 ? QStringLiteral("/sofort.png")
                                                   : QStringLiteral("/scheiben.png")));
            vis.cleanup();
        }
        long long sum = 0;
        int different = 0;
        for (int y = 0; y < size.height(); ++y)
            for (int x = 0; x < size.width(); ++x)
            {
                const QRgb a = end[0].pixel(x, y);
                const QRgb b = end[1].pixel(x, y);
                const int d = std::abs(qRed(a) - qRed(b)) + std::abs(qGreen(a) - qGreen(b)) +
                              std::abs(qBlue(a) - qBlue(b));
                sum += d;
                if (d != 0) ++different;
            }
        const double area = static_cast<double>(size.width()) * size.height();
        MESSAGE("Probe " << preset.toStdString() << ": after " << images
                         << " frames — table in slices done from frame " << doneFrom[1]
                         << " (-1 = never being built)"
                         << "; different pixels " << different << " ("
                         << 100.0 * different / area << " %), mean deviation per channel "
                         << static_cast<double>(sum) / (area * 3.0) << " of 255");
    }

    TEST_CASE("Table in slices == table in one piece; entry by entry")
    {
        struct Fall
        {
            const char* code;
            bool rect, wrap, subpixel;
        };
        const Fall cases[] = {
            {"x = x + (cos(y * 18) * .02); y = y + (sin(x * 14) * .03);", true, false, true},
            {"r = r + 0.04; d = d * (0.96 + cos(d * $PI) * 0.05);", false, false, true},
            {"r = cos(r * 3)", false, true, true},
            {"x=x+0.25;y=y+0.25", true, false, false},
            {"y = (r*6)/($PI); x = d;", true, true, false},
            // traegt Zustand von Pixel zu Pixel: nur in derselben Reihenfolge gleich
            {"n = n + 1; x = x + sin(n * 0.001) * 0.1;", true, false, true},
        };
        constexpr int w = 97, h = 61;  // ungerade: w/2 und h/2 runden
        for (const Fall& f : cases)
        {
            CAPTURE(f.code);
            ScriptGridModule whole;
            whole.setPointCode(f.code);
            whole.setRectCoords(f.rect);
            std::vector<int> target;
            REQUIRE(whole.buildTransTable(w, h, f.wrap, f.subpixel, target));

            ScriptGridModule piece;
            piece.setPointCode(f.code);
            piece.setRectCoords(f.rect);
            int calls = 0;
            const std::vector<int> actual = inSlices(piece, w, h, f.wrap, f.subpixel, &calls);
            CHECK(calls == h);  // eine Zeile je Aufruf
            REQUIRE(actual.size() == target.size());
            CHECK(actual == target);
        }
    }

    TEST_CASE("Slices: progress; large budget; without point slot; restart in the middle of the build")
    {
        constexpr int w = 40, h = 30;
        ScriptGridModule grid;
        grid.setPointCode("x=x*0.9");
        grid.setRectCoords(true);
        CHECK(grid.continueTransTable(1.0) == ScriptGridModule::TransBuild::Error);  // nichts begonnen

        REQUIRE(grid.beginTransTable(w, h, false, true));
        CHECK(grid.transTableProgress() == doctest::Approx(0.0));
        CHECK(grid.continueTransTable(1.0e-9) == ScriptGridModule::TransBuild::Running);
        CHECK(grid.transTableProgress() == doctest::Approx(1.0 / h));

        // Neubeginn verwirft den halben Bau; ohne Grenze geht er in einem Stueck durch
        REQUIRE(grid.beginTransTable(w, h, false, true));
        CHECK(grid.continueTransTable(0.0) == ScriptGridModule::TransBuild::Done);
        const std::vector<int> a = grid.takeTransTable();
        std::vector<int> b;
        REQUIRE(grid.buildTransTable(w, h, false, true, b));
        CHECK(a == b);

        ScriptGridModule empty;
        CHECK_FALSE(empty.beginTransTable(w, h, false, true));
        CHECK_FALSE(empty.transTableBuilding());
    }

    TEST_CASE("Renderer: default at once; in slices bit-identical after the build; memory; impure script")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QGuiApplication app{argc, argv};
        QOpenGLContext ctx;
        QSurfaceFormat fmt;
        fmt.setVersion(3, 3);
        fmt.setProfile(QSurfaceFormat::CoreProfile);
        ctx.setFormat(fmt);
        QOffscreenSurface surface;
        bool good = ctx.create();
        if (good)
        {
            surface.setFormat(ctx.format());
            surface.create();
            good = surface.isValid() && ctx.makeCurrent(&surface);
        }
        if (!good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        SliceGuard guard;
        CHECK(MultiEffectVisualizer::movementSliceMs() == doctest::Approx(0.0));  // Vorgabe
        MultiEffectVisualizer::clearMovementCache();

        const QSize size(96, 64);
        const std::string code = "x = x + (cos(y * 18) * .02); y = y + (sin(x * 14) * .03);";
        constexpr int kFrames = 80;  // mehr als Zeilen: der Bau ist sicher fertig
        constexpr float kDelta = 0.02f;

        // --- sofort: die Tabelle steht im ersten Bild ------------------------
        std::vector<QImage> target;
        {
            MultiEffectVisualizer vis;
            vis.setChain(movementChain(code, true));
            vis.initialize();
            vis.resize(size);
            lumi::composer::Canvas image;
            for (int i = 0; i < kFrames; ++i)
            {
                image.render(vis, kDelta, size);
                CHECK_FALSE(vis.movementTableBuilding());
                target.push_back(image.image());
            }
            vis.cleanup();
        }
        CHECK(MultiEffectVisualizer::movementTablesInCache() == 0);  // sofort teilt nichts
        CHECK(different(target[0], target[kFrames - 1]) > 0);               // die Balken wandern

        // --- in Scheiben: erst Gitter, nach dem Bau dieselben Bilder ---------
        MultiEffectVisualizer::setMovementSliceMs(1.0e-9);  // eine Zeile je Bild
        int doneFrom = -1;
        {
            MultiEffectVisualizer vis;
            vis.setChain(movementChain(code, true));
            vis.initialize();
            vis.resize(size);
            lumi::composer::Canvas image;
            for (int i = 0; i < kFrames; ++i)
            {
                image.render(vis, kDelta, size);
                if (vis.movementTableBuilding())
                {
                    CHECK(doneFrom < 0);  // einmal fertig, immer fertig
                }
                else
                {
                    if (doneFrom < 0) doneFrom = i;
                    CAPTURE(i);
                    CHECK(different(image.image(), target[static_cast<size_t>(i)]) == 0);
                }
            }
            vis.cleanup();
        }
        // kleinstes Budget: eine Zeile beim Besuch des Knotens, eine im Frame-Takt
        CHECK(doneFrom > 1);
        CHECK(doneFrom <= size.height());
        CHECK(MultiEffectVisualizer::movementTablesInCache() == 1);

        // --- zweiter Renderer: die Tabelle kommt aus dem Speicher ------------
        {
            MultiEffectVisualizer vis;
            vis.setChain(movementChain(code, true));
            vis.initialize();
            vis.resize(size);
            lumi::composer::Canvas image;
            for (int i = 0; i < 3; ++i)
            {
                image.render(vis, kDelta, size);
                CHECK_FALSE(vis.movementTableBuilding());
                CHECK(different(image.image(), target[static_cast<size_t>(i)]) == 0);
            }
            // andere Groesse = andere Tabelle: wieder ein Bau
            const QSize large(128, 80);
            vis.resize(large);
            image.render(vis, kDelta, large);
            CHECK(vis.movementTableBuilding());
            vis.cleanup();
        }
        CHECK(MultiEffectVisualizer::movementTablesInCache() == 1);  // der halbe Bau zaehlt nicht

        // --- liest den gemeinsamen Zustand (Entscheid Patrik S94: a): baut
        //     auch in Scheiben, wird aber nicht geteilt. reg00 ist hier nie
        //     gesetzt (0), die Tabelle also dieselbe wie im Sofort-Betrieb.
        const std::string impure = "x = x + reg00 * 0.01 + 0.05;";
        QImage impureExpected;
        {
            MultiEffectVisualizer::setMovementSliceMs(0.0);
            MultiEffectVisualizer vis;
            vis.setChain(movementChain(impure, true));
            vis.initialize();
            vis.resize(size);
            lumi::composer::Canvas image;
            for (int i = 0; i < kFrames; ++i) image.render(vis, kDelta, size);
            impureExpected = image.image();
            vis.cleanup();
            MultiEffectVisualizer::setMovementSliceMs(1.0e-9);
        }
        for (int run = 0; run < 2; ++run)
        {
            CAPTURE(run);
            MultiEffectVisualizer vis;
            vis.setChain(movementChain(impure, true));
            vis.initialize();
            vis.resize(size);
            lumi::composer::Canvas image;
            image.render(vis, kDelta, size);
            CHECK(vis.movementTableBuilding());  // auch der zweite Lauf baut selbst
            for (int i = 1; i < kFrames; ++i) image.render(vis, kDelta, size);
            CHECK_FALSE(vis.movementTableBuilding());
            CHECK(different(image.image(), impureExpected) == 0);
            vis.cleanup();
        }
        CHECK(MultiEffectVisualizer::movementTablesInCache() == 1);  // nichts dazugekommen
    }

    TEST_CASE("Renderer: the build goes on every frame even when the node only gets its turn on the beat")
    {
        // Befund Patrik S94 (Sichttest F7, „pixeliger"): ein Movement in einer
        // Liste, die nur beim Beat rechnet, bekam eine Scheibe je Beat — das
        // Gitter-Bild blieb viele Sekunden stehen.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QGuiApplication app{argc, argv};
        QOpenGLContext ctx;
        QSurfaceFormat fmt;
        fmt.setVersion(3, 3);
        fmt.setProfile(QSurfaceFormat::CoreProfile);
        ctx.setFormat(fmt);
        QOffscreenSurface surface;
        bool good = ctx.create();
        if (good)
        {
            surface.setFormat(ctx.format());
            surface.create();
            good = surface.isValid() && ctx.makeCurrent(&surface);
        }
        if (!good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        SliceGuard guard;
        MultiEffectVisualizer::clearMovementCache();
        MultiEffectVisualizer::setMovementSliceMs(1.0e-9);  // eine Zeile je Scheibe

        // Wurzel → Liste „nur beim Beat, ein Bild lang" → Movement
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode beam;
        beam.params = DebugBarsParams{0x40C0FF, -2.5f};
        ChainNode beatList;
        ListParams lp;
        lp.onBeatRender = true;
        lp.onBeatFrames = 1;
        beatList.params = lp;
        ChainNode move;
        MovementParams mp;
        mp.code = "x = x * 0.9; y = y * 0.9;";
        mp.rectCoords = true;
        move.params = mp;
        beatList.children = {move};
        root.children = {clear, beam, beatList};

        const QSize size(96, 64);  // 64 Zeilen
        MultiEffectVisualizer vis;
        vis.setChain(root);
        vis.setBeatPeriodOverride(30);  // Beat auf Bild 0, 30, 60, 90 …
        vis.initialize();
        vis.resize(size);
        lumi::composer::Canvas image;
        int buildFrames = 0;
        for (int i = 0; i < 100; ++i)
        {
            image.render(vis, 0.02f, size);
            if (vis.movementTableBuilding()) ++buildFrames;
        }
        // Vier Besuche des Knotens haetten allein vier Zeilen ergeben; mit dem
        // Bau je Bild steht die Tabelle nach gut 64 Bildern und ist beim Beat
        // auf Bild 90 uebernommen (und liegt im Speicher).
        CHECK(buildFrames > 30);
        CHECK(buildFrames < 70);
        CHECK_FALSE(vis.movementTableBuilding());
        CHECK(MultiEffectVisualizer::movementTablesInCache() == 1);
        vis.cleanup();
    }
}
