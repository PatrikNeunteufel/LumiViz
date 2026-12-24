/**
 ****************************************************************************************
 * @file   test_PaletteUi.cpp
 * @brief  UI-Tests der Effekt-Palette, des Kettenbaum-Drops und des Skript-Editors
 *         (Sichttest-Protokoll S79/S80, Teile A und C) — offscreen, ohne Maus
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * Die Widgets werden mit `Qt::WA_DontShowOnScreen` „gezeigt": Layout, Fokus und
 * Ereignisse laufen wie im Programm, es erscheint aber kein Fenster. Drag & Drop
 * wird als Ereignisfolge DragEnter → DragMove → Drop an den Viewport geschickt —
 * so, wie Qt sie beim echten Ziehen auch liefert.
 *
 * QSettings laufen unter eigenem Organisations-/Programmnamen und werden vor und
 * nach jedem Fall geleert: Favoriten und „Zuletzt" des Nutzers bleiben unberuehrt.
 *
 * Screenshots: `LUMIVIZ_UI_SCHNAPPSCHUSS=<ordner>` legt dort PNGs der Widgets ab
 * (Palette gefiltert, Detailzeile, Editor mit Shape-Code) — zum Ansehen, nicht
 * zum Vergleichen. Ohne die Variable entsteht nichts.
 ****************************************************************************************
 */

#include <doctest.h>

#include "UI/dialogs/LyricsAlternativesDialog.hpp"
#include "UI/panels/AudioBrowserPanel.hpp"
#include "UI/panels/EelScriptEditing.hpp"
#include "UI/panels/EffectPalette.hpp"
#include "UI/panels/EffectPaletteWindow.hpp"
#include "UI/panels/ImportBrowserPanel.hpp"
#include "composer/AppConnection.hpp"  // OpenCompositionEvent (.lvcomp im Effect Browser, S100)
#include "FakeTone.hpp"
#include "audio/IAudioPlayer.hpp"
#include "composer/ComposerPanel.hpp"  // der Haken Karaoke im Panel Composer (S101)
#include "composer/MuteButton.hpp"      // der Mute-Knopf (S101)
#include "composer/Session.hpp"
#include "UI/PresetLists.hpp"
#include "UI/StartupFile.hpp"
#include "UI/StartPreset.hpp"
#include "core/SingleInstance.hpp"

#include <QElapsedTimer>
#include <QLockFile>
#include <QUuid>

#include <atomic>
#include <thread>
#include "UI/panels/KaraokePanel.hpp"
#include "UI/panels/LyricsSyncPanel.hpp"
#include "UI/managers/MenuManager.hpp"
#include "UI/managers/ShortcutManager.hpp"
#include "services/ShortcutRegistry.hpp"
#include "visualizers/multieffect/TrailPresetStore.hpp"
#include "audio/LyricsSource.hpp"
#include "UI/panels/MultiEffectPanel.hpp"
#include "UI/panels/PlayerPanel.hpp"
#include "UI/panels/PlaylistPanel.hpp"
#include "UI/panels/TagViewPanel.hpp"
#include "UI/widgets/PresetTypeIcons.hpp"
#include "UI/widgets/PresetRow.hpp"
#include "audio/Resume.hpp"
#include "UI/widgets/AudioFiles.hpp"
#include "UI/widgets/FileDrag.hpp"
#include "audio/IAudioPlayer.hpp"
#include "audio/Playlist.hpp"
#include "services/EventBus.hpp"
#include "services/ServiceContainer.hpp"
#include "services/ShortcutRegistry.hpp"
#include "services/events/UIEvents.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/milkdrop/MilkdropTextureResolve.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/NodePresetStore.hpp"

#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QTimer>
#include <QAction>
#include <QEventLoop>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFontComboBox>
#include <QTemporaryDir>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QHeaderView>
#include <QKeyEvent>
#include <QRegularExpression>
#include <QScrollBar>
#include <QBuffer>
#include <QElapsedTimer>
#include <QImage>
#include <QLabel>
#include <QSlider>
#include <QSet>
#include <QThread>
#include <QLineEdit>
#include <QListWidget>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QStyle>
#include <QWheelEvent>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QUrl>
#include <QVBoxLayout>

#include <QAbstractButton>
#include <QMutex>

#include <filesystem>
#include <memory>
#include <optional>
#include <set>
#include <variant>

using lumi::ui::EffectPaletteWindow;
using lumi::ui::Origin;
using lumi::ui::Role;
using lumi::ui::effectPalette;

namespace
{

/// QApplication fuer diesen Fall (die GL-Tests erzeugen je Fall eine eigene
/// QGuiApplication; es kann immer nur eine geben) + abgeschottete QSettings.
class UiEnvironment
{
public:
    UiEnvironment()
    {
        if (QCoreApplication::instance() == nullptr)
            m_app = std::make_unique<QApplication>(m_argc, m_argv);
        m_org = QCoreApplication::organizationName();
        m_name = QCoreApplication::applicationName();
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("PaletteUi"));
        QSettings().clear();
    }
    ~UiEnvironment()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(m_org);
        QCoreApplication::setApplicationName(m_name);
    }
    UiEnvironment(const UiEnvironment&) = delete;
    UiEnvironment& operator=(const UiEnvironment&) = delete;

private:
    int m_argc = 1;
    char m_arg0[10] = "UnitTests";
    char* m_argv[2] = {m_arg0, nullptr};
    std::unique_ptr<QApplication> m_app;
    QString m_org;
    QString m_name;
};

/// Ordner fuer Screenshots, leer = keine.
QString snapshotFolder()
{
    const QString d = qEnvironmentVariable("LUMIVIZ_UI_SCHNAPPSCHUSS");
    if (!d.isEmpty()) QDir().mkpath(d);
    return d;
}

void snapshot(QWidget& w, const char* name)
{
    const QString d = snapshotFolder();
    if (d.isEmpty()) return;
    w.grab().save(d + QLatin1Char('/') + QString::fromUtf8(name) + QStringLiteral(".png"));
}

void showWindow(QWidget& w)
{
    w.setAttribute(Qt::WA_DontShowOnScreen);
    w.show();
    QCoreApplication::processEvents();
}

// --- Palette -----------------------------------------------------------------

QLineEdit* search(EffectPaletteWindow& w) { return w.findChild<QLineEdit*>(); }
QTreeWidget* tree(EffectPaletteWindow& w) { return w.findChild<QTreeWidget*>(); }

QToolButton* chip(EffectPaletteWindow& w, const QString& text)
{
    for (QToolButton* b : w.findChildren<QToolButton*>())
        if (b->isCheckable() && b->text() == text) return b;
    return nullptr;
}

QPushButton* button(EffectPaletteWindow& w, const QString& text)
{
    for (QPushButton* b : w.findChildren<QPushButton*>())
        if (b->text() == text) return b;
    return nullptr;
}

/// Sichtbare Paletten-Indizes AUSSERHALB von Favoriten/Zuletzt.
std::set<int> visibleEntries(EffectPaletteWindow& w)
{
    std::set<int> out;
    QTreeWidget* t = tree(w);
    for (int s = 2; s < t->topLevelItemCount(); ++s)  // 0 = ★, 1 = Zuletzt
    {
        QTreeWidgetItem* sec = t->topLevelItem(s);
        if (sec->isHidden()) continue;
        for (int c = 0; c < sec->childCount(); ++c)
            if (!sec->child(c)->isHidden())
                out.insert(sec->child(c)->data(0, Qt::UserRole).toInt());
    }
    return out;
}

int visibleChildren(EffectPaletteWindow& w, int section)
{
    QTreeWidgetItem* sec = tree(w)->topLevelItem(section);
    int n = 0;
    for (int c = 0; c < sec->childCount(); ++c) n += sec->child(c)->isHidden() ? 0 : 1;
    return n;
}

void pressKey(QWidget* target, int key)
{
    QKeyEvent pressure(QEvent::KeyPress, key, Qt::NoModifier);
    QCoreApplication::sendEvent(target, &pressure);
}

int indexOf(const char* name)
{
    const auto& p = effectPalette();
    for (size_t i = 0; i < p.size(); ++i)
        if (!p[i].isHeader() && QString::fromUtf8(p[i].name) == QString::fromUtf8(name))
            return static_cast<int>(i);
    return -1;
}

void select(EffectPaletteWindow& w, int paletteIndex)
{
    for (QTreeWidgetItemIterator it(tree(w)); *it != nullptr; ++it)
        if ((*it)->data(0, Qt::UserRole).toInt() == paletteIndex)
        {
            tree(w)->setCurrentItem(*it);
            return;
        }
    FAIL("Entry not in the tree: " << paletteIndex);
}

// --- Kettenbaum ----------------------------------------------------------------

struct DropResult
{
    bool accepted = false;          ///< Drop-Ereignis akzeptiert
    std::optional<int> paletteIndex;  ///< onPaletteDrop gerufen
    QTreeWidgetItem* target = nullptr;
    ChainDrop wo = ChainDrop::Viewport;
};

/// Kettenbaum wie im Panel: gleiche Drag-Konfiguration, drei Knoten, der
/// mittlere eine Liste. Hoch genug, dass unter den Zeilen Leerflaeche bleibt.
struct ChainTree
{
    ChainTreeWidget tree;
    QTreeWidgetItem* a = nullptr;
    QTreeWidgetItem* list = nullptr;
    QTreeWidgetItem* c = nullptr;
    DropResult last;

    ChainTree()
    {
        tree.setColumnCount(4);
        tree.configureDragDrop();
        const auto flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable |
                           Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled;
        a = new QTreeWidgetItem(&tree, {QStringLiteral("Clear")});
        list = new QTreeWidgetItem(&tree, {QStringLiteral("Effect List")});
        c = new QTreeWidgetItem(&tree, {QStringLiteral("Milkdrop")});
        for (QTreeWidgetItem* i : {a, list, c}) i->setFlags(flags);
        tree.onPaletteDrop = [this](int idx, QTreeWidgetItem* t, ChainDrop w) {
            last.paletteIndex = idx;
            last.target = t;
            last.wo = w;
        };
        tree.resize(420, 400);
        showWindow(tree);
    }

    /// Zieht einen Paletteneintrag an `pos` (Viewport-Koordinaten) und laesst los.
    DropResult dragPalette(int paletteIndex, QPoint pos, const QString& mime = {})
    {
        last = {};
        QMimeData data;
        data.setData(mime.isEmpty() ? QString::fromUtf8(lumi::ui::kPaletteMime) : mime,
                     QByteArray::number(paletteIndex));
        QWidget* vp = tree.viewport();
        QDragEnterEvent enter(pos, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(vp, &enter);
        QDragMoveEvent move(pos, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(vp, &move);
        if (!move.isAccepted()) return last;  // Qt liefert dann auch kein Drop
        QDropEvent drop(QPointF(pos), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(vp, &drop);
        last.accepted = drop.isAccepted();
        return last;
    }
};

}  // namespace

// =============================================================================
// Teil A — Palette
// =============================================================================

TEST_CASE("PaletteUi A2: search word + Enter inserts the first match")
{
    UiEnvironment env;
    EffectPaletteWindow w;
    w.setInsertEnabled(true);
    showWindow(w);
    QList<int> spy;  // Qt Test ist nicht gelinkt — mitschreiben statt QSignalSpy
    QObject::connect(&w, &EffectPaletteWindow::addRequested,
                     [&spy](int i) { spy.append(i); });

    search(w)->setText(QStringLiteral("fract"));
    pressKey(search(w), Qt::Key_Return);

    REQUIRE(spy.count() == 1);
    const int idx = spy.at(0);
    CHECK(QString::fromUtf8(effectPalette()[static_cast<size_t>(idx)].name)
              .contains(QStringLiteral("Fract"), Qt::CaseInsensitive));
    snapshot(w, "A2_palette_fract");
}

TEST_CASE("PaletteUi A3: arrow down; another match; Enter takes exactly that one")
{
    UiEnvironment env;
    EffectPaletteWindow w;
    w.setInsertEnabled(true);
    showWindow(w);
    QList<int> spy;  // Qt Test ist nicht gelinkt — mitschreiben statt QSignalSpy
    QObject::connect(&w, &EffectPaletteWindow::addRequested,
                     [&spy](int i) { spy.append(i); });

    search(w)->setText(QStringLiteral("fract"));
    const int first = tree(w)->currentItem()->data(0, Qt::UserRole).toInt();
    pressKey(search(w), Qt::Key_Down);  // Fokus in den Baum
    pressKey(tree(w), Qt::Key_Down);   // naechste sichtbare Zeile
    const int second = tree(w)->currentItem()->data(0, Qt::UserRole).toInt();
    REQUIRE(second >= 0);
    CHECK(second != first);
    pressKey(tree(w), Qt::Key_Return);

    REQUIRE(spy.count() == 1);
    CHECK(spy.at(0) == second);
}

TEST_CASE("PaletteUi A4-A6: chips — origin; then AND role; then OR within the row")
{
    UiEnvironment env;
    EffectPaletteWindow w;
    showWindow(w);
    const auto& p = effectPalette();
    const std::set<int> all = visibleEntries(w);

    QToolButton* milk = chip(w, QStringLiteral("MilkDrop"));
    QToolButton* avs = chip(w, QStringLiteral("AVS"));
    QToolButton* draws = chip(w, lumi::ui::roleText(Role::Render));
    REQUIRE(milk != nullptr);
    REQUIRE(avs != nullptr);
    REQUIRE(draws != nullptr);

    milk->click();  // A4
    const std::set<int> milkOnly = visibleEntries(w);
    REQUIRE(!milkOnly.empty());
    CHECK(milkOnly.size() < all.size());
    for (int i : milkOnly) CHECK(p[static_cast<size_t>(i)].origin == Origin::MilkDrop);

    draws->click();  // A5: UND zwischen den Zeilen
    const std::set<int> milkDraws = visibleEntries(w);
    CHECK(milkDraws.size() <= milkOnly.size());
    for (int i : milkDraws)
    {
        CHECK(p[static_cast<size_t>(i)].origin == Origin::MilkDrop);
        CHECK(p[static_cast<size_t>(i)].role == Role::Render);
    }

    avs->click();  // A6: ODER innerhalb der Herkunftszeile
    const std::set<int> both = visibleEntries(w);
    CHECK(both.size() > milkDraws.size());
    for (int i : both)
    {
        const Origin o = p[static_cast<size_t>(i)].origin;
        CHECK((o == Origin::MilkDrop || o == Origin::Avs));
        CHECK(p[static_cast<size_t>(i)].role == Role::Render);
    }
    snapshot(w, "A6_palette_chips");
}

TEST_CASE("PaletteUi A7: detail row names name; origin/role and formula fields")
{
    UiEnvironment env;
    EffectPaletteWindow w;
    w.setInsertEnabled(true);
    showWindow(w);
    const int idx = indexOf("Clear");
    REQUIRE(idx >= 0);
    select(w, idx);

    QString detail;
    for (QLabel* l : w.findChildren<QLabel*>())
        if (l->text().contains(QStringLiteral("<b>Clear</b>"))) detail = l->text();
    REQUIRE(!detail.isEmpty());
    CHECK(detail.contains(QStringLiteral("AVS")));
    CHECK(detail.contains(QStringLiteral("Formula fields")));
    CHECK(detail.contains(QStringLiteral("module variable")));
    snapshot(w, "A7_palette_detail_clear");
}

TEST_CASE("PaletteUi A8/A9: favorite and recent survive a restart of the window")
{
    UiEnvironment env;
    const int clear = indexOf("Clear");
    const int fractal = indexOf("Fractal 2D");
    REQUIRE(clear >= 0);
    REQUIRE(fractal >= 0);
    {
        EffectPaletteWindow w;
        showWindow(w);
        select(w, clear);
        chip(w, QString::fromUtf8("★"))->click();  // der ★-Knopf ist auch checkable
        CHECK(visibleChildren(w, 0) == 1);           // A8
        w.noteUsed(fractal);
        CHECK(visibleChildren(w, 1) == 1);
    }
    EffectPaletteWindow fresh;  // liest QSettings wie nach einem App-Neustart
    showWindow(fresh);
    REQUIRE(visibleChildren(fresh, 0) == 1);
    CHECK(tree(fresh)->topLevelItem(0)->child(0)->data(0, Qt::UserRole).toInt() == clear);
    REQUIRE(visibleChildren(fresh, 1) == 1);
    CHECK(tree(fresh)->topLevelItem(1)->child(0)->data(0, Qt::UserRole).toInt() == fractal);
}

TEST_CASE("PaletteUi A1/A17: Add button reports and the window stays open; locked without Multi Effect")
{
    UiEnvironment env;
    EffectPaletteWindow w;
    showWindow(w);
    QList<int> spy;  // Qt Test ist nicht gelinkt — mitschreiben statt QSignalSpy
    QObject::connect(&w, &EffectPaletteWindow::addRequested,
                     [&spy](int i) { spy.append(i); });
    select(w, indexOf("Clear"));

    QPushButton* add = button(w, QStringLiteral("Add"));
    REQUIRE(add != nullptr);
    CHECK_FALSE(add->isEnabled());  // noch kein Multi-Effect-Visualizer
    w.setInsertEnabled(true);
    CHECK(add->isEnabled());
    add->click();
    add->click();
    CHECK(spy.count() == 2);
    CHECK(w.isVisible());  // A17: bleibt offen
    button(w, QStringLiteral("Close"))->click();
    CHECK_FALSE(w.isVisible());
}

TEST_CASE("PaletteUi A18: window size is remembered")
{
    UiEnvironment env;
    {
        EffectPaletteWindow w;
        showWindow(w);
        w.resize(510, 470);
        QCoreApplication::processEvents();
        w.hide();  // hideEvent speichert die Geometrie
    }
    EffectPaletteWindow fresh;
    CHECK(fresh.size() == QSize(510, 470));
}

// =============================================================================
// Teil A — Drop in den Kettenbaum
// =============================================================================

TEST_CASE("PaletteUi A12: drop ON a row -> OnItem with this target")
{
    UiEnvironment env;
    ChainTree k;
    const QPoint center = k.tree.visualItemRect(k.list).center();
    const DropResult r = k.dragPalette(7, center);
    CHECK(r.accepted);
    REQUIRE(r.paletteIndex.has_value());
    CHECK(*r.paletteIndex == 7);
    CHECK(r.target == k.list);
    CHECK(r.wo == ChainDrop::OnItem);
}

TEST_CASE("PaletteUi A13: drop on the edge between two rows -> Above/Below")
{
    UiEnvironment env;
    ChainTree k;
    const QRect rc = k.tree.visualItemRect(k.c);
    const DropResult r = k.dragPalette(7, QPoint(rc.center().x(), rc.top() + 1));
    CHECK(r.accepted);
    REQUIRE(r.paletteIndex.has_value());
    const bool interpolated = (r.target == k.c && r.wo == ChainDrop::Above) ||
                          (r.target == k.list && r.wo == ChainDrop::Below);
    CHECK(interpolated);
}

TEST_CASE("PaletteUi A14: drop on the empty area far below the last row -> end")
{
    UiEnvironment env;
    ChainTree k;
    const QRect last = k.tree.visualItemRect(k.c);
    const QPoint farBelow(last.center().x(), k.tree.viewport()->height() - 10);
    REQUIRE(farBelow.y() > last.bottom() + 100);  // wirklich freie Flaeche

    const DropResult r = k.dragPalette(7, farBelow);
    CHECK(r.accepted);
    REQUIRE(r.paletteIndex.has_value());
    CHECK(r.target == nullptr);
    CHECK(r.wo == ChainDrop::Viewport);
}

TEST_CASE("PaletteUi A16: foreign data (no palette entry) is rejected")
{
    UiEnvironment env;
    ChainTree k;
    const QPoint center = k.tree.visualItemRect(k.a).center();
    const DropResult r = k.dragPalette(7, center, QStringLiteral("text/plain"));
    CHECK_FALSE(r.accepted);
    CHECK_FALSE(r.paletteIndex.has_value());
}

// =============================================================================
// Teil A — Ende zu Ende am ECHTEN Panel (Kette waechst wirklich)
// =============================================================================
//
// Der Nachbau oben prueft nur den Baum. Hier laeuft dieselbe Ereignisfolge
// gegen ein vollstaendiges MultiEffectPanel mit Host — so, wie es in der App
// haengt (Host kommt ueber das VisualizerChangedEvent). Gezaehlt wird an der
// KETTE, nicht am Baum.

namespace
{
using lumi::multieffect::ChainNode;

struct PanelEnvironment
{
    ServiceContainer services;
    MultiEffectVisualizer vis;
    QMutex mutex;
    std::unique_ptr<MultiEffectPanel> panel;
    ChainTreeWidget* tree = nullptr;

    PanelEnvironment()
    {
        services.registerInstance<IEventBus>(std::make_unique<EventBus>());
        // Startkette: Clear · Effect List (mit einem Clear) · Milkdrop
        ChainNode root;
        root.params = lumi::multieffect::ListParams{};
        root.children.push_back(nodes("Clear"));
        ChainNode list = nodes("Effect List");
        list.children.push_back(nodes("Clear"));
        root.children.push_back(std::move(list));
        root.children.push_back(nodes("Milkdrop (Preset-Pipeline)"));
        vis.setChain(std::move(root));

        panel = std::make_unique<MultiEffectPanel>(services);
        panel->resize(460, 900);
        showWindow(*panel);
        services.tryResolve<IEventBus>()->publish(VisualizerChangedEvent(
            "multieffect", "Multi Effect", static_cast<IVisualizer*>(&vis), &mutex));
        QCoreApplication::processEvents();
        // ChainTreeWidget hat kein Q_OBJECT -> findChild geht nicht, also casten
        for (QTreeWidget* t : panel->findChildren<QTreeWidget*>())
            if (auto* c = dynamic_cast<ChainTreeWidget*>(t)) tree = c;
    }

    static ChainNode nodes(const char* paletteName)
    {
        const int i = indexOf(paletteName);
        REQUIRE(i >= 0);
        ChainNode n;
        n.params = effectPalette()[static_cast<size_t>(i)].make();
        return n;
    }

    [[nodiscard]] const ChainNode& root() const { return vis.chain(); }

    [[nodiscard]] QTreeWidgetItem* top(int row) const { return tree->topLevelItem(row); }

    /// Drop wie oben, danach die Warteschlange leeren (das Panel fuegt
    /// verzoegert ein, erst nach dem dropEvent des Baums).
    bool drag(const char* paletteName, QPoint pos)
    {
        QMimeData data;
        data.setData(QString::fromUtf8(lumi::ui::kPaletteMime),
                     QByteArray::number(indexOf(paletteName)));
        QWidget* vp = tree->viewport();
        QDragEnterEvent enter(pos, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(vp, &enter);
        QDragMoveEvent move(pos, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(vp, &move);
        if (!move.isAccepted()) return false;
        QDropEvent drop(QPointF(pos), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(vp, &drop);
        QCoreApplication::processEvents();
        QCoreApplication::processEvents();
        return drop.isAccepted();
    }
};

template <typename T>
bool actual(const ChainNode& n)
{
    return std::holds_alternative<T>(n.params);
}

size_t wavesIn(const ChainNode& n)
{
    const auto* mp = std::get_if<lumi::multieffect::MilkdropNodeParams>(&n.params);
    return mp == nullptr ? 0 : mp->preset.waves.size();
}
}  // namespace

TEST_CASE("PaletteUi Panel: start state — host attached and tree shows the three nodes")
{
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    CHECK(p.tree->isEnabled());
    CHECK(p.tree->topLevelItemCount() == 3);
    CHECK(p.root().children.size() == 3);
    snapshot(*p.panel, "A_panel_start");
}

// S169: Patrik schloss das Fenster des Visualizers, das Panel behielt den toten Host, und die
// Live-Anzeige eines Felds las 100 ms spaeter aus ihm (Absturz, LumiViz.log endete mit
// „VisualizerWidget destructor"). Der Widget meldet jetzt, dass sein Visualizer geht.
TEST_CASE("PaletteUi Panel S169: when the visualizer dies the panel lets go of it — only of its own")
{
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.panel->hasHost());
    IEventBus* bus = p.services.tryResolve<IEventBus>();
    QMutex foreign;
    bus->publish(VisualizerGoneEvent{&foreign});  // ein anderes Fenster schliesst
    CHECK(p.panel->hasHost());
    CHECK(p.panel->host() == &p.vis);
    bus->publish(VisualizerGoneEvent{&p.mutex});
    CHECK_FALSE(p.panel->hasHost());
    CHECK(p.panel->renderMutex() == nullptr);
    CHECK_FALSE(p.tree->isEnabled());
}

// S89, KE2 Schritt 2 (Entscheid K2 a): dasselbe Panel an den Baum der
// Karaoke-Ebene gebunden — der Baum zeigt deren Knoten, ein Edit trifft die
// Ebene und nicht die Kette, und zurueck steht wieder die Kette da.
TEST_CASE("PaletteUi Panel S89: bound to the karaoke tree an edit hits the layer and not the chain")
{
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    CHECK(p.panel->tree() == MultiEffectPanel::Tree::Chain);

    p.panel->setTree(MultiEffectPanel::Tree::Karaoke);
    QCoreApplication::processEvents();
    REQUIRE(p.tree->topLevelItemCount() == 2);  // Lyrics + Trail-Liste
    CHECK(p.top(1)->childCount() == 3);        // Drift, Fadeout, Lyrics Trail
    CHECK(actual<lumi::multieffect::LyricsParams>(p.vis.karaokeChain().children[0]));

    // Lyrics-Knoten im Baum umbenennen: die Ebene aendert sich, die Kette nicht
    const std::string chainBefore = p.root().children[0].displayName;
    p.top(0)->setText(0, QStringLiteral("Meine Zeile"));
    QCoreApplication::processEvents();
    CHECK(p.vis.karaokeChain().children[0].displayName == "Meine Zeile");
    CHECK(p.root().children.size() == 3);
    CHECK(p.root().children[0].displayName == chainBefore);
    snapshot(*p.panel, "S89_panel_karaoke_baum");

    p.panel->setTree(MultiEffectPanel::Tree::Chain);
    QCoreApplication::processEvents();
    CHECK(p.tree->topLevelItemCount() == 3);
}

// S89, KE2 Schritt 3: das Karaoke-Panel — Hauptschalter, Karaoke-Presets
// (.lvkar) und Reiter „Lyrics" mit dem Editor des Lyrics-Knotens der Ebene.
// Jeder Edit landet in der Ablage; ein Preset stellt den Stand wieder her.
TEST_CASE("Karaoke panel S89: switch; editor of the layer; store and karaoke presets")
{
    UiEnvironment env;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString store = tmp.filePath(QStringLiteral("karaoke/current.lvkar"));
    MultiEffectVisualizer::setKaraokeStore(store);
    MultiEffectVisualizer::setKaraokeLayer(false);
    using lumi::multieffect::LyricsParams;
    {
        ServiceContainer services;
        services.registerInstance<IEventBus>(std::make_unique<EventBus>());
        MultiEffectVisualizer vis;
        QMutex mutex;
        KaraokePanel panel(services);
        panel.resize(520, 1400);
        showWindow(panel);
        services.tryResolve<IEventBus>()->publish(VisualizerChangedEvent(
            "multieffect", "Multi Effect", static_cast<IVisualizer*>(&vis), &mutex));
        QCoreApplication::processEvents();
        QCoreApplication::processEvents();
        const auto lyrics = [&]() -> const LyricsParams& {
            return std::get<LyricsParams>(vis.karaokeChain().children[0].params);
        };

        // --- Hauptschalter: schaltet die Ebene und merkt es sich
        auto* switchControl = panel.findChild<QCheckBox*>(QStringLiteral("karaokeSchalter"));
        REQUIRE(switchControl != nullptr);
        CHECK_FALSE(switchControl->isChecked());
        switchControl->setChecked(true);
        CHECK(MultiEffectVisualizer::karaokeLayer());
        CHECK(QSettings().value(QStringLiteral("karaoke/enabled")).toBool());

        // --- Reiter 1: der Editor steht auf dem Lyrics-Knoten der Ebene, ohne Baum
        MultiEffectPanel* editor = nullptr;
        for (MultiEffectPanel* e : panel.findChildren<MultiEffectPanel*>())
            if (e->tree() == MultiEffectPanel::Tree::Karaoke) editor = e;
        REQUIRE(editor != nullptr);
        for (QTreeWidget* t : editor->findChildren<QTreeWidget*>())
            if (dynamic_cast<ChainTreeWidget*>(t) != nullptr) CHECK_FALSE(t->isVisible());
        auto* yShift = editor->findChild<QSpinBox*>(QStringLiteral("yShift"));
        REQUIRE(yShift != nullptr);  // ein Feld des Lyrics-Knotens
        CHECK(editor->findChild<QComboBox*>(QStringLiteral("knotenPreset")) != nullptr);
        snapshot(panel, "S89_karaoke_panel");

        // --- ein Edit trifft die Ebene und landet in der Ablage
        const int defaultValue = lyrics().yShift;
        yShift->setValue(defaultValue - 20);
        QCoreApplication::processEvents();
        CHECK(lyrics().yShift == defaultValue - 20);
        editor->saveKaraokeNow();
        REQUIRE(QFile::exists(store));
        {
            MultiEffectVisualizer fresh;  // laedt die Ablage im Konstruktor
            CHECK(std::get<LyricsParams>(fresh.karaokeChain().children[0].params).yShift ==
                  defaultValue - 20);
        }

        // --- Karaoke-Presets (Auftrag Patrik S89): frei waehlbarer Ort, Preset-
        //     Zeile mit laufendem Preset / zuletzt; hier ohne Dialoge
        using lumi::ui::PresetArt;
        using lumi::ui::PresetLists;
        const KaraokePanel::Target target{&vis, &mutex, services.tryResolve<IEventBus>(), nullptr};
        const QString evening = tmp.filePath(QStringLiteral("woanders/Abend.lvkar"));
        CHECK(vis.karaokeChanged());                              // der Edit von eben
        // S141: einen Takt des Panels (500 ms) abwarten — die Zeile traegt jetzt den Stern. So lief
        // der Fall unter Last schon bisher; danach stand nach dem Speichern „Abend *" (er wackelte)
        auto* headerRow = panel.findChild<lumi::ui::PresetRow*>();
        REQUIRE(headerRow != nullptr);
        auto* headerCombo = headerRow->findChild<QComboBox*>(QStringLiteral("presetZeileCombo"));
        REQUIRE(headerCombo != nullptr);
        QElapsedTimer bar;
        bar.start();
        while (bar.elapsed() < 700 && !headerCombo->itemText(0).endsWith(QStringLiteral(" *")))
        {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            QThread::msleep(10);
        }
        REQUIRE(headerCombo->itemText(0).endsWith(QStringLiteral(" *")));
        CHECK_FALSE(KaraokePanel::saveKaraokeTo(target, store));  // die Ablage ist kein Preset
        REQUIRE(KaraokePanel::saveKaraokeTo(target, evening));   // der Ordner entsteht
        CHECK(QFile::exists(evening));
        CHECK_FALSE(vis.karaokeChanged());                        // gespeichert = ungeaendert
        CHECK(QFileInfo(PresetLists::runningKaraokePreset()) == QFileInfo(evening));
        CHECK(PresetLists::position(PresetLists::mostRecent(PresetArt::Karaoke), evening) == 0);
        auto* row = panel.findChild<lumi::ui::PresetRow*>();
        REQUIRE(row != nullptr);
        QCoreApplication::processEvents();
        CHECK(QFileInfo(row->running()) == QFileInfo(evening));
        auto* combo = row->findChild<QComboBox*>(QStringLiteral("presetZeileCombo"));
        REQUIRE(combo != nullptr);
        CHECK(combo->itemText(0) == QStringLiteral("Abend"));

        // Default (nichts ungespeichert → keine Rueckfrage): Vorgabe, kein laufendes Preset
        panel.applyDefaults();
        QCoreApplication::processEvents();
        CHECK(lyrics().yShift == defaultValue);
        CHECK(PresetLists::runningKaraokePreset().isEmpty());
        CHECK(row->running().isEmpty());

        // Laden stellt den Stand her; beide Reiter und die Zeile ziehen nach
        REQUIRE(panel.loadFile(evening));
        QCoreApplication::processEvents();
        CHECK(lyrics().yShift == defaultValue - 20);
        CHECK_FALSE(vis.karaokeChanged());
        yShift = editor->findChild<QSpinBox*>(QStringLiteral("yShift"));
        REQUIRE(yShift != nullptr);
        CHECK(yShift->value() == defaultValue - 20);
        CHECK(QFileInfo(row->running()) == QFileInfo(evening));

        // unlesbar / fremd: abgewiesen, die Ebene bleibt
        CHECK_FALSE(KaraokePanel::loadKaraokeFile(target, tmp.filePath(QStringLiteral("gibtsnicht.lvkar"))));
        CHECK(lyrics().yShift == defaultValue - 20);
        CHECK(QFile::exists(store));  // die laufende Ebene bleibt
    }
    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setKaraokeStore(QString());
}

// S89, KE3: Reiter „Lyrics Trail" — die Trail-Liste der Ebene als kurze Kette.
// Die Palette zeigt nur Erlaubtes (Rollen Transform und Color, Entscheid K1 a),
// der Lyrics Trail am Ende ist fest, „Trail on" ist das Auge der Liste.
TEST_CASE("Karaoke panel S89: tab Lyrics Trail — list; palette filter; fixed trail; Trail on/off")
{
    UiEnvironment env;
    MultiEffectVisualizer::setKaraokeStore(QString());
    using lumi::multieffect::LyricsTrailParams;

    // --- der uebergeordnete Filter der Palette
    {
        EffectPaletteWindow w;
        const std::set<int> all = visibleEntries(w);
        w.setParentFilter(&lumi::ui::karaokeTrailAllowed, QStringLiteral("Trail"));
        const std::set<int> allowed = visibleEntries(w);
        CHECK(allowed.size() > 10);
        CHECK(allowed.size() < all.size());
        for (int i : allowed)
        {
            const auto& t = effectPalette()[static_cast<size_t>(i)];
            CAPTURE(t.name);
            CHECK((t.role == lumi::ui::Role::Transform || t.role == lumi::ui::Role::Color));
        }
        CHECK(allowed.count(indexOf("Blitter Feedback")) == 1);
        CHECK(allowed.count(indexOf("Fadeout")) == 1);
        CHECK(allowed.count(indexOf("Lyrics")) == 0);
        CHECK(allowed.count(indexOf("Lyrics Trail")) == 0);
        CHECK(allowed.count(indexOf("Effect List")) == 0);
        // die Chips der Rollen ohne erlaubten Eintrag sind weg
        w.show();
        CHECK_FALSE(chip(w, lumi::ui::roleText(lumi::ui::Role::Render))->isVisible());
        CHECK(chip(w, lumi::ui::roleText(lumi::ui::Role::Color))->isVisible());
    }

    ServiceContainer services;
    services.registerInstance<IEventBus>(std::make_unique<EventBus>());
    MultiEffectVisualizer vis;
    QMutex mutex;
    KaraokePanel panel(services);
    panel.resize(520, 1000);
    showWindow(panel);
    services.tryResolve<IEventBus>()->publish(VisualizerChangedEvent(
        "multieffect", "Multi Effect", static_cast<IVisualizer*>(&vis), &mutex));
    QCoreApplication::processEvents();
    auto* tabs = panel.findChild<QTabWidget*>();
    REQUIRE(tabs != nullptr);
    REQUIRE(tabs->count() == 2);
    tabs->setCurrentIndex(1);
    QCoreApplication::processEvents();

    MultiEffectPanel* trail = nullptr;
    for (MultiEffectPanel* e : panel.findChildren<MultiEffectPanel*>())
        if (e->tree() == MultiEffectPanel::Tree::KaraokeTrail) trail = e;
    REQUIRE(trail != nullptr);
    ChainTreeWidget* tree = nullptr;
    for (QTreeWidget* t : trail->findChildren<QTreeWidget*>())
        if (auto* c = dynamic_cast<ChainTreeWidget*>(t)) tree = c;
    REQUIRE(tree != nullptr);
    CHECK(tree->isVisible());
    const auto children = [&]() -> const std::vector<ChainNode>& {
        return vis.karaokeChain().children[1].children;
    };
    const auto isTrail = [](const ChainNode& n) {
        return std::holds_alternative<LyricsTrailParams>(n.params);
    };
    // Vorgabe: Drift, Fadeout, Lyrics Trail — der Baum zeigt genau diese drei
    REQUIRE(children().size() == 3);
    CHECK(tree->topLevelItemCount() == 3);
    snapshot(panel, "S89_karaoke_trail");

    const auto drag = [&](const char* name) {
        QMimeData data;
        data.setData(QString::fromUtf8(lumi::ui::kPaletteMime), QByteArray::number(indexOf(name)));
        const QPoint pos(60, tree->viewport()->height() - 10);  // Leerflaeche = anhaengen
        QWidget* vp = tree->viewport();
        QDragEnterEvent enter(pos, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(vp, &enter);
        QDragMoveEvent move(pos, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(vp, &move);
        QDropEvent drop(QPointF(pos), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(vp, &drop);
        QCoreApplication::processEvents();
        QCoreApplication::processEvents();
    };

    // --- Erlaubtes ans Ende gezogen landet VOR dem festen Lyrics Trail
    drag("Invert");
    REQUIRE(children().size() == 4);
    CHECK(actual<lumi::multieffect::InvertParams>(children()[2]));
    CHECK(isTrail(children()[3]));
    CHECK(tree->topLevelItemCount() == 4);

    // --- nicht Erlaubtes wird abgewiesen (auch aus dem Fenster der Kette gezogen)
    drag("Lyrics");
    drag("Effect List");
    drag("Lyrics Trail");
    CHECK(children().size() == 4);

    // --- der Lyrics Trail ist nicht entfernbar, ein anderer Knoten schon
    tree->setCurrentItem(tree->topLevelItem(3));
    tree->onDeleteKey();
    QCoreApplication::processEvents();
    CHECK(children().size() == 4);
    tree->setCurrentItem(tree->topLevelItem(2));
    tree->onDeleteKey();
    QCoreApplication::processEvents();
    REQUIRE(children().size() == 3);
    CHECK(isTrail(children()[2]));

    // --- Trail on/off = das Auge der Trail-Liste
    auto* switchControl = panel.findChild<QCheckBox*>(QStringLiteral("karaokeTrailSchalter"));
    REQUIRE(switchControl != nullptr);
    CHECK(switchControl->isChecked());
    switchControl->setChecked(false);
    CHECK_FALSE(vis.karaokeChain().children[1].enabled);
    switchControl->setChecked(true);
    CHECK(vis.karaokeChain().children[1].enabled);
    // die Zeile (Kind 0) bleibt davon unberuehrt
    CHECK(vis.karaokeChain().children[0].enabled);
}

// S92 (Wunsch Patrik): Trail-Presets — die Trail-Liste der Ebene fuer sich
// waehlen, speichern, loeschen. Die Verzeichnisse sind umgebogen (kein Zugriff
// auf den Benutzerordner); zwei „mitgelieferte" Presets entstehen im Test.
TEST_CASE("Karaoke panel S92: trail presets — dropdown; load; (unsaved); Save As; Delete")
{
    UiEnvironment env;
    MultiEffectVisualizer::setKaraokeStore(QString());
    namespace tp = lumi::multieffect::trailpresets;
    using lumi::multieffect::BlitterFeedbackParams;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    tp::setRootForTesting(tmp.path());
    REQUIRE(QDir().mkpath(tp::assetDir()));

    MultiEffectVisualizer vis;
    QMutex mutex;
    // „Drift Up" = das mitgelieferte Aussehen; „Fall Back" = dasselbe mit Blitter 44
    {
        const ChainNode drift = tp::forLayer(vis.karaokeChain().children[1]);
        REQUIRE(lumi::multieffect::saveChainToFile(drift, tp::assetDir() + "/Drift Up.lvtrail"));
        ChainNode fall = drift;
        std::get<BlitterFeedbackParams>(fall.children[0].params).scale = 44;
        REQUIRE(lumi::multieffect::saveChainToFile(fall, tp::assetDir() + "/Fall Back.lvtrail"));
    }
    REQUIRE(tp::list().size() == 2);

    ServiceContainer services;
    services.registerInstance<IEventBus>(std::make_unique<EventBus>());
    KaraokePanel panel(services);
    panel.resize(520, 1000);
    showWindow(panel);
    services.tryResolve<IEventBus>()->publish(VisualizerChangedEvent(
        "multieffect", "Multi Effect", static_cast<IVisualizer*>(&vis), &mutex));
    QCoreApplication::processEvents();
    auto* tabs = panel.findChild<QTabWidget*>();
    auto* combo = panel.findChild<QComboBox*>(QStringLiteral("karaokeTrailPreset"));
    auto* deleteEntry = panel.findChild<QPushButton*>(QStringLiteral("karaokeTrailDelete"));
    auto* switchControl = panel.findChild<QCheckBox*>(QStringLiteral("karaokeTrailSchalter"));
    REQUIRE(tabs != nullptr);
    REQUIRE(combo != nullptr);
    REQUIRE(deleteEntry != nullptr);
    REQUIRE(switchControl != nullptr);
    REQUIRE(panel.findChild<QPushButton*>(QStringLiteral("karaokeTrailSaveAs")) != nullptr);
    const auto readAgain = [&] {  // der Reiterwechsel liest die Zeile neu (wie der Takt des Panels)
        tabs->setCurrentIndex(0);
        tabs->setCurrentIndex(1);
        QCoreApplication::processEvents();
    };
    const auto blitter = [&] {
        return std::get<BlitterFeedbackParams>(vis.karaokeChain().children[1].children[0].params)
            .scale;
    };
    readAgain();

    // --- die Ebene traegt ihr mitgeliefertes Aussehen: das IST „Drift Up"
    CHECK(combo->isEnabled());
    REQUIRE(combo->count() == 2);
    CHECK(combo->currentText() == QStringLiteral("Drift Up"));
    CHECK(KaraokePanel::trailPresetName() == QStringLiteral("Drift Up"));
    CHECK(panel.trailFitsPreset());
    CHECK_FALSE(deleteEntry->isEnabled());  // mitgeliefert

    // --- laden ersetzt NUR den Trail: die Zeile bleibt, „Trail on" auch
    std::get<lumi::multieffect::LyricsParams>(vis.karaokeChain().children[0].params).fontHeight = -77;
    const QJsonObject rowBefore = lumi::multieffect::nodeToJson(vis.karaokeChain().children[0]);
    switchControl->setChecked(false);
    REQUIRE(panel.loadTrailPreset(QStringLiteral("Fall Back")));
    CHECK(blitter() == 44);
    CHECK(lumi::multieffect::nodeToJson(vis.karaokeChain().children[0]) == rowBefore);
    CHECK_FALSE(vis.karaokeChain().children[1].enabled);
    CHECK_FALSE(switchControl->isChecked());
    switchControl->setChecked(true);
    CHECK(combo->currentText() == QStringLiteral("Fall Back"));
    CHECK(combo->count() == 2);
    CHECK_FALSE(panel.loadTrailPreset(QStringLiteral("Gibt es nicht")));
    CHECK(blitter() == 44);

    // --- die Liste weicht ab: „(unsaved) – Name" steht oben und ist gewaehlt
    {
        QMutexLocker lock(&mutex);
        std::get<BlitterFeedbackParams>(vis.karaokeChain().children[1].children[0].params).scale = 40;
        (void)vis.recompileKaraoke();
    }
    readAgain();
    CHECK_FALSE(panel.trailFitsPreset());
    REQUIRE(combo->count() == 3);
    CHECK(combo->itemText(0) == QString::fromUtf8("(unsaved) – Fall Back"));
    CHECK(combo->currentIndex() == 0);
    CHECK(combo->itemData(0).toString().isEmpty());

    // --- Save As: eigenes Preset im Benutzerordner, unter dem Strich, loeschbar
    CHECK_FALSE(panel.saveTrailPreset(QStringLiteral("///")));  // kein Name
    REQUIRE(panel.saveTrailPreset(QStringLiteral("Mine")));
    CHECK(QFile::exists(tp::userDir() + "/Mine.lvtrail"));
    CHECK(combo->currentText() == QStringLiteral("Mine"));
    CHECK(combo->count() == 4);  // zwei mitgelieferte, Strich, das eigene
    CHECK(deleteEntry->isEnabled());
    CHECK(panel.trailFitsPreset());
    // das gespeicherte ist die Liste der Ebene: neu geladen wieder Blitter 40
    REQUIRE(panel.loadTrailPreset(QStringLiteral("Drift Up")));
    CHECK(blitter() == 35);
    CHECK_FALSE(deleteEntry->isEnabled());
    REQUIRE(panel.loadTrailPreset(QStringLiteral("Mine")));
    CHECK(blitter() == 40);
    snapshot(panel, "S92_karaoke_trail_presets");

    // --- Delete: nur eigene; die Liste der Ebene bleibt und heisst dann „(custom)"
    CHECK_FALSE(panel.deleteTrailPreset(QStringLiteral("Drift Up")));
    CHECK(QFile::exists(tp::assetDir() + "/Drift Up.lvtrail"));
    REQUIRE(panel.deleteTrailPreset(QStringLiteral("Mine")));
    CHECK_FALSE(QFile::exists(tp::userDir() + "/Mine.lvtrail"));
    CHECK(blitter() == 40);
    REQUIRE(combo->count() == 3);
    CHECK(combo->itemText(0) == QStringLiteral("(custom)"));
    CHECK(KaraokePanel::trailPresetName().isEmpty());

    // --- Default bringt das mitgelieferte Aussehen zurueck — und seinen Namen
    vis.rememberKaraokeRevision();  // sonst fragt Default nach den ungespeicherten Aenderungen
    panel.applyDefaults();
    CHECK(blitter() == 35);
    CHECK(combo->currentText() == QStringLiteral("Drift Up"));
    CHECK(combo->count() == 2);

    // --- ein eigenes mit dem Namen eines mitgelieferten verdraengt es (und laesst sich loeschen)
    REQUIRE(panel.saveTrailPreset(QStringLiteral("Fall Back")));
    REQUIRE(tp::list().size() == 2);
    CHECK_FALSE(tp::find(QStringLiteral("Fall Back")).builtin);
    REQUIRE(panel.deleteTrailPreset(QStringLiteral("Fall Back")));
    CHECK(tp::find(QStringLiteral("Fall Back")).builtin);

    // --- fuer die Kette: mischt additiv, traegt den Namen
    {
        ChainNode list;
        REQUIRE(tp::load(tp::find(QStringLiteral("Fall Back")).path, list, nullptr));
        const ChainNode k = tp::forChain(list, QStringLiteral("Fall Back"));
        CHECK(std::get<lumi::multieffect::ListParams>(k.params).blendOut ==
              lumi::multieffect::BlendMode::Additive);
        CHECK(k.displayName == "Fall Back");
        CHECK(tp::same(k, list));  // dieselbe Liste — Name und Mischung zaehlen nicht
    }

    tp::setRootForTesting(QString());
}

// S89 (Auftrag Patrik): Favoriten und „zuletzt benutzt" fuer Preset-Dateien —
// je eine Liste fuer die Kette und fuer Karaoke, in den QSettings.
TEST_CASE("PresetLists S89: favorites and the ten most recently used; separate per kind")
{
    UiEnvironment env;  // eigene, leere QSettings
    using lumi::ui::PresetArt;
    using L = lumi::ui::PresetLists;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const auto filePath = [&](int i) { return dir.filePath(QStringLiteral("p%1.lvfx").arg(i)); };

    CHECK(L::favorites(PresetArt::Chain).isEmpty());
    CHECK(L::mostRecent(PresetArt::Chain).isEmpty());

    // zuletzt: juengstes zuerst, hoechstens zehn, kein Eintrag doppelt
    for (int i = 0; i < 12; ++i) L::rememberUsed(PresetArt::Chain, filePath(i));
    QStringList z = L::mostRecent(PresetArt::Chain);
    REQUIRE(z.size() == L::kMostRecentMax);
    CHECK(QFileInfo(z.first()) == QFileInfo(filePath(11)));
    CHECK(QFileInfo(z.last()) == QFileInfo(filePath(2)));
    L::rememberUsed(PresetArt::Chain, filePath(5));            // schon drin: wandert nach vorn
    L::rememberUsed(PresetArt::Chain, filePath(5).toUpper());  // andere Schreibweise = dieselbe Datei
    z = L::mostRecent(PresetArt::Chain);
    CHECK(z.size() == L::kMostRecentMax);
    CHECK(L::position(z, filePath(5)) == 0);
    L::rememberUsed(PresetArt::Chain, QString());           // leer zaehlt nicht
    CHECK(L::mostRecent(PresetArt::Chain).size() == L::kMostRecentMax);

    // Favoriten: setzen, nehmen, kein Doppel, Reihenfolge des Setzens
    L::setFavorite(PresetArt::Chain, filePath(3), true);
    L::setFavorite(PresetArt::Chain, filePath(1), true);
    L::setFavorite(PresetArt::Chain, filePath(3).toUpper(), true);
    CHECK(L::favorites(PresetArt::Chain).size() == 2);
    CHECK(L::isFavorite(PresetArt::Chain, filePath(3)));
    CHECK(L::position(L::favorites(PresetArt::Chain), filePath(3)) == 0);
    L::setFavorite(PresetArt::Chain, filePath(3), false);
    CHECK_FALSE(L::isFavorite(PresetArt::Chain, filePath(3)));
    CHECK(L::isFavorite(PresetArt::Chain, filePath(1)));

    // die Arten teilen nichts
    CHECK(L::mostRecent(PresetArt::Karaoke).isEmpty());
    L::rememberUsed(PresetArt::Karaoke, dir.filePath(QStringLiteral("abend.lvkar")));
    L::setFavorite(PresetArt::Karaoke, dir.filePath(QStringLiteral("abend.lvkar")), true);
    CHECK(L::mostRecent(PresetArt::Karaoke).size() == 1);
    CHECK(L::favorites(PresetArt::Chain).size() == 1);

    // vergiss: aus beiden Listen der Art
    L::forget(PresetArt::Chain, filePath(1));
    CHECK_FALSE(L::isFavorite(PresetArt::Chain, filePath(1)));
    CHECK(L::position(L::mostRecent(PresetArt::Chain), filePath(1)) < 0);
    CHECK(L::mostRecent(PresetArt::Karaoke).size() == 1);

    // die Listen ueberleben ein „neues Programm" (QSettings)
    CHECK(QSettings().value(QStringLiteral("presets/chain/recent")).toStringList().size() ==
          L::mostRecent(PresetArt::Chain).size());
}

// S89 (Auftrag Patrik): die Preset-Zeile — laufendes Preset, Favoriten, zuletzt;
// eine Auswahl laedt sofort (1a), das Mausrad laedt nichts, kein Loeschen (2a).
TEST_CASE("PresetRow S89: current preset; favorites; recent — selection reports loading but the wheel does not")
{
    UiEnvironment env;
    using lumi::ui::PresetArt;
    using lumi::ui::PresetLists;
    using lumi::ui::PresetRow;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const auto place = [&](const QString& name) {
        const QString filePath = dir.filePath(name);
        QFile f(filePath);
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write("{}");
        return filePath;
    };
    const QString one = place(QStringLiteral("Eins.lvfx"));
    const QString two = place(QStringLiteral("Zwei.lvfx"));
    const QString path = dir.filePath(QStringLiteral("Weg.lvfx"));  // gibt es nicht
    PresetLists::rememberUsed(PresetArt::Chain, path);
    PresetLists::rememberUsed(PresetArt::Chain, two);
    PresetLists::rememberUsed(PresetArt::Chain, one);
    PresetLists::setFavorite(PresetArt::Chain, two, true);

    PresetRow row(PresetArt::Chain);
    showWindow(row);
    auto* combo = row.findChild<QComboBox*>(QStringLiteral("presetZeileCombo"));
    auto* star = row.findChild<QToolButton*>(QStringLiteral("presetZeileStern"));
    REQUIRE(combo != nullptr);
    REQUIRE(star != nullptr);
    QStringList loaded;
    int lists = 0;
    QObject::connect(&row, &PresetRow::loadFile, [&](const QString& p) { loaded.append(p); });
    QObject::connect(&row, &PresetRow::listsChanged, [&] { ++lists; });

    // Aufbau: laufend · Kopf Favoriten · Zwei · Kopf Zuletzt · Eins · Zwei · Weg
    REQUIRE(combo->count() == 7);
    CHECK(combo->itemText(0) == QStringLiteral("(new effect chain)"));
    CHECK(combo->itemText(2) == QStringLiteral("Zwei"));
    CHECK(combo->itemText(4) == QStringLiteral("Eins"));
    CHECK(combo->itemText(6) == QStringLiteral("Weg"));
    CHECK_FALSE(star->isEnabled());  // ohne laufendes Preset kein Favorit
    // die Kopfzeilen sind nicht waehlbar
    const auto* model = qobject_cast<QStandardItemModel*>(combo->model());
    REQUIRE(model != nullptr);
    CHECK(model->item(1)->flags() == Qt::NoItemFlags);
    CHECK(model->item(3)->flags() == Qt::NoItemFlags);

    // laufendes Preset + Stern fuer „geaendert"
    row.setRunning(one);
    CHECK(combo->itemText(0) == QStringLiteral("Eins"));
    CHECK(star->isEnabled());
    CHECK_FALSE(star->isChecked());
    row.setChanged(true);
    CHECK(combo->itemText(0) == QStringLiteral("Eins *"));
    row.setChanged(false);

    // Auswahl laedt sofort — und die Zeile zeigt danach wieder das laufende Preset
    emit combo->activated(2);
    REQUIRE(loaded.size() == 1);
    CHECK(QFileInfo(loaded[0]) == QFileInfo(two));
    CHECK(combo->currentIndex() == 0);
    // Zeile 0 und Kopfzeilen laden nichts
    emit combo->activated(0);
    emit combo->activated(1);
    CHECK(loaded.size() == 1);

    // das Mausrad laedt nichts und wechselt nichts
    QWheelEvent rad(QPointF(5, 5), combo->mapToGlobal(QPointF(5, 5)), QPoint(), QPoint(0, -120),
                    Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(combo, &rad);
    CHECK(combo->currentIndex() == 0);
    CHECK(loaded.size() == 1);

    // ein fehlender Eintrag faellt beim Anklicken aus den Listen (kein Laden)
    emit combo->activated(6);
    CHECK(loaded.size() == 1);
    CHECK(PresetLists::position(PresetLists::mostRecent(PresetArt::Chain), path) < 0);
    CHECK(combo->count() == 6);
    CHECK(lists == 1);

    // ★ macht das laufende Preset zum Favoriten und nimmt es wieder
    star->setChecked(true);
    CHECK(PresetLists::isFavorite(PresetArt::Chain, one));
    CHECK(combo->count() == 7);
    star->setChecked(false);
    CHECK_FALSE(PresetLists::isFavorite(PresetArt::Chain, one));
    CHECK(lists == 3);

    // Knoepfe melden Load… / Save / Save As…
    int dialogs = 0;
    std::vector<bool> save;
    QObject::connect(&row, &PresetRow::loadDialog, [&] { ++dialogs; });
    QObject::connect(&row, &PresetRow::savePreset, [&](bool a) { save.push_back(a); });
    row.findChild<QPushButton*>(QStringLiteral("presetZeileLaden"))->click();
    row.findChild<QPushButton*>(QStringLiteral("presetZeileSpeichern"))->click();
    row.findChild<QPushButton*>(QStringLiteral("presetZeileSpeichernAls"))->click();
    CHECK(dialogs == 1);
    CHECK(save == std::vector<bool>{false, true});
    snapshot(row, "S89_preset_zeile");
}

// S93 (Wunsch Patrik): im Dropdown der Kette steht immer ein Eintrag fuer eine
// neue, leere Kette — direkt unter dem laufenden Preset, vor Favoriten und Zuletzt.
TEST_CASE("PaletteUi Panel S93: the dropdown of the chain always carries the entry for a new empty chain")
{
    UiEnvironment env;
    using lumi::ui::PresetArt;
    using L = lumi::ui::PresetLists;
    for (const QString& old : L::favorites(PresetArt::Chain)) L::setFavorite(PresetArt::Chain, old, false);
    for (const QString& old : L::mostRecent(PresetArt::Chain)) L::forget(PresetArt::Chain, old);

    PanelEnvironment p;
    auto* row = p.panel->findChild<lumi::ui::PresetRow*>();
    REQUIRE(row != nullptr);
    auto* combo = row->findChild<QComboBox*>(QStringLiteral("presetZeileCombo"));
    REQUIRE(combo != nullptr);
    IEventBus* bus = p.services.tryResolve<IEventBus>();
    int fresh = 0;
    int loaded = 0;
    const auto a1 = bus->subscribeScoped<NewEffectChainEvent>([&](const NewEffectChainEvent&) { ++fresh; });
    const auto a2 = bus->subscribeScoped<LoadEffectChainEvent>([&](const LoadEffectChainEvent&) { ++loaded; });
    const QString kNew = QStringLiteral("+ New empty effect chain");

    // --- ohne laufendes Preset, ohne Listen: zwei Zeilen
    row->setRunning(QString());
    REQUIRE(combo->count() == 2);
    CHECK(combo->itemText(1) == kNew);
    CHECK(combo->currentIndex() == 0);

    // --- waehlen meldet „neu" — einmal, kein Laden — und das Dropdown zeigt
    //     wieder das Laufende (die Rueckfrage des Fensters kann verneint werden)
    combo->setCurrentIndex(1);
    emit combo->activated(1);
    CHECK(fresh == 1);
    CHECK(loaded == 0);
    CHECK(combo->currentIndex() == 0);

    // --- mit laufendem Preset, Favorit und Zuletzt: weiter Zeile 1, davor nichts
    row->setRunning(QStringLiteral("C:/x/Mein Preset.lvfx"));
    L::setFavorite(PresetArt::Chain, QStringLiteral("C:/x/Liebling.lvfx"), true);
    L::rememberUsed(PresetArt::Chain, QStringLiteral("C:/x/Neulich.lvfx"));
    row->refresh();
    REQUIRE(combo->count() == 6);  // laufend, neu, Kopf, Favorit, Kopf, Zuletzt
    CHECK(combo->itemText(0) == QStringLiteral("Mein Preset"));
    CHECK(combo->itemText(1) == kNew);
    CHECK(combo->itemText(3) == QStringLiteral("Liebling"));
    emit combo->activated(1);
    CHECK(fresh == 2);

    // --- der Stern fuer ungespeicherte Aenderungen trifft weiter nur Zeile 0
    row->setChanged(true);
    CHECK(combo->itemText(0) == QStringLiteral("Mein Preset *"));
    CHECK(combo->itemText(1) == kNew);

    // --- das Karaoke-Panel hat keinen solchen Eintrag
    lumi::ui::PresetRow karaoke(PresetArt::Karaoke);
    auto* kCombo = karaoke.findChild<QComboBox*>(QStringLiteral("presetZeileCombo"));
    REQUIRE(kCombo != nullptr);
    CHECK(kCombo->findText(kNew) < 0);

    L::setFavorite(PresetArt::Chain, QStringLiteral("C:/x/Liebling.lvfx"), false);
    L::forget(PresetArt::Chain, QStringLiteral("C:/x/Neulich.lvfx"));
}

// S89: die Preset-Zeile im Effect-Chain-Panel haengt an denselben Wegen wie
// Menue File und Effect Browser — sie meldet nur, das Fenster laedt/speichert.
TEST_CASE("PaletteUi Panel S89: preset row of the chain reports loading per type and saving; it shows the current preset")
{
    UiEnvironment env;
    PanelEnvironment p;
    auto* row = p.panel->findChild<lumi::ui::PresetRow*>();
    REQUIRE(row != nullptr);
    IEventBus* bus = p.services.tryResolve<IEventBus>();
    QStringList reported;
    const auto a1 = bus->subscribeScoped<ImportAvsPresetEvent>([&](const ImportAvsPresetEvent& e) {
        reported.append(QStringLiteral("avs:") + QString::fromStdString(e.path));
    });
    const auto a2 = bus->subscribeScoped<ImportMilkPresetEvent>([&](const ImportMilkPresetEvent& e) {
        reported.append(QStringLiteral("milk:") + QString::fromStdString(e.path));
    });
    const auto a3 = bus->subscribeScoped<LoadEffectChainEvent>([&](const LoadEffectChainEvent& e) {
        reported.append(QStringLiteral("lvfx:") + QString::fromStdString(e.path));
        // S91: „Load…" (leerer Pfad) bietet im Dialog jedes Preset an, auch
        // .avs und .milk — ein Favorit mit Pfad geht direkt als Kette
        CHECK(e.anyPreset == e.path.empty());
    });
    // S91: welcher Ladeweg zu welcher Datei gehoert — Panel und Fenster fragen dasselbe
    using lumi::ui::PresetFileKind;
    CHECK(lumi::ui::presetFileKind(QStringLiteral("C:/x/a.avs")) == PresetFileKind::Avs);
    CHECK(lumi::ui::presetFileKind(QStringLiteral("C:/x/b.MILK")) == PresetFileKind::Milk);
    CHECK(lumi::ui::presetFileKind(QStringLiteral("C:/x/c.lvfx2")) == PresetFileKind::Chain);
    CHECK(lumi::ui::presetFileKind(QStringLiteral("C:/x/ohne")) == PresetFileKind::Chain);
    CHECK(lumi::ui::presetFileKind(QStringLiteral("C:/x.avs/d.lvfx")) == PresetFileKind::Chain);
    const auto a4 = bus->subscribeScoped<SaveEffectChainEvent>([&](const SaveEffectChainEvent& e) {
        reported.append(e.saveAs ? QStringLiteral("saveas") : QStringLiteral("save"));
    });

    emit row->loadFile(QStringLiteral("C:/x/a.avs"));
    emit row->loadFile(QStringLiteral("C:/x/b.MILK"));
    emit row->loadFile(QStringLiteral("C:/x/c.lvfx2"));
    emit row->loadDialog();
    emit row->savePreset(false);
    emit row->savePreset(true);
    CHECK(reported == QStringList{QStringLiteral("avs:C:/x/a.avs"), QStringLiteral("milk:C:/x/b.MILK"),
                                  QStringLiteral("lvfx:C:/x/c.lvfx2"), QStringLiteral("lvfx:"),
                                  QStringLiteral("save"), QStringLiteral("saveas")});

    // das Fenster meldet das laufende Preset: die Zeile zeigt es
    bus->publish(CurrentPresetChangedEvent{"C:/x/Mein Preset.lvfx"});
    CHECK(QFileInfo(row->running()).completeBaseName() == QStringLiteral("Mein Preset"));
    bus->publish(CurrentPresetChangedEvent{std::string()});
    CHECK(row->running().isEmpty());

    // die Reiter des Karaoke-Panels haben KEINE Ketten-Zeile (es hat seine eigene)
    MultiEffectPanel lyrics(p.services, MultiEffectPanel::KaraokeLyrics{});
    CHECK(lyrics.findChild<lumi::ui::PresetRow*>() == nullptr);
}

// S89, KE4: ein Schalter fuer Panel, Menue und Tastenkuerzel — und die
// Zustandszeile „Preset shows its own lyrics", wenn die Kette gewinnt.
TEST_CASE("Karaoke panel S89: shared switch (panel/menu/shortcut) and state row")
{
    UiEnvironment env;
    MultiEffectVisualizer::setKaraokeStore(QString());
    MultiEffectVisualizer::setKaraokeLayer(false);
    ServiceContainer services;
    services.registerInstance<IEventBus>(std::make_unique<EventBus>());
    IEventBus* bus = services.tryResolve<IEventBus>();
    std::vector<bool> reported;
    const auto subscription = bus->subscribeScoped<KaraokeEnabledChangedEvent>(
        [&](const KaraokeEnabledChangedEvent& e) { reported.push_back(e.enabled); });

    // die Aktion steht in der Tastenkuerzel-Tabelle
    const lumi::services::ShortcutAction* action = lumi::services::shortcutAction("view.karaoke");
    REQUIRE(action != nullptr);
    CHECK(action->wired);
    CHECK_FALSE(action->defaultSequence.empty());

    MultiEffectVisualizer vis;
    QMutex mutex;
    KaraokePanel panel(services);
    panel.resize(520, 700);
    showWindow(panel);
    bus->publish(VisualizerChangedEvent("multieffect", "Multi Effect",
                                        static_cast<IVisualizer*>(&vis), &mutex));
    QCoreApplication::processEvents();
    auto* switchControl = panel.findChild<QCheckBox*>(QStringLiteral("karaokeSchalter"));
    auto* state = panel.findChild<QLabel*>(QStringLiteral("karaokeZustand"));
    REQUIRE(switchControl != nullptr);
    REQUIRE(state != nullptr);

    // --- von aussen geschaltet (Menue, Kuerzel): Renderer, Einstellung, Haken — einmal gemeldet
    KaraokePanel::setKaraokeOn(bus, true);
    CHECK(MultiEffectVisualizer::karaokeLayer());
    CHECK(QSettings().value(QStringLiteral("karaoke/enabled")).toBool());
    CHECK(switchControl->isChecked());
    CHECK(reported == std::vector<bool>{true});  // der nachgezogene Haken meldet nicht noch einmal

    // --- im Panel geschaltet: derselbe Weg
    switchControl->setChecked(false);
    CHECK_FALSE(MultiEffectVisualizer::karaokeLayer());
    CHECK(reported == std::vector<bool>{true, false});

    // --- Zustandszeile: die Kette zeigt selbst Lyrics und die Ebene ist an
    const auto waitFor = [&](const QString& text) {
        QElapsedTimer t;
        t.start();
        while (state->text() != text && t.elapsed() < 3000)
        {
            QCoreApplication::processEvents();
            QThread::msleep(20);
        }
        return state->text() == text;
    };
    const auto setChain = [&](bool lyricsAn) {
        ChainNode root;
        root.params = lumi::multieffect::ListParams{};
        ChainNode lyr;
        lyr.params = lumi::multieffect::LyricsParams{};
        lyr.enabled = lyricsAn;
        root.children = {lyr};
        QMutexLocker lock(&mutex);
        vis.setChain(std::move(root));
    };
    const QString hint = QStringLiteral("Preset shows its own lyrics");
    setChain(true);
    CHECK(state->text().isEmpty());            // Ebene aus: kein Hinweis
    switchControl->setChecked(true);
    CHECK(waitFor(hint));
    setChain(false);                           // Lyrics-Knoten aus: die Ebene uebernimmt
    CHECK(waitFor(QString()));
    setChain(true);
    CHECK(waitFor(hint));
    switchControl->setChecked(false);                 // Ebene aus: der Hinweis geht sofort
    CHECK(state->text().isEmpty());

    MultiEffectVisualizer::setKaraokeLayer(false);
}

// S89, KE2 Schritt 4: Mischart und Staerke der Ebene standen bis S88 in den
// QSettings — sie wandern einmal in die Ablage, die Schluessel verschwinden.
TEST_CASE("Karaoke S89: old blend mode settings move into the store once")
{
    UiEnvironment env;  // eigene QSettings
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString store = tmp.filePath(QStringLiteral("karaoke/current.lvkar"));
    using lumi::multieffect::LyricsParams;
    using lumi::multieffect::LyricsTrailParams;
    using Part = MultiEffectVisualizer::KaraokePart;
    const auto setOld = [] {
        QSettings s;
        s.setValue(QStringLiteral("karaoke/LineBlend"), 4);
        s.setValue(QStringLiteral("karaoke/LineStrength"), 50);
        s.setValue(QStringLiteral("karaoke/TrailBlend"), 3);
    };

    // nichts Altes da: nichts zu tun
    MultiEffectVisualizer::setKaraokeStore(store);
    CHECK_FALSE(MultiEffectVisualizer::applyOldKaraokeMix());
    CHECK_FALSE(QFile::exists(store));

    // alte Werte, noch keine Ablage: sie wird mit ihnen geschrieben
    setOld();
    CHECK(MultiEffectVisualizer::applyOldKaraokeMix());
    REQUIRE(QFile::exists(store));
    CHECK_FALSE(QSettings().contains(QStringLiteral("karaoke/LineBlend")));
    CHECK_FALSE(QSettings().contains(QStringLiteral("karaoke/TrailBlend")));
    {
        MultiEffectVisualizer vis;  // laedt die Ablage
        const auto& lp = std::get<LyricsParams>(vis.karaokeChain().children[0].params);
        CHECK(lp.blend == 4);
        CHECK(lp.blendStrength == 50);
        const auto& tp =
            std::get<LyricsTrailParams>(vis.karaokeChain().children[1].children[2].params);
        CHECK(tp.blend == 3);
        CHECK(tp.blendStrength == 100);
    }
    // die prozessweite Vorgabe steht danach wieder auf dem Mitgelieferten
    CHECK(MultiEffectVisualizer::karaokeMixMode(Part::Line) == 0);
    CHECK(MultiEffectVisualizer::karaokeMixMode(Part::Trail) == 1);

    // alte Werte, aber die Ablage gibt es schon: sie gilt, die Schluessel gehen trotzdem
    const QByteArray previous = [&] {
        QFile f(store);
        REQUIRE(f.open(QIODevice::ReadOnly));
        return f.readAll();
    }();
    QSettings().setValue(QStringLiteral("karaoke/LineBlend"), 7);
    CHECK_FALSE(MultiEffectVisualizer::applyOldKaraokeMix());
    CHECK_FALSE(QSettings().contains(QStringLiteral("karaoke/LineBlend")));
    QFile f(store);
    REQUIRE(f.open(QIODevice::ReadOnly));
    CHECK(f.readAll() == previous);

    MultiEffectVisualizer::setKaraokeStore(QString());
}

TEST_CASE("PaletteUi Panel A14: drop on the empty area appends to the end of the chain")
{
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    // unterste sichtbare Zeile (der Milkdrop-Knoten hat aufgeklappte Sektionen)
    int bottom = 0;
    for (QTreeWidgetItemIterator it(p.tree); *it != nullptr; ++it)
        bottom = std::max(bottom, p.tree->visualItemRect(*it).bottom());
    const QPoint farBelow(60, p.tree->viewport()->height() - 10);
    INFO("Viewport height " << p.tree->viewport()->height() << ", bottom of the last row at "
                           << bottom);
    REQUIRE(farBelow.y() > bottom + 40);

    CHECK(p.drag("Clear", farBelow));
    REQUIRE(p.root().children.size() == 4);
    CHECK(actual<lumi::multieffect::ClearParams>(p.root().children.back()));
}

// S121 (Stufe 19b): der Knoten Shape im Panel — die Zeile Shape mit den
// mitgelieferten Formen, die Zeile Contour mit den Konturen der Datei, die
// Regler und die vier Skriptfelder. `LUMIVIZ_SHAPE_PANEL_BILD=<datei.png>` legt
// ein Bild des Panels ab.
TEST_CASE("PaletteUi Panel S121: the node Shape — shapes; contours; controls; script fields")
{
    using lumi::multieffect::ShapeParams;
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    const QPoint farBelow(60, p.tree->viewport()->height() - 10);
    REQUIRE(p.drag("Shape", farBelow));
    REQUIRE(p.root().children.size() == 4);
    REQUIRE(actual<ShapeParams>(p.root().children.back()));
    const auto shape = [&]() -> const ShapeParams& {
        return std::get<ShapeParams>(p.root().children.back().params);
    };
    CHECK(shape().shape == "heart");  // ein neuer Knoten zeigt gleich etwas

    p.tree->setCurrentItem(p.top(3));
    QCoreApplication::processEvents();
    auto* shapes = p.panel->findChild<QComboBox*>(QStringLiteral("shapeChoice"));
    REQUIRE(shapes != nullptr);
    // die sechs mitgelieferten Formen, die gewaehlte ist die des Knotens
    for (const char* name : {"circle", "square", "triangle", "star", "heart", "heart_and_star"})
        CHECK(shapes->findData(QString::fromLatin1(name)) >= 0);
    CHECK(shapes->currentData().toString() == QStringLiteral("heart"));
    CHECK(p.panel->findChild<QPushButton*>(QStringLiteral("shapeBrowse")) != nullptr);
    CHECK(p.panel->findChild<QLabel*>(QStringLiteral("shapeMissing")) == nullptr);
    auto* contours = p.panel->findChild<QComboBox*>(QStringLiteral("contour"));
    REQUIRE(contours != nullptr);
    CHECK(contours->count() == 2);  // All ticked und die eine Kontur des Herzens
    CHECK(contours->currentData().toInt() == 0);
    for (const char* field : {"harmonics", "lineWidth", "xShift", "yShift", "size", "rotation", "speed"})
    {
        CAPTURE(field);
        CHECK(p.panel->findChild<QDoubleSpinBox*>(QString::fromLatin1(field)) != nullptr);
    }
    CHECK(p.panel->findChild<QSpinBox*>(QStringLiteral("points")) != nullptr);
    CHECK(p.panel->findChild<QCheckBox*>(QStringLiteral("showCircles")) != nullptr);
    CHECK(p.panel->findChild<QCheckBox*>(QStringLiteral("useOwnColor")) != nullptr);
    CHECK(p.panel->findChild<QComboBox*>(QStringLiteral("lineBlend")) != nullptr);
    // jedes Feld traegt seinen Hinweis aus EffectChain.hpp
    CHECK_FALSE(p.panel->findChild<QDoubleSpinBox*>(QStringLiteral("harmonics"))->toolTip().isEmpty());
    CHECK_FALSE(contours->toolTip().isEmpty());
    {
        const QString target = qEnvironmentVariable("LUMIVIZ_SHAPE_PANEL_BILD");
        if (!target.isEmpty())
        {
            // die Seite der Felder ganz, nicht nur den Ausschnitt, den das Panel zeigt
            QWidget* side = shapes;
            QScrollArea* roles = nullptr;
            for (QWidget* w = shapes; w != nullptr && roles == nullptr; w = w->parentWidget())
                roles = qobject_cast<QScrollArea*>(w);
            if (roles != nullptr && roles->widget() != nullptr) side = roles->widget();
            CHECK(side->grab().save(target));
        }
    }

    // --- eine Kontur waehlen: der Knoten nennt ihre Kennung
    const int two = shapes->findData(QStringLiteral("heart_and_star"));
    REQUIRE(two >= 0);
    shapes->setCurrentIndex(two);
    emit shapes->activated(two);
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();
    CHECK(shape().shape == "heart_and_star");
    contours = p.panel->findChild<QComboBox*>(QStringLiteral("contour"));
    REQUIRE(contours != nullptr);
    REQUIRE(contours->count() == 3);  // All ticked, Heart, Star
    CHECK(contours->itemText(1) == QStringLiteral("Heart"));
    CHECK(contours->itemText(2) == QStringLiteral("Star"));
    contours->setCurrentIndex(2);
    emit contours->activated(2);
    QCoreApplication::processEvents();
    CHECK(shape().contour == 2);

    // --- eine andere Form: die Wahl der Kontur faellt auf „alle"
    shapes = p.panel->findChild<QComboBox*>(QStringLiteral("shapeChoice"));
    REQUIRE(shapes != nullptr);
    const int star = shapes->findData(QStringLiteral("star"));
    shapes->setCurrentIndex(star);
    emit shapes->activated(star);
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();
    CHECK(shape().shape == "star");
    CHECK(shape().contour == 0);

    // --- ein Regler schreibt in den Knoten
    auto* harmonics = p.panel->findChild<QDoubleSpinBox*>(QStringLiteral("harmonics"));
    REQUIRE(harmonics != nullptr);
    harmonics->setValue(12.5);
    QCoreApplication::processEvents();
    CHECK(shape().harmonics == doctest::Approx(12.5f));
}

TEST_CASE("PaletteUi Panel A14b: Custom Shape on the empty area lands in the Milkdrop node")
{
    // Befund Patrik S80: nach „Milkdrop einfuegen" eine Shape gezogen — nur
    // direkt unter der letzten Zeile (= Milkdrop-Sektion „Sprites") nahm der
    // Baum sie an, weiter unten auf der Leerflaeche passierte nichts.
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    const auto* mp =
        std::get_if<lumi::multieffect::MilkdropNodeParams>(&p.root().children[2].params);
    REQUIRE(mp != nullptr);
    const size_t previous = mp->preset.shapes.size();
    const QPoint farBelow(60, p.tree->viewport()->height() - 10);

    CHECK(p.drag("Custom Shape", farBelow));
    CHECK(p.root().children.size() == 3);
    mp = std::get_if<lumi::multieffect::MilkdropNodeParams>(&p.root().children[2].params);
    CHECK(mp->preset.shapes.size() == previous + 1);
}

TEST_CASE("PaletteUi Panel B1: what is collapsed stays closed after a structure change (S82)")
{
    // Befund Patrik S82: „Zu dieser Gruppe wechseln" (= Strukturaenderung)
    // klappte die ganze Kette wieder auf.
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    REQUIRE(p.top(1)->childCount() > 0);
    REQUIRE(p.top(2)->childCount() > 0);  // Milkdrop: Sektionen
    // eine Milkdrop-Sektion MIT Kindern (Waves traegt immer die Basis-Wave)
    int s = 0;
    while (s < p.top(2)->childCount() && p.top(2)->child(s)->childCount() == 0) ++s;
    REQUIRE(s < p.top(2)->childCount());
    p.top(1)->setExpanded(false);             // Effect List zu
    p.top(2)->child(s)->setExpanded(false);   // Milkdrop-Sektion zu
    const QString section = p.top(2)->child(s)->text(0);

    const QPoint farBelow(60, p.tree->viewport()->height() - 10);
    REQUIRE(p.drag("Clear", farBelow));  // Neuaufbau des Baums
    REQUIRE(p.tree->topLevelItemCount() == 4);

    CHECK_FALSE(p.top(1)->isExpanded());
    CHECK(p.top(2)->isExpanded());  // war offen, bleibt offen
    CHECK(p.top(2)->child(s)->text(0) == section);
    CHECK_FALSE(p.top(2)->child(s)->isExpanded());
}

TEST_CASE("PaletteUi Panel A12: drop on the list places INTO the list")
{
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    CHECK(p.drag("Clear", p.tree->visualItemRect(p.top(1)).center()));
    CHECK(p.root().children.size() == 3);
    CHECK(p.root().children[1].children.size() == 2);
}

TEST_CASE("PaletteUi Panel A13: drop on the edge between two nodes places in between")
{
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    const QRect second = p.tree->visualItemRect(p.top(1));
    CHECK(p.drag("Effect List", QPoint(second.center().x(), second.top() + 1)));
    REQUIRE(p.root().children.size() == 4);
    // Zwischen Clear (0) und der alten Liste: neue Liste an Position 1, leer
    CHECK(actual<lumi::multieffect::ListParams>(p.root().children[1]));
    CHECK(p.root().children[1].children.empty());
    CHECK(p.root().children[2].children.size() == 1);
}

TEST_CASE("PaletteUi Panel A15: Custom Wave on the Milkdrop node becomes a wave in it")
{
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    const size_t previous = wavesIn(p.root().children[2]);
    CHECK(p.drag("Custom Wave", p.tree->visualItemRect(p.top(2)).center()));
    CHECK(p.root().children.size() == 3);  // kein eigener Kettenknoten
    CHECK(wavesIn(p.root().children[2]) == previous + 1);
}

TEST_CASE("PaletteUi Panel A16: Custom Wave on a non-Milkdrop node changes nothing")
{
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    const size_t previous = wavesIn(p.root().children[2]);
    p.drag("Custom Wave", p.tree->visualItemRect(p.top(0)).center());
    CHECK(p.root().children.size() == 3);
    CHECK(wavesIn(p.root().children[2]) == previous);
    CHECK(actual<lumi::multieffect::ClearParams>(p.root().children[0]));
}

TEST_CASE("PaletteUi Panel A10/A11: Add from the palette window — list selected: into it; node: below it")
{
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    QAbstractButton* plus = nullptr;
    for (QAbstractButton* b : p.panel->findChildren<QAbstractButton*>())
        if (b->text() == QStringLiteral("+")) plus = b;
    REQUIRE(plus != nullptr);
    plus->click();
    QCoreApplication::processEvents();
    auto* pal = p.panel->findChild<EffectPaletteWindow*>();
    REQUIRE(pal != nullptr);
    pal->setAttribute(Qt::WA_DontShowOnScreen);
    CHECK(pal->isVisible());

    // A10: Liste markiert -> hinein
    p.tree->setCurrentItem(p.top(1));
    select(*pal, indexOf("Clear"));
    button(*pal, QStringLiteral("Add"))->click();
    QCoreApplication::processEvents();
    CHECK(p.root().children[1].children.size() == 2);

    // A11: gewoehnlicher Knoten markiert -> darunter
    p.tree->setCurrentItem(p.top(0));
    select(*pal, indexOf("Effect List"));
    button(*pal, QStringLiteral("Add"))->click();
    QCoreApplication::processEvents();
    REQUIRE(p.root().children.size() == 4);
    CHECK(actual<lumi::multieffect::ListParams>(p.root().children[1]));
    CHECK(pal->isVisible());  // A17 am echten Panel
    snapshot(*p.panel, "A11_panel_nach_add");
}

// =============================================================================
// Teil C — Skript-Editor
// =============================================================================

namespace
{
/// Vordergrundfarbe, die der Highlighter dem Zeichen an `spalte` in `zeile` gab.
QColor colorAt(QTextDocument& doc, int row, int column)
{
    const QTextBlock block = doc.findBlockByNumber(row);
    for (const QTextLayout::FormatRange& r : block.layout()->formats())
        if (column >= r.start && column < r.start + r.length)
            return r.format.foreground().color();
    return {};
}
}  // namespace

// S92 (Wunsch Patrik): Trail-Presets in die Kette und aus ihr heraus — das
// Kontextmenue des Kettenbaums. Verzeichnisse umgebogen wie im Test darueber.
TEST_CASE("PaletteUi Panel S92: insert a trail preset into the chain; save Effect List as a trail preset")
{
    UiEnvironment env;
    namespace tp = lumi::multieffect::trailpresets;
    using lumi::multieffect::BlendMode;
    using lumi::multieffect::BlitterFeedbackParams;
    using lumi::multieffect::ListParams;
    using lumi::multieffect::LyricsTrailParams;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    tp::setRootForTesting(tmp.path());
    REQUIRE(QDir().mkpath(tp::assetDir()));
    {
        MultiEffectVisualizer layer;
        REQUIRE(lumi::multieffect::saveChainToFile(tp::forLayer(layer.karaokeChain().children[1]),
                                                   tp::assetDir() + "/Drift Up.lvtrail"));
    }

    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    REQUIRE(p.root().children.size() == 3);  // Knoten, Liste, Knoten
    REQUIRE(std::holds_alternative<ListParams>(p.root().children[1].params));
    const auto has = [](const QMenu& m, const char* name) {
        return m.findChild<QAction*>(QLatin1String(name)) != nullptr;
    };

    // --- Menue: an einem gewoehnlichen Knoten nur „Add trail preset"
    {
        QMenu menu;
        p.panel->fillChainMenu(menu, {0});
        CHECK_FALSE(has(menu, "chainMenuSaveTrail"));
        const QList<QAction*> names =
            menu.findChildren<QAction*>(QStringLiteral("chainMenuAddTrailEntry"));
        REQUIRE(names.size() == 1);
        CHECK(names.first()->text() == QStringLiteral("Drift Up"));
        // einfuegen: direkt UNTER dem Knoten, als Effect List, additiv, mit Namen
        names.first()->trigger();
        QCoreApplication::processEvents();
    }
    REQUIRE(p.root().children.size() == 4);
    {
        const ChainNode& fresh = p.root().children[1];
        REQUIRE(std::holds_alternative<ListParams>(fresh.params));
        CHECK(std::get<ListParams>(fresh.params).blendOut == BlendMode::Additive);
        CHECK(fresh.displayName == "Drift Up");
        REQUIRE(fresh.children.size() == 3);
        CHECK(std::holds_alternative<BlitterFeedbackParams>(fresh.children[0].params));
        CHECK(std::holds_alternative<LyricsTrailParams>(fresh.children[2].params));
        CHECK(p.tree->topLevelItemCount() == 4);
    }

    // --- der Baum erkennt die Trail-Liste (Effect List mit Lyrics Trail) und
    //     gibt ihr das Icon der Trail-Presets; eine gewoehnliche Liste nicht.
    //     (Geprueft an Zuordnung und Datei — ein QIcon aus .ico ist im
    //     Testprozess leer, S88.)
    CHECK(tp::isTrailList(p.root().children[1]));
    CHECK_FALSE(tp::isTrailList(p.root().children[2]));
    CHECK_FALSE(tp::isTrailList(p.root().children[0]));
    CHECK(p.top(1)->toolTip(2).startsWith(QStringLiteral("Trail list")));
    CHECK_FALSE(p.top(2)->toolTip(2).startsWith(QStringLiteral("Trail list")));
    CHECK(QFileInfo::exists(lumi::ui::presetIconDir() + QStringLiteral("/lumiviz_trail.ico")));
    CHECK(&lumi::ui::presetTypeIconForSuffix(QStringLiteral("lvtrail")) ==
          &lumi::ui::presetTypeIcon(lumi::ui::PresetIconKind::Trail));

    // --- an einer Liste: hinein, ans Ende; an der freien Flaeche: ans Ende der Kette
    const std::size_t inList = p.root().children[2].children.size();
    REQUIRE(p.panel->insertTrailPreset(QStringLiteral("Drift Up"), {2}));
    REQUIRE(p.root().children[2].children.size() == inList + 1);
    CHECK(p.root().children[2].children.back().displayName == "Drift Up");
    REQUIRE(p.panel->insertTrailPreset(QStringLiteral("Drift Up"), {}));
    REQUIRE(p.root().children.size() == 5);
    CHECK(p.root().children.back().displayName == "Drift Up");
    CHECK_FALSE(p.panel->insertTrailPreset(QStringLiteral("Gibt es nicht"), {}));
    CHECK(p.root().children.size() == 5);

    // --- Menue an einer Effect List: „Save as trail preset…" ist da
    {
        QMenu menu;
        p.panel->fillChainMenu(menu, {1});
        CHECK(has(menu, "chainMenuSaveTrail"));
        CHECK(menu.findChild<QMenu*>(QStringLiteral("chainMenuAddTrail")) != nullptr);
    }
    {
        QMenu menu;  // freie Flaeche: nur einfuegen
        p.panel->fillChainMenu(menu, {});
        CHECK_FALSE(has(menu, "chainMenuSaveTrail"));
        CHECK(menu.findChild<QMenu*>(QStringLiteral("chainMenuAddTrail")) != nullptr);
    }

    // --- speichern: die eingefuegte Liste, veraendert, als eigenes Trail-Preset
    std::get<BlitterFeedbackParams>(p.vis.chain().children[1].children[0].params).scale = 41;
    CHECK_FALSE(p.panel->saveAsTrailPreset({0}, QStringLiteral("Kein Knoten")));  // keine Liste
    CHECK_FALSE(p.panel->saveAsTrailPreset({}, QStringLiteral("Wurzel")));
    REQUIRE(p.panel->saveAsTrailPreset({1}, QStringLiteral("From Chain")));
    const tp::Entry own = tp::find(QStringLiteral("From Chain"));
    REQUIRE_FALSE(own.path.isEmpty());
    CHECK_FALSE(own.builtin);
    ChainNode back;
    REQUIRE(tp::load(own.path, back, nullptr));
    // so, wie die Ebene sie braucht: mischt nicht selbst, heisst Karaoke Trail, Inhalt gleich
    CHECK(std::get<ListParams>(back.params).blendOut == BlendMode::Ignore);
    CHECK(back.displayName == "Karaoke Trail");
    REQUIRE(back.children.size() == 3);
    CHECK(std::get<BlitterFeedbackParams>(back.children[0].params).scale == 41);
    CHECK(tp::same(back, p.root().children[1]));
    // eine Liste OHNE Lyrics Trail bekommt beim Speichern einen ans Ende
    REQUIRE(p.panel->saveAsTrailPreset({2}, QStringLiteral("Plain List")));
    ChainNode simple;
    REQUIRE(tp::load(tp::find(QStringLiteral("Plain List")).path, simple, nullptr));
    REQUIRE_FALSE(simple.children.empty());
    int trails = 0;
    for (const ChainNode& k : simple.children)
        if (std::holds_alternative<LyricsTrailParams>(k.params)) ++trails;
    CHECK(trails == 1);
    CHECK(std::holds_alternative<LyricsTrailParams>(simple.children.back().params));

    tp::setRootForTesting(QString());
}

// S93 (Wunsch Patrik): Wave, Shape und Sprite per Rechtsklick in den
// Milkdrop-Knoten; das Sprite-Bild als voller Pfad; das Frame-Feld der Shape
// sagt, dass es je Instanz laeuft (Entscheid 1a).
TEST_CASE("PaletteUi Panel S93: context menu on the Milkdrop node inserts Wave; Shape and Sprite")
{
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    using lumi::multieffect::MilkdropNodeParams;
    using lumi::ui::MilkElement;
    const auto milk = [&p]() -> const lumi::milkdrop::PresetState& {
        return std::get<MilkdropNodeParams>(p.root().children[2].params).preset;
    };
    const auto has = [](const QMenu& m, const char* name) {
        return m.findChild<QAction*>(QLatin1String(name)) != nullptr;
    };
    const int kSection = 1000000;  // kMilkSectionBase des Panels

    // --- an einem gewoehnlichen Knoten und auf der freien Flaeche: nichts davon
    for (const QList<int>& place : {QList<int>{0}, QList<int>{1}, QList<int>{}})
    {
        QMenu menu;
        p.panel->fillChainMenu(menu, place);
        CHECK_FALSE(has(menu, "chainMenuMilkWave"));
        CHECK_FALSE(has(menu, "chainMenuMilkShape"));
        CHECK_FALSE(has(menu, "chainMenuMilkSprite"));
    }

    // --- am Milkdrop-Knoten, an einer Sektion und an einem Element: alle drei
    const std::size_t waveCount = milk().waves.size();
    const std::size_t shapes = milk().shapes.size();
    {
        QMenu menu;
        p.panel->fillChainMenu(menu, {2});
        REQUIRE(has(menu, "chainMenuMilkWave"));
        REQUIRE(has(menu, "chainMenuMilkShape"));
        REQUIRE(has(menu, "chainMenuMilkSprite"));
        menu.findChild<QAction*>(QStringLiteral("chainMenuMilkWave"))->trigger();
        QCoreApplication::processEvents();
    }
    CHECK(milk().waves.size() == waveCount + 1);
    CHECK(milk().waves.back().enabled);
    {
        QMenu menu;  // Sektion Shapes
        p.panel->fillChainMenu(menu, {2, kSection + 2});
        REQUIRE(has(menu, "chainMenuMilkShape"));
        menu.findChild<QAction*>(QStringLiteral("chainMenuMilkShape"))->trigger();
        QCoreApplication::processEvents();
    }
    REQUIRE(milk().shapes.size() == shapes + 1);
    CHECK(milk().shapes.back().enabled);
    CHECK(p.root().children.size() == 3);  // nichts davon wurde ein Kettenknoten
    {
        QMenu menu;  // die eben angelegte Wave
        p.panel->fillChainMenu(menu, {2, kSection + 1, static_cast<int>(waveCount)});
        CHECK(has(menu, "chainMenuMilkSprite"));
    }

    // --- 1a: die neue Shape ist markiert, ihr Frame-Feld heisst „per instance"
    {
        bool found = false;
        for (const QLabel* l : p.panel->findChildren<QLabel*>())
            if (l->text().endsWith(QStringLiteral("Frame (per instance)")))
            {
                found = true;
                CHECK(l->toolTip().contains(QStringLiteral("once per instance")));
            }
        CHECK(found);
    }

    // --- Sprite mit Bild: der volle Pfad steht im Feld Image
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString image = tmp.path() + QStringLiteral("/stern.png");
    {
        QImage img(8, 8, QImage::Format_ARGB32);
        img.fill(Qt::yellow);
        REQUIRE(img.save(image));
    }
    const std::size_t sprites = milk().sprites.size();
    REQUIRE(p.panel->insertMilkElementAt(MilkElement::Sprite, {2}, image));
    QCoreApplication::processEvents();
    REQUIRE(milk().sprites.size() == sprites + 1);
    CHECK(QString::fromStdString(milk().sprites.back().imageName) == image);
    auto* field = p.panel->findChild<QLineEdit*>(QStringLiteral("milkSpriteImage"));
    REQUIRE(field != nullptr);
    CHECK(field->text() == image);
    CHECK(p.panel->findChild<QToolButton*>(QStringLiteral("milkSpriteImageBrowse")) != nullptr);

    // --- der volle Pfad wird gefunden, auch ohne Preset-Ordner; ein Name ohne
    //     Ordner dort weiter nicht
    CHECK(lumi::milkdrop::resolveSpriteFile(QString(), image) == image);
    CHECK(lumi::milkdrop::resolveSpriteFile(QStringLiteral("C:/gibt/es/nicht"), image) == image);
    CHECK(lumi::milkdrop::resolveSpriteFile(QString(), QStringLiteral("stern.png")).isEmpty());
    CHECK(lumi::milkdrop::resolveSpriteFile(QString(), tmp.path() + "/fehlt.png").isEmpty());
    CHECK(lumi::milkdrop::resolveSpriteFile(tmp.path(), QStringLiteral("stern.png")) == image);

    // --- kein Milkdrop-Knoten: nichts passiert
    CHECK_FALSE(p.panel->insertMilkElementAt(MilkElement::Shape, {0}));
    CHECK_FALSE(p.panel->insertMilkElementAt(MilkElement::Wave, {}));
    CHECK(milk().shapes.size() == shapes + 1);
}

// S93 (Entscheid Patrik 2a): Favoriten und zuletzt benutzte Presets stehen im
// Kontextmenue des Kettenbaums und kommen als Presetverweis IN die Kette.
TEST_CASE("PaletteUi Panel S93: Add preset in the context menu inserts favorites and recent as a preset link")
{
    UiEnvironment env;
    using lumi::multieffect::HostGroupParams;
    using lumi::ui::PresetArt;
    using L = lumi::ui::PresetLists;
    for (const QString& old : L::favorites(PresetArt::Chain)) L::setFavorite(PresetArt::Chain, old, false);
    for (const QString& old : L::mostRecent(PresetArt::Chain)) L::forget(PresetArt::Chain, old);

    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString favorite = tmp.path() + QStringLiteral("/Liebling.lvfx2");
    const QString recent = tmp.path() + QStringLiteral("/Neulich.lvfx2");
    const QString path = tmp.path() + QStringLiteral("/Weg.lvfx2");
    {
        ChainNode chain;
        chain.params = lumi::multieffect::ListParams{};
        chain.children.push_back(PanelEnvironment::nodes("Clear"));
        REQUIRE(lumi::multieffect::saveChainToFile(chain, favorite));
        REQUIRE(lumi::multieffect::saveChainToFile(chain, recent));
    }

    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    REQUIRE(p.root().children.size() == 3);

    // --- ohne Favoriten und Zuletzt: das Untermenue ist da, aber nichts zum Waehlen
    {
        QMenu menu;
        p.panel->fillChainMenu(menu, {0});
        auto* presets = menu.findChild<QMenu*>(QStringLiteral("chainMenuAddPreset"));
        REQUIRE(presets != nullptr);
        CHECK(presets->findChildren<QAction*>(QStringLiteral("chainMenuAddPresetEntry")).isEmpty());
    }

    L::setFavorite(PresetArt::Chain, favorite, true);
    L::rememberUsed(PresetArt::Chain, path);  // gibt es nicht (mehr)
    L::rememberUsed(PresetArt::Chain, recent);

    // --- Favorit zuerst, dann Zuletzt (juengstes zuerst); die fehlende Datei ist grau
    {
        QMenu menu;
        p.panel->fillChainMenu(menu, {0});
        auto* presets = menu.findChild<QMenu*>(QStringLiteral("chainMenuAddPreset"));
        REQUIRE(presets != nullptr);
        const QList<QAction*> names =
            presets->findChildren<QAction*>(QStringLiteral("chainMenuAddPresetEntry"));
        REQUIRE(names.size() == 3);
        CHECK(names[0]->text() == QStringLiteral("Liebling"));
        CHECK(names[1]->text() == QStringLiteral("Neulich"));
        CHECK(names[2]->text() == QStringLiteral("Weg"));
        CHECK(names[0]->isEnabled());
        CHECK_FALSE(names[2]->isEnabled());
        // an einem Knoten: direkt darunter
        names[0]->trigger();
        QCoreApplication::processEvents();
    }
    REQUIRE(p.root().children.size() == 4);
    {
        const ChainNode& fresh = p.root().children[1];
        REQUIRE(std::holds_alternative<HostGroupParams>(fresh.params));
        const auto& hg = std::get<HostGroupParams>(fresh.params);
        CHECK(hg.verweis);
        CHECK(QFileInfo(QString::fromStdString(hg.sourceFile)) == QFileInfo(favorite));
        CHECK(fresh.displayName == "Liebling");
        CHECK(fresh.children.size() == 1);
    }

    // --- freie Flaeche: ans Ende; an einer Effect List: hinein
    REQUIRE(p.panel->insertPresetLink(recent, {}));
    REQUIRE(p.root().children.size() == 5);
    CHECK(p.root().children.back().displayName == "Neulich");
    REQUIRE(std::holds_alternative<lumi::multieffect::ListParams>(p.root().children[2].params));
    const std::size_t inList = p.root().children[2].children.size();
    REQUIRE(p.panel->insertPresetLink(recent, {2}));
    CHECK(p.root().children[2].children.size() == inList + 1);
    CHECK(p.root().children.size() == 5);

    // --- Einfuegen ist kein Laden: die Listen bleiben, wie sie waren
    CHECK(L::mostRecent(PresetArt::Chain).size() == 2);
    CHECK(L::position(L::mostRecent(PresetArt::Chain), recent) == 0);
    CHECK_FALSE(p.panel->insertPresetLink(QString(), {}));

    L::setFavorite(PresetArt::Chain, favorite, false);
    L::forget(PresetArt::Chain, recent);
    L::forget(PresetArt::Chain, path);
}

// S93 (Wunsch Patrik): die Favoriten und die zuletzt benutzten Module der
// Palette im Kontextmenue des Kettenbaums — ohne das Palettenfenster.
TEST_CASE("PaletteUi Panel S93: Add module in the context menu shows favorites and recent of the palette")
{
    UiEnvironment env;
    using lumi::multieffect::MilkdropNodeParams;
    const QString kFav = QStringLiteral("effectPalette/favorites");
    const QString kMostRecent = QStringLiteral("effectPalette/recent");
    QSettings().remove(kFav);
    QSettings().remove(kMostRecent);

    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    REQUIRE(p.root().children.size() == 3);
    const auto entries = [](const QMenu& menu) {
        auto* module = menu.findChild<QMenu*>(QStringLiteral("chainMenuAddModule"));
        REQUIRE(module != nullptr);
        return module->findChildren<QAction*>(QStringLiteral("chainMenuAddModuleEntry"));
    };

    // --- nichts gemerkt: nur der Weg zur Palette
    {
        QMenu menu;
        p.panel->fillChainMenu(menu, {0});
        CHECK(entries(menu).isEmpty());
        CHECK(menu.findChild<QAction*>(QStringLiteral("chainMenuAddModuleAll")) != nullptr);
    }
    CHECK(EffectPaletteWindow::savedFavorites().isEmpty());
    CHECK(EffectPaletteWindow::savedRecent().isEmpty());

    // --- zwei Favoriten, einer davon ein Milkdrop-Element; ein Name, den es nicht gibt
    QSettings().setValue(kFav, QStringList{QStringLiteral("Clear"), QStringLiteral("Custom Wave"),
                                           QStringLiteral("Gibt es nicht")});
    REQUIRE(EffectPaletteWindow::savedFavorites().size() == 2);
    {
        QMenu menu;  // an einem gewoehnlichen Knoten
        p.panel->fillChainMenu(menu, {0});
        const QList<QAction*> e = entries(menu);
        REQUIRE(e.size() == 2);
        CHECK(e[0]->text() == QStringLiteral("Clear"));
        CHECK(e[0]->isEnabled());
        CHECK(e[1]->text() == QStringLiteral("Custom Wave"));
        CHECK_FALSE(e[1]->isEnabled());  // braucht einen Milkdrop-Knoten
        e[0]->trigger();                 // direkt unter den Knoten
        QCoreApplication::processEvents();
    }
    REQUIRE(p.root().children.size() == 4);
    CHECK(p.root().children[1].params.index() == p.root().children[0].params.index());

    // --- das Eingefuegte steht jetzt unter „Recently used", auch ohne Palettenfenster
    REQUIRE(EffectPaletteWindow::savedRecent().size() == 1);
    CHECK(EffectPaletteWindow::savedRecent().first() == indexOf("Clear"));
    {
        QMenu menu;
        p.panel->fillChainMenu(menu, {0});
        CHECK(entries(menu).size() == 3);  // zwei Favoriten + einmal Zuletzt
    }

    // --- am Milkdrop-Knoten geht das Milkdrop-Element, und es landet IM Knoten
    const auto waveCount = [&p] {
        return std::get<MilkdropNodeParams>(p.root().children[3].params).preset.waves.size();
    };
    const std::size_t previous = waveCount();
    {
        QMenu menu;
        p.panel->fillChainMenu(menu, {3});
        const QList<QAction*> e = entries(menu);
        REQUIRE(e.size() == 3);
        REQUIRE(e[1]->isEnabled());
        e[1]->trigger();
        QCoreApplication::processEvents();
    }
    CHECK(waveCount() == previous + 1);
    CHECK(p.root().children.size() == 4);

    // --- an einer Effect List: hinein; freie Flaeche: ans Ende
    const std::size_t inList = p.root().children[2].children.size();
    REQUIRE(p.panel->insertModule(indexOf("Clear"), {2}));
    CHECK(p.root().children[2].children.size() == inList + 1);
    REQUIRE(p.panel->insertModule(indexOf("Clear"), {}));
    CHECK(p.root().children.size() == 5);
    CHECK_FALSE(p.panel->insertModule(-1, {}));

    QSettings().remove(kFav);
    QSettings().remove(kMostRecent);
}

TEST_CASE("PaletteUi C1: in the shape code b is colored like r and g and r2 and g2 and b2")
{
    UiEnvironment env;
    QTextDocument doc;
    doc.setPlainText(QStringLiteral("r = red;\ng = green;\nb = blue;\nr2 = red;\nb2 = blue;"));
    lumi::scriptedit::EelHighlighter hl(&doc);
    hl.rehighlight();

    const QColor r = colorAt(doc, 0, 0);
    REQUIRE(r.isValid());
    CHECK(colorAt(doc, 1, 0) == r);  // g
    CHECK(colorAt(doc, 2, 0) == r);  // b  <- der Befund S80
    CHECK(colorAt(doc, 3, 0) == r);  // r2
    CHECK(colorAt(doc, 4, 0) == r);  // b2

    if (!snapshotFolder().isEmpty())
    {
        QPlainTextEdit ed;
        ed.setPlainText(QStringLiteral(
            "x = bass * .5;\ny = (mid + treb) * .25;\nred = mid * bass * 0.2;\n"
            "r = r2 = red;\ng = g2 = green;\nb = b2 = blue;\na = a2 = 1;"));
        QFont mono(QStringLiteral("Consolas"));
        mono.setStyleHint(QFont::Monospace);
        ed.setFont(mono);
        QPalette pal = ed.palette();  // dunkel wie die App, sonst sind die Farben blass
        pal.setColor(QPalette::Base, QColor(0x1E, 0x1E, 0x1E));
        pal.setColor(QPalette::Text, QColor(0xD4, 0xD4, 0xD4));
        ed.setPalette(pal);
        lumi::scriptedit::EelHighlighter hl2(ed.document());
        ed.resize(420, 170);
        showWindow(ed);
        snapshot(ed, "C1_editor_shape_code");
    }
}

TEST_CASE("PaletteUi C3: the script reference explains multiple assignment")
{
    UiEnvironment env;
    const QString html = lumi::scriptedit::builtinsHtml();
    CHECK(html.contains(QStringLiteral("Chained assignment")));
    CHECK(html.contains(QStringLiteral("r = r2 = red;")));
}

// =============================================================================
// Teil D — Knoten-Voreinstellungen im Editor (S83)
// =============================================================================

TEST_CASE("PaletteUi Panel D1: preset combo keeps the selection; editing -> (unsaved) – name")
{
    // Befund Patrik S83: nach der Auswahl sprang die Combo auf „(unchanged)"
    // zurueck (der Editor wird nach dem Laden neu gebaut) — „Delete selected"
    // konnte so nie greifen. Soll: Name bleibt stehen, erste Aenderung zeigt
    // „(unsaved) – Name" (Entscheid a), Loeschen zielt weiter auf die Quelle.
    namespace np = lumi::multieffect::nodepresets;
    UiEnvironment env;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    np::setRootForTesting(root.path());
    struct Restore
    {
        ~Restore() { np::setRootForTesting(QString()); }
    } back;

    const QString factoryDir = QDir(root.path()).filePath(QStringLiteral("asset/clear"));
    REQUIRE(QDir().mkpath(factoryDir));
    {
        QFile f(QDir(factoryDir).filePath(QStringLiteral("Werk.json")));
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write(R"({"format":"lumiviz-nodepreset","formatVersion":1,)"
                R"("node":{"type":"clear","blend":2,"color":1057856,"onlyFirst":false}})");
    }
    lumi::multieffect::ClearParams own;
    own.color = 0x123456;
    own.onlyFirst = false;
    QString written;
    REQUIRE(np::save(QStringLiteral("Eigen"), lumi::multieffect::EffectParams{own}, {},
                     &written));

    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    const auto wait = [] {
        for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
    };
    const auto combo = [&p] { return p.panel->findChild<QComboBox*>(QStringLiteral("knotenPreset")); };
    const auto deleteEntry = [&p] {
        return p.panel->findChild<QToolButton*>(QStringLiteral("knotenPresetLoeschen"));
    };
    const auto onlyFirst = [&p] { return p.panel->findChild<QCheckBox*>(QStringLiteral("onlyFirst")); };
    const auto clearColor = [&p] {
        return std::get<lumi::multieffect::ClearParams>(p.root().children[0].params).color;
    };

    p.tree->setCurrentItem(p.top(0));  // Clear
    wait();
    REQUIRE(combo() != nullptr);
    CHECK(combo()->currentIndex() == 0);
    CHECK(combo()->currentText() == QStringLiteral("(none)"));
    CHECK_FALSE(deleteEntry()->isEnabled());

    // Werks-Voreinstellung laden: Name bleibt nach dem Neuaufbau stehen
    combo()->setCurrentIndex(combo()->findText(QStringLiteral("Werk")));
    wait();
    CHECK(clearColor() == 1057856u);
    CHECK(combo()->currentText() == QStringLiteral("Werk"));
    CHECK_FALSE(deleteEntry()->isEnabled());  // mitgeliefert: nicht loeschbar

    // erste Aenderung -> „(unsaved) – Werk"
    REQUIRE(onlyFirst() != nullptr);
    onlyFirst()->setChecked(true);
    wait();
    CHECK(combo()->currentIndex() == 0);
    CHECK(combo()->currentText() == QString::fromUtf8("(unsaved) – Werk"));

    // eigene Voreinstellung: Loeschen aktiv, auch nach einer Aenderung
    combo()->setCurrentIndex(combo()->findText(QStringLiteral("Eigen *")));
    wait();
    CHECK(clearColor() == 0x123456u);
    CHECK(combo()->currentText() == QStringLiteral("Eigen *"));
    CHECK(deleteEntry()->isEnabled());
    onlyFirst()->setChecked(true);
    wait();
    CHECK(combo()->currentText() == QString::fromUtf8("(unsaved) – Eigen"));
    CHECK(deleteEntry()->isEnabled());

    // Knotenwechsel und zurueck: die Marke ueberlebt den Neuaufbau
    p.tree->setCurrentItem(p.top(1));
    wait();
    p.tree->setCurrentItem(p.top(0));
    wait();
    CHECK(combo()->currentText() == QString::fromUtf8("(unsaved) – Eigen"));
    CHECK(deleteEntry()->isEnabled());

    // Name/Beschreibung gehoeren nicht zur Voreinstellung: kein „(unsaved)"
    combo()->setCurrentIndex(combo()->findText(QStringLiteral("Eigen *")));
    wait();
    REQUIRE(combo()->currentText() == QStringLiteral("Eigen *"));
    p.top(0)->setText(3, QStringLiteral("nur eine Notiz"));  // Spalte Beschreibung
    wait();
    CHECK(combo()->currentText() == QStringLiteral("Eigen *"));
}

TEST_CASE("PaletteUi Panel D1b: a preset brings its song script along (S87)")
{
    // Der Song-Slot liegt am Knoten (ChainNode::songCode), nicht in den params.
    // Gespeichert wurde er schon immer, geladen nie — aufgefallen an der
    // Host-Switcher-Vorlage „Random Runtime", die im Song-Skript wuerfelt.
    namespace np = lumi::multieffect::nodepresets;
    UiEnvironment env;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    np::setRootForTesting(root.path());
    struct Restore
    {
        ~Restore() { np::setRootForTesting(QString()); }
    } back;

    const QString factoryDir = QDir(root.path()).filePath(QStringLiteral("asset/clear"));
    REQUIRE(QDir().mkpath(factoryDir));
    {
        QFile f(QDir(factoryDir).filePath(QStringLiteral("Mit Song.json")));
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write(R"({"format":"lumiviz-nodepreset","formatVersion":1,)"
                R"("node":{"type":"clear","blend":2,"songCode":"x = 1;"}})");
    }
    {
        QFile f(QDir(factoryDir).filePath(QStringLiteral("Ohne Song.json")));
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write(R"({"format":"lumiviz-nodepreset","formatVersion":1,)"
                R"("node":{"type":"clear","blend":1}})");
    }

    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    const auto wait = [] {
        for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
    };
    const auto combo = [&p] { return p.panel->findChild<QComboBox*>(QStringLiteral("knotenPreset")); };

    p.tree->setCurrentItem(p.top(0));  // Clear
    wait();
    REQUIRE(combo() != nullptr);
    CHECK(p.root().children[0].songCode.empty());

    combo()->setCurrentIndex(combo()->findText(QStringLiteral("Mit Song")));
    wait();
    CHECK(p.root().children[0].songCode == "x = 1;");

    // Teil-Preset ohne Song-Skript: das vorhandene bleibt stehen (Merge)
    combo()->setCurrentIndex(combo()->findText(QStringLiteral("Ohne Song")));
    wait();
    CHECK(p.root().children[0].songCode == "x = 1;");
}

TEST_CASE("PaletteUi Panel D2: Custom Wave carries its own preset row (S83)")
{
    // Entscheid Patrik E3a: Waves/Shapes/Sprites bekommen Voreinstellungen.
    // Die Zeile sitzt in der Einzel-Ansicht des Elements; nach dem Laden
    // bleibt der Editor dort (Neuaufbau ueber den vollen Baum-Pfad).
    namespace np = lumi::multieffect::nodepresets;
    UiEnvironment env;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    np::setRootForTesting(root.path());
    struct Restore
    {
        ~Restore() { np::setRootForTesting(QString()); }
    } back;
    const QString dir = QDir(root.path()).filePath(QStringLiteral("asset/milkWave"));
    REQUIRE(QDir().mkpath(dir));
    {
        QFile f(QDir(dir).filePath(QStringLiteral("Linie.json")));
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write(R"({"format":"lumiviz-nodepreset","formatVersion":1,)"
                R"("node":{"type":"milkWave","samples":300,"pointCode":"x = sample;"}})");
    }

    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    REQUIRE(p.drag("Custom Wave", p.tree->visualItemRect(p.top(2)).center()));
    const auto waveform = [&p]() -> const lumi::milkdrop::WaveState& {
        return std::get<lumi::multieffect::MilkdropNodeParams>(p.root().children[2].params)
            .preset.waves.front();
    };
    REQUIRE(wavesIn(p.root().children[2]) >= 1);
    const int index = waveform().index;

    // Element-Item der ersten Custom Wave: Pfad {2, Sektion 1, Element 0}.
    QTreeWidgetItem* item = nullptr;
    for (QTreeWidgetItemIterator it(p.tree); *it != nullptr; ++it)
    {
        const QVariantList v = (*it)->data(0, Qt::UserRole).toList();
        if (v.size() == 3 && v[0].toInt() == 2 && v[1].toInt() == 1000000 + 1 &&
            v[2].toInt() == 0)
            item = *it;
    }
    REQUIRE(item != nullptr);
    const auto wait = [] {
        for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
    };
    const auto combo = [&p] { return p.panel->findChild<QComboBox*>(QStringLiteral("knotenPreset")); };
    p.tree->setCurrentItem(item);
    wait();
    REQUIRE(combo() != nullptr);
    CHECK(combo()->currentText() == QStringLiteral("(none)"));

    combo()->setCurrentIndex(combo()->findText(QStringLiteral("Linie")));
    wait();
    CHECK(waveform().samples == 300);
    CHECK(waveform().pointCode == "x = sample;");
    CHECK(waveform().index == index);  // Rahmen bleibt
    REQUIRE(combo() != nullptr);    // Editor steht noch in der Element-Ansicht
    CHECK(combo()->currentText() == QStringLiteral("Linie"));

    auto* samples = p.panel->findChild<QSpinBox*>(QStringLiteral("samples"));
    REQUIRE(samples != nullptr);
    samples->setValue(128);
    wait();
    CHECK(waveform().samples == 128);
    CHECK(combo()->currentText() == QString::fromUtf8("(unsaved) – Linie"));
}

TEST_CASE("PaletteUi Panel D3: Milkdrop parameters carry presets (setting + so-far switch)")
{
    // Wunsch Patrik S83: auch Code und Parameter des Milkdrop-Nodes bekommen
    // Presets — etwa den alten LumiViz-Look (Drift + Weichzeichnen + die
    // „bisher"-Schalter) in einem Zug. Laden setzt die Felder, Waves & Co.
    // bleiben unberuehrt.
    namespace np = lumi::multieffect::nodepresets;
    UiEnvironment env;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    np::setRootForTesting(root.path());
    struct Restore
    {
        ~Restore() { np::setRootForTesting(QString()); }
    } back;
    const QString dir = QDir(root.path()).filePath(QStringLiteral("asset/milkParams"));
    REQUIRE(QDir().mkpath(dir));
    {
        QFile f(QDir(dir).filePath(QStringLiteral("Old Look.json")));
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write(R"({"format":"lumiviz-nodepreset","formatVersion":1,"node":{"type":"milkParams",)"
                R"("gestaltLinAn":true,"gestaltLinStaerke":0.7071,"gestaltLinRichtung":135.0,)"
                R"("gestaltWeichAn":true,"gestaltWeich":1.0,"audioOriginal":false}})");
    }

    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    const auto preset = [&p]() -> const lumi::milkdrop::PresetState& {
        return std::get<lumi::multieffect::MilkdropNodeParams>(p.root().children[2].params)
            .preset;
    };
    const std::size_t waveCount = preset().waves.size();

    QTreeWidgetItem* item = nullptr;  // Sektion Parameter: Pfad {2, Basis + 5}
    for (QTreeWidgetItemIterator it(p.tree); *it != nullptr; ++it)
    {
        const QVariantList v = (*it)->data(0, Qt::UserRole).toList();
        if (v.size() == 2 && v[0].toInt() == 2 && v[1].toInt() == 1000000 + 5) item = *it;
    }
    REQUIRE(item != nullptr);
    const auto wait = [] {
        for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
    };
    const auto combo = [&p] { return p.panel->findChild<QComboBox*>(QStringLiteral("knotenPreset")); };
    p.tree->setCurrentItem(item);
    wait();
    REQUIRE(combo() != nullptr);
    combo()->setCurrentIndex(combo()->findText(QStringLiteral("Old Look")));
    wait();
    CHECK(preset().layoutLinOn);
    CHECK(preset().layoutLinDirection == doctest::Approx(135.0));
    CHECK(preset().layoutSmoothOn);
    CHECK_FALSE(preset().audioOriginal);
    CHECK(preset().waves.size() == waveCount);  // der Rest des Presets bleibt
    REQUIRE(combo() != nullptr);             // Editor steht noch in der Sektion
    CHECK(combo()->currentText() == QStringLiteral("Old Look"));

    auto* decay = p.panel->findChild<QDoubleSpinBox*>(QStringLiteral("decay"));
    REQUIRE(decay != nullptr);
    decay->setValue(decay->value() > 0.5 ? 0.5 : 0.9);
    wait();
    CHECK(combo()->currentText() == QString::fromUtf8("(unsaved) – Old Look"));
}

// --- Shader-Vorlagen-Zeile im Gross-Editor (S84) ----------------------------
//
// Befund Patrik S84: die Combo sprang nach der Wahl auf „— choose a template —"
// zurueck, wie vorher die Preset-Zeile. Jetzt zeigt sie den Zustand.

namespace
{

struct TemplateRoot
{
    QTemporaryDir dir;
    TemplateRoot()
    {
        namespace sv = lumi::multieffect::shadertemplates;
        const auto write = [this](const QString& rel, const QByteArray& text) {
            const QString filePath = dir.filePath(rel);
            QDir().mkpath(QFileInfo(filePath).absolutePath());
            QFile f(filePath);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write(text);
        };
        write(QStringLiteral("asset/pixelfilter/Alpha.glsl"), "vec4 farbe(vec2 uv, vec4 src) { return src; }");
        write(QStringLiteral("asset/pixelfilter/Beta.glsl"), "vec4 farbe(vec2 uv, vec4 src) { return 1.0 - src; }");
        sv::setRootForTesting(dir.path());
    }
    ~TemplateRoot() { lumi::multieffect::shadertemplates::setRootForTesting(QString()); }
};

/// Text wie beim Tippen/Einfuegen ersetzen (ueber den Cursor, loest textChanged aus).
void replaceText(QPlainTextEdit& e, const QString& text)
{
    QTextCursor c(e.document());
    c.select(QTextCursor::Document);
    c.insertText(text);
}

}  // namespace

TEST_CASE("PaletteUi S84: template row keeps the selection and shows (unsaved) after a change")
{
    UiEnvironment environment;
    TemplateRoot root;
    QWidget dlg;
    auto* editor = new QPlainTextEdit(&dlg);
    editor->setPlainText(QStringLiteral("// eigener Code"));
    auto* lay = new QVBoxLayout(&dlg);
    lay->addLayout(lumi::scriptedit::templateRow(&dlg, editor, QStringLiteral("pixelfilter")));
    lay->addWidget(editor);
    showWindow(dlg);
    auto* combo = dlg.findChild<QComboBox*>(QStringLiteral("shaderVorlage"));
    REQUIRE(combo != nullptr);
    CHECK(combo->currentText() == QStringLiteral("(none)"));

    const int alpha = combo->findText(QStringLiteral("Alpha"));
    REQUIRE(alpha > 0);
    combo->setCurrentIndex(alpha);
    emit combo->activated(alpha);
    CHECK(editor->toPlainText().startsWith(QStringLiteral("vec4 farbe")));
    CHECK(combo->currentText() == QStringLiteral("Alpha"));  // vorher: Rueckfall auf Index 0

    replaceText(*editor, editor->toPlainText() + QStringLiteral(" // x"));
    CHECK(combo->currentText() == QString::fromUtf8("(unsaved) – Alpha"));

    // Zurueck auf den Vorlagen-Text => wieder sauber.
    replaceText(*editor, combo->itemData(alpha).toString());
    CHECK(combo->currentText() == QStringLiteral("Alpha"));

    // Strg+Z bis zum Ausgangstext => Zustand beim Oeffnen, nicht „(unsaved) – Alpha".
    while (editor->document()->isUndoAvailable()) editor->undo();
    CHECK(editor->toPlainText() == QStringLiteral("// eigener Code"));
    CHECK(combo->currentText() == QStringLiteral("(none)"));

    // Die Zustandszeile ist keine Wahl: sie aendert den Text nicht.
    emit combo->activated(0);
    CHECK(editor->toPlainText() == QStringLiteral("// eigener Code"));
}

TEST_CASE("PaletteUi S84: template row recognizes the text of a template when opened")
{
    UiEnvironment environment;
    TemplateRoot root;
    QWidget dlg;
    auto* editor = new QPlainTextEdit(&dlg);
    editor->setPlainText(QStringLiteral("vec4 farbe(vec2 uv, vec4 src) { return 1.0 - src; }"));
    auto* lay = new QVBoxLayout(&dlg);
    lay->addLayout(lumi::scriptedit::templateRow(&dlg, editor, QStringLiteral("pixelfilter")));
    auto* combo = dlg.findChild<QComboBox*>(QStringLiteral("shaderVorlage"));
    REQUIRE(combo != nullptr);
    CHECK(combo->currentText() == QStringLiteral("Beta"));
    replaceText(*editor, QStringLiteral("x"));
    CHECK(combo->currentText() == QString::fromUtf8("(unsaved) – Beta"));
}

// --- Preset-Dateien ziehen: Effect Browser -> Effect Chain (S84) ---------------
//
// Plan S84 Punkt 1: ein Preset aus dem Effect Browser in die Kette ziehen legt
// einen Presetverweis an. Die Datei reist als Datei-URL — dieselbe Form wie aus
// dem Explorer.

namespace
{

/// Legt eine kleine, ladbare Kette als .lvfx ab (ein Clear-Knoten).
QString writeLvfx(const QTemporaryDir& dir, const QString& name)
{
    ChainNode root;
    root.params = lumi::multieffect::ListParams{};
    root.children.push_back(PanelEnvironment::nodes("Clear"));
    const QString filePath = dir.filePath(name);
    REQUIRE(lumi::multieffect::saveChainToFile(root, filePath));
    return filePath;
}

/// Drag-Folge an den Viewport; false = der Baum hat den Zug abgewiesen.
bool sendDrop(QWidget* vp, QMimeData& data, QPoint pos)
{
    QDragEnterEvent enter(pos, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(vp, &enter);
    QDragMoveEvent move(pos, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(vp, &move);
    if (!move.isAccepted()) return false;
    QDropEvent drop(QPointF(pos), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(vp, &drop);
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();
    return drop.isAccepted();
}

const lumi::multieffect::HostGroupParams* group(const ChainNode& n)
{
    return std::get_if<lumi::multieffect::HostGroupParams>(&n.params);
}

}  // namespace

TEST_CASE("PaletteUi S84: presetFiles takes only local preset files in order")
{
    UiEnvironment env;
    QTemporaryDir dir;
    const QString lvfx = writeLvfx(dir, QStringLiteral("b.lvfx"));
    const QString txt = dir.filePath(QStringLiteral("notiz.txt"));
    REQUIRE(QFile::copy(lvfx, txt));
    const QString avs = dir.filePath(QStringLiteral("a.AVS"));  // Grossschreibung zaehlt nicht
    REQUIRE(QFile::copy(lvfx, avs));
    REQUIRE(QDir(dir.path()).mkdir(QStringLiteral("ordner.milk")));  // Ordner mit Preset-Endung

    QMimeData data;
    data.setUrls({QUrl::fromLocalFile(lvfx), QUrl::fromLocalFile(txt),
                  QUrl(QStringLiteral("https://example.org/x.milk")),
                  QUrl::fromLocalFile(dir.filePath(QStringLiteral("ordner.milk"))),
                  QUrl::fromLocalFile(avs)});
    const QStringList matches = lumi::ui::presetFiles(&data);
    REQUIRE(matches.size() == 2);
    CHECK(QFileInfo(matches[0]) == QFileInfo(lvfx));
    CHECK(QFileInfo(matches[1]) == QFileInfo(avs));

    QMimeData textOnly;
    textOnly.setUrls({QUrl::fromLocalFile(txt)});
    CHECK(lumi::ui::presetFiles(&textOnly).isEmpty());
    CHECK(lumi::ui::fileMime({}) == nullptr);
}

TEST_CASE("PaletteUi S84: chain tree reports dropped preset files and rejects others")
{
    UiEnvironment env;
    QTemporaryDir dir;
    const QString lvfx = writeLvfx(dir, QStringLiteral("show.lvfx"));
    ChainTree k;
    QStringList reported;
    QTreeWidgetItem* target = nullptr;
    k.tree.onFileDrop = [&](const QStringList& files, QTreeWidgetItem* t, ChainDrop) {
        reported = files;
        target = t;
    };
    std::unique_ptr<QMimeData> data(lumi::ui::fileMime({lvfx}));
    CHECK(sendDrop(k.tree.viewport(), *data, k.tree.visualItemRect(k.a).center()));
    REQUIRE(reported.size() == 1);
    CHECK(QFileInfo(reported[0]) == QFileInfo(lvfx));
    CHECK(target == k.a);
    CHECK_FALSE(k.last.paletteIndex.has_value());  // kein Paletten-Drop

    // Gegenprobe: eine Datei ohne Preset-Endung nimmt der Baum nicht an.
    const QString txt = dir.filePath(QStringLiteral("notiz.txt"));
    REQUIRE(QFile::copy(lvfx, txt));
    reported.clear();
    std::unique_ptr<QMimeData> foreign(lumi::ui::fileMime({txt}));
    CHECK_FALSE(sendDrop(k.tree.viewport(), *foreign, k.tree.visualItemRect(k.a).center()));
    CHECK(reported.isEmpty());
}

TEST_CASE("PaletteUi S84 Panel: a preset file dragged into the chain becomes a preset link")
{
    UiEnvironment env;
    QTemporaryDir dir;
    const QString lvfx = writeLvfx(dir, QStringLiteral("Intro.lvfx"));
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);

    // Auf die Kante zwischen Clear und Liste: an Position 1
    const QRect second = p.tree->visualItemRect(p.top(1));
    std::unique_ptr<QMimeData> data(lumi::ui::fileMime({lvfx}));
    CHECK(sendDrop(p.tree->viewport(), *data, QPoint(second.center().x(), second.top() + 1)));
    REQUIRE(p.root().children.size() == 4);
    const ChainNode& fresh = p.root().children[1];
    const auto* hg = group(fresh);
    REQUIRE(hg != nullptr);
    CHECK(hg->verweis);  // Verweis, keine Kopie
    CHECK(QFileInfo(QString::fromStdString(hg->sourceFile)) == QFileInfo(lvfx));
    CHECK(fresh.displayName == "Intro");
    CHECK(actual<lumi::multieffect::ListParams>(p.root().children[2]));  // alte Liste rutscht
}

TEST_CASE("PaletteUi S84 Panel: several files on the empty area -> links at the end in order")
{
    UiEnvironment env;
    QTemporaryDir dir;
    const QString one = writeLvfx(dir, QStringLiteral("Eins.lvfx"));
    const QString two = writeLvfx(dir, QStringLiteral("Zwei.lvfx"));
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    std::unique_ptr<QMimeData> data(lumi::ui::fileMime({one, two}));
    CHECK(sendDrop(p.tree->viewport(), *data, QPoint(60, p.tree->viewport()->height() - 10)));
    REQUIRE(p.root().children.size() == 5);
    CHECK(p.root().children[3].displayName == "Eins");
    CHECK(p.root().children[4].displayName == "Zwei");
    CHECK(group(p.root().children[4]) != nullptr);
}

// Befund Patrik S93: nach dem Start lief nicht das zuletzt aktive Preset. Der
// Effect Browser lud beim Start, was ER sich gemerkt hatte — und merkte nur,
// was ueber ihn selbst geoeffnet wurde. Seit S93 (Entscheid 1a) sichert und
// laedt das Hauptfenster (UI/StartPreset.hpp); der Browser markiert nur noch.
TEST_CASE("PaletteUi S93: the current preset across the restart — save; select; load")
{
    UiEnvironment env;
    namespace sp = lumi::ui::startpreset;
    QSettings().remove(sp::key());
    QSettings().remove(sp::oldKey());
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString chain = writeLvfx(dir, QStringLiteral("Kette.lvfx"));
    const QString old = writeLvfx(dir, QStringLiteral("AusDemBrowser.lvfx"));
    const QString defaultValue = writeLvfx(dir, QStringLiteral("Mitgeliefert.lvfx"));
    const QString missing = dir.filePath(QStringLiteral("Fehlt.lvfx"));

    // --- nichts gesichert: die Vorgabe; gibt es auch die nicht: nichts
    CHECK(QFileInfo(sp::select(defaultValue)) == QFileInfo(defaultValue));
    CHECK(sp::select(missing).isEmpty());
    CHECK(sp::select(QString()).isEmpty());

    // --- was der Effect Browser vor S93 gemerkt hatte, gilt weiter
    QSettings().setValue(sp::oldKey(), old);
    CHECK(QFileInfo(sp::select(defaultValue)) == QFileInfo(old));

    // --- gesichert gewinnt; leer (neue Kette ohne Namen) aendert nichts
    sp::savePath(chain);
    CHECK(QFileInfo(sp::select(defaultValue)) == QFileInfo(chain));
    sp::savePath(QString());
    CHECK(QFileInfo(sp::savedPath()) == QFileInfo(chain));

    // --- die gesicherte Datei ist weg: der alte Eintrag, dann die Vorgabe
    sp::savePath(missing);
    CHECK(QFileInfo(sp::select(defaultValue)) == QFileInfo(old));
    QSettings().remove(sp::oldKey());
    CHECK(QFileInfo(sp::select(defaultValue)) == QFileInfo(defaultValue));

    // --- laden: je Endung der richtige Weg, AVS und MilkDrop ohne Rueckfrage
    ServiceContainer services;
    services.registerInstance<IEventBus>(std::make_unique<EventBus>());
    IEventBus* bus = services.tryResolve<IEventBus>();
    QStringList paths;
    auto a1 = bus->subscribeScoped<LoadEffectChainEvent>([&paths](const LoadEffectChainEvent& e) {
        paths << QStringLiteral("kette:") + QString::fromStdString(e.path);
    });
    auto a2 = bus->subscribeScoped<ImportAvsPresetEvent>([&paths](const ImportAvsPresetEvent& e) {
        paths << QString::fromLatin1(e.confirmed ? "avs+:" : "avs?:") + QString::fromStdString(e.path);
    });
    auto a3 = bus->subscribeScoped<ImportMilkPresetEvent>([&paths](const ImportMilkPresetEvent& e) {
        paths << QString::fromLatin1(e.confirmed ? "milk+:" : "milk?:") + QString::fromStdString(e.path);
    });
    sp::load(*bus, QStringLiteral("C:/x/a.lvfx2"));
    sp::load(*bus, QStringLiteral("C:/x/b.AVS"));
    sp::load(*bus, QStringLiteral("C:/x/c.milk"));
    REQUIRE(paths.size() == 3);
    CHECK(paths[0] == QStringLiteral("kette:C:/x/a.lvfx2"));
    CHECK(paths[1] == QStringLiteral("avs+:C:/x/b.AVS"));
    CHECK(paths[2] == QStringLiteral("milk+:C:/x/c.milk"));

    QSettings().remove(sp::key());
}

// S101 (Entscheid Patrik X1): `LumiViz.exe <datei>` — welche Angabe als Datei
// gilt und ueber welchen Ladeweg sie geht (UI/StartDatei.hpp). Das Hauptfenster
// ruft das beim Start; es selbst laeuft in keinem Unit-Test.
TEST_CASE("PaletteUi S101: a file as argument — selection; kind and load path")
{
    UiEnvironment env;
    namespace sd = lumi::ui::startupfile;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString chain = writeLvfx(dir, QStringLiteral("Mit Leerzeichen.lvfx"));
    const QString karaoke = dir.filePath(QStringLiteral("Abend.lvkar"));
    const QString composition = dir.filePath(QStringLiteral("Set.LVCOMP"));
    const QString foreign = dir.filePath(QStringLiteral("Notiz.txt"));
    for (const QString& filePath : {karaoke, composition, foreign})
    {
        QFile f(filePath);
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write("x");
    }
    const QString exe = QStringLiteral("C:/x/LumiViz.exe");

    // --- die Art haengt an der Endung, ohne Ruecksicht auf Gross und Klein
    CHECK(sd::art(QStringLiteral("a.avs")) == sd::Art::Preset);
    CHECK(sd::art(QStringLiteral("a.MILK")) == sd::Art::Preset);
    CHECK(sd::art(QStringLiteral("a.lvfx2")) == sd::Art::Preset);
    CHECK(sd::art(karaoke) == sd::Art::Karaoke);
    CHECK(sd::art(composition) == sd::Art::Composition);
    CHECK(sd::art(foreign) == sd::Art::None);
    CHECK(sd::art(QString()) == sd::Art::None);

    // --- ohne Angabe, nur Schalter, eine fehlende oder fremde Datei: keine
    CHECK(sd::fromArguments({}).isEmpty());
    CHECK(sd::fromArguments({exe}).isEmpty());
    CHECK(sd::fromArguments({exe, QStringLiteral("-platform"), QStringLiteral("--x")}).isEmpty());
    CHECK(sd::fromArguments({exe, dir.filePath(QStringLiteral("Fehlt.lvfx"))}).isEmpty());
    CHECK(sd::fromArguments({exe, foreign}).isEmpty());
    CHECK(sd::fromArguments({exe, dir.path()}).isEmpty());  // ein Ordner ist keine Datei
    // der Programmname selbst zaehlt nie
    CHECK(sd::fromArguments({chain}).isEmpty());

    // --- die erste passende Angabe gilt, Schalter und Fremdes davor werden uebergangen
    CHECK(QFileInfo(sd::fromArguments({exe, chain})) == QFileInfo(chain));
    CHECK(QFileInfo(sd::fromArguments({exe, QStringLiteral("-style"), foreign, composition, chain})) ==
          QFileInfo(composition));
    CHECK(QFileInfo(sd::fromArguments({exe, chain})).isAbsolute());

    // --- der Ladeweg: beim Start ohne Rueckfrage, sonst fragt der Empfaenger
    ServiceContainer services;
    services.registerInstance<IEventBus>(std::make_unique<EventBus>());
    IEventBus* bus = services.tryResolve<IEventBus>();
    QStringList paths;
    auto a1 = bus->subscribeScoped<LoadEffectChainEvent>([&paths](const LoadEffectChainEvent& e) {
        paths << QStringLiteral("kette:") + QString::fromStdString(e.path);
    });
    auto a2 = bus->subscribeScoped<ImportAvsPresetEvent>([&paths](const ImportAvsPresetEvent& e) {
        paths << QString::fromLatin1(e.confirmed ? "avs+:" : "avs?:") + QString::fromStdString(e.path);
    });
    auto a3 = bus->subscribeScoped<ImportMilkPresetEvent>([&paths](const ImportMilkPresetEvent& e) {
        paths << QString::fromLatin1(e.confirmed ? "milk+:" : "milk?:") + QString::fromStdString(e.path);
    });
    auto a4 = bus->subscribeScoped<LoadKaraokePresetEvent>([&paths](const LoadKaraokePresetEvent& e) {
        paths << QStringLiteral("karaoke:") + QString::fromStdString(e.path);
    });
    CHECK(sd::openFile(*bus, QStringLiteral("C:/x/a.lvfx"), true));
    CHECK(sd::openFile(*bus, QStringLiteral("C:/x/b.avs"), true));
    CHECK(sd::openFile(*bus, QStringLiteral("C:/x/b.avs"), false));
    CHECK(sd::openFile(*bus, QStringLiteral("C:/x/c.milk"), false));
    CHECK(sd::openFile(*bus, QStringLiteral("C:/x/d.lvkar"), true));
    // eine Komposition oeffnet der Aufrufer (Composer-Naht N8), Fremdes niemand
    CHECK_FALSE(sd::openFile(*bus, QStringLiteral("C:/x/e.lvcomp"), true));
    CHECK_FALSE(sd::openFile(*bus, QStringLiteral("C:/x/f.txt"), true));
    REQUIRE(paths.size() == 5);
    CHECK(paths[0] == QStringLiteral("kette:C:/x/a.lvfx"));
    CHECK(paths[1] == QStringLiteral("avs+:C:/x/b.avs"));
    CHECK(paths[2] == QStringLiteral("avs?:C:/x/b.avs"));
    CHECK(paths[3] == QStringLiteral("milk?:C:/x/c.milk"));
    CHECK(paths[4] == QStringLiteral("karaoke:C:/x/d.lvkar"));
}

// S101 (Entscheid Patrik KS1: a): der Haken „Karaoke" im Panel Composer ist
// derselbe Schalter wie „Karaoke on" im Panel Karaoke — gekoppelt ueber das
// Ereignis, das jeder Weg des Schaltens meldet.
TEST_CASE("PaletteUi S101: karaoke in the Composer — the check mark follows the Karaoke panel and vice versa")
{
    UiEnvironment env;
    MultiEffectVisualizer::setKaraokeStore(QString());
    const bool previous = QSettings().value(QStringLiteral("karaoke/enabled"), false).toBool();
    MultiEffectVisualizer::setKaraokeLayer(false);
    QSettings().setValue(QStringLiteral("karaoke/enabled"), false);
    {
        ServiceContainer services;
        services.registerInstance<IEventBus>(std::make_unique<EventBus>());
        IEventBus* bus = services.tryResolve<IEventBus>();
        KaraokePanel karaokePanel(services);
        lumi::composer::ComposerPanel composer(services);
        auto* imKaraoke = karaokePanel.findChild<QCheckBox*>(QStringLiteral("karaokeSchalter"));
        auto* imComposer = composer.findChild<QCheckBox*>(QStringLiteral("composerKaraoke"));
        REQUIRE(imKaraoke != nullptr);
        REQUIRE(imComposer != nullptr);
        CHECK_FALSE(imKaraoke->isChecked());
        CHECK_FALSE(imComposer->isChecked());

        // im Composer angehakt: die Ebene ist an, das Panel Karaoke zeigt es
        imComposer->click();
        CHECK(MultiEffectVisualizer::karaokeLayer());
        CHECK(imKaraoke->isChecked());
        CHECK(QSettings().value(QStringLiteral("karaoke/enabled")).toBool());

        // im Panel Karaoke ausgeschaltet: der Haken im Composer geht mit
        imKaraoke->click();
        CHECK_FALSE(MultiEffectVisualizer::karaokeLayer());
        CHECK_FALSE(imComposer->isChecked());

        // Menue und Tastenkuerzel gehen denselben Weg
        KaraokePanel::setKaraokeOn(bus, true);
        CHECK(imComposer->isChecked());
        CHECK(imKaraoke->isChecked());
        KaraokePanel::setKaraokeOn(bus, false);
        lumi::composer::Session::setBus(nullptr);  // das Composer-Panel hatte ihn gesetzt
    }
    MultiEffectVisualizer::setKaraokeLayer(false);
    QSettings().setValue(QStringLiteral("karaoke/enabled"), previous);
}

// S101 (Vorgabe Patrik, Entscheid AM2: c): der Mute-Knopf fuer Durchsagen — im
// Panel Player und im Panel Composer derselbe Knopf, ein Zustand; das Profil
// kommt aus dem Dialog der Mute-Profile.
TEST_CASE("PaletteUi S101: the Mute button — two buttons; one state; the profile from the dialog")
{
    UiEnvironment env;
    using namespace lumi::composer;
    struct LevelPlayer : fake::FakePlayer
    {
        float p = 1.0f;
        [[nodiscard]] float level() const override { return p; }
        void setLevel(float fresh) override { p = fresh; }
    };
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    muteprofile::setRootForTests(dir.path());
    const QString previous = muteprofile::selected();
    muteprofile::setSelected(QString());
    MuteSwitch& switchControl = MuteSwitch::instance();
    std::int64_t time = 0;
    switchControl.setClockForTests([&time] { return time; });
    switchControl.loadProfile();
    {
        ServiceContainer services;
        services.registerInstance<IAudioPlayer>(std::make_unique<LevelPlayer>());
        auto* player = dynamic_cast<LevelPlayer*>(services.tryResolve<IAudioPlayer>());
        REQUIRE(player != nullptr);

        // derselbe Knopf, wie ihn das Panel Player bekommt (Naht N18), und ein zweiter
        QWidget* fromPanel = createMuteButton(services, nullptr);
        auto* a = qobject_cast<MuteButton*>(fromPanel);
        REQUIRE(a != nullptr);
        MuteButton b(services);
        CHECK(a->isCheckable());
        CHECK_FALSE(a->isChecked());
        CHECK_FALSE(b.isChecked());
        CHECK(a->toolTip().contains(QStringLiteral("(default)")));

        // einer gedrueckt: beide zeigen es, der Pegel des Players geht nach der Vorgabe
        // (0,4 s auf 0 %) hinunter
        a->click();
        CHECK(a->isChecked());
        CHECK(b.isChecked());
        CHECK(switchControl.muted());
        time = 200;
        switchControl.bar();
        CHECK(player->p == doctest::Approx(0.5f));
        time = 400;
        switchControl.bar();
        CHECK(player->p == doctest::Approx(0.0f));
        // am anderen geloest: beide gehen hoch, der Ton kommt in 0,8 s zurueck
        b.click();
        CHECK_FALSE(a->isChecked());
        CHECK_FALSE(b.isChecked());
        time = 1200;
        switchControl.bar();
        CHECK(player->p == doctest::Approx(1.0f));

        // der Dialog: ein Profil einstellen, speichern — es ist danach gewaehlt
        MuteProfileDialog dialog;
        auto* level = dialog.findChild<QDoubleSpinBox*>(QStringLiteral("mutePegel"));
        auto* out = dialog.findChild<QDoubleSpinBox*>(QStringLiteral("muteAus"));
        auto* in = dialog.findChild<QDoubleSpinBox*>(QStringLiteral("muteEin"));
        auto* fadeOutShape = dialog.findChild<QComboBox*>(QStringLiteral("muteAusForm"));
        auto* visuals = dialog.findChild<QCheckBox*>(QStringLiteral("muteVisuals"));
        auto* deleteEntry = dialog.findChild<QPushButton*>(QStringLiteral("muteDelete"));
        REQUIRE(level != nullptr);
        REQUIRE(out != nullptr);
        REQUIRE(in != nullptr);
        REQUIRE(fadeOutShape != nullptr);
        REQUIRE(visuals != nullptr);
        REQUIRE(deleteEntry != nullptr);
        // die Vorgabe steht in den Feldern; die Formen sind die Blenden-Presets
        CHECK(level->value() == doctest::Approx(0.0));
        CHECK(out->value() == doctest::Approx(0.4));
        CHECK(in->value() == doctest::Approx(0.8));
        CHECK(fadeOutShape->findData(QStringLiteral("S-curve")) >= 0);
        CHECK(fadeOutShape->currentData().toString() == QStringLiteral("Linear"));
        CHECK_FALSE(deleteEntry->isEnabled());
        level->setValue(30.0);
        out->setValue(0.2);
        in->setValue(0.5);
        fadeOutShape->setCurrentIndex(fadeOutShape->findData(QStringLiteral("S-curve")));
        visuals->setChecked(true);
        REQUIRE(dialog.saveAs(QStringLiteral("Probe")));
        CHECK(muteprofile::selected() == QStringLiteral("Probe"));
        CHECK(deleteEntry->isEnabled());  // ein eigenes
        MuteProfile loaded;
        REQUIRE(muteprofile::load(muteprofile::find(QStringLiteral("Probe")).filePath, loaded));
        CHECK(loaded.targetLevel == doctest::Approx(0.3));
        CHECK(loaded.fadeOutMs == 200);
        CHECK(loaded.fadeInMs == 500);
        CHECK(loaded.visualsFollow);
        CHECK(loaded.fadeOutShape.points.front().form == CurveShape::SCurve);
        CHECK(same(dialog.profile(), loaded));

        // der Knopf schaltet jetzt nach diesem Profil — und die Visuals gehen mit
        MuteButton::selectProfile(QStringLiteral("Probe"));
        time = 5000;
        b.click();
        CHECK(a->toolTip().contains(QStringLiteral("Probe")));
        time = 5200;
        switchControl.bar();
        CHECK(player->p == doctest::Approx(0.3f));
        CHECK(muteFactorForVisuals() == doctest::Approx(0.3f));
        a->click();
        time = 5700;
        switchControl.bar();
        CHECK(player->p == doctest::Approx(1.0f));
        CHECK(muteFactorForVisuals() == doctest::Approx(1.0f));

        switchControl.setPlayer(nullptr);
        delete fromPanel;
    }
    switchControl.setClockForTests(nullptr);
    muteprofile::setSelected(previous);
    muteprofile::setRootForTests({});
    switchControl.loadProfile();
}

// S101 (Entscheide Patrik X1: a, X1b: a): eine laufende App je Exe — der erste
// Start nimmt die Sperre und lauscht, jeder weitere gibt seine Datei ab
// (core/EinzelInstanz). Der zweite Start laeuft hier in einem eigenen Thread:
// derselbe Kanal und dieselbe Sperrdatei wie zwischen zwei Prozessen, nur dass
// es ein Prozess ist.
TEST_CASE("PaletteUi S101: one running app per exe — the second start hands over its file")
{
    UiEnvironment env;
    using lumi::core::SingleInstance;

    // --- der Name haengt an Exe und Benutzer, nicht an der Schreibweise des Pfads
    const QString a = SingleInstance::nameFor(QStringLiteral("C:/Build/Release/LumiViz.exe"));
    CHECK(a == SingleInstance::nameFor(QStringLiteral("c:\\build\\RELEASE\\lumiviz.exe")));
    CHECK(a == SingleInstance::nameFor(QStringLiteral("C:/Build/Debug/../Release/LumiViz.exe")));
    CHECK(a != SingleInstance::nameFor(QStringLiteral("C:/Build/Debug/LumiViz.exe")));
    CHECK(a.startsWith(QStringLiteral("LumiViz-")));

    // --- der Schalter: nur hinter dem Programmnamen
    CHECK(SingleInstance::newInstanceRequested({QStringLiteral("x.exe"), QStringLiteral("a.lvfx"),
                                              QStringLiteral("--new-instance")}));
    CHECK_FALSE(SingleInstance::newInstanceRequested({QStringLiteral("x.exe"), QStringLiteral("a.lvfx")}));
    CHECK_FALSE(SingleInstance::newInstanceRequested({QStringLiteral("--new-instance")}));

    const QString name =
        QStringLiteral("LumiVizTest-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    QStringList received;
    const auto secondStart = [&](const QString& file, int patienceMs) {
        std::atomic<bool> done{false};
        SingleInstance::Role role = SingleInstance::Role::First;
        const qsizetype previous = received.size();
        std::thread start([&] {
            SingleInstance second;
            role = second.start(name, file, patienceMs);
            done = true;
        });
        QElapsedTimer clock;
        clock.start();
        // die laufende App antwortet aus ihrer Ereignisschleife
        while ((!done || (role == SingleInstance::Role::HandedOver && received.size() == previous)) &&
               clock.elapsed() < 10000)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        start.join();
        return role;
    };

    {
        // --- der erste Start: die laufende App
        SingleInstance first;
        QObject::connect(&first, &SingleInstance::fileHandedOver,
                         [&received](const QString& file) { received << file; });
        REQUIRE(first.start(name, QString(), 200) == SingleInstance::Role::First);
        CHECK(QFile::exists(SingleInstance::lockFile(name)));
        CHECK(received.isEmpty());

        // --- ein zweiter Start mit Datei (Leerzeichen, Umlaut): sie kommt an, er endet
        const QString file = QStringLiteral("C:/Presets/Mein Ordner/Größe 2.lvfx");
        CHECK(secondStart(file, 3000) == SingleInstance::Role::HandedOver);
        REQUIRE(received.size() == 1);
        CHECK(received[0] == file);

        // --- ohne Datei: nur die Nachricht „nach vorn" (leer)
        CHECK(secondStart(QString(), 3000) == SingleInstance::Role::HandedOver);
        REQUIRE(received.size() == 2);
        CHECK(received[1].isEmpty());
    }

    // --- die erste App ist beendet: der naechste Start ist wieder die laufende
    {
        SingleInstance next;
        CHECK(next.start(name, QStringLiteral("C:/x/a.lvfx"), 200) == SingleInstance::Role::First);
    }
    CHECK(received.size() == 2);

    // --- jemand haelt die Sperre, lauscht aber nicht (haengt, oder faehrt erst hoch):
    //     nach der Geduld laeuft der neue Start fuer sich
    {
        QLockFile lock(SingleInstance::lockFile(name));
        lock.setStaleLockTime(0);
        REQUIRE(lock.tryLock(0));
        CHECK(secondStart(QStringLiteral("C:/x/a.lvfx"), 400) == SingleInstance::Role::Alone);
    }
    CHECK(received.size() == 2);
    QFile::remove(SingleInstance::lockFile(name));
}

// S93 (Entscheid Patrik): der Effect Browser laedt beim Start nichts mehr und
// wechselt nicht von selbst dorthin, woher das laufende Preset kommt. Zeigt er
// dessen Ordner, markiert er es; der Knopf ◎ springt hin.
TEST_CASE("PaletteUi S93: Effect Browser marks the current preset but follows it only at the press of a button")
{
    UiEnvironment env;
    lumi::ui::PresetLists::setRunningChainPreset(QString());
    QTemporaryDir here, there;
    REQUIRE(here.isValid());
    REQUIRE(there.isValid());
    const QString a = writeLvfx(here, QStringLiteral("A.lvfx"));
    const QString b = writeLvfx(here, QStringLiteral("B.lvfx"));
    const QString farthest = writeLvfx(there, QStringLiteral("Fern.lvfx"));
    ServiceContainer services;
    services.registerInstance<IEventBus>(std::make_unique<EventBus>());
    IEventBus* bus = services.tryResolve<IEventBus>();
    int loaded = 0;
    auto subscription = bus->subscribeScoped<LoadEffectChainEvent>(
        [&loaded](const LoadEffectChainEvent&) { ++loaded; });

    ImportBrowserPanel browser(services);
    showWindow(browser);
    QCoreApplication::processEvents();
    CHECK(loaded == 0);  // der Browser wirft beim Start nichts mehr an
    CHECK(browser.activePreset().isEmpty());

    QLineEdit* filePath = nullptr;
    for (QLineEdit* e : browser.findChildren<QLineEdit*>())
        if (e->placeholderText().startsWith(QStringLiteral("Folder path"))) filePath = e;
    REQUIRE(filePath != nullptr);
    auto* list = browser.findChild<QListWidget*>(QStringLiteral("effectBrowserListe"));
    REQUIRE(list != nullptr);
    auto* jump = browser.findChild<QPushButton*>(QStringLiteral("effectBrowserJump"));
    REQUIRE(jump != nullptr);
    CHECK_FALSE(jump->isEnabled());  // nichts laeuft
    const auto marked = [list] {
        const QListWidgetItem* it = list->currentItem();
        return it != nullptr ? QFileInfo(it->data(Qt::UserRole).toString()).fileName() : QString();
    };
    filePath->setText(here.path());
    emit filePath->returnPressed();
    REQUIRE(QDir(browser.folder()) == QDir(here.path()));

    // --- das laufende Preset liegt im gezeigten Ordner: markiert, egal woher es kam
    bus->publish(CurrentPresetChangedEvent{b.toStdString()});
    CHECK(QFileInfo(browser.activePreset()) == QFileInfo(b));
    CHECK(marked() == QStringLiteral("B.lvfx"));
    CHECK(jump->isEnabled());
    bus->publish(CurrentPresetChangedEvent{a.toStdString()});
    CHECK(marked() == QStringLiteral("A.lvfx"));

    // --- es kommt aus einem ANDEREN Ordner: der Browser bleibt, wo er ist
    bus->publish(CurrentPresetChangedEvent{farthest.toStdString()});
    CHECK(QFileInfo(browser.activePreset()) == QFileInfo(farthest));
    CHECK(QDir(browser.folder()) == QDir(here.path()));

    // --- der Knopf springt hin und markiert
    jump->click();
    CHECK(QDir(browser.folder()) == QDir(there.path()));
    CHECK(marked() == QStringLiteral("Fern.lvfx"));

    // --- zurueck im alten Ordner wird nichts Falsches markiert; ein Filter,
    //     der das aktive Preset verdeckt, wird beim Sprung geloest
    filePath->setText(here.path());
    emit filePath->returnPressed();
    CHECK(marked() != QStringLiteral("Fern.lvfx"));
    auto* filter = browser.findChild<QComboBox*>(QStringLiteral("effectBrowserFilter"));
    REQUIRE(filter != nullptr);
    filter->setCurrentIndex(0);  // nur AVS
    REQUIRE(browser.jumpToActivePreset());
    CHECK(QDir(browser.folder()) == QDir(there.path()));
    CHECK(marked() == QStringLiteral("Fern.lvfx"));

    // --- aus der Ansicht ★ Favorites heraus (das aktive ist kein Favorit)
    filter->setCurrentIndex(4);
    filePath->setText(here.path());
    REQUIRE(browser.jumpToActivePreset());
    CHECK(filter->currentIndex() != 4);
    CHECK(marked() == QStringLiteral("Fern.lvfx"));

    // --- neue Kette ohne Namen: nichts ist markiert, der Knopf ruht
    bus->publish(CurrentPresetChangedEvent{std::string()});
    CHECK(browser.activePreset().isEmpty());
    CHECK(list->currentItem() == nullptr);
    CHECK_FALSE(jump->isEnabled());
    CHECK_FALSE(browser.jumpToActivePreset());

    // --- der Ordner des Browsers ist sofort gesichert: ein zweiter beginnt dort,
    //     nicht im Ordner eines laufenden Presets
    lumi::ui::PresetLists::setRunningChainPreset(a);
    ImportBrowserPanel second(services);
    CHECK(QDir(second.folder()) == QDir(there.path()));
    CHECK(QFileInfo(second.activePreset()) == QFileInfo(a));
    QCoreApplication::processEvents();
    CHECK(loaded == 0);
    lumi::ui::PresetLists::setRunningChainPreset(QString());
}

TEST_CASE("PaletteUi S84: Effect Browser hands presets over as a file URL but not folders")
{
    UiEnvironment env;
    QTemporaryDir dir;
    const QString lvfx = writeLvfx(dir, QStringLiteral("Intro.lvfx"));
    REQUIRE(QDir(dir.path()).mkdir(QStringLiteral("Unterordner")));
    ServiceContainer services;
    services.registerInstance<IEventBus>(std::make_unique<EventBus>());
    ImportBrowserPanel browser(services);
    showWindow(browser);

    QLineEdit* filePath = nullptr;
    for (QLineEdit* e : browser.findChildren<QLineEdit*>())
        if (e->placeholderText().startsWith(QStringLiteral("Folder path"))) filePath = e;
    REQUIRE(filePath != nullptr);
    filePath->setText(dir.path());
    emit filePath->returnPressed();
    auto* list = browser.findChild<QListWidget*>(QStringLiteral("effectBrowserListe"));
    REQUIRE(list != nullptr);
    CHECK(list->dragEnabled());

    QListWidgetItem* file = nullptr;
    QListWidgetItem* folder = nullptr;
    for (int i = 0; i < list->count(); ++i)
    {
        if (list->item(i)->text() == QStringLiteral("Intro.lvfx")) file = list->item(i);
        if (list->item(i)->text() == QStringLiteral("Unterordner")) folder = list->item(i);
    }
    REQUIRE(file != nullptr);
    REQUIRE(folder != nullptr);
    CHECK(file->flags().testFlag(Qt::ItemIsDragEnabled));
    CHECK_FALSE(folder->flags().testFlag(Qt::ItemIsDragEnabled));
    CHECK(list->model()->supportedDragActions() == Qt::CopyAction);  // nie verschieben

    std::unique_ptr<QMimeData> data(list->model()->mimeData({list->indexFromItem(file)}));
    REQUIRE(data != nullptr);
    const QStringList matches = lumi::ui::presetFiles(data.get());
    REQUIRE(matches.size() == 1);
    CHECK(QFileInfo(matches[0]) == QFileInfo(lvfx));
    // Ordner allein ergibt keine Drag-Daten.
    std::unique_ptr<QMimeData> empty(list->model()->mimeData({list->indexFromItem(folder)}));
    CHECK(empty == nullptr);
}

// S89: Karaoke-Presets (.lvkar) im Effect Browser — eigener Typ: ein
// Doppelklick fordert das Laden in die Karaoke-Ebene an (nicht in die Kette),
// die Datei ist nicht in die Kette ziehbar, und das Karaoke-Panel liest die
// Ebene neu, wenn sie von aussen ersetzt wurde.
TEST_CASE("Karaoke S89: .lvkar in the Effect Browser — double-click loads into the layer and the panel reads anew")
{
    UiEnvironment env;
    MultiEffectVisualizer::setKaraokeStore(QString());
    using lumi::multieffect::LyricsParams;
    QTemporaryDir dir;
    const QString lvfx = writeLvfx(dir, QStringLiteral("Intro.lvfx"));
    const QString lvkar = dir.filePath(QStringLiteral("Abend.lvkar"));
    {
        MultiEffectVisualizer source;
        std::get<LyricsParams>(source.karaokeChain().children[0].params).yShift = -33;
        REQUIRE(source.saveKaraokeFile(lvkar));
    }

    ServiceContainer services;
    services.registerInstance<IEventBus>(std::make_unique<EventBus>());
    IEventBus* bus = services.tryResolve<IEventBus>();
    std::vector<std::string> karaoke;
    int chains = 0;
    const auto subscription1 = bus->subscribeScoped<LoadKaraokePresetEvent>(
        [&](const LoadKaraokePresetEvent& e) { karaoke.push_back(e.path); });
    const auto subscription2 =
        bus->subscribeScoped<LoadEffectChainEvent>([&](const LoadEffectChainEvent&) { ++chains; });

    // --- Zuordnung: Typ und Icon
    CHECK(QFileInfo::exists(lumi::ui::presetIconDir() + QStringLiteral("/lumiviz_karaoke.ico")));
    // beim Blaettern (preset.next) zaehlt ein Karaoke-Preset nicht als Preset
    CHECK(ImportBrowserPanel::nextPresetRow(
              {ImportBrowserPanel::Type_Karaoke, ImportBrowserPanel::Type_Lvfx}, -1, 1) == 1);

    ImportBrowserPanel browser(services);
    showWindow(browser);
    QLineEdit* filePath = nullptr;
    for (QLineEdit* e : browser.findChildren<QLineEdit*>())
        if (e->placeholderText().startsWith(QStringLiteral("Folder path"))) filePath = e;
    REQUIRE(filePath != nullptr);
    filePath->setText(dir.path());
    emit filePath->returnPressed();
    auto* list = browser.findChild<QListWidget*>(QStringLiteral("effectBrowserListe"));
    REQUIRE(list != nullptr);
    QListWidgetItem* entry = nullptr;
    for (int i = 0; i < list->count(); ++i)
        if (list->item(i)->text() == QStringLiteral("Abend.lvkar")) entry = list->item(i);
    REQUIRE(entry != nullptr);  // der Filter „All" zeigt die Datei
    CHECK(entry->data(Qt::UserRole + 1).toInt() == ImportBrowserPanel::Type_Karaoke);

    // nicht in die Kette ziehbar
    std::unique_ptr<QMimeData> empty(list->model()->mimeData({list->indexFromItem(entry)}));
    CHECK(empty == nullptr);

    // Doppelklick: Karaoke-Ereignis mit dem Pfad, KEIN Ketten-Laden
    emit list->itemDoubleClicked(entry);
    REQUIRE(karaoke.size() == 1);
    CHECK(QFileInfo(QString::fromStdString(karaoke[0])) == QFileInfo(lvkar));
    CHECK(chains == 0);

    // --- das Karaoke-Panel liest die von aussen ersetzte Ebene neu
    MultiEffectVisualizer vis;
    QMutex mutex;
    KaraokePanel panel(services);
    panel.resize(520, 900);
    showWindow(panel);
    bus->publish(VisualizerChangedEvent("multieffect", "Multi Effect",
                                        static_cast<IVisualizer*>(&vis), &mutex));
    QCoreApplication::processEvents();
    MultiEffectPanel* editor = nullptr;
    for (MultiEffectPanel* e : panel.findChildren<MultiEffectPanel*>())
        if (e->tree() == MultiEffectPanel::Tree::Karaoke) editor = e;
    REQUIRE(editor != nullptr);
    auto* yShift = editor->findChild<QSpinBox*>(QStringLiteral("yShift"));
    REQUIRE(yShift != nullptr);
    CHECK(yShift->value() != -33);
    // so, wie es das Fenster tut: laden, dann melden
    REQUIRE(vis.loadKaraokeFile(lvkar));
    bus->publish(KaraokeLayerChangedEvent{});
    QCoreApplication::processEvents();
    yShift = editor->findChild<QSpinBox*>(QStringLiteral("yShift"));
    REQUIRE(yShift != nullptr);
    CHECK(yShift->value() == -33);
}

// S100, Composer-Naht N8 (Entscheide Patrik I1 a, I2, I2b a): Kompositionen
// (.lvcomp) im Effect Browser — eigene Art mit eigenem Icon (der Faecher mit
// Zeitstrahl); ein Doppelklick meldet „Komposition oeffnen" mit dem Pfad. Eine
// Komposition ist kein Preset: nicht im Blaettern, kein Favorit, nicht ziehbar.
TEST_CASE("Composer S100: .lvcomp in the Effect Browser — own icon; double-click opens; no preset")
{
    UiEnvironment env;
    QTemporaryDir dir;
    const QString lvfx = writeLvfx(dir, QStringLiteral("Intro.lvfx"));
    const QString lvcomp = dir.filePath(QStringLiteral("Abend.lvcomp"));
    {
        QFile file(lvcomp);
        REQUIRE(file.open(QIODevice::WriteOnly));
        file.write("{}");  // der Browser liest die Datei nicht, er listet sie nur
    }

    ServiceContainer services;
    services.registerInstance<IEventBus>(std::make_unique<EventBus>());
    IEventBus* bus = services.tryResolve<IEventBus>();
    std::vector<std::string> opened;
    int chains = 0;
    const auto subscription1 = bus->subscribeScoped<lumi::composer::OpenCompositionEvent>(
        [&](const lumi::composer::OpenCompositionEvent& e) { opened.push_back(e.path); });
    const auto subscription2 =
        bus->subscribeScoped<LoadEffectChainEvent>([&](const LoadEffectChainEvent&) { ++chains; });

    // --- Zuordnung: Icon-Datei, Endung, Blaettern
    CHECK(QFileInfo::exists(lumi::ui::presetIconDir() + QStringLiteral("/lumiviz_lvcomp.ico")));
    CHECK(&lumi::ui::presetTypeIconForSuffix(QStringLiteral("lvcomp")) ==
          &lumi::ui::presetTypeIcon(lumi::ui::PresetIconKind::Composition));
    CHECK(&lumi::ui::presetTypeIconForSuffix(QStringLiteral("LVCOMP")) !=
          &lumi::ui::presetTypeIcon(lumi::ui::PresetIconKind::Native));
    CHECK(ImportBrowserPanel::nextPresetRow(
              {ImportBrowserPanel::Type_Composition, ImportBrowserPanel::Type_Lvfx}, -1, 1) == 1);

    ImportBrowserPanel browser(services);
    showWindow(browser);
    QLineEdit* filePath = nullptr;
    for (QLineEdit* e : browser.findChildren<QLineEdit*>())
        if (e->placeholderText().startsWith(QStringLiteral("Folder path"))) filePath = e;
    REQUIRE(filePath != nullptr);
    filePath->setText(dir.path());
    emit filePath->returnPressed();
    auto* list = browser.findChild<QListWidget*>(QStringLiteral("effectBrowserListe"));
    REQUIRE(list != nullptr);
    QListWidgetItem* entry = nullptr;
    for (int i = 0; i < list->count(); ++i)
        if (list->item(i)->text() == QStringLiteral("Abend.lvcomp")) entry = list->item(i);
    REQUIRE(entry != nullptr);  // der Filter „All" zeigt die Datei
    CHECK(entry->data(Qt::UserRole + 1).toInt() == ImportBrowserPanel::Type_Composition);

    // nicht in die Kette ziehbar, kein Favorit
    std::unique_ptr<QMimeData> empty(list->model()->mimeData({list->indexFromItem(entry)}));
    CHECK(empty == nullptr);
    CHECK_FALSE(browser.toggleFavorite(list->row(entry)));

    // Doppelklick: „Komposition oeffnen" mit dem Pfad, KEIN Ketten-Laden
    emit list->itemDoubleClicked(entry);
    REQUIRE(opened.size() == 1);
    CHECK(QFileInfo(QString::fromStdString(opened[0])) == QFileInfo(lvcomp));
    CHECK(chains == 0);
}

// S92: die drei Entscheide zu den offenen Fragen aus S89 (1a, 2a, 4a).
TEST_CASE("Karaoke S92: double-click switches the layer on; the store is not in the browser; Ctrl+K rests in the text field")
{
    UiEnvironment env;
    MultiEffectVisualizer::setKaraokeStore(QString());
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString lvkar = dir.filePath(QStringLiteral("Abend.lvkar"));
    const QString store = dir.filePath(QStringLiteral("current.lvkar"));
    {
        MultiEffectVisualizer source;
        REQUIRE(source.saveKaraokeFile(lvkar));
        REQUIRE(source.saveKaraokeFile(store));
    }
    ServiceContainer services;
    services.registerInstance<IEventBus>(std::make_unique<EventBus>());
    IEventBus* bus = services.tryResolve<IEventBus>();

    // --- 2a: die Ablage der laufenden Ebene ist kein Preset — der Browser zeigt sie nicht
    {
        ImportBrowserPanel browser(services);
        showWindow(browser);
        QLineEdit* filePath = nullptr;
        for (QLineEdit* e : browser.findChildren<QLineEdit*>())
            if (e->placeholderText().startsWith(QStringLiteral("Folder path"))) filePath = e;
        REQUIRE(filePath != nullptr);
        auto* list = browser.findChild<QListWidget*>(QStringLiteral("effectBrowserListe"));
        REQUIRE(list != nullptr);
        const auto names = [&] {
            filePath->setText(dir.path());
            emit filePath->returnPressed();
            QStringList n;
            for (int i = 0; i < list->count(); ++i) n << list->item(i)->text();
            return n;
        };
        // Gegenprobe: ohne gesetzte Ablage ist `current.lvkar` eine Datei wie jede andere
        CHECK(names().contains(QStringLiteral("current.lvkar")));
        MultiEffectVisualizer::setKaraokeStore(store);
        const QStringList with = names();
        CHECK_FALSE(with.contains(QStringLiteral("current.lvkar")));
        CHECK(with.contains(QStringLiteral("Abend.lvkar")));
        MultiEffectVisualizer::setKaraokeStore(QString());
    }

    // --- 1a: der Weg des Doppelklicks laedt UND schaltet die Ebene ein
    {
        MultiEffectVisualizer vis;
        QMutex mutex;
        std::vector<bool> reported;
        const auto subscription = bus->subscribeScoped<KaraokeEnabledChangedEvent>(
            [&](const KaraokeEnabledChangedEvent& e) { reported.push_back(e.enabled); });
        const KaraokePanel::Target target{&vis, &mutex, bus, nullptr};
        MultiEffectVisualizer::setKaraokeLayer(false);
        // ein Ladefehler laesst den Schalter, wie er ist
        CHECK_FALSE(KaraokePanel::loadAndShowKaraokeFile(target, dir.filePath("fehlt.lvkar")));
        CHECK_FALSE(MultiEffectVisualizer::karaokeLayer());
        CHECK(reported.empty());
        REQUIRE(KaraokePanel::loadAndShowKaraokeFile(target, lvkar));
        CHECK(MultiEffectVisualizer::karaokeLayer());
        REQUIRE(reported.size() == 1);
        CHECK(reported[0]);
        // schon an: laden, ohne noch einmal zu melden
        REQUIRE(KaraokePanel::loadAndShowKaraokeFile(target, lvkar));
        CHECK(reported.size() == 1);
        // der Weg des Panels (Dropdown, Load…) schaltet NICHT
        MultiEffectVisualizer::setKaraokeLayer(false);
        REQUIRE(KaraokePanel::loadKaraokeFile(target, lvkar));
        CHECK_FALSE(MultiEffectVisualizer::karaokeLayer());
    }

    // --- 4a: Ctrl+K ruht im Textfeld, andere Ctrl-Kombinationen wirken dort weiter
    {
        using lumi::services::shortcutAction;
        const auto* karaoke = shortcutAction("view.karaoke");
        REQUIRE(karaoke != nullptr);
        CHECK(karaoke->notWhileTyping);
        CHECK(karaoke->wired);
        CHECK(karaoke->defaultSequence == "Ctrl+K");
        for (const auto& a : lumi::services::shortcutActions())
        {
            CAPTURE(std::string(a.id));
            CHECK(a.notWhileTyping == (a.id == "view.karaoke"));
        }
        const QKeySequence ctrlK(QStringLiteral("Ctrl+K"));
        CHECK(ShortcutManager::belongsToTextField(ctrlK, karaoke->notWhileTyping, false));
        // die Regel fuer alle anderen bleibt: modifiziert wirkt, unmodifiziert gehoert dem Text
        CHECK_FALSE(ShortcutManager::belongsToTextField(ctrlK, false, false));
        CHECK_FALSE(ShortcutManager::belongsToTextField(QKeySequence(QStringLiteral("Ctrl+Right")),
                                                        false, false));
        CHECK(ShortcutManager::belongsToTextField(QKeySequence(QStringLiteral("Space")), false, false));
        CHECK(ShortcutManager::belongsToTextField(QKeySequence(QStringLiteral("Shift+K")), false, false));
        CHECK(ShortcutManager::belongsToTextField(QKeySequence(), false, false));
        // das Tastenaufnahme-Feld schluckt alles
        CHECK(ShortcutManager::belongsToTextField(QKeySequence(QStringLiteral("Ctrl+Right")), false, true));
    }

    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setKaraokeStore(QString());
}

// S91 (Entscheid F1 a): Favoriten im Effect Browser — Stern vor dem Namen,
// setzen / nehmen ohne zu laden, und die Ansicht „★ Favorites" mit allen
// Favoriten aus allen Ordnern, durch die die Hotkeys blaettern.
TEST_CASE("PaletteUi S91: Effect Browser — mark favorites; toggle; view Favorites")
{
    UiEnvironment env;
    using lumi::ui::PresetArt;
    using lumi::ui::PresetLists;
    QTemporaryDir dir1;
    QTemporaryDir dir2;
    const QString a = writeLvfx(dir1, QStringLiteral("Anfang.lvfx"));
    const QString b = writeLvfx(dir1, QStringLiteral("Bogen.lvfx"));
    const QString c = writeLvfx(dir2, QStringLiteral("Chor.lvfx"));
    const QString k = dir2.filePath(QStringLiteral("Karaoke.lvkar"));
    {
        QFile f(k);
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write("x");
    }
    const QString path = dir2.filePath(QStringLiteral("weg.avs"));  // gibt es nicht

    ServiceContainer services;
    services.registerInstance<IEventBus>(std::make_unique<EventBus>());
    IEventBus* bus = services.tryResolve<IEventBus>();
    QStringList loaded;
    int lists = 0;
    int imports = 0;
    const auto subscription1 = bus->subscribeScoped<LoadEffectChainEvent>([&](const LoadEffectChainEvent& e) {
        loaded.append(QFileInfo(QString::fromStdString(e.path)).fileName());
    });
    const auto subscription2 =
        bus->subscribeScoped<PresetListsChangedEvent>([&](const PresetListsChangedEvent&) { ++lists; });
    const auto subscription3 =
        bus->subscribeScoped<ImportAvsPresetEvent>([&](const ImportAvsPresetEvent&) { ++imports; });

    ImportBrowserPanel browser(services);
    showWindow(browser);
    QLineEdit* filePath = nullptr;
    for (QLineEdit* e : browser.findChildren<QLineEdit*>())
        if (e->placeholderText().startsWith(QStringLiteral("Folder path"))) filePath = e;
    REQUIRE(filePath != nullptr);
    filePath->setText(dir1.path());
    emit filePath->returnPressed();
    auto* list = browser.findChild<QListWidget*>(QStringLiteral("effectBrowserListe"));
    auto* filter = browser.findChild<QComboBox*>(QStringLiteral("effectBrowserFilter"));
    REQUIRE(list != nullptr);
    REQUIRE(filter != nullptr);
    const auto texts = [&] {
        QStringList t;
        for (int i = 0; i < list->count(); ++i) t.append(list->item(i)->text());
        return t;
    };
    const auto series = [&](const QString& text) {
        for (int i = 0; i < list->count(); ++i)
            if (list->item(i)->text() == text) return i;
        return -1;
    };

    // --- Ordneransicht: noch kein Stern
    REQUIRE(series(QStringLiteral("Anfang.lvfx")) >= 0);
    REQUIRE(series(QStringLiteral("Bogen.lvfx")) >= 0);
    CHECK_FALSE(browser.favoritesView());

    // --- umschalten ohne zu laden: Stern vor dem Namen, Liste der Preset-Zeile, Meldung
    REQUIRE(browser.toggleFavorite(series(QStringLiteral("Anfang.lvfx"))));
    CHECK(PresetLists::isFavorite(PresetArt::Chain, a));
    CHECK(series(QString::fromUtf8("★ Anfang.lvfx")) >= 0);
    CHECK(series(QStringLiteral("Bogen.lvfx")) >= 0);  // der Nachbar bleibt ohne
    CHECK(lists == 1);
    CHECK(loaded.isEmpty());
    // ".." und Ordner sind keine Presets
    CHECK_FALSE(browser.toggleFavorite(series(QStringLiteral(".."))));
    CHECK_FALSE(browser.toggleFavorite(-1));
    // ein Stern von aussen (Preset-Zeile) kommt an
    PresetLists::setFavorite(PresetArt::Chain, b, true);
    bus->publish(PresetListsChangedEvent{});
    CHECK(series(QString::fromUtf8("★ Bogen.lvfx")) >= 0);
    PresetLists::setFavorite(PresetArt::Chain, b, false);

    // --- Ansicht „★ Favorites": alle Favoriten aus allen Ordnern, nach Name,
    //     Karaoke-Favoriten dabei, eine fehlende Datei steht noch da
    PresetLists::setFavorite(PresetArt::Chain, c, true);
    PresetLists::setFavorite(PresetArt::Karaoke, k, true);
    PresetLists::setFavorite(PresetArt::Chain, path, true);
    browser.setFavoritesView(true);
    CHECK(browser.favoritesView());
    CHECK(filter->currentText().contains(QStringLiteral("Favorites")));
    CHECK(texts() == QStringList{QStringLiteral("Anfang.lvfx"), QStringLiteral("Chor.lvfx"),
                                 QStringLiteral("Karaoke.lvkar"), QStringLiteral("weg.avs")});
    CHECK(list->item(2)->data(Qt::UserRole + 1).toInt() == ImportBrowserPanel::Type_Karaoke);
    CHECK_FALSE(filePath->isEnabled());  // kein Ordner in dieser Ansicht

    // --- die Hotkeys blaettern durch die Favoriten (Karaoke zaehlt nicht als Preset)
    bus->publish(PresetStepEvent{1});
    bus->publish(PresetStepEvent{1});
    CHECK(loaded == QStringList{QStringLiteral("Anfang.lvfx"), QStringLiteral("Chor.lvfx")});
    // der naechste waere die fehlende Datei: sie faellt aus Liste und Favoriten, nichts wird geladen
    const int listsBefore = lists;
    bus->publish(PresetStepEvent{1});
    CHECK(imports == 0);
    CHECK_FALSE(PresetLists::isFavorite(PresetArt::Chain, path));
    CHECK(lists == listsBefore + 1);
    CHECK(texts() == QStringList{QStringLiteral("Anfang.lvfx"), QStringLiteral("Chor.lvfx"),
                                 QStringLiteral("Karaoke.lvkar")});

    // --- in der Ansicht einen Favoriten nehmen: er verschwindet
    REQUIRE(browser.toggleFavorite(series(QStringLiteral("Anfang.lvfx"))));
    CHECK_FALSE(PresetLists::isFavorite(PresetArt::Chain, a));
    CHECK(texts() == QStringList{QStringLiteral("Chor.lvfx"), QStringLiteral("Karaoke.lvkar")});
    // der Karaoke-Favorit geht in SEINE Liste
    REQUIRE(browser.toggleFavorite(series(QStringLiteral("Karaoke.lvkar"))));
    CHECK_FALSE(PresetLists::isFavorite(PresetArt::Karaoke, k));
    CHECK(PresetLists::isFavorite(PresetArt::Chain, c));

    snapshot(browser, "S91_effect_browser_favoriten");

    // --- zurueck: wieder der Ordner von vorher, ohne Stern an Anfang
    browser.setFavoritesView(false);
    CHECK(filePath->isEnabled());
    CHECK(QFileInfo(filePath->text()) == QFileInfo(dir1.path()));
    CHECK(series(QStringLiteral("Anfang.lvfx")) >= 0);
    CHECK(series(QStringLiteral("Bogen.lvfx")) >= 0);
}

// --- Audio ziehen: Audio Browser, Playlist, Player, Visualisierung (S84) -------
//
// Entscheide Patrik S84: 1a Playlist nimmt an und gibt ab; Drop auf Player/
// Visualisierung springt zum Eintrag (fehlt er, wird er angehaengt);
// 2a Doppelklick im Audio Browser = anhaengen + abspielen; 3a Icons je Familie.

namespace
{

/// Player-Attrappe: schreibt nur mit, welcher Eintrag gespielt werden soll.
class DummyPlayer : public IAudioPlayer
{
public:
    QList<int> played;

    bool load(const QString&) override { return true; }
    void play() override {}
    void pause() override {}
    void togglePlayPause() override {}
    void stop() override {}
    bool next() override { return false; }
    bool previous() override { return false; }
    bool playIndex(int index) override
    {
        played.append(index);
        return true;
    }
    int lastJump = -1;  ///< S87: wohin zuletzt gesprungen wurde
    void seek(int ms) override { lastJump = ms; }
    void seekFraction(float) override {}
    void seekRelative(int) override {}
    float tempoValue = 1.0F;  ///< S91: zuletzt gesetztes Tempo
    [[nodiscard]] float tempo() const override { return tempoValue; }
    void setTempo(float t) override { tempoValue = t; }
    [[nodiscard]] float volume() const override { return 1.0F; }
    void setVolume(float) override {}
    [[nodiscard]] bool isMuted() const override { return false; }
    void setMuted(bool) override {}
    void toggleMute() override {}
    [[nodiscard]] PlaybackState state() const override { return PlaybackState{}; }
    [[nodiscard]] bool isPlaying() const override { return false; }
    [[nodiscard]] bool isPaused() const override { return false; }
    [[nodiscard]] bool isStopped() const override { return true; }
    [[nodiscard]] int positionMs() const override { return 0; }
    [[nodiscard]] int durationMs() const override { return 0; }
    [[nodiscard]] float positionFraction() const override { return 0.0F; }
    [[nodiscard]] TrackInfo currentTrack() const override { return {}; }
    [[nodiscard]] bool hasTrack() const override { return false; }
    void setPlaylist(IPlaylist*) override {}
    [[nodiscard]] IPlaylist* playlist() const override { return nullptr; }
    [[nodiscard]] int playlistIndex() const override { return -1; }
    [[nodiscard]] RepeatMode repeatMode() const override { return RepeatMode::None; }
    void setRepeatMode(RepeatMode) override {}
    [[nodiscard]] bool shuffle() const override { return false; }
    void setShuffle(bool) override {}
    void update() override {}
};

/// Dienste mit echter Playlist und Player-Attrappe, dazu Dateien in einem
/// Temp-Ordner (Inhalt egal: die Playlist prueft nur, ob die Datei existiert).
struct AudioEnvironment
{
    ServiceContainer services;
    QTemporaryDir dir;
    IPlaylist* playlist = nullptr;
    DummyPlayer* player = nullptr;

    AudioEnvironment()
    {
        services.registerInstance<IEventBus>(std::make_unique<EventBus>());
        auto pl = std::make_unique<Playlist>(*services.tryResolve<IEventBus>());
        playlist = pl.get();
        services.registerInstance<IPlaylist>(std::move(pl));
        auto p = std::make_unique<DummyPlayer>();
        player = p.get();
        services.registerInstance<IAudioPlayer>(std::move(p));
    }

    QString file(const QString& name)
    {
        const QString filePath = QFileInfo(dir.filePath(name)).absoluteFilePath();
        QFile f(filePath);
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write("x");
        return filePath;
    }
};

QStringList playlistPaths(const IPlaylist& pl)
{
    return pl.filePaths();
}

}  // namespace

TEST_CASE("PaletteUi S84: newOrder — rows before the target; dragged ones in order")
{
    using V = std::vector<int>;
    CHECK(PlaylistPanel::newOrder(5, {1}, 4) == V{0, 2, 3, 1, 4});
    CHECK(PlaylistPanel::newOrder(5, {1}, 5) == V{0, 2, 3, 4, 1});   // ans Ende
    CHECK(PlaylistPanel::newOrder(5, {3, 4}, 0) == V{3, 4, 0, 1, 2});
    CHECK(PlaylistPanel::newOrder(5, {0, 2}, 5) == V{1, 3, 4, 0, 2});
    CHECK(PlaylistPanel::newOrder(5, {1, 2}, 2) == V{0, 1, 2, 3, 4});  // auf sich selbst
    CHECK(PlaylistPanel::newOrder(3, {}, 1) == V{0, 1, 2});
}

TEST_CASE("PaletteUi S84: audio icons — every family has its own visible icon")
{
    UiEnvironment env;
    REQUIRE_FALSE(lumi::ui::presetIconDir().isEmpty());
    CHECK(lumi::ui::audioFamily(QStringLiteral("MP3")) == QStringLiteral("mp3"));
    CHECK(lumi::ui::audioFamily(QStringLiteral("opus")) == QStringLiteral("ogg"));
    CHECK(lumi::ui::audioFamily(QStringLiteral("xyz")).isEmpty());
    QSet<qint64> seen;
    for (const char* e : {"mp3", "wav", "flac", "ogg", "m4a", "mid"})
    {
        INFO("Extension " << e);
        const QIcon icon = lumi::ui::audioTypeIcon(QString::fromUtf8(e));
        REQUIRE_FALSE(icon.isNull());
        const QImage image = icon.pixmap(64, 64).toImage();
        REQUIRE_FALSE(image.isNull());
        CHECK(qAlpha(image.pixel(32, 32)) > 0);  // gezeichnet, nicht leer
        seen.insert(icon.pixmap(64, 64).cacheKey());
        const QString d = snapshotFolder();
        if (!d.isEmpty()) image.save(d + QStringLiteral("/audio_icon_%1.png").arg(e));
    }
    CHECK(seen.size() == 6);  // keine zwei Familien teilen ein Bild
}

TEST_CASE("PaletteUi S84: playFiles jumps to what is present and appends what is missing")
{
    UiEnvironment env;
    AudioEnvironment a;
    const QString one = a.file(QStringLiteral("eins.mp3"));
    const QString two = a.file(QStringLiteral("zwei.wav"));
    REQUIRE(a.playlist->addTrack(one) == 0);

    CHECK(lumi::ui::playFiles(a.services, {two}));
    CHECK(playlistPaths(*a.playlist) == QStringList{one, two});
    CHECK(a.player->played == QList<int>{1});

    CHECK(lumi::ui::playFiles(a.services, {one}));
    CHECK(a.playlist->count() == 2);  // nicht doppelt angehaengt
    CHECK(a.player->played == QList<int>{1, 0});
}

TEST_CASE("PaletteUi S84: playDrop — playlist row applies exactly and foreign files do nothing")
{
    UiEnvironment env;
    AudioEnvironment a;
    const QString songFile = a.file(QStringLiteral("lied.mp3"));
    a.playlist->addTrack(songFile);
    a.playlist->addTrack(a.file(QStringLiteral("anderes.mp3")));
    a.playlist->addTrack(songFile);  // Doppel an Zeile 2

    std::unique_ptr<QMimeData> row(lumi::ui::fileMime({songFile}));
    row->setData(QString::fromUtf8(lumi::ui::kPlaylistRowsMime), "2");
    CHECK(lumi::ui::playDrop(row.get(), a.services));
    CHECK(a.player->played == QList<int>{2});  // nicht der erste Treffer (0)

    // Gegenprobe: keine Audiodatei -> nichts abgespielt, nichts angehaengt.
    std::unique_ptr<QMimeData> foreign(lumi::ui::fileMime({a.file(QStringLiteral("notiz.txt"))}));
    CHECK_FALSE(lumi::ui::hasPlayable(foreign.get(), a.services));
    CHECK_FALSE(lumi::ui::playDrop(foreign.get(), a.services));
    CHECK(a.playlist->count() == 3);
    CHECK(a.player->played == QList<int>{2});
}

TEST_CASE("PaletteUi S84: drop on the player panel plays the file")
{
    UiEnvironment env;
    AudioEnvironment a;
    const QString songFile = a.file(QStringLiteral("lied.flac"));
    PlayerPanel panel(a.services);
    panel.resize(400, 200);
    showWindow(panel);
    CHECK(panel.acceptDrops());

    std::unique_ptr<QMimeData> data(lumi::ui::fileMime({songFile}));
    CHECK(sendDrop(&panel, *data, QPoint(20, 20)));
    CHECK(playlistPaths(*a.playlist) == QStringList{songFile});
    CHECK(a.player->played == QList<int>{0});

    std::unique_ptr<QMimeData> foreign(lumi::ui::fileMime({a.file(QStringLiteral("x.txt"))}));
    CHECK_FALSE(sendDrop(&panel, *foreign, QPoint(20, 20)));
}

TEST_CASE("PaletteUi S84: playlist — reordering by drag reaches the service and files land at the position")
{
    UiEnvironment env;
    AudioEnvironment a;
    const QString s0 = a.file(QStringLiteral("a.mp3"));
    const QString s1 = a.file(QStringLiteral("b.mp3"));
    const QString s2 = a.file(QStringLiteral("c.mp3"));
    for (const QString& s : {s0, s1, s2}) a.playlist->addTrack(s);
    PlaylistPanel panel(a.services);
    panel.resize(400, 400);
    showWindow(panel);
    auto* list = panel.findChild<QListWidget*>(QStringLiteral("playlistListe"));
    REQUIRE(list != nullptr);
    REQUIRE(list->count() == 3);

    // Hinausziehen: Datei-URLs + Zeilennummern (fuer Doppel)
    std::unique_ptr<QMimeData> data(list->model()->mimeData(
        {list->model()->index(2, 0), list->model()->index(0, 0)}));
    REQUIRE(data != nullptr);
    CHECK(lumi::ui::playlistRows(data.get()) == QList<int>{0, 2});
    CHECK(lumi::ui::audioFiles(data.get(), a.services) == QStringList{s0, s2});

    // Dateien von aussen: vor Zeile 1 einfuegen
    const QString fresh = a.file(QStringLiteral("neu.wav"));
    std::unique_ptr<QMimeData> outer(lumi::ui::fileMime({fresh}));
    const QRect second = list->visualItemRect(list->item(1));
    CHECK(sendDrop(list->viewport(), *outer, QPoint(second.center().x(), second.top() + 1)));
    CHECK(playlistPaths(*a.playlist) == QStringList{s0, fresh, s1, s2});
    CHECK(list->count() == 4);  // Liste aus dem Dienst neu aufgebaut
    CHECK(a.player->played.isEmpty());  // in die Playlist ziehen spielt nicht

    // Umsortieren (Befund S84: vorher nur in der Anzeige): Zeile 0 ans Ende —
    // im DIENST, die Liste folgt.
    PlaylistPanel::moveRows(*a.playlist, {0}, 4);
    CHECK(playlistPaths(*a.playlist) == QStringList{fresh, s1, s2, s0});
    REQUIRE(list->count() == 4);
    CHECK(list->item(3)->data(Qt::UserRole).toString() == s0);
    PlaylistPanel::moveRows(*a.playlist, {2, 3}, 0);
    CHECK(playlistPaths(*a.playlist) == QStringList{s2, s0, fresh, s1});
}

// S93 (Wunsch Patrik): wie der Effect Browser das laufende Preset — der Audio
// Browser markiert den laufenden Titel, wenn sein Ordner ihn zeigt, wechselt
// nie von selbst den Ordner, und der Knopf ◎ springt hin.
TEST_CASE("PaletteUi S93: Audio Browser marks the running title but follows it only at the press of a button")
{
    UiEnvironment env;
    AudioEnvironment a;
    const QString one = a.file(QStringLiteral("eins.mp3"));
    const QString two = a.file(QStringLiteral("zwei.mp3"));
    REQUIRE(QDir(a.dir.path()).mkdir(QStringLiteral("Album")));
    const QString farthest = a.file(QStringLiteral("Album/fern.mp3"));
    IEventBus* bus = a.services.tryResolve<IEventBus>();
    const auto notify = [bus](const QString& filePath) {
        TrackChangedEvent e;
        e.track.filePath = filePath;
        bus->publish(e);
    };

    AudioBrowserPanel browser(a.services);
    showWindow(browser);
    CHECK(browser.currentTitle().isEmpty());
    QLineEdit* filePath = nullptr;
    QLineEdit* search = nullptr;
    for (QLineEdit* e : browser.findChildren<QLineEdit*>())
    {
        if (e->placeholderText().startsWith(QStringLiteral("Folder path"))) filePath = e;
        if (e->placeholderText().startsWith(QStringLiteral("Filter"))) search = e;
    }
    REQUIRE(filePath != nullptr);
    REQUIRE(search != nullptr);
    auto* list = browser.findChild<QListWidget*>(QStringLiteral("audioBrowserListe"));
    REQUIRE(list != nullptr);
    auto* jump = browser.findChild<QPushButton*>(QStringLiteral("audioBrowserJump"));
    REQUIRE(jump != nullptr);
    CHECK_FALSE(jump->isEnabled());  // kein Titel geladen
    CHECK_FALSE(browser.jumpToCurrentTitle());
    const auto marked = [list] {
        const QListWidgetItem* it = list->currentItem();
        return it != nullptr ? it->text() : QString();
    };
    filePath->setText(a.dir.path());
    emit filePath->returnPressed();
    REQUIRE(QDir(browser.folder()) == QDir(a.dir.path()));

    // --- der laufende Titel liegt im gezeigten Ordner: markiert
    notify(two);
    CHECK(QFileInfo(browser.currentTitle()) == QFileInfo(two));
    CHECK(marked() == QStringLiteral("zwei.mp3"));
    CHECK(jump->isEnabled());
    notify(one);
    CHECK(marked() == QStringLiteral("eins.mp3"));

    // --- er kommt aus einem anderen Ordner: der Browser bleibt, wo er ist
    notify(farthest);
    CHECK(QFileInfo(browser.currentTitle()) == QFileInfo(farthest));
    CHECK(QDir(browser.folder()) == QDir(a.dir.path()));

    // --- der Knopf springt hin und markiert
    jump->click();
    CHECK(QDir(browser.folder()) == QDir(a.dir.path() + QStringLiteral("/Album")));
    CHECK(marked() == QStringLiteral("fern.mp3"));

    // --- ein Suchtext, der ihn verdeckt, wird beim Sprung geloest
    filePath->setText(a.dir.path());
    emit filePath->returnPressed();
    search->setText(QStringLiteral("gibt es nicht"));
    REQUIRE(browser.jumpToCurrentTitle());
    CHECK(search->text().isEmpty());
    CHECK(marked() == QStringLiteral("fern.mp3"));

    // --- nichts spielt, es wird nichts abgespielt durch das Markieren
    CHECK(a.player->played.isEmpty());
    notify(QString());
    CHECK(browser.currentTitle().isEmpty());
    CHECK_FALSE(jump->isEnabled());
}

TEST_CASE("PaletteUi S84: Audio Browser — icons; drag as a file URL; double-click plays")
{
    UiEnvironment env;
    AudioEnvironment a;
    const QString songFile = a.file(QStringLiteral("lied.mp3"));
    a.file(QStringLiteral("notiz.txt"));
    REQUIRE(QDir(a.dir.path()).mkdir(QStringLiteral("Alben")));
    AudioBrowserPanel browser(a.services);
    showWindow(browser);

    QLineEdit* filePath = nullptr;
    for (QLineEdit* e : browser.findChildren<QLineEdit*>())
        if (e->placeholderText().startsWith(QStringLiteral("Folder path"))) filePath = e;
    REQUIRE(filePath != nullptr);
    filePath->setText(a.dir.path());
    emit filePath->returnPressed();
    auto* list = browser.findChild<QListWidget*>(QStringLiteral("audioBrowserListe"));
    REQUIRE(list != nullptr);

    QListWidgetItem* file = nullptr;
    QListWidgetItem* folder = nullptr;
    for (int i = 0; i < list->count(); ++i)
    {
        const QString t = list->item(i)->text();
        CHECK(t != QStringLiteral("notiz.txt"));  // nur Abspielbares
        if (t == QStringLiteral("lied.mp3")) file = list->item(i);
        if (t == QStringLiteral("Alben")) folder = list->item(i);
    }
    REQUIRE(file != nullptr);
    REQUIRE(folder != nullptr);
    CHECK_FALSE(file->icon().isNull());
    CHECK_FALSE(folder->flags().testFlag(Qt::ItemIsDragEnabled));
    CHECK(list->model()->supportedDragActions() == Qt::CopyAction);

    std::unique_ptr<QMimeData> data(list->model()->mimeData({list->indexFromItem(file)}));
    REQUIRE(data != nullptr);
    CHECK(lumi::ui::audioFiles(data.get(), a.services) == QStringList{songFile});

    emit list->itemDoubleClicked(file);
    CHECK(playlistPaths(*a.playlist) == QStringList{songFile});
    CHECK(a.player->played == QList<int>{0});
    snapshot(browser, "S84_audio_browser");
}

TEST_CASE("PaletteUi S109: Audio Browser shows the loops of the folder and the double-click sends them to the Loop panel")
{
    UiEnvironment env;
    AudioEnvironment a;
    const QString songFile = a.file(QStringLiteral("lied.mp3"));
    const QString loop = a.file(QStringLiteral("beat.lvloop"));
    IEventBus* bus = a.services.tryResolve<IEventBus>();
    REQUIRE(bus != nullptr);
    QStringList requested;
    const IEventBus::SubscriberHandle subscription = bus->subscribeScoped<LoadLoopEvent>(
        [&requested](const LoadLoopEvent& e) { requested << QString::fromStdString(e.path); });

    AudioBrowserPanel browser(a.services);
    showWindow(browser);
    QLineEdit* filePath = nullptr;
    for (QLineEdit* e : browser.findChildren<QLineEdit*>())
        if (e->placeholderText().startsWith(QStringLiteral("Folder path"))) filePath = e;
    REQUIRE(filePath != nullptr);
    filePath->setText(a.dir.path());
    emit filePath->returnPressed();
    auto* list = browser.findChild<QListWidget*>(QStringLiteral("audioBrowserListe"));
    REQUIRE(list != nullptr);

    QListWidgetItem* song = nullptr;
    QListWidgetItem* entry = nullptr;
    for (int i = 0; i < list->count(); ++i)
    {
        if (list->item(i)->text() == QStringLiteral("lied.mp3")) song = list->item(i);
        if (list->item(i)->text() == QStringLiteral("beat.lvloop")) entry = list->item(i);
    }
    REQUIRE(song != nullptr);
    REQUIRE(entry != nullptr);
    CHECK(list->row(entry) > list->row(song));  // die Loops stehen hinter den Songs
    CHECK(entry->data(Qt::UserRole + 1).toInt() == AudioBrowserPanel::Type_Loop);
    CHECK(QFileInfo(entry->data(Qt::UserRole).toString()) == QFileInfo(loop));
    CHECK_FALSE(entry->icon().isNull());
    // S120: das Datei-Icon der Loops (die Marke mit Schritt-Raster), nicht
    // mehr der Kreispfeil des Systems
    const QIcon marker = lumi::ui::fileKindIcon(QStringLiteral("lvloop"));
    REQUIRE_FALSE(marker.isNull());
    CHECK(entry->icon().pixmap(32, 32).toImage() == marker.pixmap(32, 32).toImage());
    CHECK(entry->icon().pixmap(32, 32).toImage()
          != browser.style()->standardIcon(QStyle::SP_BrowserReload).pixmap(32, 32).toImage());
    // die acht Datei-Icons aus S120 liegen bei den uebrigen; was es nicht gibt, ist ein Null-Icon
    for (const char* extension : {"lvloop", "lvinst", "lvcontour", "lvfade", "lvshape", "lvmute", "lvdata", "grad"})
    {
        CAPTURE(extension);
        CHECK_FALSE(lumi::ui::fileKindIcon(QString::fromLatin1(extension)).isNull());
    }
    CHECK_FALSE(lumi::ui::fileKindIcon(QStringLiteral("LVLOOP")).isNull());
    CHECK(lumi::ui::fileKindIcon(QStringLiteral("gibtesnicht")).isNull());
    CHECK(lumi::ui::fileKindIcon(QString()).isNull());
    CHECK(entry->toolTip().contains(QStringLiteral("Loop panel")));
    bool statusNamesLoop = false;
    for (const QLabel* label : browser.findChildren<QLabel*>())
        statusNamesLoop = statusNamesLoop || label->text().contains(QStringLiteral("1 loop(s)"));
    CHECK(statusNamesLoop);

    // er reist als Datei-URL — ein Song ist er nicht
    CHECK(entry->flags().testFlag(Qt::ItemIsDragEnabled));
    std::unique_ptr<QMimeData> data(list->model()->mimeData({list->indexFromItem(entry)}));
    REQUIRE(data != nullptr);
    REQUIRE(data->urls().size() == 1);
    CHECK(QFileInfo(data->urls().first().toLocalFile()) == QFileInfo(loop));
    CHECK(lumi::ui::audioFiles(data.get(), a.services).isEmpty());

    // der Doppelklick: ans Loop-Panel, nicht in die Playlist
    emit list->itemDoubleClicked(entry);
    REQUIRE(requested.size() == 1);
    CHECK(QFileInfo(requested.first()) == QFileInfo(loop));
    CHECK(playlistPaths(*a.playlist).isEmpty());
    CHECK(a.player->played.isEmpty());
}

TEST_CASE("PaletteUi S84: Audio Browser shows the embedded cover or else the type icon")
{
    UiEnvironment env;
    AudioEnvironment a;
    // Rotes PNG als Frontcover in einem ID3v2.3-Tag
    QImage rot(16, 16, QImage::Format_RGB32);
    rot.fill(Qt::red);
    QByteArray png;
    {
        QBuffer buffer(&png);
        REQUIRE(buffer.open(QIODevice::WriteOnly));
        REQUIRE(rot.save(&buffer, "PNG"));
    }
    QByteArray frame;
    frame.append('\0');
    frame.append("image/png");
    frame.append('\0');
    frame.append(static_cast<char>(3));
    frame.append('\0');
    frame.append(png);
    const auto be32 = [](qsizetype v) {
        QByteArray b(4, '\0');
        for (int i = 0; i < 4; ++i) b[i] = static_cast<char>((v >> (24 - 8 * i)) & 0xFF);
        return b;
    };
    QByteArray body = QByteArray("APIC") + be32(frame.size()) + QByteArray(2, '\0') + frame;
    const qsizetype n = body.size();
    QByteArray tag("ID3\x03\x00\x00", 6);
    for (int s : {21, 14, 7, 0}) tag.append(static_cast<char>((n >> s) & 0x7F));
    const QString withCover = QFileInfo(a.dir.filePath(QStringLiteral("mit.mp3"))).absoluteFilePath();
    {
        QFile f(withCover);
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write(tag + body + QByteArray("MPEG"));
    }
    a.file(QStringLiteral("ohne.mp3"));

    AudioBrowserPanel browser(a.services);
    showWindow(browser);
    QLineEdit* filePath = nullptr;
    for (QLineEdit* e : browser.findChildren<QLineEdit*>())
        if (e->placeholderText().startsWith(QStringLiteral("Folder path"))) filePath = e;
    REQUIRE(filePath != nullptr);
    filePath->setText(a.dir.path());
    emit filePath->returnPressed();
    auto* list = browser.findChild<QListWidget*>(QStringLiteral("audioBrowserListe"));
    REQUIRE(list != nullptr);
    CHECK(list->iconSize() == QSize(AudioBrowserPanel::kIconEdge, AudioBrowserPanel::kIconEdge));

    const auto entry = [list](const char* name) -> QListWidgetItem* {
        for (int i = 0; i < list->count(); ++i)
            if (list->item(i)->text() == QString::fromUtf8(name)) return list->item(i);
        return nullptr;
    };
    const auto center = [](const QListWidgetItem* item) {
        const QImage b = item->icon().pixmap(32, 32).toImage();
        return b.pixelColor(b.width() / 2, b.height() / 2);
    };
    // Der Lader laeuft im Hintergrund: bis zu 5 s auf das Cover warten.
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < 5000 && center(entry("mit.mp3")) != QColor(Qt::red))
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(10);
    }
    REQUIRE(entry("mit.mp3") != nullptr);
    CHECK(center(entry("mit.mp3")) == QColor(Qt::red));
    // Gegenprobe: ohne Cover bleibt das Typ-Icon (nicht rot, nicht leer)
    REQUIRE(entry("ohne.mp3") != nullptr);
    CHECK_FALSE(entry("ohne.mp3")->icon().isNull());
    CHECK(center(entry("ohne.mp3")) != QColor(Qt::red));
    snapshot(browser, "S84_audio_browser_cover");
}

TEST_CASE("PaletteUi S84 F5: highlighter colors module fields after the module reference")
{
    // Block F (F5): seit F2 ist jedes Feld skriptbar — der Highlighter kennt
    // die Namen aus der Referenz des Moduls. Gegenprobe: ohne Modul-Kategorien
    // bleibt `onbeatrandom` ungefaerbt (unbekannter Bezeichner).
    UiEnvironment env;
    const auto kat = lumi::scriptedit::SymCat::InOut;
    QTextDocument with;
    with.setPlainText(QStringLiteral("onbeatrandom = 1;"));
    lumi::scriptedit::EelHighlighter hlWith(&with, {}, {{QStringLiteral("onbeatrandom"), kat}});
    hlWith.rehighlight();
    QTextDocument without;
    without.setPlainText(QStringLiteral("onbeatrandom = 1;"));
    lumi::scriptedit::EelHighlighter hlWithout(&without);
    hlWithout.rehighlight();

    QTextDocument reference;  // eine global bekannte In/Out-Variable
    reference.setPlainText(QStringLiteral("zoom = 1;"));
    lumi::scriptedit::EelHighlighter hlRef(&reference);
    hlRef.rehighlight();

    REQUIRE(colorAt(reference, 0, 0).isValid());
    CHECK(colorAt(with, 0, 0) == colorAt(reference, 0, 0));
    CHECK_FALSE(colorAt(without, 0, 0).isValid());
}

// Block F, F4 (S85): „~"-Knopf an modulierbaren Feldzeilen — Dialog setzt die
// Modulation am Knoten, danach erscheint „Modulation active", Entfernen raeumt ab.
TEST_CASE("PaletteUi S85 F4: set; toggle and remove modulation with the ~ button")
{
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    const auto wait = [] {
        for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
    };
    // Erster Knoten wird ein Bloom: intensity (modulierbar), post (Schalter),
    // downsample (Struktur) — die beiden letzten bekommen keinen Knopf
    p.vis.chain().children[0].params = lumi::multieffect::BloomParams{};
    p.tree->setCurrentItem(p.top(0));
    wait();
    auto* button = p.panel->findChild<QToolButton*>(QStringLiteral("mod_intensity"));
    REQUIRE(button != nullptr);
    CHECK_FALSE(button->isChecked());
    CHECK(p.panel->findChild<QToolButton*>(QStringLiteral("mod_post")) == nullptr);
    CHECK(p.panel->findChild<QToolButton*>(QStringLiteral("mod_downsample")) == nullptr);
    CHECK(p.panel->findChild<QCheckBox*>(QStringLiteral("modulationActive")) == nullptr);
    // Das Feld selbst ist weiter unter seinem Vertragsnamen zu finden
    CHECK(p.panel->findChild<QDoubleSpinBox*>(QStringLiteral("intensity")) != nullptr);

    // Dialog: Quelle LFO square, Tiefe 0.2, OK
    // Im Timer keine REQUIRE/CHECK: eine Ausnahme quer durch die Qt-Schleife
    // beendet den Prozess. Gefunden wird der Dialog ueber seinen Namen; das
    // Ergebnis prueft der Test danach am Knoten.
    static bool dialogSeen = false;
    const auto operate = [](int source, double depth, const char* buttonName) {
        dialogSeen = false;
        QTimer::singleShot(50, [=] {
            QDialog* dlg = nullptr;
            for (QWidget* w : QApplication::topLevelWidgets())
                if (w->objectName() == QStringLiteral("modulationDialog") && w->isVisible())
                    dlg = qobject_cast<QDialog*>(w);
            if (dlg == nullptr) return;
            dialogSeen = true;
            if (auto* c = dlg->findChild<QComboBox*>(QStringLiteral("modSource")); c && source >= 0)
                c->setCurrentIndex(source);
            if (auto* s = dlg->findChild<QDoubleSpinBox*>(QStringLiteral("modDepth")); s && depth != 0.0)
                s->setValue(depth);
            QAbstractButton* b = nullptr;
            if (buttonName != nullptr)
                b = dlg->findChild<QPushButton*>(QString::fromLatin1(buttonName));
            else if (auto* box = dlg->findChild<QDialogButtonBox*>())
                b = box->button(QDialogButtonBox::Ok);
            if (b != nullptr)
                b->click();
            else
                dlg->reject();
        });
    };
    operate(static_cast<int>(lumi::multieffect::ModSource::LfoSquare), 0.2, nullptr);
    button->click();
    wait();
    CHECK(dialogSeen);
    {
        const auto& mods = p.root().children[0].mods;
        REQUIRE(mods.size() == 1);
        CHECK(mods[0].field == "intensity");
        CHECK(mods[0].source == lumi::multieffect::ModSource::LfoSquare);
        CHECK(mods[0].depth == doctest::Approx(0.2));
    }
    // Seite neu aufbauen (Knoten erneut waehlen): Knopf markiert, Schalter da
    p.tree->setCurrentItem(p.top(1));
    wait();
    p.tree->setCurrentItem(p.top(0));
    wait();
    button = p.panel->findChild<QToolButton*>(QStringLiteral("mod_intensity"));
    REQUIRE(button != nullptr);
    CHECK(button->isChecked());
    auto* switchControl = p.panel->findChild<QCheckBox*>(QStringLiteral("modulationActive"));
    REQUIRE(switchControl != nullptr);
    switchControl->setChecked(false);
    wait();
    CHECK_FALSE(p.root().children[0].modsActive);

    // Entfernen (Knopf frisch suchen — der Schalter kann die Seite neu gebaut haben)
    button = p.panel->findChild<QToolButton*>(QStringLiteral("mod_intensity"));
    REQUIRE(button != nullptr);
    operate(-1, 0.0, "modRemove");
    button->click();
    wait();
    CHECK(dialogSeen);
    CHECK(p.root().children[0].mods.empty());
}

// Block F, F4c (S86): SuperScope und Effect List haben keinen Skripttraeger,
// ihre Zahlfelder tragen trotzdem den „~"-Knopf — Auswahlfelder und Schalter nicht.
TEST_CASE("PaletteUi S86 F4c: ~ button on SuperScope fields and list fields")
{
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    const auto wait = [] {
        for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
    };
    const auto hasButton = [&](const char* field) {
        return p.panel->findChild<QToolButton*>(QStringLiteral("mod_") +
                                                QLatin1String(field)) != nullptr;
    };
    p.vis.chain().children[0].params = lumi::multieffect::SuperScopeParams{};
    p.tree->setCurrentItem(p.top(1));
    wait();
    p.tree->setCurrentItem(p.top(0));
    wait();
    for (const char* field : {"pointCount", "lineWidth", "dotSize", "colorCycleFrames"})
    {
        CAPTURE(field);
        CHECK(hasButton(field));
    }
    CHECK_FALSE(hasButton("renderMode"));
    CHECK_FALSE(hasButton("spectrumSource"));

    p.vis.chain().children[0].params = lumi::multieffect::ListParams{};
    p.tree->setCurrentItem(p.top(1));
    wait();
    p.tree->setCurrentItem(p.top(0));
    wait();
    for (const char* field :
         {"inAdjustAlpha", "outAdjustAlpha", "bufferIn", "bufferOut", "onBeatFrames"})
    {
        CAPTURE(field);
        CHECK(hasButton(field));
    }
    CHECK_FALSE(hasButton("blendOut"));
    CHECK_FALSE(hasButton("clearEveryFrame"));

    // F4b (S86): Farbfelder tragen den Knopf ebenfalls
    p.vis.chain().children[0].params = lumi::multieffect::ClearParams{};
    p.tree->setCurrentItem(p.top(1));
    wait();
    p.tree->setCurrentItem(p.top(0));
    wait();
    CHECK(hasButton("color"));
    CHECK_FALSE(hasButton("onlyFirst"));
}

// S85 (Wunsch Patrik): die Info-Seite eines Skript-Slots beginnt mit seinem
// Takt (einmal, je Frame, je Beat, je Punkt …). Waechter: JEDES Slot-Feld, das
// das Panel mit addScript anlegt, bekommt einen Text — ein neuer Slot ohne
// Beschreibung faellt hier auf.
// S86 (Befund Patrik): die Zeile „Lyrics" im Editor stand auf dem Stand beim
// Oeffnen der Seite und meldete „not found", waehrend laengst ein Text lief.
// Sie laeuft jetzt mit; „Open folder" ist nur bei einer eigenen Datei aktiv.
TEST_CASE("PaletteUi S86/S87: Lyrics — the table follows along; fetch status; folder button only with a file")
{
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    namespace ly = lumi::multieffect::lyrics;
    const auto wait = [](int ms) {
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < ms) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    };
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    p.vis.chain().children[0].params = lumi::multieffect::LyricsParams{};
    p.tree->setCurrentItem(p.top(1));
    wait(20);
    p.tree->setCurrentItem(p.top(0));
    wait(20);
    // S87 (Wunsch Patrik): die Angaben stehen als Tabelle — je Angabe ein Feld
    const auto field = [&p](const char* name) {
        auto* l = p.panel->findChild<QLabel*>(QLatin1String(name));
        REQUIRE(l != nullptr);
        return l;
    };
    auto* status = field("lyricsStatus");
    auto* source = field("lyricsSource");
    auto* bar = field("lyricsTiming");
    auto* rows = field("lyricsLines");
    auto* origin = field("lyricsOrigin");
    auto* file = field("lyricsFile");
    auto* folder = p.panel->findChild<QToolButton*>(QStringLiteral("lyricsOpenFolder"));
    REQUIRE(folder != nullptr);
    const QString tick = QStringLiteral("—");
    MultiEffectVisualizer::setLyricsFetch(ly::Fetch::Idle);
    wait(700);
    CHECK(status->text().startsWith(QStringLiteral("No lyrics")));
    CHECK(source->text() == tick);
    CHECK(bar->text() == tick);
    CHECK(rows->text() == tick);
    CHECK(file->text() == tick);
    CHECK_FALSE(folder->isEnabled());

    // S87: solange ein Online-Abruf laeuft, steht das da — auch waehrend der
    // Dienst um Geduld bittet; danach das Ergebnis
    MultiEffectVisualizer::setLyricsFetch(ly::Fetch::Loading);
    wait(700);
    CHECK(status->text() == QString::fromUtf8("…downloading…"));
    MultiEffectVisualizer::setLyricsFetch(ly::Fetch::Waiting);
    wait(700);
    CHECK(status->text().startsWith(QString::fromUtf8("…downloading…")));
    CHECK(status->text().contains(QStringLiteral("busy")));
    MultiEffectVisualizer::setLyricsFetch(ly::Fetch::NotFound);
    wait(700);
    CHECK(status->text().contains(QStringLiteral("not online either")));
    MultiEffectVisualizer::setLyricsFetch(ly::Fetch::Failed);
    wait(700);
    CHECK(status->text().contains(QStringLiteral("failed")));

    // der Text kommt NACH dem Oeffnen der Seite (Titelwechsel, Online-Fund)
    ly::Lyrics s = ly::readLrc("[00:01.00]eins\n[00:02.00]zwei\n");
    s.source = "lied.lrc";
    s.file = "C:/Musik/lied.lrc";
    MultiEffectVisualizer::setLyrics(s);
    MultiEffectVisualizer::setLyricsFetch(ly::Fetch::Found);
    wait(700);
    CHECK(status->text() == QStringLiteral("Lyrics loaded"));
    CHECK(source->text() == QStringLiteral("lied.lrc"));
    CHECK(bar->text() == QStringLiteral("synced"));
    CHECK(rows->text() == QStringLiteral("2"));
    CHECK(origin->text() == tick);
    CHECK(file->text() == QStringLiteral("lied.lrc"));
    CHECK(file->toolTip() == QStringLiteral("C:/Musik/lied.lrc"));
    CHECK(folder->isEnabled());

    // S88: Versatz nur dieses Titels — eigene Formularzeile, ohne Titel gesperrt,
    // folgt dem Titel und haelt eine Eingabe fest (QSettings/AppData abgeschottet)
    auto* offset = p.panel->findChild<QSpinBox*>(QStringLiteral("lyricsTrackOffset"));
    auto* assignButton = p.panel->findChild<QToolButton*>(QStringLiteral("lyricsAssignFile"));
    REQUIRE(offset != nullptr);
    REQUIRE(assignButton != nullptr);
    CHECK_FALSE(offset->isEnabled());  // Gegenprobe: es laeuft kein Titel
    CHECK_FALSE(assignButton->isEnabled());
    TrackInfo title;
    title.filePath = QStringLiteral("C:/Musik/lied.mp3");
    title.title = QStringLiteral("Lied S88 Versatz");
    title.artist = QStringLiteral("Wer");
    lumi::audio::setRunningTitle(title);
    MultiEffectVisualizer::setLyricsTitleOffset(250);  // wie beim Songwechsel
    wait(700);
    CHECK(offset->isEnabled());
    CHECK(assignButton->isEnabled());
    CHECK(offset->value() == 250);
    CHECK(lumi::audio::lyricsTitleOffsetMs(title) == 0);  // nachziehen schreibt nichts
    offset->setValue(-100);
    CHECK(MultiEffectVisualizer::lyricsTitleOffsetMs() == -100);
    CHECK(lumi::audio::lyricsTitleOffsetMs(title) == -100);
    snapshot(*offset->parentWidget(), "lyrics_editor_s88");  // der Editor, nicht das Panel
    offset->setValue(0);  // raeumt den Eintrag wieder ab
    CHECK(lumi::audio::lyricsTitleOffsetMs(title) == 0);
    lumi::audio::setRunningTitle(TrackInfo{});

    // aus dem Netz geholt: der Vermerk aus der Datei hat sein eigenes Feld
    s.origin = "LRCLIB id 7, fetched 2026-10-01";
    MultiEffectVisualizer::setLyrics(s);
    wait(700);
    CHECK(origin->text() == QStringLiteral("LRCLIB id 7, fetched 2026-10-01"));
    s.origin.clear();

    // eingebetteter, unsynchroner Text: keine Datei, kein Ordner zu oeffnen
    s = ly::readLrc("eins\nzwei\ndrei\n");
    s.source = "embedded";
    MultiEffectVisualizer::setLyrics(s);
    wait(700);
    CHECK(source->text() == QStringLiteral("embedded"));
    CHECK(bar->text() == QStringLiteral("not synced"));
    CHECK(rows->text() == QStringLiteral("3"));
    CHECK(file->text() == tick);
    CHECK_FALSE(folder->isEnabled());

    // ein vorhandener Text geht vor: der Stand eines Abrufs ueberschreibt ihn nicht
    MultiEffectVisualizer::setLyricsFetch(ly::Fetch::Loading);
    wait(700);
    CHECK(status->text() == QStringLiteral("Lyrics loaded"));

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::setLyricsFetch(ly::Fetch::Idle);
}

// S87 (Wunsch Patrik): die Playlist zeigt die Laenge je Titel
TEST_CASE("PaletteUi S87: playlist — duration as m:ss and from one hour on h:mm:ss")
{
    CHECK(PlaylistPanel::durationText(0).isEmpty());   // noch nicht gelesen / nicht lesbar
    CHECK(PlaylistPanel::durationText(-5).isEmpty());
    CHECK(PlaylistPanel::durationText(7000) == QStringLiteral("0:07"));
    CHECK(PlaylistPanel::durationText(187400) == QStringLiteral("3:07"));
    CHECK(PlaylistPanel::durationText(187600) == QStringLiteral("3:08"));  // gerundet
    CHECK(PlaylistPanel::durationText(3723000) == QStringLiteral("1:02:03"));
}

// S87 (Befund Patrik): bei schmaler Playlist stand die Dauer rechts ausserhalb
// des Sichtbaren, weil die Zeile so breit war wie der laengste Name. Die Zeile
// folgt jetzt der Breite der Liste — schmal wie breit.
TEST_CASE("PaletteUi S87: playlist — the row is as wide as the list and never wider")
{
    UiEnvironment env;
    ServiceContainer services;
    PlaylistPanel panel(services);
    auto* list = panel.findChild<QListWidget*>(QStringLiteral("playlistListe"));
    REQUIRE(list != nullptr);
    panel.show();  // baut die Liste aus dem Dienst neu auf — erst danach fuellen
    for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
    auto* item = new QListWidgetItem(
        QStringLiteral("ein sehr langer Dateiname, der in keine schmale Liste passt und "
                       "frueher die Zeile verbreitert hat.mp3"),
        list);
    item->setData(PlaylistPanel::kDurationRole, 187000);
    for (const int width : {180, 520})
    {
        CAPTURE(width);
        panel.resize(width, 300);
        for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
        const QRect row = list->visualItemRect(item);
        CHECK(row.width() > 0);
        CHECK(row.right() <= list->viewport()->width());  // rechter Rand sichtbar
        CHECK(row.width() >= list->viewport()->width() - 2);  // und sie fuellt die Breite
        CHECK_FALSE(list->horizontalScrollBar()->isVisible());
    }
}

// S87 (Befund Patrik): der Suchbegriff blieb nach Aus- und Einblenden im Feld
// stehen, gefiltert war aber nichts mehr — die Liste wird beim Einblenden neu
// gebaut und vergass dabei den Filter.
TEST_CASE("PaletteUi S87: playlist — the search filter survives the rebuild of the list")
{
    UiEnvironment env;
    AudioEnvironment audio;
    audio.playlist->addTrack(audio.file(QStringLiteral("alpha.mp3")));
    audio.playlist->addTrack(audio.file(QStringLiteral("beta.mp3")));
    PlaylistPanel panel(audio.services);
    panel.show();
    for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
    auto* list = panel.findChild<QListWidget*>(QStringLiteral("playlistListe"));
    auto* search = panel.findChild<QLineEdit*>();
    REQUIRE(list != nullptr);
    REQUIRE(search != nullptr);
    REQUIRE(list->count() == 2);
    const auto visible = [list] {
        QStringList names;
        for (int i = 0; i < list->count(); ++i)
            if (!list->item(i)->isHidden()) names << list->item(i)->text();
        return names;
    };

    search->setText(QStringLiteral("bet"));
    for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
    CHECK(visible() == QStringList{QStringLiteral("beta.mp3")});

    // aus- und wieder einblenden: Begriff UND Filter stehen noch
    panel.hide();
    for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
    panel.show();
    for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
    CHECK(search->text() == QStringLiteral("bet"));
    CHECK(visible() == QStringList{QStringLiteral("beta.mp3")});

    // die Playlist aendert sich (Liste wird neu gebaut): der Filter gilt weiter
    audio.playlist->addTrack(audio.file(QStringLiteral("gamma.mp3")));
    for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
    CHECK(list->count() == 3);
    CHECK(visible() == QStringList{QStringLiteral("beta.mp3")});
}

// S87 (Idee Patrik S86): Songtext nachsynchronisieren — mitklopfen,
// nachstellen, vorhoeren, speichern.
TEST_CASE("PaletteUi S87: Lyrics Sync — tap; shift; save as .lrc beside the source")
{
    UiEnvironment env;
    AudioEnvironment audio;
    namespace ly = lumi::multieffect::lyrics;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());

    // ein unsynchroner Text aus einer Datei, mit einer Leerzeile dazwischen
    const QString source = tmp.path() + "/Wer - Lied.txt";
    {
        QFile f(source);
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write("eins\nzwei\n\ndrei\n");
    }
    TrackInfo t;
    t.filePath = tmp.path() + "/lied.mp3";
    t.title = "Lied";
    t.artist = "Wer";
    t.durationMs = 200000;
    ly::Lyrics text = ly::readLrc("eins\nzwei\n\ndrei\n");
    text.file = source.toStdString();
    lumi::audio::setRunningTitle(t);
    MultiEffectVisualizer::setLyrics(text);
    MultiEffectVisualizer::notifyPlayState(false);

    LyricsSyncPanel panel(audio.services);
    panel.setUserFolder(tmp.path() + "/nutzer");
    panel.load(t, text);
    auto* list = panel.findChild<QTableWidget*>(QStringLiteral("lyricsSyncList"));
    auto* saving = panel.findChild<QPushButton*>(QStringLiteral("lyricsSyncSave"));
    auto* status = panel.findChild<QLabel*>(QStringLiteral("lyricsSyncStatus"));
    REQUIRE(list != nullptr);
    REQUIRE(saving != nullptr);
    REQUIRE(status != nullptr);
    REQUIRE(list->rowCount() == 4);
    CHECK(list->item(0, 0)->text().isEmpty());
    CHECK(list->item(0, 2)->text() == QStringLiteral("eins"));
    CHECK(list->alternatingRowColors());
    CHECK(list->cellWidget(0, 1) == nullptr);  // ohne Zeit kein Sprung-Knopf
    CHECK(panel.openLines() == 3);  // die Leerzeile zaehlt nicht
    CHECK(status->text().contains(QStringLiteral("3")));
    CHECK_FALSE(saving->isEnabled());
    CHECK(panel.targetPath() == tmp.path() + "/Wer - Lied.lrc");  // neben der Quelle

    // klopfen: Zeit an die markierte Zeile, weiter zur naechsten TEXTzeile
    CHECK(list->currentRow() == 0);
    REQUIRE(panel.tap(10000));
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:10.00"));
    CHECK(list->currentRow() == 1);
    REQUIRE(panel.tap(20000));
    CHECK(list->currentRow() == 3);  // die Leerzeile wird uebersprungen
    CHECK(panel.changed());
    CHECK_FALSE(saving->isEnabled());  // „drei" hat noch keine Zeit
    // Vorschau: der Knoten sieht schon die beiden geklopften Zeilen
    CHECK(MultiEffectVisualizer::lyrics().synced);
    CHECK(MultiEffectVisualizer::lyrics().rows.size() == 2);
    REQUIRE(panel.tap(30000));
    CHECK(panel.openLines() == 0);
    CHECK(saving->isEnabled());

    // nachstellen: eine Zeile, dann alles ab der zweiten
    list->selectRow(0);
    panel.shiftLines(-LyricsSyncPanel::kStepMs, false);
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:09.90"));
    list->selectRow(1);
    panel.shiftLines(500, true);
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:09.90"));  // davor: unberuehrt
    CHECK(list->item(1, 0)->text() == QStringLiteral("00:20.50"));
    CHECK(list->item(3, 0)->text() == QStringLiteral("00:30.50"));
    CHECK(list->item(2, 0)->text().isEmpty());  // Leerzeile bleibt ohne Zeit

    // Zeit von Hand (F2): gueltig wird uebernommen, Unlesbares verworfen
    list->item(3, 0)->setText(QStringLiteral("00:31.25"));
    CHECK(list->item(3, 0)->text() == QStringLiteral("00:31.25"));
    list->item(3, 0)->setText(QStringLiteral("quatsch"));
    CHECK(list->item(3, 0)->text() == QStringLiteral("00:31.25"));

    // Zeit loeschen macht die Zeile wieder offen — Speichern geht dann nicht
    list->selectRow(3);
    panel.deleteTime();
    CHECK(panel.openLines() == 1);
    CHECK_FALSE(panel.save());
    REQUIRE(panel.tap(31250));

    // vorhoeren: Doppelklick springt kurz vor die Zeile
    Q_EMIT list->cellDoubleClicked(1, 1);
    CHECK(audio.player->lastJump == 20500 - LyricsSyncPanel::kPreRollMs);
    // der Knopf der Zeile springt GENAU auf ihre Zeit; flach, damit die
    // (abwechselnde) Zeilenfarbe in seiner Zelle steht
    auto* jump = qobject_cast<QToolButton*>(list->cellWidget(1, 1));
    REQUIRE(jump != nullptr);
    CHECK(jump->autoRaise());
    jump->click();
    CHECK(audio.player->lastJump == 20500);
    CHECK(list->cellWidget(2, 1) == nullptr);  // die Leerzeile hat keine Zeit
    CHECK_FALSE(panel.jumpToRow(2, 0));

    // die Spielzeit steht als Text da
    CHECK(LyricsSyncPanel::playTimeText(83450, 225000) == QStringLiteral("1:23.4 / 3:45"));
    CHECK(LyricsSyncPanel::playTimeText(0, 0) == QStringLiteral("0:00.0"));
    REQUIRE(panel.findChild<QLabel*>(QStringLiteral("lyricsSyncTime")) != nullptr);
    REQUIRE(panel.findChild<QWidget*>(QStringLiteral("lyricsSyncWave")) != nullptr);
    panel.resize(460, 420);
    snapshot(panel, "lyrics_sync");

    // speichern: .lrc neben der .txt, die Suche findet ab jetzt die .lrc
    REQUIRE(panel.save());
    CHECK_FALSE(panel.changed());
    CHECK(QFile::exists(tmp.path() + "/Wer - Lied.lrc"));
    CHECK(QFile::exists(source));  // die .txt bleibt
    const ly::Lyrics found = lumi::audio::findLyrics(t, tmp.path());
    REQUIRE(found.synced);
    REQUIRE(found.rows.size() == 3);
    CHECK(found.rows[0].timeMs == 9900);
    CHECK(found.rows[1].timeMs == 20500);
    CHECK(found.rows[2].timeMs == 31250);
    CHECK(found.rows[2].text == "drei");
    CHECK(found.lengthMs == 200000);
    CHECK(list->rowCount() == 3);  // wie in der Datei: ohne die Leerzeile
    CHECK(MultiEffectVisualizer::lyrics().rows.size() == 3);

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    lumi::audio::setRunningTitle(TrackInfo{});
}

// S90 (LB5, Entscheid L6-3 a): Duett — die Stimme je Zeile im Panel setzen.
// Zuerst der Befund, der vorher nur aus dem Code gelesen war: eine Stimme, die
// der Text schon traegt, uebersteht Klopfen und Speichern.
TEST_CASE("PaletteUi S90: Lyrics Sync — set voices (duet); column Voice; save")
{
    UiEnvironment env;
    AudioEnvironment audio;
    namespace ly = lumi::multieffect::lyrics;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());

    const QString source = tmp.path() + "/Zwei - Duett.txt";
    {
        QFile f(source);
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write("eins\nv2: zwei\ndrei\n\nvier\n");
    }
    TrackInfo t;
    t.filePath = tmp.path() + "/duett.mp3";
    t.title = "Duett";
    t.artist = "Zwei";
    t.durationMs = 200000;
    // „v2:" gilt bis zur naechsten Marke: zwei, drei und vier singt Stimme 2
    ly::Lyrics text = ly::readLrc("eins\nv2: zwei\ndrei\n\nvier\n");
    text.file = source.toStdString();
    REQUIRE(text.rows.size() == 5);
    REQUIRE(text.rows[1].voice == ly::Voice::Two);
    lumi::audio::setRunningTitle(t);
    MultiEffectVisualizer::setLyrics(text);
    MultiEffectVisualizer::notifyPlayState(false);

    LyricsSyncPanel panel(audio.services);
    panel.setUserFolder(tmp.path() + "/nutzer");
    panel.load(t, text);
    auto* list = panel.findChild<QTableWidget*>(QStringLiteral("lyricsSyncList"));
    REQUIRE(list != nullptr);
    REQUIRE(list->columnCount() == 4);
    // Spalte Voice (logisch 3) steht VOR dem Text, der Text fuellt den Rest
    CHECK(list->horizontalHeaderItem(3)->text() == QStringLiteral("Voice"));
    CHECK(list->horizontalHeader()->visualIndex(3) < list->horizontalHeader()->visualIndex(2));
    CHECK(list->item(0, 3)->text().isEmpty());
    CHECK(list->item(1, 3)->text() == QStringLiteral("2"));
    CHECK(list->item(2, 3)->text() == QStringLiteral("2"));
    CHECK(list->item(3, 3)->text().isEmpty());  // Leerzeile: niemand singt

    // Stimme setzen: Knopf fuer mehrere markierte Zeilen, Taste in der Liste
    auto* both = panel.findChild<QPushButton*>(QStringLiteral("lyricsSyncVoiceBoth"));
    REQUIRE(both != nullptr);
    REQUIRE(panel.findChild<QPushButton*>(QStringLiteral("lyricsSyncVoice1")) != nullptr);
    REQUIRE(panel.findChild<QPushButton*>(QStringLiteral("lyricsSyncVoice2")) != nullptr);
    list->clearSelection();
    list->setSelectionMode(QAbstractItemView::MultiSelection);
    list->selectRow(2);
    list->selectRow(3);  // die Leerzeile ist mit markiert — sie bleibt ohne Stimme
    list->selectRow(4);
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    both->click();
    CHECK(list->item(2, 3)->text() == QStringLiteral("1+2"));
    CHECK(list->item(3, 3)->text().isEmpty());
    CHECK(list->item(4, 3)->text() == QStringLiteral("1+2"));
    CHECK(list->item(1, 3)->text() == QStringLiteral("2"));  // nicht markiert: unberuehrt
    CHECK(panel.changed());
    list->selectRow(4);
    QKeyEvent key(QEvent::KeyPress, Qt::Key_1, Qt::NoModifier, QStringLiteral("1"));
    QCoreApplication::sendEvent(list, &key);
    CHECK(list->item(4, 3)->text() == QStringLiteral("1"));
    // zuruecknehmen und wiederholen gilt auch fuer die Stimme
    REQUIRE(panel.undo());
    CHECK(list->item(4, 3)->text() == QStringLiteral("1+2"));
    REQUIRE(panel.repeat());
    CHECK(list->item(4, 3)->text() == QStringLiteral("1"));

    // klopfen aendert die Stimmen nicht
    list->selectRow(0);
    REQUIRE(panel.tap(10000));
    REQUIRE(panel.tap(20000));
    REQUIRE(panel.tap(30000));
    REQUIRE(panel.tap(40000));
    CHECK(panel.openLines() == 0);
    CHECK(list->item(1, 3)->text() == QStringLiteral("2"));
    CHECK(list->item(2, 3)->text() == QStringLiteral("1+2"));
    // die Vorschau am Knoten traegt die Stimmen; die Zeile ohne Marke zaehlt
    // in einem Duett als Stimme 1 (in der Datei gilt eine Marke bis zur naechsten)
    const ly::Lyrics preview = MultiEffectVisualizer::lyrics();
    REQUIRE(preview.rows.size() == 4);
    CHECK(preview.rows[0].voice == ly::Voice::One);
    CHECK(preview.rows[1].voice == ly::Voice::Two);
    CHECK(preview.rows[2].voice == ly::Voice::Both);
    CHECK(preview.rows[3].voice == ly::Voice::One);

    // speichern und wieder lesen: jede Zeile kommt mit ihrer Stimme zurueck
    REQUIRE(panel.save());
    const ly::Lyrics found = lumi::audio::findLyrics(t, tmp.path());
    REQUIRE(found.synced);
    REQUIRE(found.rows.size() == 4);
    CHECK(found.rows[0].voice == ly::Voice::One);
    CHECK(found.rows[0].text == "eins");
    CHECK(found.rows[1].voice == ly::Voice::Two);
    CHECK(found.rows[2].voice == ly::Voice::Both);
    CHECK(found.rows[3].voice == ly::Voice::One);
    CHECK(found.rows[3].text == "vier");
    CHECK(list->item(0, 3)->text() == QStringLiteral("1"));  // nach dem Speichern steht sie da

    // ein Text ganz ohne Stimmen bleibt ohne: keine Marken in der Datei
    const QString without = tmp.path() + "/Wer - Solo.txt";
    {
        QFile f(without);
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write("eins\nzwei\n");
    }
    TrackInfo s;
    s.filePath = tmp.path() + "/solo.mp3";
    s.title = "Solo";
    s.artist = "Wer";
    ly::Lyrics solo = ly::readLrc("eins\nzwei\n");
    solo.file = without.toStdString();
    lumi::audio::setRunningTitle(s);
    MultiEffectVisualizer::setLyrics(solo);
    panel.load(s, solo);
    list->selectRow(0);
    REQUIRE(panel.tap(1000));
    REQUIRE(panel.tap(2000));
    REQUIRE(panel.save());
    QFile file(tmp.path() + "/Wer - Solo.lrc");
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QByteArray content = file.readAll();
    CHECK_FALSE(content.contains("v1:"));
    CHECK(content.contains("]eins"));

    panel.resize(460, 460);
    snapshot(panel, "lyrics_sync_duett");
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    lumi::audio::setRunningTitle(TrackInfo{});
}

// S90 (LB5-2, Entscheide L6-1 a / L6-2 a): Wort-Zeiten klopfen. Schalter
// „Words", Streifen mit den Worten der markierten Zeile, Tap je Wort.
TEST_CASE("PaletteUi S90: Lyrics Sync — tap word times; strip; half-tapped lines")
{
    UiEnvironment env;
    AudioEnvironment audio;
    namespace ly = lumi::multieffect::lyrics;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());

    const QString source = tmp.path() + "/Wer - Worte.txt";
    {
        QFile f(source);
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write("eins zwei drei\nvier fuenf\n");
    }
    TrackInfo t;
    t.filePath = tmp.path() + "/worte.mp3";
    t.title = "Worte";
    t.artist = "Wer";
    t.durationMs = 200000;
    ly::Lyrics text = ly::readLrc("eins zwei drei\nvier fuenf\n");
    text.file = source.toStdString();
    lumi::audio::setRunningTitle(t);
    MultiEffectVisualizer::setLyrics(text);
    MultiEffectVisualizer::notifyPlayState(false);

    LyricsSyncPanel panel(audio.services);
    panel.setUserFolder(tmp.path() + "/nutzer");
    panel.load(t, text);
    panel.resize(460, 520);
    showWindow(panel);
    auto* list = panel.findChild<QTableWidget*>(QStringLiteral("lyricsSyncList"));
    auto* words = panel.findChild<QListWidget*>(QStringLiteral("lyricsSyncWords"));
    auto* switchControl = panel.findChild<QCheckBox*>(QStringLiteral("lyricsSyncWordMode"));
    auto* clearAction = panel.findChild<QPushButton*>(QStringLiteral("lyricsSyncClearWords"));
    auto* status = panel.findChild<QLabel*>(QStringLiteral("lyricsSyncStatus"));
    REQUIRE(list != nullptr);
    REQUIRE(words != nullptr);
    REQUIRE(switchControl != nullptr);
    REQUIRE(clearAction != nullptr);
    REQUIRE(status != nullptr);

    // aus: kein Streifen, Tap gilt der Zeile (wie bisher)
    CHECK_FALSE(panel.wordMode());
    CHECK_FALSE(words->isVisible());
    CHECK_FALSE(clearAction->isVisible());

    // an: der Streifen zeigt die Worte der markierten Zeile, das erste ist dran
    switchControl->setChecked(true);
    CHECK(panel.wordMode());
    CHECK(words->isVisible());
    CHECK(clearAction->isVisible());
    REQUIRE(words->count() == 3);
    CHECK(words->item(0)->text().startsWith(QStringLiteral("eins")));
    CHECK(words->item(2)->text().startsWith(QStringLiteral("drei")));
    CHECK(words->currentRow() == 0);
    CHECK(panel.selectedWord() == 0);

    // Tap: das erste Wort bekommt die Zeit — und die Zeile mit ihm
    REQUIRE(panel.tap(10000));
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:10.00"));
    CHECK(list->currentRow() == 0);  // die Zeile bleibt, das naechste Wort ist dran
    CHECK(panel.selectedWord() == 1);
    CHECK(words->item(0)->text().contains(QStringLiteral("00:10.00")));
    CHECK(panel.openWordLines() == 1);
    CHECK(status->text().contains(QStringLiteral("words still to tap")));
    // halb geklopft: die Vorschau am Knoten traegt die Zeile OHNE Wort-Zeiten (L6-2 a)
    REQUIRE(MultiEffectVisualizer::lyrics().rows.size() == 1);
    CHECK(MultiEffectVisualizer::lyrics().rows[0].words.empty());

    REQUIRE(panel.tap(11000));
    REQUIRE(panel.tap(12000));  // letztes Wort: weiter zur naechsten Zeile, ihr erstes Wort
    CHECK(list->currentRow() == 1);
    CHECK(panel.selectedWord() == 0);
    REQUIRE(words->count() == 2);
    CHECK(words->item(0)->text().startsWith(QStringLiteral("vier")));
    CHECK(panel.openWordLines() == 0);
    // die erste Zeile ist vollstaendig: die Vorschau traegt ihre Wort-Zeiten
    {
        const ly::Lyrics v = MultiEffectVisualizer::lyrics();
        REQUIRE(v.rows.size() == 1);
        REQUIRE(v.rows[0].words.size() == 3);
        CHECK(v.rows[0].words[0].timeMs == 10000);
        CHECK(v.rows[0].words[1].timeMs == 11000);
        CHECK(v.rows[0].words[2].timeMs == 12000);
        CHECK(v.rows[0].words[0].text + v.rows[0].words[1].text + v.rows[0].words[2].text ==
              "eins zwei drei");
    }

    // zweite Zeile nur zur Haelfte
    REQUIRE(panel.tap(20000));
    CHECK(list->item(1, 0)->text() == QStringLiteral("00:20.00"));
    CHECK(panel.openLines() == 0);      // jede Zeile hat eine Zeit …
    CHECK(panel.openWordLines() == 1);  // … aber eine hat ein offenes Wort

    // ein Wort neu klopfen: im Streifen waehlen
    list->selectRow(0);
    panel.selectWord(1);
    CHECK(words->currentRow() == 1);
    REQUIRE(panel.tap(11400));
    CHECK(words->item(1)->text().contains(QStringLiteral("00:11.40")));
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:10.00"));  // die Zeile bleibt
    // −100 ms gilt mit „Words" dem gewaehlten Wort
    panel.selectWord(1);
    panel.shiftLines(-LyricsSyncPanel::kStepMs, false);
    CHECK(words->item(1)->text().contains(QStringLiteral("00:11.30")));
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:10.00"));
    // das erste Wort verschieben nimmt die Zeile mit
    panel.selectWord(0);
    panel.shiftLines(LyricsSyncPanel::kStepMs, false);
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:10.10"));
    // Undo nimmt den Schritt zurueck
    REQUIRE(panel.undo());
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:10.00"));

    // „From here +" verschiebt Zeilen samt ihren Wort-Zeiten
    list->selectRow(0);
    panel.shiftLines(500, true);
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:10.50"));
    CHECK(list->item(1, 0)->text() == QStringLiteral("00:20.50"));
    CHECK(words->item(2)->text().contains(QStringLiteral("00:12.50")));

    // S91: die Statuszeile ist ganz zu sehen (sie bricht hier um), und die
    // Liste zeigt mindestens ihren Kopf und drei Zeilen — auch im knappen Panel
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();
    CHECK(status->text().contains(QStringLiteral("still to tap")));
    CHECK(status->heightForWidth(status->width()) > status->fontMetrics().lineSpacing());
    CHECK(status->height() >= status->heightForWidth(status->width()));
    CHECK(status->geometry().bottom() <= panel.rect().bottom());
    CHECK(list->height() >= 3 * list->verticalHeader()->defaultSectionSize());
    snapshot(panel, "lyrics_sync_worte");

    // speichern: die vollstaendige Zeile mit Wort-Zeiten, die halbe als gewoehnliche Zeile
    REQUIRE(panel.save());
    const ly::Lyrics found = lumi::audio::findLyrics(t, tmp.path());
    REQUIRE(found.synced);
    REQUIRE(found.rows.size() == 2);
    REQUIRE(found.rows[0].words.size() == 3);
    CHECK(found.rows[0].timeMs == 10500);
    CHECK(found.rows[0].words[1].timeMs == 11800);
    CHECK(found.rows[0].words[2].timeMs == 12500);
    CHECK(found.rows[0].text == "eins zwei drei");
    CHECK(found.rows[1].words.empty());
    CHECK(found.rows[1].timeMs == 20500);
    CHECK(found.rows[1].text == "vier fuenf");
    CHECK(panel.openWordLines() == 0);  // nach dem Speichern: wie in der Datei

    // „Clear words": die Wort-Zeiten gehen, die Zeit der Zeile bleibt
    list->selectRow(0);
    REQUIRE(words->count() == 3);
    CHECK(words->item(1)->text().contains(QStringLiteral("00:11.80")));
    clearAction->click();
    CHECK(words->item(1)->text().contains(QString::fromUtf8("—")));
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:10.50"));
    CHECK(panel.changed());

    // ohne „Words" gilt Tap wieder der Zeile; vorhandene Wort-Zeiten gehen mit ihr
    REQUIRE(panel.undo());  // Wort-Zeiten wieder da
    switchControl->setChecked(false);
    CHECK_FALSE(words->isVisible());
    list->selectRow(0);
    REQUIRE(panel.tap(9500));
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:09.50"));
    CHECK(list->currentRow() == 1);
    {
        const ly::Lyrics v = MultiEffectVisualizer::lyrics();
        REQUIRE(v.rows[0].words.size() == 3);
        CHECK(v.rows[0].words[0].timeMs == 9500);
        CHECK(v.rows[0].words[2].timeMs == 11500);  // um dieselbe Sekunde mitgegangen
    }

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    lumi::audio::setRunningTitle(TrackInfo{});
}

// S92 (Sichttest-Befund H1): Enter und T klopften nur, solange die ZEILENLISTE
// den Fokus hatte — nach einem Klick in den Wort-Streifen, auf „Words" oder
// einen Knopf gingen sie ins Leere. Jetzt gelten sie im ganzen Panel, ausser
// in Eingabefeldern.
TEST_CASE("PaletteUi S92: Lyrics Sync — Enter and T tap in the whole panel but not in input fields")
{
    UiEnvironment env;
    AudioEnvironment audio;
    namespace ly = lumi::multieffect::lyrics;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());

    TrackInfo t;
    t.filePath = tmp.path() + "/tasten.mp3";
    t.title = "Tasten";
    t.durationMs = 200000;
    const ly::Lyrics text = ly::readLrc("eins zwei drei\nvier fuenf\n");
    lumi::audio::setRunningTitle(t);
    MultiEffectVisualizer::setLyrics(text);
    MultiEffectVisualizer::notifyPlayState(false);

    LyricsSyncPanel panel(audio.services);
    panel.setUserFolder(tmp.path() + "/nutzer");
    panel.load(t, text);
    panel.resize(460, 520);
    showWindow(panel);
    auto* list = panel.findChild<QTableWidget*>(QStringLiteral("lyricsSyncList"));
    auto* words = panel.findChild<QListWidget*>(QStringLiteral("lyricsSyncWords"));
    auto* switchControl = panel.findChild<QCheckBox*>(QStringLiteral("lyricsSyncWordMode"));
    auto* offset = panel.findChild<QSpinBox*>(QStringLiteral("lyricsSyncTrackOffset"));
    auto* tempo = panel.findChild<QSlider*>(QStringLiteral("lyricsSyncSpeed"));
    REQUIRE(list != nullptr);
    REQUIRE(words != nullptr);
    REQUIRE(switchControl != nullptr);
    REQUIRE(offset != nullptr);
    REQUIRE(tempo != nullptr);
    switchControl->setChecked(true);
    REQUIRE(words->count() == 3);
    const QString open = QString::fromUtf8("—");
    REQUIRE(words->item(0)->text().contains(open));

    // Gegenprobe zuerst: im Eingabefeld (Track offset) klopft keine Taste
    pressKey(offset, Qt::Key_T);
    pressKey(offset, Qt::Key_Return);
    CHECK(words->item(0)->text().contains(open));
    CHECK(panel.selectedWord() == 0);

    // im Wort-Streifen: Enter gibt dem ersten Wort die Zeit, das zweite ist dran
    pressKey(words, Qt::Key_Return);
    CHECK_FALSE(words->item(0)->text().contains(open));
    CHECK(panel.selectedWord() == 1);
    // auf dem Schalter „Words": T
    pressKey(switchControl, Qt::Key_T);
    CHECK_FALSE(words->item(1)->text().contains(open));
    CHECK(panel.selectedWord() == 2);
    // auf dem Schieber Speed: Enter des Ziffernblocks — letztes Wort, weiter zur naechsten Zeile
    pressKey(tempo, Qt::Key_Enter);
    CHECK(list->currentRow() == 1);
    REQUIRE(words->count() == 2);
    // in der Liste wie bisher
    pressKey(list, Qt::Key_T);
    CHECK_FALSE(words->item(0)->text().contains(open));
    CHECK(panel.selectedWord() == 1);

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    lumi::audio::setRunningTitle(TrackInfo{});
}

// S92 (Wuensche Patrik nach dem Sichttest): Vorlauf des Doppelklicks
// einstellbar, Sprungleiste ueber den ganzen Titel, Kontextmenue je Zeile.
TEST_CASE("PaletteUi S92: Lyrics Sync — Pre-roll; jump bar; context menu depending on the line")
{
    UiEnvironment env;
    AudioEnvironment audio;
    namespace ly = lumi::multieffect::lyrics;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());

    TrackInfo t;
    t.filePath = tmp.path() + "/menue.mp3";
    t.title = "Menue";
    t.durationMs = 200000;
    const ly::Lyrics text = ly::readLrc("eins zwei\nzwei\n\ndrei\n");
    lumi::audio::setRunningTitle(t);
    MultiEffectVisualizer::setLyrics(text);
    MultiEffectVisualizer::notifyPlayState(false);

    const auto has = [](const QMenu& m, const char* name) {
        return m.findChild<QAction*>(QLatin1String(name)) != nullptr;
    };
    const auto solve = [](const QMenu& m, const char* name) {
        QAction* a = m.findChild<QAction*>(QLatin1String(name));
        REQUIRE(a != nullptr);
        a->trigger();
    };

    {
        LyricsSyncPanel panel(audio.services);
        panel.setUserFolder(tmp.path() + "/nutzer");
        panel.load(t, text);
        panel.resize(460, 560);
        auto* list = panel.findChild<QTableWidget*>(QStringLiteral("lyricsSyncList"));
        auto* preRoll = panel.findChild<QDoubleSpinBox*>(QStringLiteral("lyricsSyncPreroll"));
        auto* bar = panel.findChild<QSlider*>(QStringLiteral("lyricsSyncSeek"));
        REQUIRE(list != nullptr);
        REQUIRE(preRoll != nullptr);
        REQUIRE(bar != nullptr);
        REQUIRE(panel.tap(10000));
        REQUIRE(panel.tap(20000));  // „drei" (Reihe 3) bleibt ohne Zeit

        // --- Vorlauf: Vorgabe 1,5 s, einstellbar, gilt fuer den Doppelklick ---
        CHECK(panel.preRollMs() == LyricsSyncPanel::kPreRollMs);
        CHECK(preRoll->value() == doctest::Approx(1.5));
        preRoll->setValue(3.0);
        CHECK(panel.preRollMs() == 3000);
        Q_EMIT list->cellDoubleClicked(1, 2);
        CHECK(audio.player->lastJump == 20000 - 3000);
        panel.setPreRollMs(99999);  // nie ueber 10 s
        CHECK(panel.preRollMs() == LyricsSyncPanel::kPreRollMaxMs);
        panel.setPreRollMs(3000);
        CHECK(preRoll->value() == doctest::Approx(3.0));

        // --- Kontextmenue: Zeile MIT Zeit ---
        list->selectRow(1);
        {
            QMenu menu;
            panel.fillLineMenu(menu, 1);
            CHECK(has(menu, "lyricsSyncMenuJump"));
            CHECK(has(menu, "lyricsSyncMenuJumpBefore"));
            CHECK_FALSE(has(menu, "lyricsSyncMenuJumpPrev"));
            CHECK(has(menu, "lyricsSyncMenuTap"));
            CHECK(has(menu, "lyricsSyncMenuMinus"));
            CHECK(has(menu, "lyricsSyncMenuClear"));
            CHECK_FALSE(has(menu, "lyricsSyncMenuClearWords"));  // keine Wort-Zeiten
            CHECK(has(menu, "lyricsSyncMenuVoice1"));
            CHECK(has(menu, "lyricsSyncMenuUndo"));  // es wurde geklopft
            CHECK_FALSE(has(menu, "lyricsSyncMenuRedo"));
            CHECK(menu.findChild<QAction*>(QStringLiteral("lyricsSyncMenuJumpBefore"))
                      ->text()
                      .contains(QStringLiteral("3 s")));
            solve(menu, "lyricsSyncMenuJump");
            CHECK(audio.player->lastJump == 20000);
            solve(menu, "lyricsSyncMenuJumpBefore");
            CHECK(audio.player->lastJump == 17000);
            solve(menu, "lyricsSyncMenuPlus");
            CHECK(list->item(1, 0)->text() == QStringLiteral("00:20.10"));
            solve(menu, "lyricsSyncMenuVoice2");
            CHECK(list->item(1, 3)->text() == QStringLiteral("2"));
        }
        REQUIRE(panel.undo());  // Stimme
        REQUIRE(panel.undo());  // +100 ms

        // --- Zeile OHNE Zeit: kein Sprung auf sie, aber zur letzten mit Zeit davor ---
        list->selectRow(3);
        {
            QMenu menu;
            panel.fillLineMenu(menu, 3);
            CHECK_FALSE(has(menu, "lyricsSyncMenuJump"));
            CHECK_FALSE(has(menu, "lyricsSyncMenuJumpBefore"));
            CHECK(has(menu, "lyricsSyncMenuJumpPrev"));
            CHECK(has(menu, "lyricsSyncMenuTap"));
            CHECK_FALSE(has(menu, "lyricsSyncMenuMinus"));
            CHECK_FALSE(has(menu, "lyricsSyncMenuClear"));
            CHECK(has(menu, "lyricsSyncMenuRedo"));
            audio.player->lastJump = -1;
            solve(menu, "lyricsSyncMenuJumpPrev");
            CHECK(audio.player->lastJump == 20000 - 3000);
        }
        // --- Leerzeile: weder Tap noch Stimme ---
        list->selectRow(2);
        {
            QMenu menu;
            panel.fillLineMenu(menu, 2);
            CHECK_FALSE(has(menu, "lyricsSyncMenuTap"));
            CHECK_FALSE(has(menu, "lyricsSyncMenuVoice1"));
            CHECK(has(menu, "lyricsSyncMenuJumpPrev"));
        }
        // --- freie Flaeche: nur das Allgemeine; Pre-roll 0 nimmt „davor" heraus ---
        {
            QMenu menu;
            panel.fillLineMenu(menu, -1);
            CHECK_FALSE(has(menu, "lyricsSyncMenuTap"));
            CHECK_FALSE(has(menu, "lyricsSyncMenuJumpPrev"));
            CHECK(has(menu, "lyricsSyncMenuWords"));
            CHECK(has(menu, "lyricsSyncMenuFollow"));
            const QList<QAction*> values =
                menu.findChildren<QAction*>(QStringLiteral("lyricsSyncMenuPrerollValue"));
            REQUIRE(values.size() == 7);
            int checkBox = 0;
            for (QAction* a : values)
                if (a->isChecked()) ++checkBox;
            CHECK(checkBox == 1);  // 3 s
            values.first()->trigger();  // 0 s
            CHECK(panel.preRollMs() == 0);
            CHECK(preRoll->value() == doctest::Approx(0.0));
            solve(menu, "lyricsSyncMenuWords");
            CHECK(panel.wordMode());
        }
        list->selectRow(1);
        {
            QMenu menu;
            panel.fillLineMenu(menu, 1);
            CHECK(has(menu, "lyricsSyncMenuJump"));
            CHECK_FALSE(has(menu, "lyricsSyncMenuJumpBefore"));
        }
        panel.setPreRollMs(2000);

        // --- Wort-Modus: der Tap-Eintrag nennt das Wort; Menue des Streifens ---
        list->selectRow(0);
        {
            QMenu menu;
            panel.fillLineMenu(menu, 0);
            CHECK(menu.findChild<QAction*>(QStringLiteral("lyricsSyncMenuTap"))->text() ==
                  QStringLiteral("Tap word: eins"));
        }
        {
            QMenu menu;
            panel.fillWordMenu(menu, 1);  // „zwei": noch ohne Zeit
            CHECK_FALSE(has(menu, "lyricsSyncMenuWordJump"));
            CHECK(has(menu, "lyricsSyncMenuWordTap"));
            CHECK_FALSE(has(menu, "lyricsSyncMenuWordMinus"));
            CHECK_FALSE(has(menu, "lyricsSyncMenuWordClear"));
        }
        panel.selectWord(0);
        REQUIRE(panel.tap(10000));
        REQUIRE(panel.tap(10800));  // „zwei"
        list->selectRow(0);
        {
            QMenu menu;
            panel.fillWordMenu(menu, 1);
            CHECK(has(menu, "lyricsSyncMenuWordJump"));
            CHECK(has(menu, "lyricsSyncMenuWordJumpBefore"));
            CHECK(has(menu, "lyricsSyncMenuWordClear"));
            solve(menu, "lyricsSyncMenuWordJump");
            CHECK(audio.player->lastJump == 10800);
            solve(menu, "lyricsSyncMenuWordJumpBefore");
            CHECK(audio.player->lastJump == 8800);
            solve(menu, "lyricsSyncMenuWordPlus");
            auto* words = panel.findChild<QListWidget*>(QStringLiteral("lyricsSyncWords"));
            REQUIRE(words != nullptr);
            CHECK(words->item(1)->text().contains(QStringLiteral("00:10.90")));
        }
        {
            QMenu menu;
            panel.fillLineMenu(menu, 0);
            CHECK(has(menu, "lyricsSyncMenuClearWords"));  // jetzt gibt es Wort-Zeiten
        }

        // --- Sprungleiste: laeuft stumm mit, springt nur auf den Benutzer ---
        audio.player->lastJump = -1;
        showWindow(panel);
        {
            QEventLoop wait;
            QTimer::singleShot(200, &wait, &QEventLoop::quit);
            wait.exec();
        }
        CHECK(bar->isEnabled());
        CHECK(bar->maximum() == 200000);
        CHECK(audio.player->lastJump == -1);  // Mitlaufen ist kein Sprung
        bar->setValue(42000);
        CHECK(audio.player->lastJump == 42000);
        // Klick in die Rille: dorthin, nicht einen Seitenschritt weit
        {
            const QPointF place(bar->width() * 0.75, bar->height() / 2.0);
            QMouseEvent pressure(QEvent::MouseButtonPress, place, bar->mapToGlobal(place),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(bar, &pressure);
            QMouseEvent los(QEvent::MouseButtonRelease, place, bar->mapToGlobal(place),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(bar, &los);
        }
        CHECK(audio.player->lastJump > 140000);
        CHECK(audio.player->lastJump < 160000);
        snapshot(panel, "lyrics_sync_s92");
    }

    // der Vorlauf ist gemerkt: ein neues Panel traegt ihn
    {
        LyricsSyncPanel second(audio.services);
        CHECK(second.preRollMs() == 2000);
    }

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    lumi::audio::setRunningTitle(TrackInfo{});
}

// S88 (Wunsch Patrik): „Resume playback" — waehrend des Abspielens beendet,
// beim naechsten Start genau dort weiter. Geprueft am Ablauf mit einer
// Player-Attrappe; QSettings sind abgeschottet (UiUmgebung).
namespace
{
class DummyResumePlayer : public DummyPlayer
{
public:
    IPlaylist* list = nullptr;
    TrackInfo title;
    bool playingNow = false;
    int position = 0;
    int index = -1;
    QString loaded;      ///< was `load` bekam
    int startCount = 0;    ///< wie oft `play` lief

    bool load(const QString& path) override
    {
        loaded = path;
        return true;
    }
    void play() override { ++startCount; }
    [[nodiscard]] bool isPlaying() const override { return playingNow; }
    [[nodiscard]] int positionMs() const override { return position; }
    [[nodiscard]] TrackInfo currentTrack() const override { return title; }
    [[nodiscard]] bool hasTrack() const override { return !title.filePath.isEmpty(); }
    [[nodiscard]] IPlaylist* playlist() const override { return list; }
    [[nodiscard]] int playlistIndex() const override { return index; }
};
}  // namespace

TEST_CASE("PaletteUi S88: Resume playback — status on quitting; resuming at the start")
{
    UiEnvironment env;
    AudioEnvironment audio;
    using namespace lumi::audio;
    const QString a = audio.file(QStringLiteral("a.mp3"));
    const QString b = audio.file(QStringLiteral("b.mp3"));
    const QString c = audio.file(QStringLiteral("c.mp3"));
    audio.playlist->addTrack(a);
    audio.playlist->addTrack(b);

    // Vorgabe aus; der Schalter haelt
    CHECK_FALSE(resumeOn());
    setResume(true);
    CHECK(resumeOn());

    // --- beim Beenden: Titel b lief bei 83 s
    DummyResumePlayer old;
    old.list = audio.playlist;
    old.title.filePath = b;
    old.playingNow = true;
    old.position = 83000;
    old.index = 1;
    saveResume(statusAtQuit(old));
    const ResumeStatus status = loadResume();
    CHECK(status.file == b);
    CHECK(status.index == 1);
    CHECK(status.positionMs == 83000);
    CHECK(status.wasRunning);

    // --- beim Start: derselbe Eintrag der Playlist, dann der Sprung
    DummyResumePlayer fresh;
    fresh.list = audio.playlist;
    REQUIRE(resumePlayback(fresh, status));
    CHECK(fresh.played == QList<int>{1});
    CHECK(fresh.lastJump == 83000);
    CHECK(fresh.loaded.isEmpty());  // ueber die Playlist, nicht direkt geladen

    // die Liste hat sich geaendert (b steht jetzt vorn): die Datei wird gesucht
    audio.playlist->clear();
    audio.playlist->addTrack(b);
    audio.playlist->addTrack(a);
    DummyResumePlayer shifted;
    shifted.list = audio.playlist;
    REQUIRE(resumePlayback(shifted, status));
    CHECK(shifted.played == QList<int>{0});

    // der Titel steht nicht in der Playlist: direkt laden und spielen
    ResumeStatus foreign = status;
    foreign.file = c;
    DummyResumePlayer direct;
    direct.list = audio.playlist;
    REQUIRE(resumePlayback(direct, foreign));
    CHECK(direct.played.isEmpty());
    CHECK(direct.loaded == c);
    CHECK(direct.startCount == 1);
    CHECK(direct.lastJump == 83000);

    // Gegenproben: pausiert/gestoppt beendet, Datei weg, kein Titel -> es bleibt still
    old.playingNow = false;
    saveResume(statusAtQuit(old));
    DummyResumePlayer still;
    still.list = audio.playlist;
    CHECK_FALSE(resumePlayback(still, loadResume()));
    CHECK(still.played.isEmpty());
    CHECK(still.startCount == 0);
    ResumeStatus path = status;
    path.file = audio.dir.filePath(QStringLiteral("gibt es nicht.mp3"));
    CHECK_FALSE(resumePlayback(still, path));
    DummyResumePlayer empty;  // kein Titel geladen
    saveResume(statusAtQuit(empty));
    CHECK(loadResume().file.isEmpty());
    CHECK_FALSE(loadResume().wasRunning);

    // der Schalter im Player-Panel schreibt dieselbe Einstellung
    PlayerPanel panel(audio.services);
    auto* button = panel.findChild<QPushButton*>(QStringLiteral("playerResume"));
    REQUIRE(button != nullptr);
    CHECK(button->isCheckable());
    CHECK(button->isChecked());  // oben eingeschaltet
    button->click();
    CHECK_FALSE(resumeOn());
    button->click();
    CHECK(resumeOn());
}

// S88 (Entscheid Patrik): `.lvfx2` (Preset-Stapel) traegt ein eigenes Icon —
// im Effect Browser auf einen Blick von einem Einzel-Preset zu unterscheiden.
TEST_CASE("PaletteUi S88: .lvfx2 has its own icon and .lvfx keeps that of the family")
{
    UiEnvironment env;
    using lumi::ui::PresetIconKind;
    using lumi::ui::presetTypeIcon;
    using lumi::ui::presetTypeIconForSuffix;
    REQUIRE_FALSE(lumi::ui::presetIconDir().isEmpty());
    // Die Icons selbst sind prozessweite Statics — in diesem Testlauf womoeglich
    // angelegt, bevor es eine QGuiApplication gab (dann leer). Geprueft wird
    // deshalb die ZUORDNUNG (welches Objekt) und die Dateien dahinter.
    const QIcon* single = &presetTypeIconForSuffix(QStringLiteral("lvfx"));
    const QIcon* stack = &presetTypeIconForSuffix(QStringLiteral("LVFX2"));  // Schreibweise egal
    CHECK(stack != single);
    CHECK(single == &presetTypeIcon(PresetIconKind::Native));
    CHECK(stack == &presetTypeIcon(PresetIconKind::NativeStack));
    // die anderen Formate bleiben, was sie waren
    CHECK(&presetTypeIconForSuffix(QStringLiteral("milk")) ==
          &presetTypeIcon(PresetIconKind::MilkDrop));
    CHECK(&presetTypeIconForSuffix(QStringLiteral("avs")) == &presetTypeIcon(PresetIconKind::Avs));

    // die Datei liegt da, ist ein ICO und eine andere als das Einzel-Icon. (Das
    // Bild selbst laesst sich hier nicht pruefen: in diesem Testlauf liefert
    // QIcon(<.ico>).pixmap() ein leeres Bild, Ursache nicht geklaert — ausserhalb
    // liest Qt die Datei, geprueft mit QImageReader am 2026-10-02.)
    const QString folder = lumi::ui::presetIconDir();
    const auto bytes = [&folder](const char* name) {
        QFile f(folder + QLatin1Char('/') + QLatin1String(name));
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const QByteArray stackFile = bytes("lumiviz_lvfx2.ico");
    const QByteArray singleFile = bytes("lumiviz.ico");
    REQUIRE(stackFile.size() > 1000);
    REQUIRE(singleFile.size() > 1000);
    CHECK(stackFile.startsWith(QByteArray::fromHex("00000100")));  // ICO-Kopf
    CHECK(stackFile != singleFile);
}

// S88: Lyrics Sync kannte kein Rueckgaengig — ein verklopfter Einsatz liess
// sich nur von Hand richten.
TEST_CASE("PaletteUi S88: Lyrics Sync — Undo and Redo for every step on the times")
{
    UiEnvironment env;
    AudioEnvironment audio;
    namespace ly = lumi::multieffect::lyrics;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    TrackInfo t;
    t.filePath = tmp.path() + "/lied.mp3";
    t.title = "Lied";
    t.artist = "Wer";
    const ly::Lyrics text = ly::readLrc("eins\nzwei\ndrei\n");
    lumi::audio::setRunningTitle(t);
    MultiEffectVisualizer::setLyrics(text);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    MultiEffectVisualizer::notifyPlayState(false);

    LyricsSyncPanel panel(audio.services);
    panel.setUserFolder(tmp.path() + "/nutzer");
    panel.load(t, text);
    auto* list = panel.findChild<QTableWidget*>(QStringLiteral("lyricsSyncList"));
    auto* undo = panel.findChild<QPushButton*>(QStringLiteral("lyricsSyncUndo"));
    auto* redo = panel.findChild<QPushButton*>(QStringLiteral("lyricsSyncRedo"));
    REQUIRE(list != nullptr);
    REQUIRE(undo != nullptr);
    REQUIRE(redo != nullptr);
    const auto time = [list](int r) { return list->item(r, 0)->text(); };

    // Gegenprobe: frisch geladen gibt es nichts zurueckzunehmen
    CHECK_FALSE(undo->isEnabled());
    CHECK_FALSE(redo->isEnabled());
    CHECK_FALSE(panel.undo());
    CHECK_FALSE(panel.repeat());

    // drei Schritte: klopfen, klopfen, die erste Zeile verschieben
    REQUIRE(panel.tap(10000));
    REQUIRE(panel.tap(20000));
    list->selectRow(0);
    panel.shiftLines(300, false);
    CHECK(time(0) == QStringLiteral("00:10.30"));
    CHECK(time(1) == QStringLiteral("00:20.00"));
    CHECK(undo->isEnabled());
    CHECK_FALSE(redo->isEnabled());

    // zurueck in umgekehrter Reihenfolge; die Markierung steht wieder dort,
    // wo der Schritt begann — der Einsatz laesst sich gleich neu klopfen
    undo->click();
    CHECK(time(0) == QStringLiteral("00:10.00"));
    CHECK(redo->isEnabled());
    REQUIRE(panel.undo());
    CHECK(time(1).isEmpty());
    CHECK(list->currentRow() == 1);
    CHECK(MultiEffectVisualizer::lyrics().rows.size() == 1);  // das Bild folgt
    REQUIRE(panel.undo());
    CHECK(time(0).isEmpty());
    CHECK(list->currentRow() == 0);
    CHECK_FALSE(panel.changed());  // wieder der geladene Stand
    CHECK_FALSE(undo->isEnabled());
    // ohne jede Zeit zeigt der Knoten wieder den Text, wie er geladen wurde
    CHECK_FALSE(MultiEffectVisualizer::lyrics().synced);
    CHECK(MultiEffectVisualizer::lyrics().rows.size() == 3);

    // wieder vor: alle drei Schritte
    REQUIRE(panel.repeat());
    redo->click();
    REQUIRE(panel.repeat());
    CHECK(time(0) == QStringLiteral("00:10.30"));
    CHECK(time(1) == QStringLiteral("00:20.00"));
    CHECK(panel.changed());
    CHECK_FALSE(redo->isEnabled());

    // ein neuer Schritt nach dem Zuruecknehmen verwirft das Wiederholbare
    REQUIRE(panel.undo());
    list->selectRow(1);
    panel.deleteTime();
    CHECK(time(1).isEmpty());
    CHECK_FALSE(redo->isEnabled());
    REQUIRE(panel.undo());
    CHECK(time(1) == QStringLiteral("00:20.00"));

    // Zeit von Hand zaehlt als Schritt; ein Schritt, der nichts aendert, nicht
    list->item(1, 0)->setText(QStringLiteral("00:21.50"));
    REQUIRE(panel.undo());
    CHECK(time(1) == QStringLiteral("00:20.00"));
    list->selectRow(2);  // „drei" hat keine Zeit: Verschieben aendert nichts
    panel.shiftLines(100, false);
    REQUIRE(panel.repeat());  // das Wiederholbare ist noch da
    CHECK(time(1) == QStringLiteral("00:21.50"));

    // Ctrl+Z / Ctrl+Y in der Liste
    QKeyEvent z(QEvent::KeyPress, Qt::Key_Z, Qt::ControlModifier);
    QCoreApplication::sendEvent(list, &z);
    CHECK(time(1) == QStringLiteral("00:20.00"));
    QKeyEvent y(QEvent::KeyPress, Qt::Key_Y, Qt::ControlModifier);
    QCoreApplication::sendEvent(list, &y);
    CHECK(time(1) == QStringLiteral("00:21.50"));

    // Speichern und Laden leeren die Geschichte
    REQUIRE(panel.tap(30000));
    REQUIRE(panel.save());
    CHECK_FALSE(undo->isEnabled());
    CHECK_FALSE(panel.undo());
    REQUIRE(panel.tap(5000));
    CHECK(undo->isEnabled());
    panel.load(t, text);
    CHECK_FALSE(undo->isEnabled());

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    lumi::audio::setRunningTitle(TrackInfo{});
}

// S88 (Entscheid Patrik a): der Versatz nur dieses Titels — im Panel
// einstellbar, sofort am Knoten, festgehalten in offsets.json; Spruenge und
// Klopfen rechnen ihn ein, die Zeiten der Zeilen bleiben, wie sie sind.
TEST_CASE("PaletteUi S88: Lyrics Sync — the offset per title takes effect at once and is recorded")
{
    UiEnvironment env;
    AudioEnvironment audio;
    namespace ly = lumi::multieffect::lyrics;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString users = tmp.path() + "/nutzer";
    TrackInfo t;
    t.filePath = tmp.path() + "/lied.mp3";
    t.title = "Lied";
    t.artist = "Wer";
    t.durationMs = 200000;
    const ly::Lyrics text = ly::readLrc("[00:10.00]eins\n[00:20.00]zwei\n");
    lumi::audio::setRunningTitle(t);
    MultiEffectVisualizer::setLyrics(text);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    MultiEffectVisualizer::notifyPlayState(false);

    LyricsSyncPanel panel(audio.services);
    panel.setUserFolder(users);
    panel.load(t, text);
    auto* field = panel.findChild<QSpinBox*>(QStringLiteral("lyricsSyncTrackOffset"));
    auto* list = panel.findChild<QTableWidget*>(QStringLiteral("lyricsSyncList"));
    REQUIRE(field != nullptr);
    REQUIRE(list != nullptr);
    CHECK(field->isEnabled());
    CHECK(field->value() == 0);

    // Gegenprobe: ohne Versatz springt der Knopf genau auf die Zeit der Zeile
    REQUIRE(panel.jumpToRow(1, 0));
    CHECK(audio.player->lastJump == 20000);

    // ueber das Feld: sofort am Knoten, in der Ablage, und der Sprung folgt
    field->setValue(500);  // Text 500 ms frueher
    CHECK(MultiEffectVisualizer::lyricsTitleOffsetMs() == 500);
    CHECK(lumi::audio::lyricsTitleOffsetMs(t, users) == 500);
    REQUIRE(panel.jumpToRow(1, 0));
    CHECK(audio.player->lastJump == 19500);
    // die Zeiten der Zeilen bleiben, nichts gilt als ungespeichert
    CHECK(list->item(1, 0)->text() == QStringLiteral("00:20.00"));
    CHECK_FALSE(panel.changed());
    // klopfen bei 30 s: die Zeile bekommt die Zeit, zu der der Knoten sie zeigt
    list->selectRow(0);
    REQUIRE(panel.tap(30000));
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:30.50"));

    // ein neu geladenes Panel liest den Versatz aus der Ablage
    LyricsSyncPanel second(audio.services);
    second.setUserFolder(users);
    second.load(t, text);
    CHECK(second.findChild<QSpinBox*>(QStringLiteral("lyricsSyncTrackOffset"))->value() == 500);

    // laeuft inzwischen ein anderer Titel, bleibt dessen Versatz am Knoten unberuehrt
    TrackInfo other = t;
    other.filePath = tmp.path() + "/anderes.mp3";
    other.title = "Anderes";
    lumi::audio::setRunningTitle(other);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    panel.setTitleOffset(-200);
    CHECK(MultiEffectVisualizer::lyricsTitleOffsetMs() == 0);
    CHECK(lumi::audio::lyricsTitleOffsetMs(t, users) == -200);
    CHECK(lumi::audio::lyricsTitleOffsetMs(other, users) == 0);

    // ohne Titel ist das Feld gesperrt
    LyricsSyncPanel empty(audio.services);
    CHECK_FALSE(empty.findChild<QSpinBox*>(QStringLiteral("lyricsSyncTrackOffset"))->isEnabled());

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    lumi::audio::setRunningTitle(TrackInfo{});
}

// S91 (LB5-3, Entscheid L6-4 a): langsamer abspielen. Der Player meldet die
// Position nur einige Male je Sekunde; dazwischen zaehlt die Wanduhr weiter.
// Bei halbem Tempo darf sie nur halb so schnell zaehlen — sonst sitzt jeder
// Tap bis zu einer Meldung weit daneben.
TEST_CASE("PaletteUi S91: the playback position is computed with the tempo between two reports")
{
    using M = MultiEffectVisualizer;
    M::debugSetWallClockMs(1000000);
    M::notifyPlayTempo(1.0);
    M::notifyPlayState(true);
    M::notifyPlayPosition(10000);

    // Gegenprobe: volles Tempo — 200 ms Wanduhr sind 200 ms im Titel
    M::debugSetWallClockMs(1000200);
    CHECK(M::playPositionMs() == 10200);

    // halbes Tempo: das Umschalten selbst verschiebt nichts …
    M::notifyPlayTempo(0.5);
    CHECK(M::playPositionMs() == 10200);
    // … danach ruecken 200 ms Wanduhr den Titel nur 100 ms weiter
    M::debugSetWallClockMs(1000400);
    CHECK(M::playPositionMs() == 10300);
    // eine Meldung des Players setzt neu auf, die Hochrechnung bleibt halb
    M::notifyPlayPosition(10310);
    M::debugSetWallClockMs(1000500);
    CHECK(M::playPositionMs() == 10360);

    // Pause haelt die Position, auch wenn die Wanduhr weiterlaeuft
    M::notifyPlayState(false);
    M::debugSetWallClockMs(1005000);
    CHECK(M::playPositionMs() == 10360);

    // zurueck auf volles Tempo, laufend: wieder eins zu eins
    M::notifyPlayState(true);
    M::notifyPlayTempo(1.0);
    M::debugSetWallClockMs(1005100);
    CHECK(M::playPositionMs() == 10460);

    M::notifyPlayState(false);
    M::notifyPlayPosition(0);
    M::debugSetWallClockMs(-1);
}

// S91 (LB5-3): der Schieber Speed im Panel Lyrics Sync gibt das Tempo an den
// Player — aber nur, solange das Panel sichtbar ist (Entscheid T1 a): verborgen
// spielt der Player mit 100 %, der Schieber behaelt seinen Wert.
TEST_CASE("PaletteUi S91: Lyrics Sync — the slider Speed sets the tempo as long as the panel is visible")
{
    UiEnvironment env;
    AudioEnvironment audio;
    LyricsSyncPanel panel(audio.services);
    auto* slider = panel.findChild<QSlider*>(QStringLiteral("lyricsSyncSpeed"));
    auto* number = panel.findChild<QLabel*>(QStringLiteral("lyricsSyncSpeedText"));
    REQUIRE(slider != nullptr);
    REQUIRE(number != nullptr);
    CHECK(slider->minimum() == 50);
    CHECK(slider->maximum() == 100);
    CHECK(slider->value() == 100);
    CHECK(audio.player->tempoValue == doctest::Approx(1.0F));

    // verborgen: der Schieber nimmt den Wert, der Player bleibt bei 100 %
    slider->setValue(60);
    CHECK(number->text() == QStringLiteral("60 %"));
    CHECK(audio.player->tempoValue == doctest::Approx(1.0F));

    // gezeigt: der Wert des Schiebers gilt
    panel.show();
    QCoreApplication::processEvents();
    REQUIRE(panel.isActive());
    CHECK(audio.player->tempoValue == doctest::Approx(0.6F));

    slider->setValue(50);
    CHECK(audio.player->tempoValue == doctest::Approx(0.5F));
    CHECK(number->text() == QStringLiteral("50 %"));

    // unter 50 % geht es nicht — auch nicht am Schieber vorbei
    panel.setTempo(20);
    CHECK(audio.player->tempoValue == doctest::Approx(0.5F));
    CHECK(slider->value() == 50);

    panel.setTempo(75);
    CHECK(audio.player->tempoValue == doctest::Approx(0.75F));
    CHECK(slider->value() == 75);
    CHECK(number->text() == QStringLiteral("75 %"));

    // verbergen: der Player spielt wieder mit 100 %, der Schieber bleibt stehen
    panel.hide();
    QCoreApplication::processEvents();
    REQUIRE_FALSE(panel.isActive());
    CHECK(audio.player->tempoValue == doctest::Approx(1.0F));
    CHECK(slider->value() == 75);
    CHECK(number->text() == QStringLiteral("75 %"));

    // wieder zeigen: der Wert des Schiebers gilt wieder
    panel.show();
    QCoreApplication::processEvents();
    CHECK(audio.player->tempoValue == doctest::Approx(0.75F));
    panel.hide();
    QCoreApplication::processEvents();
    CHECK(audio.player->tempoValue == doctest::Approx(1.0F));
}

// S87 (Wunsch Patrik): andere Fassungen eines Songtexts — die Kandidaten
// stehen nach Naehe der Dauer sortiert, die Vorschau zeigt den Text, und
// „Use these lyrics" speichert und zeigt die gewaehlte Fassung.
TEST_CASE("PaletteUi S87: Lyrics Alternatives — sorting; preview; apply")
{
    UiEnvironment env;
    namespace ly = lumi::multieffect::lyrics;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    TrackInfo t;
    t.filePath = tmp.path() + "/lied.mp3";
    t.title = "Lied";
    t.artist = "Wer";
    t.durationMs = 240000;
    lumi::audio::setRunningTitle(t);
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});

    LyricsAlternativesDialog::setSearchOnOpen(false);  // kein Netz im Test
    LyricsAlternativesDialog dlg(t, 11);
    LyricsAlternativesDialog::setSearchOnOpen(true);
    dlg.setUserFolder(tmp.path() + "/nutzer");
    lumi::audio::blockLyrics(13, "Wer - Lied", tmp.path() + "/nutzer");

    auto* title = dlg.findChild<QLineEdit*>(QStringLiteral("lyricsAltTitle"));
    auto* table = dlg.findChild<QTableWidget*>(QStringLiteral("lyricsAltTable"));
    auto* preview = dlg.findChild<QPlainTextEdit*>(QStringLiteral("lyricsAltPreview"));
    auto* useButton = dlg.findChild<QPushButton*>(QStringLiteral("lyricsAltUse"));
    REQUIRE(title != nullptr);
    REQUIRE(table != nullptr);
    REQUIRE(preview != nullptr);
    REQUIRE(useButton != nullptr);
    CHECK(title->text() == QStringLiteral("Lied"));  // aus den Tags vorbelegt, aenderbar
    CHECK_FALSE(useButton->isEnabled());

    dlg.showCandidates(lumi::audio::candidatesFromLrclib(
        R"([{"id":11,"trackName":"Lied","artistName":"Wer","albumName":"Kurz","duration":181,)"
        R"("instrumental":false,"plainLyrics":"kurz\n","syncedLyrics":null},)"
        R"({"id":12,"trackName":"Lied","artistName":"Wer","albumName":"Lang","duration":241,)"
        R"("instrumental":false,"plainLyrics":"lang\nmehr\n","syncedLyrics":"[00:01.00] lang\n[00:03.00] mehr\n"},)"
        R"({"id":13,"trackName":"Lied","artistName":"Wer","albumName":"Instr","duration":300,)"
        R"("instrumental":true,"plainLyrics":null,"syncedLyrics":null}])"));
    REQUIRE(table->rowCount() == 3);
    // die Fassung mit der passenden Dauer (241 gegen 240 s) steht oben und ist gewaehlt
    CHECK(table->item(0, 2)->text() == QStringLiteral("Lang"));
    CHECK(table->item(0, 3)->text() == QStringLiteral("4:01 (+1 s)"));
    CHECK(table->item(0, 4)->text() == QStringLiteral("synced"));
    CHECK(table->item(0, 5)->text() == QStringLiteral("2"));  // Zeilenzahl (Befund Patrik)
    CHECK(table->item(1, 2)->text() == QStringLiteral("Kurz"));
    CHECK(table->item(1, 5)->text() == QStringLiteral("1"));
    // die gezeigte Fassung: Vermerk UND fette Zeile
    CHECK(table->item(1, 6)->text() == QStringLiteral("shown now"));
    CHECK(table->item(1, 0)->font().bold());
    CHECK_FALSE(table->item(0, 0)->font().bold());
    CHECK(table->item(2, 4)->text() == QStringLiteral("instrumental"));
    CHECK(table->item(2, 6)->text() == QStringLiteral("blocked"));
    // der Text steht MIT Zeitmarken da
    CHECK(preview->toPlainText() == QStringLiteral("[00:01.00] lang\n[00:03.00] mehr\n"));
    CHECK(useButton->isEnabled());

    // Balken an der Abspielposition: 2 s liegt in der ersten Zeile, 4 s in der zweiten
    dlg.showPosition(2000);
    REQUIRE(preview->extraSelections().size() == 1);
    CHECK(preview->extraSelections().first().cursor.blockNumber() == 0);
    dlg.showPosition(4000);
    CHECK(preview->extraSelections().first().cursor.blockNumber() == 1);
    dlg.showPosition(-1);  // der Titel laeuft nicht (mehr): kein Balken
    CHECK(preview->extraSelections().isEmpty());

    // zwei markiert: sie stehen nebeneinander, die dritte Spalte bleibt zu
    auto* preview2 = dlg.findChild<QPlainTextEdit*>(QStringLiteral("lyricsAltPreview1"));
    auto* preview3 = dlg.findChild<QPlainTextEdit*>(QStringLiteral("lyricsAltPreview2"));
    REQUIRE(preview2 != nullptr);
    REQUIRE(preview3 != nullptr);
    CHECK(preview2->parentWidget()->isHidden());
    table->selectionModel()->select(
        table->model()->index(1, 0),
        QItemSelectionModel::Select | QItemSelectionModel::Rows);
    CHECK_FALSE(preview2->parentWidget()->isHidden());
    CHECK(preview3->parentWidget()->isHidden());
    CHECK(preview2->toPlainText() == QStringLiteral("kurz\n"));  // unsynchron: ohne Marken

    // ein Eintrag ohne Text laesst sich nicht uebernehmen
    table->selectRow(2);
    CHECK_FALSE(useButton->isEnabled());

    // uebernehmen: gespeichert, angezeigt — der Dialog bleibt offen und
    // kennzeichnet jetzt DIESE Fassung als die gezeigte
    table->selectRow(0);
    dlg.applySelected();
    CHECK(QFile::exists(tmp.path() + "/nutzer/Wer - Lied.lrc"));
    const auto a = MultiEffectVisualizer::lyricsSpec();
    CHECK(a.present);
    CHECK(a.synced);
    CHECK(lumi::audio::lrclibId(a.origin) == 12);
    CHECK(table->item(0, 6)->text() == QStringLiteral("shown now"));
    CHECK(table->item(0, 0)->font().bold());
    CHECK(table->item(1, 6)->text().isEmpty());
    CHECK_FALSE(table->item(1, 0)->font().bold());

    // S87 (Wunsch Patrik): der Kopf nennt die Laenge des Titels — der Massstab
    // fuer die Spalte Duration — und die Spielzeit
    auto* header = dlg.findChild<QLabel*>(QStringLiteral("lyricsAltHeader"));
    auto* changes = dlg.findChild<QWidget*>(QStringLiteral("lyricsAltSwitch"));
    auto* switchButton = dlg.findChild<QPushButton*>(QStringLiteral("lyricsAltSwitchButton"));
    REQUIRE(header != nullptr);
    REQUIRE(changes != nullptr);
    REQUIRE(switchButton != nullptr);
    MultiEffectVisualizer::notifyPlayState(false);
    MultiEffectVisualizer::notifyPlayPosition(83000);
    dlg.refresh();
    CHECK(header->text().contains(QString::fromUtf8("Wer — Lied")));
    CHECK(header->text().contains(QStringLiteral("length 4:00")));
    CHECK(header->text().contains(QStringLiteral("playing at 1:23")));
    CHECK(changes->isHidden());

    // Songwechsel: nicht stillschweigend umschalten — sagen und anbieten
    TrackInfo fresh;
    fresh.filePath = tmp.path() + "/anderes.mp3";
    fresh.title = "Anderes";
    fresh.artist = "Wer";
    fresh.durationMs = 185000;
    lumi::audio::setRunningTitle(fresh);
    dlg.refresh();
    CHECK_FALSE(changes->isHidden());
    CHECK(title->text() == QStringLiteral("Lied"));           // noch der alte Titel
    CHECK(table->rowCount() == 3);                           // und seine Liste
    CHECK_FALSE(header->text().contains(QStringLiteral("playing at")));  // er laeuft nicht mehr
    CHECK(preview->extraSelections().isEmpty());              // kein Balken

    // der Knopf nimmt den laufenden Titel: Begriffe neu, Liste leer, Hinweis weg
    LyricsAlternativesDialog::setSearchOnOpen(false);
    switchButton->click();
    LyricsAlternativesDialog::setSearchOnOpen(true);
    CHECK(title->text() == QStringLiteral("Anderes"));
    CHECK(table->rowCount() == 0);
    CHECK(changes->isHidden());
    CHECK(header->text().contains(QStringLiteral("length 3:05")));

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::setLyricsFetch(ly::Fetch::Idle);
    MultiEffectVisualizer::notifyPlayPosition(0);
    lumi::audio::setRunningTitle(TrackInfo{});
}

// S86 (Wunsch Patrik): Panel „Tag View" zeigt die Tags des laufenden Titels;
// ein fehlender Tag ist als „—" zu sehen, ohne Titel steht der Hinweis da.
TEST_CASE("PaletteUi S86: Tag View shows the tags of the title")
{
    UiEnvironment env;
    ServiceContainer services;
    TagViewPanel panel(services);
    const auto text = [&](const char* name) {
        auto* l = panel.findChild<QLabel*>(QLatin1String(name));
        REQUIRE(l != nullptr);
        return l->text();
    };
    CHECK(text("tagCover") == QStringLiteral("No track loaded"));
    CHECK(text("tagTitle") == QStringLiteral("—"));

    TrackInfo t;
    t.filePath = QStringLiteral("C:/Musik/gibt es nicht.mp3");
    t.title = QStringLiteral("Blue Monday");
    t.artist = QStringLiteral("New Order");
    t.year = QStringLiteral("1983");
    t.trackNumber = QStringLiteral("7");
    t.durationMs = 449000;
    panel.showState(t);
    CHECK(text("tagTitle") == QStringLiteral("Blue Monday"));
    CHECK(text("tagArtist") == QStringLiteral("New Order"));
    CHECK(text("tagAlbum") == QStringLiteral("—"));  // fehlt: sichtbar als fehlend
    CHECK(text("tagYear") == QStringLiteral("1983"));
    CHECK(text("tagTrack") == QStringLiteral("7"));
    CHECK(text("tagFormat").startsWith(QStringLiteral("7:29")));
    CHECK(text("tagCover") == QStringLiteral("No cover"));  // Datei existiert nicht
}

// S88: Tag View zeigt auch den Songtext, den der Lyrics-Knoten fuehrt — und
// zieht nach, wenn er spaeter kommt (online geholt, nachtraeglich gewaehlt).
TEST_CASE("PaletteUi S88: Tag View shows the lyrics of the title")
{
    namespace ly = lumi::multieffect::lyrics;
    UiEnvironment env;
    ServiceContainer services;
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    TagViewPanel panel(services);
    auto* source = panel.findChild<QLabel*>(QStringLiteral("tagLyricsSource"));
    auto* field = panel.findChild<QPlainTextEdit*>(QStringLiteral("tagLyrics"));
    REQUIRE(source != nullptr);
    REQUIRE(field != nullptr);
    CHECK(field->isReadOnly());

    // Gegenprobe: ohne Text steht nichts da
    panel.showLyrics();
    CHECK(source->text() == QStringLiteral("—"));
    CHECK(field->toPlainText().isEmpty());

    ly::Lyrics s = ly::readLrc("[00:01.00]erste Zeile\n[00:05.00]zweite Zeile\n");
    s.source = "user folder: Wer - Lied.lrc";
    MultiEffectVisualizer::setLyrics(s);
    CHECK(field->toPlainText().isEmpty());  // erst der naechste Takt der Uhr zieht nach
    panel.showLyrics();
    CHECK(field->toPlainText() == QStringLiteral("erste Zeile\nzweite Zeile"));
    CHECK(source->text() == QStringLiteral("user folder: Wer - Lied.lrc · synced · 2 line(s)"));

    // ein anderer (unsynchroner) Text ersetzt ihn; kein Text raeumt ab
    ly::Lyrics u = ly::readLrc("nur Text\n");
    u.source = "embedded";
    MultiEffectVisualizer::setLyrics(u);
    panel.showLyrics();
    CHECK(field->toPlainText() == QStringLiteral("nur Text"));
    CHECK(source->text().contains(QStringLiteral("not synced")));
    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    panel.showLyrics();
    CHECK(field->toPlainText().isEmpty());
    CHECK(source->text() == QStringLiteral("—"));
}

// S86 (Wunsch Patrik): der Text-Knoten waehlt die Schrift aus einer Liste und
// hat ein Haekchen Bold, das mit dem Zahlfeld Weight im Gleichschritt bleibt.
TEST_CASE("PaletteUi S86: Text — font selection list and Bold")
{
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    const auto wait = [] {
        for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
    };
    lumi::multieffect::TextParams t;
    t.text = "A;B";
    t.fontFace = "Schrift Die Es Nicht Gibt";
    p.vis.chain().children[0].params = t;
    p.tree->setCurrentItem(p.top(1));
    wait();
    p.tree->setCurrentItem(p.top(0));
    wait();

    auto* font = p.panel->findChild<QFontComboBox*>(QStringLiteral("fontFace"));
    REQUIRE(font != nullptr);
    CHECK(font->count() > 0);  // installierte Schriften
    // ein importierter, hier nicht installierter Name bleibt stehen
    CHECK(font->currentText() == QStringLiteral("Schrift Die Es Nicht Gibt"));

    auto* bold = p.panel->findChild<QCheckBox*>(QStringLiteral("fontBold"));
    auto* weight = p.panel->findChild<QSpinBox*>(QStringLiteral("fontWeight"));
    REQUIRE(bold != nullptr);
    REQUIRE(weight != nullptr);
    CHECK_FALSE(bold->isChecked());
    bold->setChecked(true);
    wait();
    CHECK(std::get<lumi::multieffect::TextParams>(p.root().children[0].params).fontWeight == 700);
}

// S86 (Fund Patrik): Text, AVI und Comment standen nie in der Effekt-Palette —
// nur der Import konnte sie anlegen. Waechter: jeder Knotentyp der Variante
// kommt in EffectPalette.cpp vor, ausser den bewusst internen.
TEST_CASE("PaletteUi S86: every node type is in the effect palette")
{
    const std::filesystem::path app =
        std::filesystem::path(__FILE__).parent_path().parent_path().parent_path().parent_path();
    const auto read = [&](const std::filesystem::path& rel) {
        QFile f(QString::fromStdWString((app / rel).wstring()));
        REQUIRE(f.open(QIODevice::ReadOnly));
        return QString::fromUtf8(f.readAll());
    };
    const QString chain =
        read(std::filesystem::path("include") / "visualizers" / "multieffect" / "EffectChain.hpp");
    const QString palette =
        read(std::filesystem::path("src") / "UI" / "panels" / "EffectPalette.cpp");

    const int start = chain.indexOf(QStringLiteral("using EffectParams"));
    REQUIRE(start >= 0);
    const QString variant = chain.mid(start, chain.indexOf(QLatin1Char(';'), start) - start);
    // Import-Protokoll und Platzhalter fuer nicht umgesetzte Effekte legt nur
    // der Import an
    const QStringList intern = {QStringLiteral("ImportNotesParams"),
                                QStringLiteral("PassthroughParams")};
    static const QRegularExpression kType(QStringLiteral("\\b(\\w+Params)\\b"));
    int found = 0;
    for (auto it = kType.globalMatch(variant); it.hasNext();)
    {
        const QString type = it.next().captured(1);
        if (type == QStringLiteral("EffectParams") || intern.contains(type)) continue;
        ++found;
        CHECK_MESSAGE(palette.contains(type), "missing in the palette: " << type.toStdString());
    }
    CHECK(found > 85);  // Schutz gegen einen Test, der still nichts prueft
}

TEST_CASE("PaletteUi S85: every script slot names its rate on the info page")
{
    using lumi::scriptedit::slotScopeHtml;
    const std::filesystem::path app =
        std::filesystem::path(__FILE__).parent_path().parent_path().parent_path().parent_path();
    QFile f(QString::fromStdWString(
        (app / "src" / "UI" / "panels" / "MultiEffectPanel.cpp").wstring()));
    REQUIRE(f.open(QIODevice::ReadOnly));
    const QString text = QString::fromUtf8(f.readAll());

    static const QRegularExpression kSlot(
        QStringLiteral("addScript\\(\"(\\w+)\",\\s*(?:t \\+ )?tr\\(\"([^\"]*)\"\\)"));
    int found = 0;
    for (auto it = kSlot.globalMatch(text); it.hasNext();)
    {
        const auto m = it.next();
        const QString field = m.captured(1);
        QString label = m.captured(2);
        label.replace(QStringLiteral("%1"), QStringLiteral("1"));
        const bool milk = field == QLatin1String("milkdrop") ||
                          field.startsWith(QLatin1String("per")) ||
                          label.contains(QLatin1String("per Frame"));
        const QString type = milk                              ? QStringLiteral("milkdrop")
                            : field == QLatin1String("code") ? QStringLiteral("movement")
                                                              : QStringLiteral("clear");
        CHECK_MESSAGE(slotScopeHtml(type, field, label).contains(QLatin1String("Runs")),
                      "without a rate: " << field.toStdString() << " / " << label.toStdString());
        ++found;
    }
    CHECK(found > 200);  // der Scan greift (Stand S85: rund 250 Aufrufe)

    // Punkt-Slot nennt die Einheit des Moduls
    CHECK(slotScopeHtml(QStringLiteral("superScope"), QStringLiteral("pointCode"),
                        QStringLiteral("Point"))
              .contains(QLatin1String("point")));
    CHECK(slotScopeHtml(QStringLiteral("texerII"), QStringLiteral("pointCode"),
                        QStringLiteral("Point"))
              .contains(QLatin1String("sprite")));
    // Gegenprobe: ein unbekanntes Feld bekommt keinen Kopf
    CHECK(slotScopeHtml(QStringLiteral("clear"), QStringLiteral("gibtEsNicht"),
                        QStringLiteral("X"))
              .isEmpty());
}

// S129 (Hotkey_Konzept §9.5, Entscheid Patrik S60): das Menue zeigt die Taste
// einer Hotkey-Aktion aus der Registry nur an — Karaoke und Fullscreen —, eine
// Umbelegung erscheint sofort im Menue, und F11 loest ueber den Filter des
// ShortcutManager aus statt ueber die Menueaktion (eine Taste, eine Wahrheit).
TEST_CASE("Hotkeys S129: the menu shows the key from the registry and F11 goes through the filter")
{
    UiEnvironment env;
    ServiceContainer services;
    services.registerInstance<IEventBus>(std::make_unique<EventBus>());
    services.registerSingleton<ShortcutManager>(
        [](ServiceContainer& c) { return std::make_unique<ShortcutManager>(c); });
    auto* hotkeys = services.tryResolve<ShortcutManager>();
    REQUIRE(hotkeys != nullptr);
    IEventBus* bus = services.tryResolve<IEventBus>();
    int fullScreen = 0;
    const auto subscription =
        bus->subscribeScoped<ToggleFullscreenEvent>([&](const ToggleFullscreenEvent&) { ++fullScreen; });

    QMenuBar bar;
    MenuManager menus(services);
    menus.buildMenuBar(&bar);
    QAction* karaoke = menus.action(QStringLiteral("menu.view.karaoke"));
    QAction* full = menus.action(QStringLiteral("menu.view.fullscreen"));
    REQUIRE(karaoke != nullptr);
    REQUIRE(full != nullptr);
    const auto display = [](const char* key) {
        return QKeySequence(QString::fromLatin1(key)).toString(QKeySequence::NativeText);
    };

    // --- die Taste steht hinter dem Tabulator, belegt ist sie im Menue nicht
    CHECK(karaoke->text() == QStringLiteral("Karaoke\t") + display("Ctrl+K"));
    CHECK(full->text() == QStringLiteral("Fullscreen\t") + display("F11"));
    CHECK(karaoke->shortcut().isEmpty());
    CHECK(full->shortcut().isEmpty());

    // --- umbelegt: das Menue zieht nach; ohne Taste kein Tabulator; zurueck
    REQUIRE(hotkeys->setSequence(QStringLiteral("view.fullscreen"),
                                 QKeySequence(QStringLiteral("F10")))
                .isEmpty());
    CHECK(full->text() == QStringLiteral("Fullscreen\t") + display("F10"));
    CHECK(karaoke->text() == QStringLiteral("Karaoke\t") + display("Ctrl+K"));
    REQUIRE(hotkeys->setSequence(QStringLiteral("view.fullscreen"), QKeySequence()).isEmpty());
    CHECK(full->text() == QStringLiteral("Fullscreen"));
    hotkeys->resetToDefault(QStringLiteral("view.fullscreen"));
    CHECK(full->text() == QStringLiteral("Fullscreen\t") + display("F11"));
    REQUIRE(hotkeys->setSequence(QStringLiteral("view.karaoke"),
                                 QKeySequence(QStringLiteral("Ctrl+J")))
                .isEmpty());
    hotkeys->resetAllToDefaults();
    CHECK(karaoke->text() == QStringLiteral("Karaoke\t") + display("Ctrl+K"));

    // --- F11 loest ueber den Filter aus, genau einmal
    QWidget anywhere;
    QKeyEvent f11(QEvent::KeyPress, Qt::Key_F11, Qt::NoModifier);
    QCoreApplication::sendEvent(&anywhere, &f11);
    QCoreApplication::processEvents();
    CHECK(fullScreen == 1);
}
