/**
 * @file test_LoopAfterImport.cpp
 * @brief After an import, open lists read again (S125, Offene_Punkte §6 Loop):
 *        the window Kits, the panel Loop on `UserDataImportedEvent`; without sound,
 *        without a shown window, own kits in a throwaway folder, own
 *        settings (`LumiVizTest` / `LoopNachImport`).
 */

#include <doctest.h>

#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentPalette.hpp"  // KitWindow holds them in a QPointer
#include "loop/KitWindow.hpp"
#include "loop/LoopPanel.hpp"
#include "services/EventBus.hpp"
#include "services/IEventBus.hpp"
#include "services/ServiceContainer.hpp"
#include "services/events/UIEvents.hpp"
#include "shape/Contour.hpp"

#include <QApplication>
#include <QDir>
#include <QSettings>
#include <QTemporaryDir>

using namespace lumi::loop;

namespace
{

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopNachImport"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

struct KitFolder
{
    QTemporaryDir tmp;
    QString folder;
    KitFolder()
    {
        REQUIRE(tmp.isValid());
        folder = QDir(tmp.path()).filePath(QStringLiteral("kits"));
        setOwnKitFolderForTests(folder);
    }
    ~KitFolder() { setOwnKitFolderForTests(QString()); }
};

}  // namespace

TEST_SUITE("Loop after import")
{
    TEST_CASE("Loop after import: the window Kits reads the list anew; the open kit and its changes stay")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        KitFolder kits;

        KitWindow window;  // not shown
        window.openFile(QStringLiteral("808"));
        const QString own = window.duplicate();
        REQUIRE_FALSE(own.isEmpty());
        REQUIRE(window.setLoudness(0, 0.25));
        REQUIRE(window.changed());

        // an import puts a kit into the folder; the list does not know it yet
        DrumKit foreign;
        foreign.title = QStringLiteral("Aus dem Import");
        REQUIRE(QDir().mkpath(kits.folder));
        REQUIRE(saveKit(ownKitFile(QStringLiteral("aus_dem_import")), foreign));
        CHECK_FALSE(window.listRows().contains(QStringLiteral("user:aus_dem_import")));

        window.reloadList();
        CHECK(window.listRows().contains(QStringLiteral("user:aus_dem_import")));
        CHECK(window.soundRef() == own);  // the open kit stays open
        CHECK(window.changed());           // with its unsaved change
    }

    TEST_CASE("Loop after import: on UserDataImportedEvent the Loop panel forgets what it has computed")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        ServiceContainer services;
        services.registerSingleton<IEventBus>([](ServiceContainer&) { return std::make_unique<EventBus>(); });
        IEventBus* bus = services.tryResolve<IEventBus>();
        REQUIRE(bus != nullptr);
        LoopPanel panel(services);  // not shown

        const std::uint64_t tones = instrumentRevision();
        const std::uint64_t shapes = lumi::shape::drawingVersion();
        bus->publish(UserDataImportedEvent{});
        CHECK(instrumentRevision() > tones);              // computed tones are no longer valid
        CHECK(lumi::shape::drawingVersion() > shapes);  // nor are shapes already read
    }
}
