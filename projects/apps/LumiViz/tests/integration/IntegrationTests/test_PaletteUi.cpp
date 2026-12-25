/**
 ****************************************************************************************
 * @file   test_PaletteUi.cpp
 * @brief  UI tests of the effect palette, the drop into the chain tree and the script editor
 *         (sichttest log S79/S80, parts A and C); offscreen, without a mouse
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * The widgets are "shown" with `Qt::WA_DontShowOnScreen`: layout, focus and
 * events run as in the program, but no window appears. Drag & drop
 * is sent to the viewport as the event sequence DragEnter → DragMove → Drop,
 * the way Qt delivers it on a real drag.
 *
 * QSettings run under their own organization/program name and are cleared before and
 * after every case: the user's favorites and "Recent" stay untouched.
 *
 * Screenshots: `LUMIVIZ_UI_SNAPSHOT=<folder>` stores PNGs of the widgets there
 * (palette filtered, detail row, editor with shape code), for looking at, not
 * for comparing. Without the variable nothing is created.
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
#include "composer/ComposerPanel.hpp"  // the Karaoke check box in the Composer panel (S101)
#include "composer/MuteButton.hpp"      // the mute button (S101)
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

/// QApplication for this case (the GL tests create their own QGuiApplication per
/// case; there can only ever be one) + isolated QSettings.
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

/// Folder for screenshots, empty = none.
QString snapshotFolder()
{
    const QString d = qEnvironmentVariable("LUMIVIZ_UI_SNAPSHOT");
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

/// Visible palette indices OUTSIDE favorites/recent.
std::set<int> visibleEntries(EffectPaletteWindow& w)
{
    std::set<int> out;
    QTreeWidget* t = tree(w);
    for (int s = 2; s < t->topLevelItemCount(); ++s)  // 0 = ★, 1 = Recent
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

// --- Chain tree ----------------------------------------------------------------

struct DropResult
{
    bool accepted = false;          ///< drop event accepted
    std::optional<int> paletteIndex;  ///< onPaletteDrop called
    QTreeWidgetItem* target = nullptr;
    ChainDrop where = ChainDrop::Viewport;
};

/// Chain tree as in the panel: the same drag configuration, three nodes, the
/// middle one a list. High enough that empty space remains below the rows.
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
            last.where = w;
        };
        tree.resize(420, 400);
        showWindow(tree);
    }

    /// Drags a palette entry to `pos` (viewport coordinates) and releases it.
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
        if (!move.isAccepted()) return last;  // then Qt does not deliver a drop either
        QDropEvent drop(QPointF(pos), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(vp, &drop);
        last.accepted = drop.isAccepted();
        return last;
    }
};

}  // namespace

// =============================================================================
// Part A — Palette
// =============================================================================

TEST_CASE("PaletteUi A2: search word + Enter inserts the first match")
{
    UiEnvironment env;
    EffectPaletteWindow w;
    w.setInsertEnabled(true);
    showWindow(w);
    QList<int> spy;  // Qt Test is not linked: record instead of QSignalSpy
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
    QList<int> spy;  // Qt Test is not linked: record instead of QSignalSpy
    QObject::connect(&w, &EffectPaletteWindow::addRequested,
                     [&spy](int i) { spy.append(i); });

    search(w)->setText(QStringLiteral("fract"));
    const int first = tree(w)->currentItem()->data(0, Qt::UserRole).toInt();
    pressKey(search(w), Qt::Key_Down);  // focus into the tree
    pressKey(tree(w), Qt::Key_Down);   // next visible row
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

    draws->click();  // A5: AND between the rows
    const std::set<int> milkDraws = visibleEntries(w);
    CHECK(milkDraws.size() <= milkOnly.size());
    for (int i : milkDraws)
    {
        CHECK(p[static_cast<size_t>(i)].origin == Origin::MilkDrop);
        CHECK(p[static_cast<size_t>(i)].role == Role::Render);
    }

    avs->click();  // A6: OR within the origin row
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
        chip(w, QString::fromUtf8("★"))->click();  // the ★ button is checkable too
        CHECK(visibleChildren(w, 0) == 1);           // A8
        w.noteUsed(fractal);
        CHECK(visibleChildren(w, 1) == 1);
    }
    EffectPaletteWindow fresh;  // reads QSettings as after an app restart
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
    QList<int> spy;  // Qt Test is not linked: record instead of QSignalSpy
    QObject::connect(&w, &EffectPaletteWindow::addRequested,
                     [&spy](int i) { spy.append(i); });
    select(w, indexOf("Clear"));

    QPushButton* add = button(w, QStringLiteral("Add"));
    REQUIRE(add != nullptr);
    CHECK_FALSE(add->isEnabled());  // no multi-effect visualizer yet
    w.setInsertEnabled(true);
    CHECK(add->isEnabled());
    add->click();
    add->click();
    CHECK(spy.count() == 2);
    CHECK(w.isVisible());  // A17: stays open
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
        w.hide();  // hideEvent saves the geometry
    }
    EffectPaletteWindow fresh;
    CHECK(fresh.size() == QSize(510, 470));
}

// =============================================================================
// Part A: drop into the chain tree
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
    CHECK(r.where == ChainDrop::OnItem);
}

TEST_CASE("PaletteUi A13: drop on the edge between two rows -> Above/Below")
{
    UiEnvironment env;
    ChainTree k;
    const QRect rc = k.tree.visualItemRect(k.c);
    const DropResult r = k.dragPalette(7, QPoint(rc.center().x(), rc.top() + 1));
    CHECK(r.accepted);
    REQUIRE(r.paletteIndex.has_value());
    const bool interpolated = (r.target == k.c && r.where == ChainDrop::Above) ||
                          (r.target == k.list && r.where == ChainDrop::Below);
    CHECK(interpolated);
}

TEST_CASE("PaletteUi A14: drop on the empty area far below the last row -> end")
{
    UiEnvironment env;
    ChainTree k;
    const QRect last = k.tree.visualItemRect(k.c);
    const QPoint farBelow(last.center().x(), k.tree.viewport()->height() - 10);
    REQUIRE(farBelow.y() > last.bottom() + 100);  // really free space

    const DropResult r = k.dragPalette(7, farBelow);
    CHECK(r.accepted);
    REQUIRE(r.paletteIndex.has_value());
    CHECK(r.target == nullptr);
    CHECK(r.where == ChainDrop::Viewport);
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
// Part A: end to end on the REAL panel (the chain really grows)
// =============================================================================
//
// The replica above only checks the tree. Here the same event sequence runs
// against a complete MultiEffectPanel with a host, the way it is attached in the
// app (the host comes through the VisualizerChangedEvent). The counting is done on the
// CHAIN, not on the tree.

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
        // Start chain: Clear · Effect List (with one Clear) · Milkdrop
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
        // ChainTreeWidget has no Q_OBJECT -> findChild does not work, hence the cast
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

    /// Drop as above, then empty the queue (the panel inserts
    /// with a delay, only after the tree's dropEvent).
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

// S169: Patrik closed the window of the visualizer, the panel kept the dead host, and the
// live display of a field read from it 100 ms later (crash, LumiViz.log ended with
// "VisualizerWidget destructor"). The widget now reports that its visualizer is going.
TEST_CASE("PaletteUi Panel S169: when the visualizer dies the panel lets go of it — only of its own")
{
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.panel->hasHost());
    IEventBus* bus = p.services.tryResolve<IEventBus>();
    QMutex foreign;
    bus->publish(VisualizerGoneEvent{&foreign});  // another window closes
    CHECK(p.panel->hasHost());
    CHECK(p.panel->host() == &p.vis);
    bus->publish(VisualizerGoneEvent{&p.mutex});
    CHECK_FALSE(p.panel->hasHost());
    CHECK(p.panel->renderMutex() == nullptr);
    CHECK_FALSE(p.tree->isEnabled());
}

// S89, KE2 step 2 (decision K2 a): the same panel bound to the tree of the
// karaoke layer: the tree shows its nodes, an edit hits the
// layer and not the chain, and on the way back the chain is there again.
TEST_CASE("PaletteUi Panel S89: bound to the karaoke tree an edit hits the layer and not the chain")
{
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    CHECK(p.panel->tree() == MultiEffectPanel::Tree::Chain);

    p.panel->setTree(MultiEffectPanel::Tree::Karaoke);
    QCoreApplication::processEvents();
    REQUIRE(p.tree->topLevelItemCount() == 2);  // Lyrics + trail list
    CHECK(p.top(1)->childCount() == 3);        // Drift, Fadeout, Lyrics Trail
    CHECK(actual<lumi::multieffect::LyricsParams>(p.vis.karaokeChain().children[0]));

    // rename the Lyrics node in the tree: the layer changes, the chain does not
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

// S89, KE2 step 3: the karaoke panel: main switch, karaoke presets
// (.lvkar) and the tab "Lyrics" with the editor of the layer's Lyrics node.
// Every edit ends up in the store; a preset restores the state.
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

        // --- main switch: switches the layer and remembers it
        auto* switchControl = panel.findChild<QCheckBox*>(QStringLiteral("karaokeSchalter"));
        REQUIRE(switchControl != nullptr);
        CHECK_FALSE(switchControl->isChecked());
        switchControl->setChecked(true);
        CHECK(MultiEffectVisualizer::karaokeLayer());
        CHECK(QSettings().value(QStringLiteral("karaoke/enabled")).toBool());

        // --- tab 1: the editor is on the layer's Lyrics node, without a tree
        MultiEffectPanel* editor = nullptr;
        for (MultiEffectPanel* e : panel.findChildren<MultiEffectPanel*>())
            if (e->tree() == MultiEffectPanel::Tree::Karaoke) editor = e;
        REQUIRE(editor != nullptr);
        for (QTreeWidget* t : editor->findChildren<QTreeWidget*>())
            if (dynamic_cast<ChainTreeWidget*>(t) != nullptr) CHECK_FALSE(t->isVisible());
        auto* yShift = editor->findChild<QSpinBox*>(QStringLiteral("yShift"));
        REQUIRE(yShift != nullptr);  // a field of the Lyrics node
        CHECK(editor->findChild<QComboBox*>(QStringLiteral("knotenPreset")) != nullptr);
        snapshot(panel, "S89_karaoke_panel");

        // --- an edit hits the layer and ends up in the store
        const int defaultValue = lyrics().yShift;
        yShift->setValue(defaultValue - 20);
        QCoreApplication::processEvents();
        CHECK(lyrics().yShift == defaultValue - 20);
        editor->saveKaraokeNow();
        REQUIRE(QFile::exists(store));
        {
            MultiEffectVisualizer fresh;  // loads the store in the constructor
            CHECK(std::get<LyricsParams>(fresh.karaokeChain().children[0].params).yShift ==
                  defaultValue - 20);
        }

        // --- karaoke presets (job Patrik S89): freely chosen place, preset
        //     row with the running preset / recent; here without dialogs
        using lumi::ui::PresetKind;
        using lumi::ui::PresetLists;
        const KaraokePanel::Target target{&vis, &mutex, services.tryResolve<IEventBus>(), nullptr};
        const QString evening = tmp.filePath(QStringLiteral("woanders/Abend.lvkar"));
        CHECK(vis.karaokeChanged());                              // the edit from just now
        // S141: wait for one tick of the panel (500 ms): the row now carries the star. Under load the case
        // already ran this way before; after that the row said "Abend *" after saving (it was flaky)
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
        CHECK_FALSE(KaraokePanel::saveKaraokeTo(target, store));  // the store is not a preset
        REQUIRE(KaraokePanel::saveKaraokeTo(target, evening));   // the folder is created
        CHECK(QFile::exists(evening));
        CHECK_FALSE(vis.karaokeChanged());                        // saved = unchanged
        CHECK(QFileInfo(PresetLists::runningKaraokePreset()) == QFileInfo(evening));
        CHECK(PresetLists::position(PresetLists::mostRecent(PresetKind::Karaoke), evening) == 0);
        auto* row = panel.findChild<lumi::ui::PresetRow*>();
        REQUIRE(row != nullptr);
        QCoreApplication::processEvents();
        CHECK(QFileInfo(row->running()) == QFileInfo(evening));
        auto* combo = row->findChild<QComboBox*>(QStringLiteral("presetZeileCombo"));
        REQUIRE(combo != nullptr);
        CHECK(combo->itemText(0) == QStringLiteral("Abend"));

        // Default (nothing unsaved → no confirmation): the default, no running preset
        panel.applyDefaults();
        QCoreApplication::processEvents();
        CHECK(lyrics().yShift == defaultValue);
        CHECK(PresetLists::runningKaraokePreset().isEmpty());
        CHECK(row->running().isEmpty());

        // loading restores the state; both tabs and the row follow
        REQUIRE(panel.loadFile(evening));
        QCoreApplication::processEvents();
        CHECK(lyrics().yShift == defaultValue - 20);
        CHECK_FALSE(vis.karaokeChanged());
        yShift = editor->findChild<QSpinBox*>(QStringLiteral("yShift"));
        REQUIRE(yShift != nullptr);
        CHECK(yShift->value() == defaultValue - 20);
        CHECK(QFileInfo(row->running()) == QFileInfo(evening));

        // unreadable / foreign: rejected, the layer stays
        CHECK_FALSE(KaraokePanel::loadKaraokeFile(target, tmp.filePath(QStringLiteral("gibtsnicht.lvkar"))));
        CHECK(lyrics().yShift == defaultValue - 20);
        CHECK(QFile::exists(store));  // the running layer stays
    }
    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setKaraokeStore(QString());
}

// S89, KE3: tab "Lyrics Trail": the layer's trail list as a short chain.
// The palette shows only what is allowed (roles Transform and Color, decision K1 a),
// the Lyrics Trail at the end is fixed, "Trail on" is the eye of the list.
TEST_CASE("Karaoke panel S89: tab Lyrics Trail — list; palette filter; fixed trail; Trail on/off")
{
    UiEnvironment env;
    MultiEffectVisualizer::setKaraokeStore(QString());
    using lumi::multieffect::LyricsTrailParams;

    // --- the superordinate filter of the palette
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
        // the chips of the roles without an allowed entry are gone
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
    // default: Drift, Fadeout, Lyrics Trail; the tree shows exactly these three
    REQUIRE(children().size() == 3);
    CHECK(tree->topLevelItemCount() == 3);
    snapshot(panel, "S89_karaoke_trail");

    const auto drag = [&](const char* name) {
        QMimeData data;
        data.setData(QString::fromUtf8(lumi::ui::kPaletteMime), QByteArray::number(indexOf(name)));
        const QPoint pos(60, tree->viewport()->height() - 10);  // empty space = append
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

    // --- something allowed dragged to the end lands BEFORE the fixed Lyrics Trail
    drag("Invert");
    REQUIRE(children().size() == 4);
    CHECK(actual<lumi::multieffect::InvertParams>(children()[2]));
    CHECK(isTrail(children()[3]));
    CHECK(tree->topLevelItemCount() == 4);

    // --- something not allowed is rejected (also when dragged from the window of the chain)
    drag("Lyrics");
    drag("Effect List");
    drag("Lyrics Trail");
    CHECK(children().size() == 4);

    // --- the Lyrics Trail cannot be removed, another node can
    tree->setCurrentItem(tree->topLevelItem(3));
    tree->onDeleteKey();
    QCoreApplication::processEvents();
    CHECK(children().size() == 4);
    tree->setCurrentItem(tree->topLevelItem(2));
    tree->onDeleteKey();
    QCoreApplication::processEvents();
    REQUIRE(children().size() == 3);
    CHECK(isTrail(children()[2]));

    // --- Trail on/off = the eye of the trail list
    auto* switchControl = panel.findChild<QCheckBox*>(QStringLiteral("karaokeTrailSchalter"));
    REQUIRE(switchControl != nullptr);
    CHECK(switchControl->isChecked());
    switchControl->setChecked(false);
    CHECK_FALSE(vis.karaokeChain().children[1].enabled);
    switchControl->setChecked(true);
    CHECK(vis.karaokeChain().children[1].enabled);
    // the row (child 0) stays untouched by it
    CHECK(vis.karaokeChain().children[0].enabled);
}

// S92 (request Patrik): trail presets: select, save and delete the layer's trail list
// on its own. The directories are redirected (no access
// to the user folder); two "bundled" presets are created in the test.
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
    // "Drift Up" = the bundled look; "Fall Back" = the same with blitter 44
    {
        const ChainNode drift = tp::forLayer(vis.karaokeChain().children[1]);
        REQUIRE(lumi::multieffect::saveChainToFile(drift, tp::assetDir() + "/Drift Up.lvtrail"));
        ChainNode testCase = drift;
        std::get<BlitterFeedbackParams>(testCase.children[0].params).scale = 44;
        REQUIRE(lumi::multieffect::saveChainToFile(testCase, tp::assetDir() + "/Fall Back.lvtrail"));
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
    const auto readAgain = [&] {  // the tab change reads the row anew (like the tick of the panel)
        tabs->setCurrentIndex(0);
        tabs->setCurrentIndex(1);
        QCoreApplication::processEvents();
    };
    const auto blitter = [&] {
        return std::get<BlitterFeedbackParams>(vis.karaokeChain().children[1].children[0].params)
            .scale;
    };
    readAgain();

    // --- the layer carries its bundled look: that IS "Drift Up"
    CHECK(combo->isEnabled());
    REQUIRE(combo->count() == 2);
    CHECK(combo->currentText() == QStringLiteral("Drift Up"));
    CHECK(KaraokePanel::trailPresetName() == QStringLiteral("Drift Up"));
    CHECK(panel.trailFitsPreset());
    CHECK_FALSE(deleteEntry->isEnabled());  // bundled

    // --- loading replaces ONLY the trail: the row stays, so does "Trail on"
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

    // --- the list deviates: "(unsaved) – Name" is at the top and selected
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

    // --- Save As: an own preset in the user folder, below the line, deletable
    CHECK_FALSE(panel.saveTrailPreset(QStringLiteral("///")));  // no name
    REQUIRE(panel.saveTrailPreset(QStringLiteral("Mine")));
    CHECK(QFile::exists(tp::userDir() + "/Mine.lvtrail"));
    CHECK(combo->currentText() == QStringLiteral("Mine"));
    CHECK(combo->count() == 4);  // two bundled ones, a line, the own one
    CHECK(deleteEntry->isEnabled());
    CHECK(panel.trailFitsPreset());
    // the saved one is the layer's list: loaded anew, blitter 40 again
    REQUIRE(panel.loadTrailPreset(QStringLiteral("Drift Up")));
    CHECK(blitter() == 35);
    CHECK_FALSE(deleteEntry->isEnabled());
    REQUIRE(panel.loadTrailPreset(QStringLiteral("Mine")));
    CHECK(blitter() == 40);
    snapshot(panel, "S92_karaoke_trail_presets");

    // --- Delete: only own ones; the layer's list stays and is then called "(custom)"
    CHECK_FALSE(panel.deleteTrailPreset(QStringLiteral("Drift Up")));
    CHECK(QFile::exists(tp::assetDir() + "/Drift Up.lvtrail"));
    REQUIRE(panel.deleteTrailPreset(QStringLiteral("Mine")));
    CHECK_FALSE(QFile::exists(tp::userDir() + "/Mine.lvtrail"));
    CHECK(blitter() == 40);
    REQUIRE(combo->count() == 3);
    CHECK(combo->itemText(0) == QStringLiteral("(custom)"));
    CHECK(KaraokePanel::trailPresetName().isEmpty());

    // --- Default brings back the bundled look, and its name
    vis.rememberKaraokeRevision();  // otherwise Default asks about the unsaved changes
    panel.applyDefaults();
    CHECK(blitter() == 35);
    CHECK(combo->currentText() == QStringLiteral("Drift Up"));
    CHECK(combo->count() == 2);

    // --- an own one with the name of a bundled one displaces it (and can be deleted)
    REQUIRE(panel.saveTrailPreset(QStringLiteral("Fall Back")));
    REQUIRE(tp::list().size() == 2);
    CHECK_FALSE(tp::find(QStringLiteral("Fall Back")).builtin);
    REQUIRE(panel.deleteTrailPreset(QStringLiteral("Fall Back")));
    CHECK(tp::find(QStringLiteral("Fall Back")).builtin);

    // --- for the chain: blends additively, carries the name
    {
        ChainNode list;
        REQUIRE(tp::load(tp::find(QStringLiteral("Fall Back")).path, list, nullptr));
        const ChainNode k = tp::forChain(list, QStringLiteral("Fall Back"));
        CHECK(std::get<lumi::multieffect::ListParams>(k.params).blendOut ==
              lumi::multieffect::BlendMode::Additive);
        CHECK(k.displayName == "Fall Back");
        CHECK(tp::same(k, list));  // the same list: name and blending do not count
    }

    tp::setRootForTesting(QString());
}

// S89 (job Patrik): favorites and "recently used" for preset files,
// one list each for the chain and for karaoke, in the QSettings.
TEST_CASE("PresetLists S89: favorites and the ten most recently used; separate per kind")
{
    UiEnvironment env;  // own, empty QSettings
    using lumi::ui::PresetKind;
    using L = lumi::ui::PresetLists;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const auto filePath = [&](int i) { return dir.filePath(QStringLiteral("p%1.lvfx").arg(i)); };

    CHECK(L::favorites(PresetKind::Chain).isEmpty());
    CHECK(L::mostRecent(PresetKind::Chain).isEmpty());

    // recent: most recent first, at most ten, no entry twice
    for (int i = 0; i < 12; ++i) L::rememberUsed(PresetKind::Chain, filePath(i));
    QStringList z = L::mostRecent(PresetKind::Chain);
    REQUIRE(z.size() == L::kMostRecentMax);
    CHECK(QFileInfo(z.first()) == QFileInfo(filePath(11)));
    CHECK(QFileInfo(z.last()) == QFileInfo(filePath(2)));
    L::rememberUsed(PresetKind::Chain, filePath(5));            // already in it: moves to the front
    L::rememberUsed(PresetKind::Chain, filePath(5).toUpper());  // another spelling = the same file
    z = L::mostRecent(PresetKind::Chain);
    CHECK(z.size() == L::kMostRecentMax);
    CHECK(L::position(z, filePath(5)) == 0);
    L::rememberUsed(PresetKind::Chain, QString());           // empty does not count
    CHECK(L::mostRecent(PresetKind::Chain).size() == L::kMostRecentMax);

    // favorites: set, take away, no duplicate, order of setting
    L::setFavorite(PresetKind::Chain, filePath(3), true);
    L::setFavorite(PresetKind::Chain, filePath(1), true);
    L::setFavorite(PresetKind::Chain, filePath(3).toUpper(), true);
    CHECK(L::favorites(PresetKind::Chain).size() == 2);
    CHECK(L::isFavorite(PresetKind::Chain, filePath(3)));
    CHECK(L::position(L::favorites(PresetKind::Chain), filePath(3)) == 0);
    L::setFavorite(PresetKind::Chain, filePath(3), false);
    CHECK_FALSE(L::isFavorite(PresetKind::Chain, filePath(3)));
    CHECK(L::isFavorite(PresetKind::Chain, filePath(1)));

    // the kinds share nothing
    CHECK(L::mostRecent(PresetKind::Karaoke).isEmpty());
    L::rememberUsed(PresetKind::Karaoke, dir.filePath(QStringLiteral("abend.lvkar")));
    L::setFavorite(PresetKind::Karaoke, dir.filePath(QStringLiteral("abend.lvkar")), true);
    CHECK(L::mostRecent(PresetKind::Karaoke).size() == 1);
    CHECK(L::favorites(PresetKind::Chain).size() == 1);

    // forget: from both lists of the kind
    L::forget(PresetKind::Chain, filePath(1));
    CHECK_FALSE(L::isFavorite(PresetKind::Chain, filePath(1)));
    CHECK(L::position(L::mostRecent(PresetKind::Chain), filePath(1)) < 0);
    CHECK(L::mostRecent(PresetKind::Karaoke).size() == 1);

    // the lists survive a "new program" (QSettings)
    CHECK(QSettings().value(QStringLiteral("presets/chain/recent")).toStringList().size() ==
          L::mostRecent(PresetKind::Chain).size());
}

// S89 (job Patrik): the preset row: running preset, favorites, recent;
// a selection loads at once (1a), the mouse wheel loads nothing, no deleting (2a).
TEST_CASE("PresetRow S89: current preset; favorites; recent — selection reports loading but the wheel does not")
{
    UiEnvironment env;
    using lumi::ui::PresetKind;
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
    const QString path = dir.filePath(QStringLiteral("Weg.lvfx"));  // does not exist
    PresetLists::rememberUsed(PresetKind::Chain, path);
    PresetLists::rememberUsed(PresetKind::Chain, two);
    PresetLists::rememberUsed(PresetKind::Chain, one);
    PresetLists::setFavorite(PresetKind::Chain, two, true);

    PresetRow row(PresetKind::Chain);
    showWindow(row);
    auto* combo = row.findChild<QComboBox*>(QStringLiteral("presetZeileCombo"));
    auto* star = row.findChild<QToolButton*>(QStringLiteral("presetZeileStern"));
    REQUIRE(combo != nullptr);
    REQUIRE(star != nullptr);
    QStringList loaded;
    int lists = 0;
    QObject::connect(&row, &PresetRow::loadFile, [&](const QString& p) { loaded.append(p); });
    QObject::connect(&row, &PresetRow::listsChanged, [&] { ++lists; });

    // Layout: running · header Favorites · Zwei · header Recent · Eins · Zwei · Weg
    REQUIRE(combo->count() == 7);
    CHECK(combo->itemText(0) == QStringLiteral("(new effect chain)"));
    CHECK(combo->itemText(2) == QStringLiteral("Zwei"));
    CHECK(combo->itemText(4) == QStringLiteral("Eins"));
    CHECK(combo->itemText(6) == QStringLiteral("Weg"));
    CHECK_FALSE(star->isEnabled());  // no favorite without a running preset
    // the header rows cannot be selected
    const auto* model = qobject_cast<QStandardItemModel*>(combo->model());
    REQUIRE(model != nullptr);
    CHECK(model->item(1)->flags() == Qt::NoItemFlags);
    CHECK(model->item(3)->flags() == Qt::NoItemFlags);

    // running preset + star for "changed"
    row.setRunning(one);
    CHECK(combo->itemText(0) == QStringLiteral("Eins"));
    CHECK(star->isEnabled());
    CHECK_FALSE(star->isChecked());
    row.setChanged(true);
    CHECK(combo->itemText(0) == QStringLiteral("Eins *"));
    row.setChanged(false);

    // a selection loads at once, and afterwards the row shows the running preset again
    emit combo->activated(2);
    REQUIRE(loaded.size() == 1);
    CHECK(QFileInfo(loaded[0]) == QFileInfo(two));
    CHECK(combo->currentIndex() == 0);
    // row 0 and header rows load nothing
    emit combo->activated(0);
    emit combo->activated(1);
    CHECK(loaded.size() == 1);

    // the mouse wheel loads nothing and changes nothing
    QWheelEvent rad(QPointF(5, 5), combo->mapToGlobal(QPointF(5, 5)), QPoint(), QPoint(0, -120),
                    Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(combo, &rad);
    CHECK(combo->currentIndex() == 0);
    CHECK(loaded.size() == 1);

    // a missing entry drops out of the lists when clicked (no loading)
    emit combo->activated(6);
    CHECK(loaded.size() == 1);
    CHECK(PresetLists::position(PresetLists::mostRecent(PresetKind::Chain), path) < 0);
    CHECK(combo->count() == 6);
    CHECK(lists == 1);

    // ★ makes the running preset a favorite and takes it away again
    star->setChecked(true);
    CHECK(PresetLists::isFavorite(PresetKind::Chain, one));
    CHECK(combo->count() == 7);
    star->setChecked(false);
    CHECK_FALSE(PresetLists::isFavorite(PresetKind::Chain, one));
    CHECK(lists == 3);

    // buttons report Load… / Save / Save As…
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

// S93 (request Patrik): the chain's dropdown always has an entry for a
// new, empty chain, directly below the running preset, before favorites and recent.
TEST_CASE("PaletteUi Panel S93: the dropdown of the chain always carries the entry for a new empty chain")
{
    UiEnvironment env;
    using lumi::ui::PresetKind;
    using L = lumi::ui::PresetLists;
    for (const QString& old : L::favorites(PresetKind::Chain)) L::setFavorite(PresetKind::Chain, old, false);
    for (const QString& old : L::mostRecent(PresetKind::Chain)) L::forget(PresetKind::Chain, old);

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

    // --- without a running preset, without lists: two rows
    row->setRunning(QString());
    REQUIRE(combo->count() == 2);
    CHECK(combo->itemText(1) == kNew);
    CHECK(combo->currentIndex() == 0);

    // --- selecting reports "new", once, no loading, and the dropdown shows
    //     the running one again (the window's confirmation can be answered with no)
    combo->setCurrentIndex(1);
    emit combo->activated(1);
    CHECK(fresh == 1);
    CHECK(loaded == 0);
    CHECK(combo->currentIndex() == 0);

    // --- with a running preset, favorite and recent: still row 1, nothing before it
    row->setRunning(QStringLiteral("C:/x/Mein Preset.lvfx"));
    L::setFavorite(PresetKind::Chain, QStringLiteral("C:/x/Liebling.lvfx"), true);
    L::rememberUsed(PresetKind::Chain, QStringLiteral("C:/x/Neulich.lvfx"));
    row->refresh();
    REQUIRE(combo->count() == 6);  // running, new, header, favorite, header, recent
    CHECK(combo->itemText(0) == QStringLiteral("Mein Preset"));
    CHECK(combo->itemText(1) == kNew);
    CHECK(combo->itemText(3) == QStringLiteral("Liebling"));
    emit combo->activated(1);
    CHECK(fresh == 2);

    // --- the star for unsaved changes still affects only row 0
    row->setChanged(true);
    CHECK(combo->itemText(0) == QStringLiteral("Mein Preset *"));
    CHECK(combo->itemText(1) == kNew);

    // --- the karaoke panel has no such entry
    lumi::ui::PresetRow karaoke(PresetKind::Karaoke);
    auto* kCombo = karaoke.findChild<QComboBox*>(QStringLiteral("presetZeileCombo"));
    REQUIRE(kCombo != nullptr);
    CHECK(kCombo->findText(kNew) < 0);

    L::setFavorite(PresetKind::Chain, QStringLiteral("C:/x/Liebling.lvfx"), false);
    L::forget(PresetKind::Chain, QStringLiteral("C:/x/Neulich.lvfx"));
}

// S89: the preset row in the Effect Chain panel is attached to the same paths as the
// File menu and the Effect Browser; it only reports, the window loads/saves.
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
        // S91: "Load…" (empty path) offers every preset in the dialog, including
        // .avs and .milk; a favorite with a path goes directly as a chain
        CHECK(e.anyPreset == e.path.empty());
    });
    // S91: which load path belongs to which file; panel and window ask the same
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

    // the window reports the running preset: the row shows it
    bus->publish(CurrentPresetChangedEvent{"C:/x/Mein Preset.lvfx"});
    CHECK(QFileInfo(row->running()).completeBaseName() == QStringLiteral("Mein Preset"));
    bus->publish(CurrentPresetChangedEvent{std::string()});
    CHECK(row->running().isEmpty());

    // the tabs of the karaoke panel have NO chain row (it has its own)
    MultiEffectPanel lyrics(p.services, MultiEffectPanel::KaraokeLyrics{});
    CHECK(lyrics.findChild<lumi::ui::PresetRow*>() == nullptr);
}

// S89, KE4: one switch for panel, menu and keyboard shortcut, and the
// status line "Preset shows its own lyrics" when the chain wins.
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

    // the action is in the keyboard shortcut table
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

    // --- switched from outside (menu, shortcut): renderer, setting, check box, reported once
    KaraokePanel::setKaraokeOn(bus, true);
    CHECK(MultiEffectVisualizer::karaokeLayer());
    CHECK(QSettings().value(QStringLiteral("karaoke/enabled")).toBool());
    CHECK(switchControl->isChecked());
    CHECK(reported == std::vector<bool>{true});  // the check box that follows does not report a second time

    // --- switched in the panel: the same path
    switchControl->setChecked(false);
    CHECK_FALSE(MultiEffectVisualizer::karaokeLayer());
    CHECK(reported == std::vector<bool>{true, false});

    // --- status line: the chain itself shows lyrics and the layer is on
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
    const auto setChain = [&](bool lyricsOn) {
        ChainNode root;
        root.params = lumi::multieffect::ListParams{};
        ChainNode lyr;
        lyr.params = lumi::multieffect::LyricsParams{};
        lyr.enabled = lyricsOn;
        root.children = {lyr};
        QMutexLocker lock(&mutex);
        vis.setChain(std::move(root));
    };
    const QString hint = QStringLiteral("Preset shows its own lyrics");
    setChain(true);
    CHECK(state->text().isEmpty());            // layer off: no hint
    switchControl->setChecked(true);
    CHECK(waitFor(hint));
    setChain(false);                           // Lyrics node off: the layer takes over
    CHECK(waitFor(QString()));
    setChain(true);
    CHECK(waitFor(hint));
    switchControl->setChecked(false);                 // layer off: the hint goes at once
    CHECK(state->text().isEmpty());

    MultiEffectVisualizer::setKaraokeLayer(false);
}

// S89, KE2 step 4: blend mode and strength of the layer were in the
// QSettings until S88; they move into the store once, the keys disappear.
TEST_CASE("Karaoke S89: old blend mode settings move into the store once")
{
    UiEnvironment env;  // own QSettings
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

    // nothing old there: nothing to do
    MultiEffectVisualizer::setKaraokeStore(store);
    CHECK_FALSE(MultiEffectVisualizer::applyOldKaraokeMix());
    CHECK_FALSE(QFile::exists(store));

    // old values, no store yet: it is written with them
    setOld();
    CHECK(MultiEffectVisualizer::applyOldKaraokeMix());
    REQUIRE(QFile::exists(store));
    CHECK_FALSE(QSettings().contains(QStringLiteral("karaoke/LineBlend")));
    CHECK_FALSE(QSettings().contains(QStringLiteral("karaoke/TrailBlend")));
    {
        MultiEffectVisualizer vis;  // loads the store
        const auto& lp = std::get<LyricsParams>(vis.karaokeChain().children[0].params);
        CHECK(lp.blend == 4);
        CHECK(lp.blendStrength == 50);
        const auto& tp =
            std::get<LyricsTrailParams>(vis.karaokeChain().children[1].children[2].params);
        CHECK(tp.blend == 3);
        CHECK(tp.blendStrength == 100);
    }
    // the process-wide default is back on the bundled one afterwards
    CHECK(MultiEffectVisualizer::karaokeMixMode(Part::Line) == 0);
    CHECK(MultiEffectVisualizer::karaokeMixMode(Part::Trail) == 1);

    // old values, but the store already exists: it counts, the keys go all the same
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
    // lowest visible row (the Milkdrop node has expanded sections)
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

// S121 (stage 19b): the Shape node in the panel: the Shape row with the
// bundled shapes, the Contour row with the contours of the file, the
// controls and the four script fields. `LUMIVIZ_SHAPE_PANEL_IMAGE=<datei.png>` stores
// an image of the panel.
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
    CHECK(shape().shape == "heart");  // a new node shows something right away

    p.tree->setCurrentItem(p.top(3));
    QCoreApplication::processEvents();
    auto* shapes = p.panel->findChild<QComboBox*>(QStringLiteral("shapeChoice"));
    REQUIRE(shapes != nullptr);
    // the six bundled shapes, the selected one is that of the node
    for (const char* name : {"circle", "square", "triangle", "star", "heart", "heart_and_star"})
        CHECK(shapes->findData(QString::fromLatin1(name)) >= 0);
    CHECK(shapes->currentData().toString() == QStringLiteral("heart"));
    CHECK(p.panel->findChild<QPushButton*>(QStringLiteral("shapeBrowse")) != nullptr);
    CHECK(p.panel->findChild<QLabel*>(QStringLiteral("shapeMissing")) == nullptr);
    auto* contours = p.panel->findChild<QComboBox*>(QStringLiteral("contour"));
    REQUIRE(contours != nullptr);
    CHECK(contours->count() == 2);  // All ticked and the one contour of the heart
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
    // every field carries its hint from EffectChain.hpp
    CHECK_FALSE(p.panel->findChild<QDoubleSpinBox*>(QStringLiteral("harmonics"))->toolTip().isEmpty());
    CHECK_FALSE(contours->toolTip().isEmpty());
    {
        const QString target = qEnvironmentVariable("LUMIVIZ_SHAPE_PANEL_IMAGE");
        if (!target.isEmpty())
        {
            // the page of the fields in full, not only the excerpt the panel shows
            QWidget* side = shapes;
            QScrollArea* roles = nullptr;
            for (QWidget* w = shapes; w != nullptr && roles == nullptr; w = w->parentWidget())
                roles = qobject_cast<QScrollArea*>(w);
            if (roles != nullptr && roles->widget() != nullptr) side = roles->widget();
            CHECK(side->grab().save(target));
        }
    }

    // --- select a contour: the node names its id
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

    // --- another shape: the contour selection falls back to "all"
    shapes = p.panel->findChild<QComboBox*>(QStringLiteral("shapeChoice"));
    REQUIRE(shapes != nullptr);
    const int star = shapes->findData(QStringLiteral("star"));
    shapes->setCurrentIndex(star);
    emit shapes->activated(star);
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();
    CHECK(shape().shape == "star");
    CHECK(shape().contour == 0);

    // --- a control writes into the node
    auto* harmonics = p.panel->findChild<QDoubleSpinBox*>(QStringLiteral("harmonics"));
    REQUIRE(harmonics != nullptr);
    harmonics->setValue(12.5);
    QCoreApplication::processEvents();
    CHECK(shape().harmonics == doctest::Approx(12.5f));
}

TEST_CASE("PaletteUi Panel A14b: Custom Shape on the empty area lands in the Milkdrop node")
{
    // Finding Patrik S80: after "insert Milkdrop" a shape was dragged; the tree
    // accepted it only directly below the last row (= Milkdrop section "Sprites"),
    // further down on the empty space nothing happened.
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
    // Finding Patrik S82: "Switch to this group" (= a structural change)
    // expanded the whole chain again.
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    REQUIRE(p.top(1)->childCount() > 0);
    REQUIRE(p.top(2)->childCount() > 0);  // Milkdrop: sections
    // a Milkdrop section WITH children (Waves always carries the base wave)
    int s = 0;
    while (s < p.top(2)->childCount() && p.top(2)->child(s)->childCount() == 0) ++s;
    REQUIRE(s < p.top(2)->childCount());
    p.top(1)->setExpanded(false);             // Effect List zu
    p.top(2)->child(s)->setExpanded(false);   // Milkdrop section collapsed
    const QString section = p.top(2)->child(s)->text(0);

    const QPoint farBelow(60, p.tree->viewport()->height() - 10);
    REQUIRE(p.drag("Clear", farBelow));  // rebuild of the tree
    REQUIRE(p.tree->topLevelItemCount() == 4);

    CHECK_FALSE(p.top(1)->isExpanded());
    CHECK(p.top(2)->isExpanded());  // was open, stays open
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
    // Between Clear (0) and the old list: a new list at position 1, empty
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
    CHECK(p.root().children.size() == 3);  // no chain node of its own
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

    // A10: list marked -> into it
    p.tree->setCurrentItem(p.top(1));
    select(*pal, indexOf("Clear"));
    button(*pal, QStringLiteral("Add"))->click();
    QCoreApplication::processEvents();
    CHECK(p.root().children[1].children.size() == 2);

    // A11: ordinary node marked -> below it
    p.tree->setCurrentItem(p.top(0));
    select(*pal, indexOf("Effect List"));
    button(*pal, QStringLiteral("Add"))->click();
    QCoreApplication::processEvents();
    REQUIRE(p.root().children.size() == 4);
    CHECK(actual<lumi::multieffect::ListParams>(p.root().children[1]));
    CHECK(pal->isVisible());  // A17 on the real panel
    snapshot(*p.panel, "A11_panel_nach_add");
}

// =============================================================================
// Part C: script editor
// =============================================================================

namespace
{
/// Foreground color the highlighter gave the character at `column` in `row`.
QColor colorAt(QTextDocument& doc, int row, int column)
{
    const QTextBlock block = doc.findBlockByNumber(row);
    for (const QTextLayout::FormatRange& r : block.layout()->formats())
        if (column >= r.start && column < r.start + r.length)
            return r.format.foreground().color();
    return {};
}
}  // namespace

// S92 (request Patrik): trail presets into the chain and out of it: the
// context menu of the chain tree. Directories redirected as in the test above.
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
    REQUIRE(p.root().children.size() == 3);  // node, list, node
    REQUIRE(std::holds_alternative<ListParams>(p.root().children[1].params));
    const auto has = [](const QMenu& m, const char* name) {
        return m.findChild<QAction*>(QLatin1String(name)) != nullptr;
    };

    // --- menu: on an ordinary node only "Add trail preset"
    {
        QMenu menu;
        p.panel->fillChainMenu(menu, {0});
        CHECK_FALSE(has(menu, "chainMenuSaveTrail"));
        const QList<QAction*> names =
            menu.findChildren<QAction*>(QStringLiteral("chainMenuAddTrailEntry"));
        REQUIRE(names.size() == 1);
        CHECK(names.first()->text() == QStringLiteral("Drift Up"));
        // insert: directly BELOW the node, as an Effect List, additive, with a name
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

    // --- the tree recognizes the trail list (Effect List with Lyrics Trail) and
    //     gives it the icon of the trail presets; an ordinary list not.
    //     (Checked by assignment and file: a QIcon from .ico is empty in the
    //     test process, S88.)
    CHECK(tp::isTrailList(p.root().children[1]));
    CHECK_FALSE(tp::isTrailList(p.root().children[2]));
    CHECK_FALSE(tp::isTrailList(p.root().children[0]));
    CHECK(p.top(1)->toolTip(2).startsWith(QStringLiteral("Trail list")));
    CHECK_FALSE(p.top(2)->toolTip(2).startsWith(QStringLiteral("Trail list")));
    CHECK(QFileInfo::exists(lumi::ui::presetIconDir() + QStringLiteral("/lumiviz_trail.ico")));
    CHECK(&lumi::ui::presetTypeIconForSuffix(QStringLiteral("lvtrail")) ==
          &lumi::ui::presetTypeIcon(lumi::ui::PresetIconKind::Trail));

    // --- on a list: into it, at the end; on the free space: at the end of the chain
    const std::size_t inList = p.root().children[2].children.size();
    REQUIRE(p.panel->insertTrailPreset(QStringLiteral("Drift Up"), {2}));
    REQUIRE(p.root().children[2].children.size() == inList + 1);
    CHECK(p.root().children[2].children.back().displayName == "Drift Up");
    REQUIRE(p.panel->insertTrailPreset(QStringLiteral("Drift Up"), {}));
    REQUIRE(p.root().children.size() == 5);
    CHECK(p.root().children.back().displayName == "Drift Up");
    CHECK_FALSE(p.panel->insertTrailPreset(QStringLiteral("Gibt es nicht"), {}));
    CHECK(p.root().children.size() == 5);

    // --- menu on an Effect List: "Save as trail preset…" is there
    {
        QMenu menu;
        p.panel->fillChainMenu(menu, {1});
        CHECK(has(menu, "chainMenuSaveTrail"));
        CHECK(menu.findChild<QMenu*>(QStringLiteral("chainMenuAddTrail")) != nullptr);
    }
    {
        QMenu menu;  // free space: only insert
        p.panel->fillChainMenu(menu, {});
        CHECK_FALSE(has(menu, "chainMenuSaveTrail"));
        CHECK(menu.findChild<QMenu*>(QStringLiteral("chainMenuAddTrail")) != nullptr);
    }

    // --- save: the inserted list, changed, as an own trail preset
    std::get<BlitterFeedbackParams>(p.vis.chain().children[1].children[0].params).scale = 41;
    CHECK_FALSE(p.panel->saveAsTrailPreset({0}, QStringLiteral("Kein Knoten")));  // not a list
    CHECK_FALSE(p.panel->saveAsTrailPreset({}, QStringLiteral("Wurzel")));
    REQUIRE(p.panel->saveAsTrailPreset({1}, QStringLiteral("From Chain")));
    const tp::Entry own = tp::find(QStringLiteral("From Chain"));
    REQUIRE_FALSE(own.path.isEmpty());
    CHECK_FALSE(own.builtin);
    ChainNode back;
    REQUIRE(tp::load(own.path, back, nullptr));
    // the way the layer needs it: does not blend itself, is called Karaoke Trail, same content
    CHECK(std::get<ListParams>(back.params).blendOut == BlendMode::Ignore);
    CHECK(back.displayName == "Karaoke Trail");
    REQUIRE(back.children.size() == 3);
    CHECK(std::get<BlitterFeedbackParams>(back.children[0].params).scale == 41);
    CHECK(tp::same(back, p.root().children[1]));
    // a list WITHOUT a Lyrics Trail gets one at the end when saved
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

// S93 (request Patrik): wave, shape and sprite by right click into the
// Milkdrop node; the sprite image as a full path; the frame field of the shape
// says that it runs per instance (decision 1a).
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
    const int kSection = 1000000;  // kMilkSectionBase of the panel

    // --- on an ordinary node and on the free space: none of it
    for (const QList<int>& place : {QList<int>{0}, QList<int>{1}, QList<int>{}})
    {
        QMenu menu;
        p.panel->fillChainMenu(menu, place);
        CHECK_FALSE(has(menu, "chainMenuMilkWave"));
        CHECK_FALSE(has(menu, "chainMenuMilkShape"));
        CHECK_FALSE(has(menu, "chainMenuMilkSprite"));
    }

    // --- on the Milkdrop node, on a section and on an element: all three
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
        QMenu menu;  // section Shapes
        p.panel->fillChainMenu(menu, {2, kSection + 2});
        REQUIRE(has(menu, "chainMenuMilkShape"));
        menu.findChild<QAction*>(QStringLiteral("chainMenuMilkShape"))->trigger();
        QCoreApplication::processEvents();
    }
    REQUIRE(milk().shapes.size() == shapes + 1);
    CHECK(milk().shapes.back().enabled);
    CHECK(p.root().children.size() == 3);  // none of it became a chain node
    {
        QMenu menu;  // the wave just created
        p.panel->fillChainMenu(menu, {2, kSection + 1, static_cast<int>(waveCount)});
        CHECK(has(menu, "chainMenuMilkSprite"));
    }

    // --- 1a: the new shape is marked, its frame field is called "per instance"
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

    // --- sprite with an image: the full path is in the Image field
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

    // --- the full path is found, even without a preset folder; a name without a
    //     folder still is not
    CHECK(lumi::milkdrop::resolveSpriteFile(QString(), image) == image);
    CHECK(lumi::milkdrop::resolveSpriteFile(QStringLiteral("C:/gibt/es/nicht"), image) == image);
    CHECK(lumi::milkdrop::resolveSpriteFile(QString(), QStringLiteral("stern.png")).isEmpty());
    CHECK(lumi::milkdrop::resolveSpriteFile(QString(), tmp.path() + "/fehlt.png").isEmpty());
    CHECK(lumi::milkdrop::resolveSpriteFile(tmp.path(), QStringLiteral("stern.png")) == image);

    // --- not a Milkdrop node: nothing happens
    CHECK_FALSE(p.panel->insertMilkElementAt(MilkElement::Shape, {0}));
    CHECK_FALSE(p.panel->insertMilkElementAt(MilkElement::Wave, {}));
    CHECK(milk().shapes.size() == shapes + 1);
}

// S93 (decision Patrik 2a): favorites and recently used presets are in the
// context menu of the chain tree and come INTO the chain as a preset link.
TEST_CASE("PaletteUi Panel S93: Add preset in the context menu inserts favorites and recent as a preset link")
{
    UiEnvironment env;
    using lumi::multieffect::HostGroupParams;
    using lumi::ui::PresetKind;
    using L = lumi::ui::PresetLists;
    for (const QString& old : L::favorites(PresetKind::Chain)) L::setFavorite(PresetKind::Chain, old, false);
    for (const QString& old : L::mostRecent(PresetKind::Chain)) L::forget(PresetKind::Chain, old);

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

    // --- without favorites and recent: the submenu is there, but nothing to select
    {
        QMenu menu;
        p.panel->fillChainMenu(menu, {0});
        auto* presets = menu.findChild<QMenu*>(QStringLiteral("chainMenuAddPreset"));
        REQUIRE(presets != nullptr);
        CHECK(presets->findChildren<QAction*>(QStringLiteral("chainMenuAddPresetEntry")).isEmpty());
    }

    L::setFavorite(PresetKind::Chain, favorite, true);
    L::rememberUsed(PresetKind::Chain, path);  // does not exist (any more)
    L::rememberUsed(PresetKind::Chain, recent);

    // --- favorite first, then recent (most recent first); the missing file is gray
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
        // on a node: directly below it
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

    // --- free space: at the end; on an Effect List: into it
    REQUIRE(p.panel->insertPresetLink(recent, {}));
    REQUIRE(p.root().children.size() == 5);
    CHECK(p.root().children.back().displayName == "Neulich");
    REQUIRE(std::holds_alternative<lumi::multieffect::ListParams>(p.root().children[2].params));
    const std::size_t inList = p.root().children[2].children.size();
    REQUIRE(p.panel->insertPresetLink(recent, {2}));
    CHECK(p.root().children[2].children.size() == inList + 1);
    CHECK(p.root().children.size() == 5);

    // --- inserting is not loading: the lists stay as they were
    CHECK(L::mostRecent(PresetKind::Chain).size() == 2);
    CHECK(L::position(L::mostRecent(PresetKind::Chain), recent) == 0);
    CHECK_FALSE(p.panel->insertPresetLink(QString(), {}));

    L::setFavorite(PresetKind::Chain, favorite, false);
    L::forget(PresetKind::Chain, recent);
    L::forget(PresetKind::Chain, path);
}

// S93 (request Patrik): the favorites and the recently used modules of the
// palette in the context menu of the chain tree, without the palette window.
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

    // --- nothing remembered: only the way to the palette
    {
        QMenu menu;
        p.panel->fillChainMenu(menu, {0});
        CHECK(entries(menu).isEmpty());
        CHECK(menu.findChild<QAction*>(QStringLiteral("chainMenuAddModuleAll")) != nullptr);
    }
    CHECK(EffectPaletteWindow::savedFavorites().isEmpty());
    CHECK(EffectPaletteWindow::savedRecent().isEmpty());

    // --- two favorites, one of them a Milkdrop element; a name that does not exist
    QSettings().setValue(kFav, QStringList{QStringLiteral("Clear"), QStringLiteral("Custom Wave"),
                                           QStringLiteral("Gibt es nicht")});
    REQUIRE(EffectPaletteWindow::savedFavorites().size() == 2);
    {
        QMenu menu;  // on an ordinary node
        p.panel->fillChainMenu(menu, {0});
        const QList<QAction*> e = entries(menu);
        REQUIRE(e.size() == 2);
        CHECK(e[0]->text() == QStringLiteral("Clear"));
        CHECK(e[0]->isEnabled());
        CHECK(e[1]->text() == QStringLiteral("Custom Wave"));
        CHECK_FALSE(e[1]->isEnabled());  // needs a Milkdrop node
        e[0]->trigger();                 // directly below the node
        QCoreApplication::processEvents();
    }
    REQUIRE(p.root().children.size() == 4);
    CHECK(p.root().children[1].params.index() == p.root().children[0].params.index());

    // --- what was inserted is now under "Recently used", even without the palette window
    REQUIRE(EffectPaletteWindow::savedRecent().size() == 1);
    CHECK(EffectPaletteWindow::savedRecent().first() == indexOf("Clear"));
    {
        QMenu menu;
        p.panel->fillChainMenu(menu, {0});
        CHECK(entries(menu).size() == 3);  // two favorites + one recent
    }

    // --- on the Milkdrop node the Milkdrop element works, and it lands IN the node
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

    // --- on an Effect List: into it; free space: at the end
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
    CHECK(colorAt(doc, 2, 0) == r);  // b  <- the finding S80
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
        QPalette pal = ed.palette();  // dark like the app, otherwise the colors are pale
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
// Part D: node presets in the editor (S83)
// =============================================================================

TEST_CASE("PaletteUi Panel D1: preset combo keeps the selection; editing -> (unsaved) – name")
{
    // Finding Patrik S83: after the selection the combo jumped back to
    // "(unchanged)" (the editor is rebuilt after loading), so "Delete selected"
    // could never take effect. Expected: the name stays, the first change shows
    // "(unsaved) – Name" (decision a), deleting still targets the source.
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

    // load a factory preset: the name stays after the rebuild
    combo()->setCurrentIndex(combo()->findText(QStringLiteral("Werk")));
    wait();
    CHECK(clearColor() == 1057856u);
    CHECK(combo()->currentText() == QStringLiteral("Werk"));
    CHECK_FALSE(deleteEntry()->isEnabled());  // bundled: not deletable

    // first change -> "(unsaved) – Werk"
    REQUIRE(onlyFirst() != nullptr);
    onlyFirst()->setChecked(true);
    wait();
    CHECK(combo()->currentIndex() == 0);
    CHECK(combo()->currentText() == QString::fromUtf8("(unsaved) – Werk"));

    // own preset: deleting enabled, even after a change
    combo()->setCurrentIndex(combo()->findText(QStringLiteral("Eigen *")));
    wait();
    CHECK(clearColor() == 0x123456u);
    CHECK(combo()->currentText() == QStringLiteral("Eigen *"));
    CHECK(deleteEntry()->isEnabled());
    onlyFirst()->setChecked(true);
    wait();
    CHECK(combo()->currentText() == QString::fromUtf8("(unsaved) – Eigen"));
    CHECK(deleteEntry()->isEnabled());

    // changing the node and back: the marker survives the rebuild
    p.tree->setCurrentItem(p.top(1));
    wait();
    p.tree->setCurrentItem(p.top(0));
    wait();
    CHECK(combo()->currentText() == QString::fromUtf8("(unsaved) – Eigen"));
    CHECK(deleteEntry()->isEnabled());

    // name/description do not belong to the preset: no "(unsaved)"
    combo()->setCurrentIndex(combo()->findText(QStringLiteral("Eigen *")));
    wait();
    REQUIRE(combo()->currentText() == QStringLiteral("Eigen *"));
    p.top(0)->setText(3, QStringLiteral("nur eine Notiz"));  // column Description
    wait();
    CHECK(combo()->currentText() == QStringLiteral("Eigen *"));
}

TEST_CASE("PaletteUi Panel D1b: a preset brings its song script along (S87)")
{
    // The song slot is on the node (ChainNode::songCode), not in the params.
    // It was always saved but never loaded, noticed with the
    // host switcher preset "Random Runtime", which rolls its random values in the song script.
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

    // partial preset without a song script: the existing one stays (merge)
    combo()->setCurrentIndex(combo()->findText(QStringLiteral("Ohne Song")));
    wait();
    CHECK(p.root().children[0].songCode == "x = 1;");
}

TEST_CASE("PaletteUi Panel D2: Custom Wave carries its own preset row (S83)")
{
    // Decision Patrik E3a: waves/shapes/sprites get presets.
    // The row is in the single view of the element; after loading
    // the editor stays there (rebuild through the full tree path).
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

    // Element item of the first custom wave: path {2, section 1, element 0}.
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
    CHECK(waveform().index == index);  // frame stays
    REQUIRE(combo() != nullptr);    // the editor is still in the element view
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
    // Request Patrik S83: code and parameters of the Milkdrop node get
    // presets too, for example the old LumiViz look (drift + blur + the
    // "previous" switches) in one go. Loading sets the fields, waves & co.
    // stay untouched.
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

    QTreeWidgetItem* item = nullptr;  // section Parameters: path {2, base + 5}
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
    CHECK(preset().waves.size() == waveCount);  // the rest of the preset stays
    REQUIRE(combo() != nullptr);             // the editor is still in the section
    CHECK(combo()->currentText() == QStringLiteral("Old Look"));

    auto* decay = p.panel->findChild<QDoubleSpinBox*>(QStringLiteral("decay"));
    REQUIRE(decay != nullptr);
    decay->setValue(decay->value() > 0.5 ? 0.5 : 0.9);
    wait();
    CHECK(combo()->currentText() == QString::fromUtf8("(unsaved) – Old Look"));
}

// --- Shader template row in the large editor (S84) --------------------------
//
// Finding Patrik S84: after the selection the combo jumped back to "— choose a template —",
// like the preset row before it. Now it shows the state.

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

/// Replace the text as when typing/pasting (through the cursor, triggers textChanged).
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
    CHECK(combo->currentText() == QStringLiteral("Alpha"));  // before: fell back to index 0

    replaceText(*editor, editor->toPlainText() + QStringLiteral(" // x"));
    CHECK(combo->currentText() == QString::fromUtf8("(unsaved) – Alpha"));

    // Back to the template text => clean again.
    replaceText(*editor, combo->itemData(alpha).toString());
    CHECK(combo->currentText() == QStringLiteral("Alpha"));

    // Ctrl+Z to the initial text => the state on opening, not "(unsaved) – Alpha".
    while (editor->document()->isUndoAvailable()) editor->undo();
    CHECK(editor->toPlainText() == QStringLiteral("// eigener Code"));
    CHECK(combo->currentText() == QStringLiteral("(none)"));

    // The status row is not a choice: it does not change the text.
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

// --- Dragging preset files: Effect Browser -> Effect Chain (S84) ---------------
//
// Plan S84 item 1: dragging a preset from the Effect Browser into the chain creates
// a preset link. The file travels as a file URL, the same form as from
// the Explorer.

namespace
{

/// Stores a small loadable chain as .lvfx (one Clear node).
QString writeLvfx(const QTemporaryDir& dir, const QString& name)
{
    ChainNode root;
    root.params = lumi::multieffect::ListParams{};
    root.children.push_back(PanelEnvironment::nodes("Clear"));
    const QString filePath = dir.filePath(name);
    REQUIRE(lumi::multieffect::saveChainToFile(root, filePath));
    return filePath;
}

/// Drag sequence to the viewport; false = the tree rejected the drag.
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
    const QString avs = dir.filePath(QStringLiteral("a.AVS"));  // upper case does not count
    REQUIRE(QFile::copy(lvfx, avs));
    REQUIRE(QDir(dir.path()).mkdir(QStringLiteral("ordner.milk")));  // folder with a preset extension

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
    CHECK_FALSE(k.last.paletteIndex.has_value());  // not a palette drop

    // Counter-check: the tree does not accept a file without a preset extension.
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

    // Onto the edge between Clear and list: at position 1
    const QRect second = p.tree->visualItemRect(p.top(1));
    std::unique_ptr<QMimeData> data(lumi::ui::fileMime({lvfx}));
    CHECK(sendDrop(p.tree->viewport(), *data, QPoint(second.center().x(), second.top() + 1)));
    REQUIRE(p.root().children.size() == 4);
    const ChainNode& fresh = p.root().children[1];
    const auto* hg = group(fresh);
    REQUIRE(hg != nullptr);
    CHECK(hg->verweis);  // a link, not a copy
    CHECK(QFileInfo(QString::fromStdString(hg->sourceFile)) == QFileInfo(lvfx));
    CHECK(fresh.displayName == "Intro");
    CHECK(actual<lumi::multieffect::ListParams>(p.root().children[2]));  // the old list moves down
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

// Finding Patrik S93: after the start the last active preset was not running. The
// Effect Browser loaded at the start what IT had remembered, and remembered only
// what was opened through itself. Since S93 (decision 1a) the main window saves and
// loads (UI/StartPreset.hpp); the browser only marks.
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

    // --- nothing saved: the default; if that does not exist either: nothing
    CHECK(QFileInfo(sp::select(defaultValue)) == QFileInfo(defaultValue));
    CHECK(sp::select(missing).isEmpty());
    CHECK(sp::select(QString()).isEmpty());

    // --- what the Effect Browser had remembered before S93 still counts
    QSettings().setValue(sp::oldKey(), old);
    CHECK(QFileInfo(sp::select(defaultValue)) == QFileInfo(old));

    // --- the saved one wins; empty (a new chain without a name) changes nothing
    sp::savePath(chain);
    CHECK(QFileInfo(sp::select(defaultValue)) == QFileInfo(chain));
    sp::savePath(QString());
    CHECK(QFileInfo(sp::savedPath()) == QFileInfo(chain));

    // --- the saved file is gone: the old entry, then the default
    sp::savePath(missing);
    CHECK(QFileInfo(sp::select(defaultValue)) == QFileInfo(old));
    QSettings().remove(sp::oldKey());
    CHECK(QFileInfo(sp::select(defaultValue)) == QFileInfo(defaultValue));

    // --- loading: the right path per extension, AVS and MilkDrop without a confirmation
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

// S101 (decision Patrik X1): `LumiViz.exe <file>`: which argument counts as a file
// and which load path it takes (UI/StartupFile.hpp). The main window
// calls this at the start; the window itself runs in no unit test.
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

    // --- the kind depends on the extension, regardless of upper and lower case
    CHECK(sd::kind(QStringLiteral("a.avs")) == sd::Kind::Preset);
    CHECK(sd::kind(QStringLiteral("a.MILK")) == sd::Kind::Preset);
    CHECK(sd::kind(QStringLiteral("a.lvfx2")) == sd::Kind::Preset);
    CHECK(sd::kind(karaoke) == sd::Kind::Karaoke);
    CHECK(sd::kind(composition) == sd::Kind::Composition);
    CHECK(sd::kind(foreign) == sd::Kind::None);
    CHECK(sd::kind(QString()) == sd::Kind::None);

    // --- without an argument, only switches, a missing or foreign file: none
    CHECK(sd::fromArguments({}).isEmpty());
    CHECK(sd::fromArguments({exe}).isEmpty());
    CHECK(sd::fromArguments({exe, QStringLiteral("-platform"), QStringLiteral("--x")}).isEmpty());
    CHECK(sd::fromArguments({exe, dir.filePath(QStringLiteral("Fehlt.lvfx"))}).isEmpty());
    CHECK(sd::fromArguments({exe, foreign}).isEmpty());
    CHECK(sd::fromArguments({exe, dir.path()}).isEmpty());  // a folder is not a file
    // the program name itself never counts
    CHECK(sd::fromArguments({chain}).isEmpty());

    // --- the first matching argument counts, switches and foreign ones before it are skipped
    CHECK(QFileInfo(sd::fromArguments({exe, chain})) == QFileInfo(chain));
    CHECK(QFileInfo(sd::fromArguments({exe, QStringLiteral("-style"), foreign, composition, chain})) ==
          QFileInfo(composition));
    CHECK(QFileInfo(sd::fromArguments({exe, chain})).isAbsolute());

    // --- the load path: at the start without a confirmation, otherwise the receiver asks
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
    // the caller opens a composition (composer seam N8), nobody opens a foreign one
    CHECK_FALSE(sd::openFile(*bus, QStringLiteral("C:/x/e.lvcomp"), true));
    CHECK_FALSE(sd::openFile(*bus, QStringLiteral("C:/x/f.txt"), true));
    REQUIRE(paths.size() == 5);
    CHECK(paths[0] == QStringLiteral("kette:C:/x/a.lvfx"));
    CHECK(paths[1] == QStringLiteral("avs+:C:/x/b.avs"));
    CHECK(paths[2] == QStringLiteral("avs?:C:/x/b.avs"));
    CHECK(paths[3] == QStringLiteral("milk?:C:/x/c.milk"));
    CHECK(paths[4] == QStringLiteral("karaoke:C:/x/d.lvkar"));
}

// S101 (decision Patrik KS1: a): the check box "Karaoke" in the Composer panel is
// the same switch as "Karaoke on" in the Karaoke panel, coupled through the
// event that every way of switching reports.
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
        auto* inKaraoke = karaokePanel.findChild<QCheckBox*>(QStringLiteral("karaokeSchalter"));
        auto* inComposer = composer.findChild<QCheckBox*>(QStringLiteral("composerKaraoke"));
        REQUIRE(inKaraoke != nullptr);
        REQUIRE(inComposer != nullptr);
        CHECK_FALSE(inKaraoke->isChecked());
        CHECK_FALSE(inComposer->isChecked());

        // checked in the composer: the layer is on, the Karaoke panel shows it
        inComposer->click();
        CHECK(MultiEffectVisualizer::karaokeLayer());
        CHECK(inKaraoke->isChecked());
        CHECK(QSettings().value(QStringLiteral("karaoke/enabled")).toBool());

        // switched off in the Karaoke panel: the check box in the composer follows
        inKaraoke->click();
        CHECK_FALSE(MultiEffectVisualizer::karaokeLayer());
        CHECK_FALSE(inComposer->isChecked());

        // menu and keyboard shortcut take the same path
        KaraokePanel::setKaraokeOn(bus, true);
        CHECK(inComposer->isChecked());
        CHECK(inKaraoke->isChecked());
        KaraokePanel::setKaraokeOn(bus, false);
        lumi::composer::Session::setBus(nullptr);  // the composer panel had set it
    }
    MultiEffectVisualizer::setKaraokeLayer(false);
    QSettings().setValue(QStringLiteral("karaoke/enabled"), previous);
}

// S101 (instruction Patrik, decision AM2: c): the mute button for announcements: the same button
// in the Player panel and in the Composer panel, one state; the profile
// comes from the dialog of the mute profiles.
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

        // the same button as the Player panel gets it (seam N18), and a second one
        QWidget* fromPanel = createMuteButton(services, nullptr);
        auto* a = qobject_cast<MuteButton*>(fromPanel);
        REQUIRE(a != nullptr);
        MuteButton b(services);
        CHECK(a->isCheckable());
        CHECK_FALSE(a->isChecked());
        CHECK_FALSE(b.isChecked());
        CHECK(a->toolTip().contains(QStringLiteral("(default)")));

        // one pressed: both show it, the level of the player goes down according to the default
        // (0.4 s to 0 %)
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
        // released on the other one: both go up, the sound comes back in 0.8 s
        b.click();
        CHECK_FALSE(a->isChecked());
        CHECK_FALSE(b.isChecked());
        time = 1200;
        switchControl.bar();
        CHECK(player->p == doctest::Approx(1.0f));

        // the dialog: set up a profile, save; it is selected afterwards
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
        // the default is in the fields; the shapes are the fade presets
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
        CHECK(deleteEntry->isEnabled());  // an own one
        MuteProfile loaded;
        REQUIRE(muteprofile::load(muteprofile::find(QStringLiteral("Probe")).filePath, loaded));
        CHECK(loaded.targetLevel == doctest::Approx(0.3));
        CHECK(loaded.fadeOutMs == 200);
        CHECK(loaded.fadeInMs == 500);
        CHECK(loaded.visualsFollow);
        CHECK(loaded.fadeOutShape.points.front().shape == CurveShape::SCurve);
        CHECK(same(dialog.profile(), loaded));

        // the button now switches according to this profile, and the visuals follow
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

// S101 (decisions Patrik X1: a, X1b: a): one running app per exe: the first
// start takes the lock and listens, every further one hands over its file
// (core/SingleInstance). The second start runs here in a thread of its own:
// the same channel and the same lock file as between two processes, except that
// it is one process.
TEST_CASE("PaletteUi S101: one running app per exe — the second start hands over its file")
{
    UiEnvironment env;
    using lumi::core::SingleInstance;

    // --- the name depends on exe and user, not on the spelling of the path
    const QString a = SingleInstance::nameFor(QStringLiteral("C:/Build/Release/LumiViz.exe"));
    CHECK(a == SingleInstance::nameFor(QStringLiteral("c:\\build\\RELEASE\\lumiviz.exe")));
    CHECK(a == SingleInstance::nameFor(QStringLiteral("C:/Build/Debug/../Release/LumiViz.exe")));
    CHECK(a != SingleInstance::nameFor(QStringLiteral("C:/Build/Debug/LumiViz.exe")));
    CHECK(a.startsWith(QStringLiteral("LumiViz-")));

    // --- the switch: only after the program name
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
        // the running app answers from its event loop
        while ((!done || (role == SingleInstance::Role::HandedOver && received.size() == previous)) &&
               clock.elapsed() < 10000)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        start.join();
        return role;
    };

    {
        // --- the first start: the running app
        SingleInstance first;
        QObject::connect(&first, &SingleInstance::fileHandedOver,
                         [&received](const QString& file) { received << file; });
        REQUIRE(first.start(name, QString(), 200) == SingleInstance::Role::First);
        CHECK(QFile::exists(SingleInstance::lockFile(name)));
        CHECK(received.isEmpty());

        // --- a second start with a file (space, umlaut): it arrives, the second start ends
        const QString file = QStringLiteral("C:/Presets/Mein Ordner/Größe 2.lvfx");
        CHECK(secondStart(file, 3000) == SingleInstance::Role::HandedOver);
        REQUIRE(received.size() == 1);
        CHECK(received[0] == file);

        // --- without a file: only the message "to the front" (empty)
        CHECK(secondStart(QString(), 3000) == SingleInstance::Role::HandedOver);
        REQUIRE(received.size() == 2);
        CHECK(received[1].isEmpty());
    }

    // --- the first app has quit: the next start is the running one again
    {
        SingleInstance next;
        CHECK(next.start(name, QStringLiteral("C:/x/a.lvfx"), 200) == SingleInstance::Role::First);
    }
    CHECK(received.size() == 2);

    // --- someone holds the lock but does not listen (hangs, or is only starting up):
    //     once the patience is over the new start runs on its own
    {
        QLockFile lock(SingleInstance::lockFile(name));
        lock.setStaleLockTime(0);
        REQUIRE(lock.tryLock(0));
        CHECK(secondStart(QStringLiteral("C:/x/a.lvfx"), 400) == SingleInstance::Role::Alone);
    }
    CHECK(received.size() == 2);
    QFile::remove(SingleInstance::lockFile(name));
}

// S93 (decision Patrik): the Effect Browser no longer loads anything at the start and
// does not change by itself to where the running preset comes from. If it shows
// that folder, it marks the preset; the button ◎ jumps there.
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
    CHECK(loaded == 0);  // the browser no longer launches anything at the start
    CHECK(browser.activePreset().isEmpty());

    QLineEdit* filePath = nullptr;
    for (QLineEdit* e : browser.findChildren<QLineEdit*>())
        if (e->placeholderText().startsWith(QStringLiteral("Folder path"))) filePath = e;
    REQUIRE(filePath != nullptr);
    auto* list = browser.findChild<QListWidget*>(QStringLiteral("effectBrowserListe"));
    REQUIRE(list != nullptr);
    auto* jump = browser.findChild<QPushButton*>(QStringLiteral("effectBrowserJump"));
    REQUIRE(jump != nullptr);
    CHECK_FALSE(jump->isEnabled());  // nothing is running
    const auto marked = [list] {
        const QListWidgetItem* it = list->currentItem();
        return it != nullptr ? QFileInfo(it->data(Qt::UserRole).toString()).fileName() : QString();
    };
    filePath->setText(here.path());
    emit filePath->returnPressed();
    REQUIRE(QDir(browser.folder()) == QDir(here.path()));

    // --- the running preset lies in the folder shown: marked, wherever it came from
    bus->publish(CurrentPresetChangedEvent{b.toStdString()});
    CHECK(QFileInfo(browser.activePreset()) == QFileInfo(b));
    CHECK(marked() == QStringLiteral("B.lvfx"));
    CHECK(jump->isEnabled());
    bus->publish(CurrentPresetChangedEvent{a.toStdString()});
    CHECK(marked() == QStringLiteral("A.lvfx"));

    // --- it comes from ANOTHER folder: the browser stays where it is
    bus->publish(CurrentPresetChangedEvent{farthest.toStdString()});
    CHECK(QFileInfo(browser.activePreset()) == QFileInfo(farthest));
    CHECK(QDir(browser.folder()) == QDir(here.path()));

    // --- the button jumps there and marks
    jump->click();
    CHECK(QDir(browser.folder()) == QDir(there.path()));
    CHECK(marked() == QStringLiteral("Fern.lvfx"));

    // --- back in the old folder nothing wrong is marked; a filter
    //     that hides the active preset is cleared on the jump
    filePath->setText(here.path());
    emit filePath->returnPressed();
    CHECK(marked() != QStringLiteral("Fern.lvfx"));
    auto* filter = browser.findChild<QComboBox*>(QStringLiteral("effectBrowserFilter"));
    REQUIRE(filter != nullptr);
    filter->setCurrentIndex(0);  // only AVS
    REQUIRE(browser.jumpToActivePreset());
    CHECK(QDir(browser.folder()) == QDir(there.path()));
    CHECK(marked() == QStringLiteral("Fern.lvfx"));

    // --- out of the view ★ Favorites (the active one is not a favorite)
    filter->setCurrentIndex(4);
    filePath->setText(here.path());
    REQUIRE(browser.jumpToActivePreset());
    CHECK(filter->currentIndex() != 4);
    CHECK(marked() == QStringLiteral("Fern.lvfx"));

    // --- a new chain without a name: nothing is marked, the button is inactive
    bus->publish(CurrentPresetChangedEvent{std::string()});
    CHECK(browser.activePreset().isEmpty());
    CHECK(list->currentItem() == nullptr);
    CHECK_FALSE(jump->isEnabled());
    CHECK_FALSE(browser.jumpToActivePreset());

    // --- the browser's folder is saved at once: a second one starts there,
    //     not in the folder of a running preset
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
    CHECK(list->model()->supportedDragActions() == Qt::CopyAction);  // never move

    std::unique_ptr<QMimeData> data(list->model()->mimeData({list->indexFromItem(file)}));
    REQUIRE(data != nullptr);
    const QStringList matches = lumi::ui::presetFiles(data.get());
    REQUIRE(matches.size() == 1);
    CHECK(QFileInfo(matches[0]) == QFileInfo(lvfx));
    // A folder alone gives no drag data.
    std::unique_ptr<QMimeData> empty(list->model()->mimeData({list->indexFromItem(folder)}));
    CHECK(empty == nullptr);
}

// S89: karaoke presets (.lvkar) in the Effect Browser: a type of their own: a
// double click requests loading into the karaoke layer (not into the chain),
// the file cannot be dragged into the chain, and the karaoke panel reads the
// layer anew when it was replaced from outside.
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

    // --- assignment: type and icon
    CHECK(QFileInfo::exists(lumi::ui::presetIconDir() + QStringLiteral("/lumiviz_karaoke.ico")));
    // when browsing (preset.next) a karaoke preset does not count as a preset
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
    REQUIRE(entry != nullptr);  // the filter "All" shows the file
    CHECK(entry->data(Qt::UserRole + 1).toInt() == ImportBrowserPanel::Type_Karaoke);

    // cannot be dragged into the chain
    std::unique_ptr<QMimeData> empty(list->model()->mimeData({list->indexFromItem(entry)}));
    CHECK(empty == nullptr);

    // double click: karaoke event with the path, NO chain loading
    emit list->itemDoubleClicked(entry);
    REQUIRE(karaoke.size() == 1);
    CHECK(QFileInfo(QString::fromStdString(karaoke[0])) == QFileInfo(lvkar));
    CHECK(chains == 0);

    // --- the karaoke panel reads the layer replaced from outside anew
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
    // the way the window does it: load, then report
    REQUIRE(vis.loadKaraokeFile(lvkar));
    bus->publish(KaraokeLayerChangedEvent{});
    QCoreApplication::processEvents();
    yShift = editor->findChild<QSpinBox*>(QStringLiteral("yShift"));
    REQUIRE(yShift != nullptr);
    CHECK(yShift->value() == -33);
}

// S100, composer seam N8 (decisions Patrik I1 a, I2, I2b a): compositions
// (.lvcomp) in the Effect Browser: a kind of their own with their own icon (the fan with
// a timeline); a double click reports "open composition" with the path. A
// composition is not a preset: not in browsing, not a favorite, not draggable.
TEST_CASE("Composer S100: .lvcomp in the Effect Browser — own icon; double-click opens; no preset")
{
    UiEnvironment env;
    QTemporaryDir dir;
    const QString lvfx = writeLvfx(dir, QStringLiteral("Intro.lvfx"));
    const QString lvcomp = dir.filePath(QStringLiteral("Abend.lvcomp"));
    {
        QFile file(lvcomp);
        REQUIRE(file.open(QIODevice::WriteOnly));
        file.write("{}");  // the browser does not read the file, it only lists it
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

    // --- assignment: icon file, extension, browsing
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
    REQUIRE(entry != nullptr);  // the filter "All" shows the file
    CHECK(entry->data(Qt::UserRole + 1).toInt() == ImportBrowserPanel::Type_Composition);

    // cannot be dragged into the chain, not a favorite
    std::unique_ptr<QMimeData> empty(list->model()->mimeData({list->indexFromItem(entry)}));
    CHECK(empty == nullptr);
    CHECK_FALSE(browser.toggleFavorite(list->row(entry)));

    // double click: "open composition" with the path, NO chain loading
    emit list->itemDoubleClicked(entry);
    REQUIRE(opened.size() == 1);
    CHECK(QFileInfo(QString::fromStdString(opened[0])) == QFileInfo(lvcomp));
    CHECK(chains == 0);
}

// S92: the three decisions on the open questions from S89 (1a, 2a, 4a).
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

    // --- 2a: the store of the running layer is not a preset; the browser does not show it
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
        // Counter-check: without a store set, `current.lvkar` is a file like any other
        CHECK(names().contains(QStringLiteral("current.lvkar")));
        MultiEffectVisualizer::setKaraokeStore(store);
        const QStringList with = names();
        CHECK_FALSE(with.contains(QStringLiteral("current.lvkar")));
        CHECK(with.contains(QStringLiteral("Abend.lvkar")));
        MultiEffectVisualizer::setKaraokeStore(QString());
    }

    // --- 1a: the double click path loads AND switches the layer on
    {
        MultiEffectVisualizer vis;
        QMutex mutex;
        std::vector<bool> reported;
        const auto subscription = bus->subscribeScoped<KaraokeEnabledChangedEvent>(
            [&](const KaraokeEnabledChangedEvent& e) { reported.push_back(e.enabled); });
        const KaraokePanel::Target target{&vis, &mutex, bus, nullptr};
        MultiEffectVisualizer::setKaraokeLayer(false);
        // a load error leaves the switch as it is
        CHECK_FALSE(KaraokePanel::loadAndShowKaraokeFile(target, dir.filePath("fehlt.lvkar")));
        CHECK_FALSE(MultiEffectVisualizer::karaokeLayer());
        CHECK(reported.empty());
        REQUIRE(KaraokePanel::loadAndShowKaraokeFile(target, lvkar));
        CHECK(MultiEffectVisualizer::karaokeLayer());
        REQUIRE(reported.size() == 1);
        CHECK(reported[0]);
        // already on: load without reporting again
        REQUIRE(KaraokePanel::loadAndShowKaraokeFile(target, lvkar));
        CHECK(reported.size() == 1);
        // the path of the panel (dropdown, Load…) does NOT switch
        MultiEffectVisualizer::setKaraokeLayer(false);
        REQUIRE(KaraokePanel::loadKaraokeFile(target, lvkar));
        CHECK_FALSE(MultiEffectVisualizer::karaokeLayer());
    }

    // --- 4a: Ctrl+K is inactive in the text field, other Ctrl combinations still work there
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
        // the rule for all others stays: modified takes effect, unmodified belongs to the text
        CHECK_FALSE(ShortcutManager::belongsToTextField(ctrlK, false, false));
        CHECK_FALSE(ShortcutManager::belongsToTextField(QKeySequence(QStringLiteral("Ctrl+Right")),
                                                        false, false));
        CHECK(ShortcutManager::belongsToTextField(QKeySequence(QStringLiteral("Space")), false, false));
        CHECK(ShortcutManager::belongsToTextField(QKeySequence(QStringLiteral("Shift+K")), false, false));
        CHECK(ShortcutManager::belongsToTextField(QKeySequence(), false, false));
        // the key capture field swallows everything
        CHECK(ShortcutManager::belongsToTextField(QKeySequence(QStringLiteral("Ctrl+Right")), false, true));
    }

    MultiEffectVisualizer::setKaraokeLayer(false);
    MultiEffectVisualizer::setKaraokeStore(QString());
}

// S91 (decision F1 a): favorites in the Effect Browser: a star before the name,
// setting / taking away without loading, and the view "★ Favorites" with all
// favorites from all folders, which the hotkeys browse through.
TEST_CASE("PaletteUi S91: Effect Browser — mark favorites; toggle; view Favorites")
{
    UiEnvironment env;
    using lumi::ui::PresetKind;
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
    const QString path = dir2.filePath(QStringLiteral("weg.avs"));  // does not exist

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

    // --- folder view: no star yet
    REQUIRE(series(QStringLiteral("Anfang.lvfx")) >= 0);
    REQUIRE(series(QStringLiteral("Bogen.lvfx")) >= 0);
    CHECK_FALSE(browser.favoritesView());

    // --- toggling without loading: star before the name, list of the preset row, message
    REQUIRE(browser.toggleFavorite(series(QStringLiteral("Anfang.lvfx"))));
    CHECK(PresetLists::isFavorite(PresetKind::Chain, a));
    CHECK(series(QString::fromUtf8("★ Anfang.lvfx")) >= 0);
    CHECK(series(QStringLiteral("Bogen.lvfx")) >= 0);  // the neighbor stays without
    CHECK(lists == 1);
    CHECK(loaded.isEmpty());
    // ".." and folders are not presets
    CHECK_FALSE(browser.toggleFavorite(series(QStringLiteral(".."))));
    CHECK_FALSE(browser.toggleFavorite(-1));
    // a star from outside (preset row) arrives
    PresetLists::setFavorite(PresetKind::Chain, b, true);
    bus->publish(PresetListsChangedEvent{});
    CHECK(series(QString::fromUtf8("★ Bogen.lvfx")) >= 0);
    PresetLists::setFavorite(PresetKind::Chain, b, false);

    // --- view "★ Favorites": all favorites from all folders, by name,
    //     karaoke favorites included, a missing file is still listed
    PresetLists::setFavorite(PresetKind::Chain, c, true);
    PresetLists::setFavorite(PresetKind::Karaoke, k, true);
    PresetLists::setFavorite(PresetKind::Chain, path, true);
    browser.setFavoritesView(true);
    CHECK(browser.favoritesView());
    CHECK(filter->currentText().contains(QStringLiteral("Favorites")));
    CHECK(texts() == QStringList{QStringLiteral("Anfang.lvfx"), QStringLiteral("Chor.lvfx"),
                                 QStringLiteral("Karaoke.lvkar"), QStringLiteral("weg.avs")});
    CHECK(list->item(2)->data(Qt::UserRole + 1).toInt() == ImportBrowserPanel::Type_Karaoke);
    CHECK_FALSE(filePath->isEnabled());  // no folder in this view

    // --- the hotkeys browse through the favorites (karaoke does not count as a preset)
    bus->publish(PresetStepEvent{1});
    bus->publish(PresetStepEvent{1});
    CHECK(loaded == QStringList{QStringLiteral("Anfang.lvfx"), QStringLiteral("Chor.lvfx")});
    // the next one would be the missing file: it drops out of list and favorites, nothing is loaded
    const int listsBefore = lists;
    bus->publish(PresetStepEvent{1});
    CHECK(imports == 0);
    CHECK_FALSE(PresetLists::isFavorite(PresetKind::Chain, path));
    CHECK(lists == listsBefore + 1);
    CHECK(texts() == QStringList{QStringLiteral("Anfang.lvfx"), QStringLiteral("Chor.lvfx"),
                                 QStringLiteral("Karaoke.lvkar")});

    // --- taking away a favorite in the view: it disappears
    REQUIRE(browser.toggleFavorite(series(QStringLiteral("Anfang.lvfx"))));
    CHECK_FALSE(PresetLists::isFavorite(PresetKind::Chain, a));
    CHECK(texts() == QStringList{QStringLiteral("Chor.lvfx"), QStringLiteral("Karaoke.lvkar")});
    // the karaoke favorite goes into ITS list
    REQUIRE(browser.toggleFavorite(series(QStringLiteral("Karaoke.lvkar"))));
    CHECK_FALSE(PresetLists::isFavorite(PresetKind::Karaoke, k));
    CHECK(PresetLists::isFavorite(PresetKind::Chain, c));

    snapshot(browser, "S91_effect_browser_favoriten");

    // --- back: the folder from before again, without the star on Anfang
    browser.setFavoritesView(false);
    CHECK(filePath->isEnabled());
    CHECK(QFileInfo(filePath->text()) == QFileInfo(dir1.path()));
    CHECK(series(QStringLiteral("Anfang.lvfx")) >= 0);
    CHECK(series(QStringLiteral("Bogen.lvfx")) >= 0);
}

// --- Dragging audio: Audio Browser, Playlist, Player, visualization (S84) ------
//
// Decisions Patrik S84: 1a the playlist accepts and gives away; a drop on Player/
// visualization jumps to the entry (if it is missing, it is appended);
// 2a double click in the Audio Browser = append + play; 3a icons per family.

namespace
{

/// Dummy player: only records which entry is to be played.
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
    int lastJump = -1;  ///< S87: where the last jump went
    void seek(int ms) override { lastJump = ms; }
    void seekFraction(float) override {}
    void seekRelative(int) override {}
    float tempoValue = 1.0F;  ///< S91: tempo set last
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

/// Services with a real playlist and a dummy player, plus files in a
/// temp folder (content does not matter: the playlist only checks whether the file exists).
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
    CHECK(PlaylistPanel::newOrder(5, {1, 2}, 2) == V{0, 1, 2, 3, 4});  // onto itself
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
        CHECK(qAlpha(image.pixel(32, 32)) > 0);  // drawn, not empty
        seen.insert(icon.pixmap(64, 64).cacheKey());
        const QString d = snapshotFolder();
        if (!d.isEmpty()) image.save(d + QStringLiteral("/audio_icon_%1.png").arg(e));
    }
    CHECK(seen.size() == 6);  // no two families share an image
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
    CHECK(a.playlist->count() == 2);  // not appended twice
    CHECK(a.player->played == QList<int>{1, 0});
}

TEST_CASE("PaletteUi S84: playDrop — playlist row applies exactly and foreign files do nothing")
{
    UiEnvironment env;
    AudioEnvironment a;
    const QString songFile = a.file(QStringLiteral("lied.mp3"));
    a.playlist->addTrack(songFile);
    a.playlist->addTrack(a.file(QStringLiteral("anderes.mp3")));
    a.playlist->addTrack(songFile);  // duplicate at row 2

    std::unique_ptr<QMimeData> row(lumi::ui::fileMime({songFile}));
    row->setData(QString::fromUtf8(lumi::ui::kPlaylistRowsMime), "2");
    CHECK(lumi::ui::playDrop(row.get(), a.services));
    CHECK(a.player->played == QList<int>{2});  // not the first match (0)

    // Counter-check: not an audio file -> nothing played, nothing appended.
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

    // Dragging out: file URLs + row numbers (for duplicates)
    std::unique_ptr<QMimeData> data(list->model()->mimeData(
        {list->model()->index(2, 0), list->model()->index(0, 0)}));
    REQUIRE(data != nullptr);
    CHECK(lumi::ui::playlistRows(data.get()) == QList<int>{0, 2});
    CHECK(lumi::ui::audioFiles(data.get(), a.services) == QStringList{s0, s2});

    // Files from outside: insert before row 1
    const QString fresh = a.file(QStringLiteral("neu.wav"));
    std::unique_ptr<QMimeData> outer(lumi::ui::fileMime({fresh}));
    const QRect second = list->visualItemRect(list->item(1));
    CHECK(sendDrop(list->viewport(), *outer, QPoint(second.center().x(), second.top() + 1)));
    CHECK(playlistPaths(*a.playlist) == QStringList{s0, fresh, s1, s2});
    CHECK(list->count() == 4);  // list rebuilt from the service
    CHECK(a.player->played.isEmpty());  // dragging into the playlist does not play

    // Reordering (finding S84: before that only in the display): row 0 to the end,
    // in the SERVICE, the list follows.
    PlaylistPanel::moveRows(*a.playlist, {0}, 4);
    CHECK(playlistPaths(*a.playlist) == QStringList{fresh, s1, s2, s0});
    REQUIRE(list->count() == 4);
    CHECK(list->item(3)->data(Qt::UserRole).toString() == s0);
    PlaylistPanel::moveRows(*a.playlist, {2, 3}, 0);
    CHECK(playlistPaths(*a.playlist) == QStringList{s2, s0, fresh, s1});
}

// S93 (request Patrik): as the Effect Browser does with the running preset, the Audio
// Browser marks the running title if its folder shows it, never changes
// the folder by itself, and the button ◎ jumps there.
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
    CHECK_FALSE(jump->isEnabled());  // no title loaded
    CHECK_FALSE(browser.jumpToCurrentTitle());
    const auto marked = [list] {
        const QListWidgetItem* it = list->currentItem();
        return it != nullptr ? it->text() : QString();
    };
    filePath->setText(a.dir.path());
    emit filePath->returnPressed();
    REQUIRE(QDir(browser.folder()) == QDir(a.dir.path()));

    // --- the running title lies in the folder shown: marked
    notify(two);
    CHECK(QFileInfo(browser.currentTitle()) == QFileInfo(two));
    CHECK(marked() == QStringLiteral("zwei.mp3"));
    CHECK(jump->isEnabled());
    notify(one);
    CHECK(marked() == QStringLiteral("eins.mp3"));

    // --- it comes from another folder: the browser stays where it is
    notify(farthest);
    CHECK(QFileInfo(browser.currentTitle()) == QFileInfo(farthest));
    CHECK(QDir(browser.folder()) == QDir(a.dir.path()));

    // --- the button jumps there and marks
    jump->click();
    CHECK(QDir(browser.folder()) == QDir(a.dir.path() + QStringLiteral("/Album")));
    CHECK(marked() == QStringLiteral("fern.mp3"));

    // --- a search text that hides it is cleared on the jump
    filePath->setText(a.dir.path());
    emit filePath->returnPressed();
    search->setText(QStringLiteral("gibt es nicht"));
    REQUIRE(browser.jumpToCurrentTitle());
    CHECK(search->text().isEmpty());
    CHECK(marked() == QStringLiteral("fern.mp3"));

    // --- nothing plays, marking does not start playback of anything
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
        CHECK(t != QStringLiteral("notiz.txt"));  // only playable files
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
    CHECK(list->row(entry) > list->row(song));  // the loops come after the songs
    CHECK(entry->data(Qt::UserRole + 1).toInt() == AudioBrowserPanel::Type_Loop);
    CHECK(QFileInfo(entry->data(Qt::UserRole).toString()) == QFileInfo(loop));
    CHECK_FALSE(entry->icon().isNull());
    // S120: the file icon of the loops (the mark with a step grid), no
    // longer the circular arrow of the system
    const QIcon marker = lumi::ui::fileKindIcon(QStringLiteral("lvloop"));
    REQUIRE_FALSE(marker.isNull());
    CHECK(entry->icon().pixmap(32, 32).toImage() == marker.pixmap(32, 32).toImage());
    CHECK(entry->icon().pixmap(32, 32).toImage()
          != browser.style()->standardIcon(QStyle::SP_BrowserReload).pixmap(32, 32).toImage());
    // the eight file icons from S120 are with the others; what does not exist is a null icon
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

    // it travels as a file URL; it is not a song
    CHECK(entry->flags().testFlag(Qt::ItemIsDragEnabled));
    std::unique_ptr<QMimeData> data(list->model()->mimeData({list->indexFromItem(entry)}));
    REQUIRE(data != nullptr);
    REQUIRE(data->urls().size() == 1);
    CHECK(QFileInfo(data->urls().first().toLocalFile()) == QFileInfo(loop));
    CHECK(lumi::ui::audioFiles(data.get(), a.services).isEmpty());

    // the double click: to the Loop panel, not into the playlist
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
    // Red PNG as the front cover in an ID3v2.3 tag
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
    // The loader runs in the background: wait up to 5 s for the cover.
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < 5000 && center(entry("mit.mp3")) != QColor(Qt::red))
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(10);
    }
    REQUIRE(entry("mit.mp3") != nullptr);
    CHECK(center(entry("mit.mp3")) == QColor(Qt::red));
    // Counter-check: without a cover the type icon stays (not red, not empty)
    REQUIRE(entry("ohne.mp3") != nullptr);
    CHECK_FALSE(entry("ohne.mp3")->icon().isNull());
    CHECK(center(entry("ohne.mp3")) != QColor(Qt::red));
    snapshot(browser, "S84_audio_browser_cover");
}

TEST_CASE("PaletteUi S84 F5: highlighter colors module fields after the module reference")
{
    // Block F (F5): since F2 every field is scriptable; the highlighter knows
    // the names from the reference of the module. Counter-check: without module categories
    // `onbeatrandom` stays uncolored (unknown identifier).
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

    QTextDocument reference;  // a globally known in/out variable
    reference.setPlainText(QStringLiteral("zoom = 1;"));
    lumi::scriptedit::EelHighlighter hlRef(&reference);
    hlRef.rehighlight();

    REQUIRE(colorAt(reference, 0, 0).isValid());
    CHECK(colorAt(with, 0, 0) == colorAt(reference, 0, 0));
    CHECK_FALSE(colorAt(without, 0, 0).isValid());
}

// Block F, F4 (S85): "~" button on modulatable field rows: the dialog sets the
// modulation on the node, then "Modulation active" appears, removing cleans up.
TEST_CASE("PaletteUi S85 F4: set; toggle and remove modulation with the ~ button")
{
    UiEnvironment env;
    PanelEnvironment p;
    REQUIRE(p.tree != nullptr);
    const auto wait = [] {
        for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
    };
    // The first node becomes a Bloom: intensity (modulatable), post (switch),
    // downsample (structure); the last two get no button
    p.vis.chain().children[0].params = lumi::multieffect::BloomParams{};
    p.tree->setCurrentItem(p.top(0));
    wait();
    auto* button = p.panel->findChild<QToolButton*>(QStringLiteral("mod_intensity"));
    REQUIRE(button != nullptr);
    CHECK_FALSE(button->isChecked());
    CHECK(p.panel->findChild<QToolButton*>(QStringLiteral("mod_post")) == nullptr);
    CHECK(p.panel->findChild<QToolButton*>(QStringLiteral("mod_downsample")) == nullptr);
    CHECK(p.panel->findChild<QCheckBox*>(QStringLiteral("modulationActive")) == nullptr);
    // The field itself can still be found under its contract name
    CHECK(p.panel->findChild<QDoubleSpinBox*>(QStringLiteral("intensity")) != nullptr);

    // Dialog: source LFO square, depth 0.2, OK
    // No REQUIRE/CHECK in the timer: an exception across the Qt loop
    // ends the process. The dialog is found by its name; the test checks the
    // result afterwards on the node.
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
    // Rebuild the page (select the node again): button marked, switch there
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

    // Remove (look up the button afresh: the switch may have rebuilt the page)
    button = p.panel->findChild<QToolButton*>(QStringLiteral("mod_intensity"));
    REQUIRE(button != nullptr);
    operate(-1, 0.0, "modRemove");
    button->click();
    wait();
    CHECK(dialogSeen);
    CHECK(p.root().children[0].mods.empty());
}

// Block F, F4c (S86): SuperScope and Effect List have no script carrier,
// their number fields carry the "~" button all the same; selection fields and switches do not.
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

    // F4b (S86): color fields carry the button as well
    p.vis.chain().children[0].params = lumi::multieffect::ClearParams{};
    p.tree->setCurrentItem(p.top(1));
    wait();
    p.tree->setCurrentItem(p.top(0));
    wait();
    CHECK(hasButton("color"));
    CHECK_FALSE(hasButton("onlyFirst"));
}

// S85 (request Patrik): the info page of a script slot starts with its
// timing (once, per frame, per beat, per point …). Guard: EVERY slot field that
// the panel creates with addScript gets a text; a new slot without a
// description is caught here.
// S86 (finding Patrik): the row "Lyrics" in the editor was at the state from when
// the page was opened and reported "not found" while a text had long been running.
// It now keeps up; "Open folder" is only enabled for a file of its own.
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
    // S87 (request Patrik): the details are shown as a table, one field per detail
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

    // S87: as long as an online fetch is running, it says so, also while the
    // service asks for patience; after that the result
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

    // the text comes AFTER the page is opened (title change, online match)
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

    // S88: offset of this title only: a form row of its own, locked without a title,
    // follows the title and records an input (QSettings/AppData isolated)
    auto* offset = p.panel->findChild<QSpinBox*>(QStringLiteral("lyricsTrackOffset"));
    auto* assignButton = p.panel->findChild<QToolButton*>(QStringLiteral("lyricsAssignFile"));
    REQUIRE(offset != nullptr);
    REQUIRE(assignButton != nullptr);
    CHECK_FALSE(offset->isEnabled());  // Counter-check: no title is running
    CHECK_FALSE(assignButton->isEnabled());
    TrackInfo title;
    title.filePath = QStringLiteral("C:/Musik/lied.mp3");
    title.title = QStringLiteral("Lied S88 Versatz");
    title.artist = QStringLiteral("Wer");
    lumi::audio::setRunningTitle(title);
    MultiEffectVisualizer::setLyricsTitleOffset(250);  // as on a song change
    wait(700);
    CHECK(offset->isEnabled());
    CHECK(assignButton->isEnabled());
    CHECK(offset->value() == 250);
    CHECK(lumi::audio::lyricsTitleOffsetMs(title) == 0);  // following up writes nothing
    offset->setValue(-100);
    CHECK(MultiEffectVisualizer::lyricsTitleOffsetMs() == -100);
    CHECK(lumi::audio::lyricsTitleOffsetMs(title) == -100);
    snapshot(*offset->parentWidget(), "lyrics_editor_s88");  // the editor, not the panel
    offset->setValue(0);  // removes the entry again
    CHECK(lumi::audio::lyricsTitleOffsetMs(title) == 0);
    lumi::audio::setRunningTitle(TrackInfo{});

    // fetched from the network: the note from the file has its own field
    s.origin = "LRCLIB id 7, fetched 2026-10-01";
    MultiEffectVisualizer::setLyrics(s);
    wait(700);
    CHECK(origin->text() == QStringLiteral("LRCLIB id 7, fetched 2026-10-01"));
    s.origin.clear();

    // embedded, unsynchronized text: no file, no folder to open
    s = ly::readLrc("eins\nzwei\ndrei\n");
    s.source = "embedded";
    MultiEffectVisualizer::setLyrics(s);
    wait(700);
    CHECK(source->text() == QStringLiteral("embedded"));
    CHECK(bar->text() == QStringLiteral("not synced"));
    CHECK(rows->text() == QStringLiteral("3"));
    CHECK(file->text() == tick);
    CHECK_FALSE(folder->isEnabled());

    // an existing text takes precedence: the status of a fetch does not overwrite it
    MultiEffectVisualizer::setLyricsFetch(ly::Fetch::Loading);
    wait(700);
    CHECK(status->text() == QStringLiteral("Lyrics loaded"));

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::setLyricsFetch(ly::Fetch::Idle);
}

// S87 (request Patrik): the playlist shows the length per title
TEST_CASE("PaletteUi S87: playlist — duration as m:ss and from one hour on h:mm:ss")
{
    CHECK(PlaylistPanel::durationText(0).isEmpty());   // not read yet / not readable
    CHECK(PlaylistPanel::durationText(-5).isEmpty());
    CHECK(PlaylistPanel::durationText(7000) == QStringLiteral("0:07"));
    CHECK(PlaylistPanel::durationText(187400) == QStringLiteral("3:07"));
    CHECK(PlaylistPanel::durationText(187600) == QStringLiteral("3:08"));  // rounded
    CHECK(PlaylistPanel::durationText(3723000) == QStringLiteral("1:02:03"));
}

// S87 (finding Patrik): with a narrow playlist the duration was to the right, outside
// the visible area, because the row was as wide as the longest name. The row
// now follows the width of the list, narrow or wide.
TEST_CASE("PaletteUi S87: playlist — the row is as wide as the list and never wider")
{
    UiEnvironment env;
    ServiceContainer services;
    PlaylistPanel panel(services);
    auto* list = panel.findChild<QListWidget*>(QStringLiteral("playlistListe"));
    REQUIRE(list != nullptr);
    panel.show();  // rebuilds the list from the service; only fill after that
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
        CHECK(row.right() <= list->viewport()->width());  // right edge visible
        CHECK(row.width() >= list->viewport()->width() - 2);  // and it fills the width
        CHECK_FALSE(list->horizontalScrollBar()->isVisible());
    }
}

// S87 (finding Patrik): after hiding and showing, the search term stayed in the
// field, but nothing was filtered any more: the list is rebuilt when shown
// and forgot the filter in the process.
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

    // hide and show again: term AND filter are still there
    panel.hide();
    for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
    panel.show();
    for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
    CHECK(search->text() == QStringLiteral("bet"));
    CHECK(visible() == QStringList{QStringLiteral("beta.mp3")});

    // the playlist changes (the list is rebuilt): the filter still applies
    audio.playlist->addTrack(audio.file(QStringLiteral("gamma.mp3")));
    for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
    CHECK(list->count() == 3);
    CHECK(visible() == QStringList{QStringLiteral("beta.mp3")});
}

// S87 (idea Patrik S86): synchronize lyrics afterwards: tap along,
// adjust, preview, save.
TEST_CASE("PaletteUi S87: Lyrics Sync — tap; shift; save as .lrc beside the source")
{
    UiEnvironment env;
    AudioEnvironment audio;
    namespace ly = lumi::multieffect::lyrics;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());

    // an unsynchronized text from a file, with a blank line in between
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
    CHECK(list->cellWidget(0, 1) == nullptr);  // no jump button without a time
    CHECK(panel.openLines() == 3);  // the blank line does not count
    CHECK(status->text().contains(QStringLiteral("3")));
    CHECK_FALSE(saving->isEnabled());
    CHECK(panel.targetPath() == tmp.path() + "/Wer - Lied.lrc");  // next to the source

    // tapping: time onto the marked line, on to the next TEXT line
    CHECK(list->currentRow() == 0);
    REQUIRE(panel.tap(10000));
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:10.00"));
    CHECK(list->currentRow() == 1);
    REQUIRE(panel.tap(20000));
    CHECK(list->currentRow() == 3);  // the blank line is skipped
    CHECK(panel.changed());
    CHECK_FALSE(saving->isEnabled());  // "drei" has no time yet
    // preview: the node already sees the two tapped lines
    CHECK(MultiEffectVisualizer::lyrics().synced);
    CHECK(MultiEffectVisualizer::lyrics().rows.size() == 2);
    REQUIRE(panel.tap(30000));
    CHECK(panel.openLines() == 0);
    CHECK(saving->isEnabled());

    // adjusting: one line, then everything from the second on
    list->selectRow(0);
    panel.shiftLines(-LyricsSyncPanel::kStepMs, false);
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:09.90"));
    list->selectRow(1);
    panel.shiftLines(500, true);
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:09.90"));  // before it: untouched
    CHECK(list->item(1, 0)->text() == QStringLiteral("00:20.50"));
    CHECK(list->item(3, 0)->text() == QStringLiteral("00:30.50"));
    CHECK(list->item(2, 0)->text().isEmpty());  // the blank line stays without a time

    // time by hand (F2): a valid one is applied, an unreadable one discarded
    list->item(3, 0)->setText(QStringLiteral("00:31.25"));
    CHECK(list->item(3, 0)->text() == QStringLiteral("00:31.25"));
    list->item(3, 0)->setText(QStringLiteral("quatsch"));
    CHECK(list->item(3, 0)->text() == QStringLiteral("00:31.25"));

    // deleting the time reopens the line — saving is then not possible
    list->selectRow(3);
    panel.deleteTime();
    CHECK(panel.openLines() == 1);
    CHECK_FALSE(panel.save());
    REQUIRE(panel.tap(31250));

    // preview: a double-click jumps to shortly before the line
    Q_EMIT list->cellDoubleClicked(1, 1);
    CHECK(audio.player->lastJump == 20500 - LyricsSyncPanel::kPreRollMs);
    // the button of the line jumps EXACTLY to its time; flat, so that the
    // (alternating) row color shows in its cell
    auto* jump = qobject_cast<QToolButton*>(list->cellWidget(1, 1));
    REQUIRE(jump != nullptr);
    CHECK(jump->autoRaise());
    jump->click();
    CHECK(audio.player->lastJump == 20500);
    CHECK(list->cellWidget(2, 1) == nullptr);  // the blank line has no time
    CHECK_FALSE(panel.jumpToRow(2, 0));

    // the playing time is there as text
    CHECK(LyricsSyncPanel::playTimeText(83450, 225000) == QStringLiteral("1:23.4 / 3:45"));
    CHECK(LyricsSyncPanel::playTimeText(0, 0) == QStringLiteral("0:00.0"));
    REQUIRE(panel.findChild<QLabel*>(QStringLiteral("lyricsSyncTime")) != nullptr);
    REQUIRE(panel.findChild<QWidget*>(QStringLiteral("lyricsSyncWave")) != nullptr);
    panel.resize(460, 420);
    snapshot(panel, "lyrics_sync");

    // save: .lrc next to the .txt, from now on the search finds the .lrc
    REQUIRE(panel.save());
    CHECK_FALSE(panel.changed());
    CHECK(QFile::exists(tmp.path() + "/Wer - Lied.lrc"));
    CHECK(QFile::exists(source));  // the .txt stays
    const ly::Lyrics found = lumi::audio::findLyrics(t, tmp.path());
    REQUIRE(found.synced);
    REQUIRE(found.rows.size() == 3);
    CHECK(found.rows[0].timeMs == 9900);
    CHECK(found.rows[1].timeMs == 20500);
    CHECK(found.rows[2].timeMs == 31250);
    CHECK(found.rows[2].text == "drei");
    CHECK(found.lengthMs == 200000);
    CHECK(list->rowCount() == 3);  // as in the file: without the blank line
    CHECK(MultiEffectVisualizer::lyrics().rows.size() == 3);

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    lumi::audio::setRunningTitle(TrackInfo{});
}

// S90 (LB5, decision L6-3 a): duet — set the voice per line in the panel.
// First the finding that had only been read from the code before: a voice that
// the text already carries survives tapping and saving.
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
    // "v2:" applies until the next marker: voice 2 sings zwei, drei and vier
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
    // the column Voice (logical 3) stands BEFORE the text, the text fills the rest
    CHECK(list->horizontalHeaderItem(3)->text() == QStringLiteral("Voice"));
    CHECK(list->horizontalHeader()->visualIndex(3) < list->horizontalHeader()->visualIndex(2));
    CHECK(list->item(0, 3)->text().isEmpty());
    CHECK(list->item(1, 3)->text() == QStringLiteral("2"));
    CHECK(list->item(2, 3)->text() == QStringLiteral("2"));
    CHECK(list->item(3, 3)->text().isEmpty());  // blank line: nobody sings

    // set the voice: button for several marked lines, key in the list
    auto* both = panel.findChild<QPushButton*>(QStringLiteral("lyricsSyncVoiceBoth"));
    REQUIRE(both != nullptr);
    REQUIRE(panel.findChild<QPushButton*>(QStringLiteral("lyricsSyncVoice1")) != nullptr);
    REQUIRE(panel.findChild<QPushButton*>(QStringLiteral("lyricsSyncVoice2")) != nullptr);
    list->clearSelection();
    list->setSelectionMode(QAbstractItemView::MultiSelection);
    list->selectRow(2);
    list->selectRow(3);  // the blank line is marked as well — it stays without a voice
    list->selectRow(4);
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    both->click();
    CHECK(list->item(2, 3)->text() == QStringLiteral("1+2"));
    CHECK(list->item(3, 3)->text().isEmpty());
    CHECK(list->item(4, 3)->text() == QStringLiteral("1+2"));
    CHECK(list->item(1, 3)->text() == QStringLiteral("2"));  // not marked: untouched
    CHECK(panel.changed());
    list->selectRow(4);
    QKeyEvent key(QEvent::KeyPress, Qt::Key_1, Qt::NoModifier, QStringLiteral("1"));
    QCoreApplication::sendEvent(list, &key);
    CHECK(list->item(4, 3)->text() == QStringLiteral("1"));
    // undo and redo apply to the voice too
    REQUIRE(panel.undo());
    CHECK(list->item(4, 3)->text() == QStringLiteral("1+2"));
    REQUIRE(panel.repeat());
    CHECK(list->item(4, 3)->text() == QStringLiteral("1"));

    // tapping does not change the voices
    list->selectRow(0);
    REQUIRE(panel.tap(10000));
    REQUIRE(panel.tap(20000));
    REQUIRE(panel.tap(30000));
    REQUIRE(panel.tap(40000));
    CHECK(panel.openLines() == 0);
    CHECK(list->item(1, 3)->text() == QStringLiteral("2"));
    CHECK(list->item(2, 3)->text() == QStringLiteral("1+2"));
    // the preview at the node carries the voices; in a duet the line without a marker
    // counts as voice 1 (in the file a marker applies until the next one)
    const ly::Lyrics preview = MultiEffectVisualizer::lyrics();
    REQUIRE(preview.rows.size() == 4);
    CHECK(preview.rows[0].voice == ly::Voice::One);
    CHECK(preview.rows[1].voice == ly::Voice::Two);
    CHECK(preview.rows[2].voice == ly::Voice::Both);
    CHECK(preview.rows[3].voice == ly::Voice::One);

    // save and read again: every line comes back with its voice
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
    CHECK(list->item(0, 3)->text() == QStringLiteral("1"));  // after saving it is there

    // a text with no voices at all stays without: no markers in the file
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

// S90 (LB5-2, decisions L6-1 a / L6-2 a): tapping word times. Switch
// "Words", strip with the words of the marked line, one tap per word.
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

    // off: no strip, a tap applies to the line (as before)
    CHECK_FALSE(panel.wordMode());
    CHECK_FALSE(words->isVisible());
    CHECK_FALSE(clearAction->isVisible());

    // on: the strip shows the words of the marked line, the first one is up
    switchControl->setChecked(true);
    CHECK(panel.wordMode());
    CHECK(words->isVisible());
    CHECK(clearAction->isVisible());
    REQUIRE(words->count() == 3);
    CHECK(words->item(0)->text().startsWith(QStringLiteral("eins")));
    CHECK(words->item(2)->text().startsWith(QStringLiteral("drei")));
    CHECK(words->currentRow() == 0);
    CHECK(panel.selectedWord() == 0);

    // tap: the first word gets the time — and the line with it
    REQUIRE(panel.tap(10000));
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:10.00"));
    CHECK(list->currentRow() == 0);  // the line stays, the next word is up
    CHECK(panel.selectedWord() == 1);
    CHECK(words->item(0)->text().contains(QStringLiteral("00:10.00")));
    CHECK(panel.openWordLines() == 1);
    CHECK(status->text().contains(QStringLiteral("words still to tap")));
    // half tapped: the preview at the node carries the line WITHOUT word times (L6-2 a)
    REQUIRE(MultiEffectVisualizer::lyrics().rows.size() == 1);
    CHECK(MultiEffectVisualizer::lyrics().rows[0].words.empty());

    REQUIRE(panel.tap(11000));
    REQUIRE(panel.tap(12000));  // last word: on to the next line, its first word
    CHECK(list->currentRow() == 1);
    CHECK(panel.selectedWord() == 0);
    REQUIRE(words->count() == 2);
    CHECK(words->item(0)->text().startsWith(QStringLiteral("vier")));
    CHECK(panel.openWordLines() == 0);
    // the first line is complete: the preview carries its word times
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

    // second line only half
    REQUIRE(panel.tap(20000));
    CHECK(list->item(1, 0)->text() == QStringLiteral("00:20.00"));
    CHECK(panel.openLines() == 0);      // every line has a time …
    CHECK(panel.openWordLines() == 1);  // … but one has an open word

    // tap one word again: select it in the strip
    list->selectRow(0);
    panel.selectWord(1);
    CHECK(words->currentRow() == 1);
    REQUIRE(panel.tap(11400));
    CHECK(words->item(1)->text().contains(QStringLiteral("00:11.40")));
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:10.00"));  // the line stays
    // with "Words" −100 ms applies to the selected word
    panel.selectWord(1);
    panel.shiftLines(-LyricsSyncPanel::kStepMs, false);
    CHECK(words->item(1)->text().contains(QStringLiteral("00:11.30")));
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:10.00"));
    // moving the first word takes the line along
    panel.selectWord(0);
    panel.shiftLines(LyricsSyncPanel::kStepMs, false);
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:10.10"));
    // undo takes the step back
    REQUIRE(panel.undo());
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:10.00"));

    // "From here +" shifts lines together with their word times
    list->selectRow(0);
    panel.shiftLines(500, true);
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:10.50"));
    CHECK(list->item(1, 0)->text() == QStringLiteral("00:20.50"));
    CHECK(words->item(2)->text().contains(QStringLiteral("00:12.50")));

    // S91: the status line is visible in full (it wraps here), and the
    // list shows at least its header and three rows — even in a tight panel
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();
    CHECK(status->text().contains(QStringLiteral("still to tap")));
    CHECK(status->heightForWidth(status->width()) > status->fontMetrics().lineSpacing());
    CHECK(status->height() >= status->heightForWidth(status->width()));
    CHECK(status->geometry().bottom() <= panel.rect().bottom());
    CHECK(list->height() >= 3 * list->verticalHeader()->defaultSectionSize());
    snapshot(panel, "lyrics_sync_worte");

    // save: the complete line with word times, the half one as an ordinary line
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
    CHECK(panel.openWordLines() == 0);  // after saving: as in the file

    // "Clear words": the word times go, the time of the line stays
    list->selectRow(0);
    REQUIRE(words->count() == 3);
    CHECK(words->item(1)->text().contains(QStringLiteral("00:11.80")));
    clearAction->click();
    CHECK(words->item(1)->text().contains(QString::fromUtf8("—")));
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:10.50"));
    CHECK(panel.changed());

    // without "Words" a tap applies to the line again; existing word times move with it
    REQUIRE(panel.undo());  // word times are back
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
        CHECK(v.rows[0].words[2].timeMs == 11500);  // moved along by the same second
    }

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    lumi::audio::setRunningTitle(TrackInfo{});
}

// S92 (sichttest finding H1): Enter and T only tapped as long as the LINE LIST
// had the focus — after a click into the word strip, on "Words" or on a button
// they went nowhere. Now they apply in the whole panel, except in input fields.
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

    // counter-check first: no key taps in the input field (Track offset)
    pressKey(offset, Qt::Key_T);
    pressKey(offset, Qt::Key_Return);
    CHECK(words->item(0)->text().contains(open));
    CHECK(panel.selectedWord() == 0);

    // in the word strip: Enter gives the first word the time, the second one is up
    pressKey(words, Qt::Key_Return);
    CHECK_FALSE(words->item(0)->text().contains(open));
    CHECK(panel.selectedWord() == 1);
    // on the switch "Words": T
    pressKey(switchControl, Qt::Key_T);
    CHECK_FALSE(words->item(1)->text().contains(open));
    CHECK(panel.selectedWord() == 2);
    // on the slider Speed: Enter of the numeric keypad — last word, on to the next line
    pressKey(tempo, Qt::Key_Enter);
    CHECK(list->currentRow() == 1);
    REQUIRE(words->count() == 2);
    // in the list as before
    pressKey(list, Qt::Key_T);
    CHECK_FALSE(words->item(0)->text().contains(open));
    CHECK(panel.selectedWord() == 1);

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    lumi::audio::setRunningTitle(TrackInfo{});
}

// S92 (requests by Patrik after the sichttest): adjustable pre-roll of the
// double-click, jump bar over the whole title, context menu per line.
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
        REQUIRE(panel.tap(20000));  // "drei" (row 3) stays without a time

        // --- pre-roll: default 1.5 s, adjustable, applies to the double-click ---
        CHECK(panel.preRollMs() == LyricsSyncPanel::kPreRollMs);
        CHECK(preRoll->value() == doctest::Approx(1.5));
        preRoll->setValue(3.0);
        CHECK(panel.preRollMs() == 3000);
        Q_EMIT list->cellDoubleClicked(1, 2);
        CHECK(audio.player->lastJump == 20000 - 3000);
        panel.setPreRollMs(99999);  // never above 10 s
        CHECK(panel.preRollMs() == LyricsSyncPanel::kPreRollMaxMs);
        panel.setPreRollMs(3000);
        CHECK(preRoll->value() == doctest::Approx(3.0));

        // --- context menu: line WITH a time ---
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
            CHECK_FALSE(has(menu, "lyricsSyncMenuClearWords"));  // no word times
            CHECK(has(menu, "lyricsSyncMenuVoice1"));
            CHECK(has(menu, "lyricsSyncMenuUndo"));  // something was tapped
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
        REQUIRE(panel.undo());  // voice
        REQUIRE(panel.undo());  // +100 ms

        // --- line WITHOUT a time: no jump to it, but to the last one before it with a time ---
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
        // --- blank line: neither tap nor voice ---
        list->selectRow(2);
        {
            QMenu menu;
            panel.fillLineMenu(menu, 2);
            CHECK_FALSE(has(menu, "lyricsSyncMenuTap"));
            CHECK_FALSE(has(menu, "lyricsSyncMenuVoice1"));
            CHECK(has(menu, "lyricsSyncMenuJumpPrev"));
        }
        // --- empty area: only the general entries; pre-roll 0 removes "before" ---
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

        // --- word mode: the tap entry names the word; menu of the strip ---
        list->selectRow(0);
        {
            QMenu menu;
            panel.fillLineMenu(menu, 0);
            CHECK(menu.findChild<QAction*>(QStringLiteral("lyricsSyncMenuTap"))->text() ==
                  QStringLiteral("Tap word: eins"));
        }
        {
            QMenu menu;
            panel.fillWordMenu(menu, 1);  // "zwei": still without a time
            CHECK_FALSE(has(menu, "lyricsSyncMenuWordJump"));
            CHECK(has(menu, "lyricsSyncMenuWordTap"));
            CHECK_FALSE(has(menu, "lyricsSyncMenuWordMinus"));
            CHECK_FALSE(has(menu, "lyricsSyncMenuWordClear"));
        }
        panel.selectWord(0);
        REQUIRE(panel.tap(10000));
        REQUIRE(panel.tap(10800));  // "zwei"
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
            CHECK(has(menu, "lyricsSyncMenuClearWords"));  // now there are word times
        }

        // --- jump bar: follows silently, jumps only on the user's action ---
        audio.player->lastJump = -1;
        showWindow(panel);
        {
            QEventLoop wait;
            QTimer::singleShot(200, &wait, &QEventLoop::quit);
            wait.exec();
        }
        CHECK(bar->isEnabled());
        CHECK(bar->maximum() == 200000);
        CHECK(audio.player->lastJump == -1);  // following is not a jump
        bar->setValue(42000);
        CHECK(audio.player->lastJump == 42000);
        // a click into the groove: go there, not one page step
        {
            const QPointF place(bar->width() * 0.75, bar->height() / 2.0);
            QMouseEvent pressure(QEvent::MouseButtonPress, place, bar->mapToGlobal(place),
                              Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(bar, &pressure);
            QMouseEvent release(QEvent::MouseButtonRelease, place, bar->mapToGlobal(place),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(bar, &release);
        }
        CHECK(audio.player->lastJump > 140000);
        CHECK(audio.player->lastJump < 160000);
        snapshot(panel, "lyrics_sync_s92");
    }

    // the pre-roll is remembered: a new panel carries it
    {
        LyricsSyncPanel second(audio.services);
        CHECK(second.preRollMs() == 2000);
    }

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    lumi::audio::setRunningTitle(TrackInfo{});
}

// S88 (request by Patrik): "Resume playback" — quit during playback, continue
// exactly there at the next start. The procedure is checked with a player
// dummy; QSettings are isolated (UiEnvironment).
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
    QString loaded;      ///< what `load` received
    int startCount = 0;    ///< how often `play` ran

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

    // off by default; the switch holds
    CHECK_FALSE(resumeOn());
    setResume(true);
    CHECK(resumeOn());

    // --- on quitting: title b was playing at 83 s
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

    // --- on starting: the same playlist entry, then the jump
    DummyResumePlayer fresh;
    fresh.list = audio.playlist;
    REQUIRE(resumePlayback(fresh, status));
    CHECK(fresh.played == QList<int>{1});
    CHECK(fresh.lastJump == 83000);
    CHECK(fresh.loaded.isEmpty());  // through the playlist, not loaded directly

    // the list has changed (b is now at the front): the file is searched for
    audio.playlist->clear();
    audio.playlist->addTrack(b);
    audio.playlist->addTrack(a);
    DummyResumePlayer shifted;
    shifted.list = audio.playlist;
    REQUIRE(resumePlayback(shifted, status));
    CHECK(shifted.played == QList<int>{0});

    // the title is not in the playlist: load and play it directly
    ResumeStatus foreign = status;
    foreign.file = c;
    DummyResumePlayer direct;
    direct.list = audio.playlist;
    REQUIRE(resumePlayback(direct, foreign));
    CHECK(direct.played.isEmpty());
    CHECK(direct.loaded == c);
    CHECK(direct.startCount == 1);
    CHECK(direct.lastJump == 83000);

    // counter-checks: quit while paused/stopped, file gone, no title -> it stays silent
    old.playingNow = false;
    saveResume(statusAtQuit(old));
    DummyResumePlayer silent;
    silent.list = audio.playlist;
    CHECK_FALSE(resumePlayback(silent, loadResume()));
    CHECK(silent.played.isEmpty());
    CHECK(silent.startCount == 0);
    ResumeStatus path = status;
    path.file = audio.dir.filePath(QStringLiteral("gibt es nicht.mp3"));
    CHECK_FALSE(resumePlayback(silent, path));
    DummyResumePlayer empty;  // no title loaded
    saveResume(statusAtQuit(empty));
    CHECK(loadResume().file.isEmpty());
    CHECK_FALSE(loadResume().wasRunning);

    // the switch in the player panel writes the same setting
    PlayerPanel panel(audio.services);
    auto* button = panel.findChild<QPushButton*>(QStringLiteral("playerResume"));
    REQUIRE(button != nullptr);
    CHECK(button->isCheckable());
    CHECK(button->isChecked());  // switched on above
    button->click();
    CHECK_FALSE(resumeOn());
    button->click();
    CHECK(resumeOn());
}

// S88 (decision by Patrik): `.lvfx2` (preset batch) carries an icon of its own —
// to be told apart from a single preset at a glance in the Effect Browser.
TEST_CASE("PaletteUi S88: .lvfx2 has its own icon and .lvfx keeps that of the family")
{
    UiEnvironment env;
    using lumi::ui::PresetIconKind;
    using lumi::ui::presetTypeIcon;
    using lumi::ui::presetTypeIconForSuffix;
    REQUIRE_FALSE(lumi::ui::presetIconDir().isEmpty());
    // The icons themselves are process-wide statics — in this test run possibly
    // created before there was a QGuiApplication (then empty). So what is checked
    // is the ASSIGNMENT (which object) and the files behind it.
    const QIcon* single = &presetTypeIconForSuffix(QStringLiteral("lvfx"));
    const QIcon* stack = &presetTypeIconForSuffix(QStringLiteral("LVFX2"));  // case does not matter
    CHECK(stack != single);
    CHECK(single == &presetTypeIcon(PresetIconKind::Native));
    CHECK(stack == &presetTypeIcon(PresetIconKind::NativeStack));
    // the other formats stay what they were
    CHECK(&presetTypeIconForSuffix(QStringLiteral("milk")) ==
          &presetTypeIcon(PresetIconKind::MilkDrop));
    CHECK(&presetTypeIconForSuffix(QStringLiteral("avs")) == &presetTypeIcon(PresetIconKind::Avs));

    // the file is there, is an ICO and differs from the single icon. (The
    // image itself cannot be checked here: in this test run
    // QIcon(<.ico>).pixmap() returns an empty image, cause not clarified — outside
    // of it Qt reads the file, checked with QImageReader on 2026-10-02.)
    const QString folder = lumi::ui::presetIconDir();
    const auto bytes = [&folder](const char* name) {
        QFile f(folder + QLatin1Char('/') + QLatin1String(name));
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const QByteArray stackFile = bytes("lumiviz_lvfx2.ico");
    const QByteArray singleFile = bytes("lumiviz.ico");
    REQUIRE(stackFile.size() > 1000);
    REQUIRE(singleFile.size() > 1000);
    CHECK(stackFile.startsWith(QByteArray::fromHex("00000100")));  // ICO header
    CHECK(stackFile != singleFile);
}

// S88: Lyrics Sync had no undo — a mistapped onset could only be
// corrected by hand.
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

    // counter-check: freshly loaded there is nothing to undo
    CHECK_FALSE(undo->isEnabled());
    CHECK_FALSE(redo->isEnabled());
    CHECK_FALSE(panel.undo());
    CHECK_FALSE(panel.repeat());

    // three steps: tap, tap, shift the first line
    REQUIRE(panel.tap(10000));
    REQUIRE(panel.tap(20000));
    list->selectRow(0);
    panel.shiftLines(300, false);
    CHECK(time(0) == QStringLiteral("00:10.30"));
    CHECK(time(1) == QStringLiteral("00:20.00"));
    CHECK(undo->isEnabled());
    CHECK_FALSE(redo->isEnabled());

    // back in reverse order; the selection is again where the step
    // began — the onset can be tapped again right away
    undo->click();
    CHECK(time(0) == QStringLiteral("00:10.00"));
    CHECK(redo->isEnabled());
    REQUIRE(panel.undo());
    CHECK(time(1).isEmpty());
    CHECK(list->currentRow() == 1);
    CHECK(MultiEffectVisualizer::lyrics().rows.size() == 1);  // the image follows
    REQUIRE(panel.undo());
    CHECK(time(0).isEmpty());
    CHECK(list->currentRow() == 0);
    CHECK_FALSE(panel.changed());  // the loaded state again
    CHECK_FALSE(undo->isEnabled());
    // without any time the node shows the text again as it was loaded
    CHECK_FALSE(MultiEffectVisualizer::lyrics().synced);
    CHECK(MultiEffectVisualizer::lyrics().rows.size() == 3);

    // forward again: all three steps
    REQUIRE(panel.repeat());
    redo->click();
    REQUIRE(panel.repeat());
    CHECK(time(0) == QStringLiteral("00:10.30"));
    CHECK(time(1) == QStringLiteral("00:20.00"));
    CHECK(panel.changed());
    CHECK_FALSE(redo->isEnabled());

    // a new step after undoing discards what could be redone
    REQUIRE(panel.undo());
    list->selectRow(1);
    panel.deleteTime();
    CHECK(time(1).isEmpty());
    CHECK_FALSE(redo->isEnabled());
    REQUIRE(panel.undo());
    CHECK(time(1) == QStringLiteral("00:20.00"));

    // a time by hand counts as a step; a step that changes nothing does not
    list->item(1, 0)->setText(QStringLiteral("00:21.50"));
    REQUIRE(panel.undo());
    CHECK(time(1) == QStringLiteral("00:20.00"));
    list->selectRow(2);  // "drei" has no time: shifting changes nothing
    panel.shiftLines(100, false);
    REQUIRE(panel.repeat());  // what can be redone is still there
    CHECK(time(1) == QStringLiteral("00:21.50"));

    // Ctrl+Z / Ctrl+Y in the list
    QKeyEvent z(QEvent::KeyPress, Qt::Key_Z, Qt::ControlModifier);
    QCoreApplication::sendEvent(list, &z);
    CHECK(time(1) == QStringLiteral("00:20.00"));
    QKeyEvent y(QEvent::KeyPress, Qt::Key_Y, Qt::ControlModifier);
    QCoreApplication::sendEvent(list, &y);
    CHECK(time(1) == QStringLiteral("00:21.50"));

    // saving and loading clear the history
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

// S88 (decision by Patrik a): the offset of this title only — adjustable in the
// panel, immediately at the node, recorded in offsets.json; jumps and tapping
// take it into account, the times of the lines stay as they are.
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

    // counter-check: without an offset the button jumps exactly to the time of the line
    REQUIRE(panel.jumpToRow(1, 0));
    CHECK(audio.player->lastJump == 20000);

    // through the field: immediately at the node, in the store, and the jump follows
    field->setValue(500);  // text 500 ms earlier
    CHECK(MultiEffectVisualizer::lyricsTitleOffsetMs() == 500);
    CHECK(lumi::audio::lyricsTitleOffsetMs(t, users) == 500);
    REQUIRE(panel.jumpToRow(1, 0));
    CHECK(audio.player->lastJump == 19500);
    // the times of the lines stay, nothing counts as unsaved
    CHECK(list->item(1, 0)->text() == QStringLiteral("00:20.00"));
    CHECK_FALSE(panel.changed());
    // tap at 30 s: the line gets the time at which the node shows it
    list->selectRow(0);
    REQUIRE(panel.tap(30000));
    CHECK(list->item(0, 0)->text() == QStringLiteral("00:30.50"));

    // a newly loaded panel reads the offset from the store
    LyricsSyncPanel second(audio.services);
    second.setUserFolder(users);
    second.load(t, text);
    CHECK(second.findChild<QSpinBox*>(QStringLiteral("lyricsSyncTrackOffset"))->value() == 500);

    // if another title is playing meanwhile, its offset at the node stays untouched
    TrackInfo other = t;
    other.filePath = tmp.path() + "/anderes.mp3";
    other.title = "Anderes";
    lumi::audio::setRunningTitle(other);
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    panel.setTitleOffset(-200);
    CHECK(MultiEffectVisualizer::lyricsTitleOffsetMs() == 0);
    CHECK(lumi::audio::lyricsTitleOffsetMs(t, users) == -200);
    CHECK(lumi::audio::lyricsTitleOffsetMs(other, users) == 0);

    // without a title the field is disabled
    LyricsSyncPanel empty(audio.services);
    CHECK_FALSE(empty.findChild<QSpinBox*>(QStringLiteral("lyricsSyncTrackOffset"))->isEnabled());

    MultiEffectVisualizer::setLyrics(ly::Lyrics{});
    MultiEffectVisualizer::setLyricsTitleOffset(0);
    lumi::audio::setRunningTitle(TrackInfo{});
}

// S91 (LB5-3, decision L6-4 a): slower playback. The player reports the
// position only a few times per second; in between the wall clock keeps counting.
// At half tempo it may count only half as fast — otherwise every tap is far
// off until the next report.
TEST_CASE("PaletteUi S91: the playback position is computed with the tempo between two reports")
{
    using M = MultiEffectVisualizer;
    M::debugSetWallClockMs(1000000);
    M::notifyPlayTempo(1.0);
    M::notifyPlayState(true);
    M::notifyPlayPosition(10000);

    // counter-check: full tempo — 200 ms of wall clock are 200 ms in the title
    M::debugSetWallClockMs(1000200);
    CHECK(M::playPositionMs() == 10200);

    // half tempo: the switching itself shifts nothing …
    M::notifyPlayTempo(0.5);
    CHECK(M::playPositionMs() == 10200);
    // … after that 200 ms of wall clock advance the title by only 100 ms
    M::debugSetWallClockMs(1000400);
    CHECK(M::playPositionMs() == 10300);
    // a report of the player sets a new base, the extrapolation stays at half
    M::notifyPlayPosition(10310);
    M::debugSetWallClockMs(1000500);
    CHECK(M::playPositionMs() == 10360);

    // pause holds the position even if the wall clock keeps running
    M::notifyPlayState(false);
    M::debugSetWallClockMs(1005000);
    CHECK(M::playPositionMs() == 10360);

    // back to full tempo, running: one to one again
    M::notifyPlayState(true);
    M::notifyPlayTempo(1.0);
    M::debugSetWallClockMs(1005100);
    CHECK(M::playPositionMs() == 10460);

    M::notifyPlayState(false);
    M::notifyPlayPosition(0);
    M::debugSetWallClockMs(-1);
}

// S91 (LB5-3): the slider Speed in the panel Lyrics Sync passes the tempo to the
// player — but only while the panel is visible (decision T1 a): when it is hidden
// the player plays at 100 %, the slider keeps its value.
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

    // hidden: the slider takes the value, the player stays at 100 %
    slider->setValue(60);
    CHECK(number->text() == QStringLiteral("60 %"));
    CHECK(audio.player->tempoValue == doctest::Approx(1.0F));

    // shown: the value of the slider applies
    panel.show();
    QCoreApplication::processEvents();
    REQUIRE(panel.isActive());
    CHECK(audio.player->tempoValue == doctest::Approx(0.6F));

    slider->setValue(50);
    CHECK(audio.player->tempoValue == doctest::Approx(0.5F));
    CHECK(number->text() == QStringLiteral("50 %"));

    // it does not go below 50 % — not even when bypassing the slider
    panel.setTempo(20);
    CHECK(audio.player->tempoValue == doctest::Approx(0.5F));
    CHECK(slider->value() == 50);

    panel.setTempo(75);
    CHECK(audio.player->tempoValue == doctest::Approx(0.75F));
    CHECK(slider->value() == 75);
    CHECK(number->text() == QStringLiteral("75 %"));

    // hide: the player plays at 100 % again, the slider stays where it is
    panel.hide();
    QCoreApplication::processEvents();
    REQUIRE_FALSE(panel.isActive());
    CHECK(audio.player->tempoValue == doctest::Approx(1.0F));
    CHECK(slider->value() == 75);
    CHECK(number->text() == QStringLiteral("75 %"));

    // show again: the value of the slider applies again
    panel.show();
    QCoreApplication::processEvents();
    CHECK(audio.player->tempoValue == doctest::Approx(0.75F));
    panel.hide();
    QCoreApplication::processEvents();
    CHECK(audio.player->tempoValue == doctest::Approx(1.0F));
}

// S87 (request by Patrik): other versions of the lyrics — the candidates are
// sorted by closeness of the duration, the preview shows the text, and
// "Use these lyrics" saves and shows the selected version.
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

    LyricsAlternativesDialog::setSearchOnOpen(false);  // no network in the test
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
    CHECK(title->text() == QStringLiteral("Lied"));  // prefilled from the tags, editable
    CHECK_FALSE(useButton->isEnabled());

    dlg.showCandidates(lumi::audio::candidatesFromLrclib(
        R"([{"id":11,"trackName":"Lied","artistName":"Wer","albumName":"Kurz","duration":181,)"
        R"("instrumental":false,"plainLyrics":"kurz\n","syncedLyrics":null},)"
        R"({"id":12,"trackName":"Lied","artistName":"Wer","albumName":"Lang","duration":241,)"
        R"("instrumental":false,"plainLyrics":"lang\nmehr\n","syncedLyrics":"[00:01.00] lang\n[00:03.00] mehr\n"},)"
        R"({"id":13,"trackName":"Lied","artistName":"Wer","albumName":"Instr","duration":300,)"
        R"("instrumental":true,"plainLyrics":null,"syncedLyrics":null}])"));
    REQUIRE(table->rowCount() == 3);
    // the version with the matching duration (241 against 240 s) is at the top and selected
    CHECK(table->item(0, 2)->text() == QStringLiteral("Lang"));
    CHECK(table->item(0, 3)->text() == QStringLiteral("4:01 (+1 s)"));
    CHECK(table->item(0, 4)->text() == QStringLiteral("synced"));
    CHECK(table->item(0, 5)->text() == QStringLiteral("2"));  // number of lines (finding by Patrik)
    CHECK(table->item(1, 2)->text() == QStringLiteral("Kurz"));
    CHECK(table->item(1, 5)->text() == QStringLiteral("1"));
    // the shown version: note AND bold row
    CHECK(table->item(1, 6)->text() == QStringLiteral("shown now"));
    CHECK(table->item(1, 0)->font().bold());
    CHECK_FALSE(table->item(0, 0)->font().bold());
    CHECK(table->item(2, 4)->text() == QStringLiteral("instrumental"));
    CHECK(table->item(2, 6)->text() == QStringLiteral("blocked"));
    // the text is there WITH time markers
    CHECK(preview->toPlainText() == QStringLiteral("[00:01.00] lang\n[00:03.00] mehr\n"));
    CHECK(useButton->isEnabled());

    // bar at the playhead: 2 s lies in the first line, 4 s in the second
    dlg.showPosition(2000);
    REQUIRE(preview->extraSelections().size() == 1);
    CHECK(preview->extraSelections().first().cursor.blockNumber() == 0);
    dlg.showPosition(4000);
    CHECK(preview->extraSelections().first().cursor.blockNumber() == 1);
    dlg.showPosition(-1);  // the title is not playing (any more): no bar
    CHECK(preview->extraSelections().isEmpty());

    // two marked: they stand side by side, the third column stays closed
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
    CHECK(preview2->toPlainText() == QStringLiteral("kurz\n"));  // unsynchronized: without markers

    // an entry without text cannot be applied
    table->selectRow(2);
    CHECK_FALSE(useButton->isEnabled());

    // apply: saved, displayed — the dialog stays open and
    // now marks THIS version as the shown one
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

    // S87 (request by Patrik): the header names the length of the title — the measure
    // for the column Duration — and the playing time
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

    // song change: do not switch silently — say so and offer it
    TrackInfo fresh;
    fresh.filePath = tmp.path() + "/anderes.mp3";
    fresh.title = "Anderes";
    fresh.artist = "Wer";
    fresh.durationMs = 185000;
    lumi::audio::setRunningTitle(fresh);
    dlg.refresh();
    CHECK_FALSE(changes->isHidden());
    CHECK(title->text() == QStringLiteral("Lied"));           // still the old title
    CHECK(table->rowCount() == 3);                           // and its list
    CHECK_FALSE(header->text().contains(QStringLiteral("playing at")));  // it is no longer playing
    CHECK(preview->extraSelections().isEmpty());              // no bar

    // the button takes the running title: new terms, empty list, hint gone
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

// S86 (request by Patrik): the panel "Tag View" shows the tags of the running title;
// a missing tag appears as "—", without a title the hint is there.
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
    CHECK(text("tagAlbum") == QStringLiteral("—"));  // missing: visible as missing
    CHECK(text("tagYear") == QStringLiteral("1983"));
    CHECK(text("tagTrack") == QStringLiteral("7"));
    CHECK(text("tagFormat").startsWith(QStringLiteral("7:29")));
    CHECK(text("tagCover") == QStringLiteral("No cover"));  // file does not exist
}

// S88: Tag View also shows the lyrics that the lyrics node carries — and
// follows when they arrive later (fetched online, selected afterwards).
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

    // counter-check: without text nothing is there
    panel.showLyrics();
    CHECK(source->text() == QStringLiteral("—"));
    CHECK(field->toPlainText().isEmpty());

    ly::Lyrics s = ly::readLrc("[00:01.00]erste Zeile\n[00:05.00]zweite Zeile\n");
    s.source = "user folder: Wer - Lied.lrc";
    MultiEffectVisualizer::setLyrics(s);
    CHECK(field->toPlainText().isEmpty());  // only the next tick of the clock catches up
    panel.showLyrics();
    CHECK(field->toPlainText() == QStringLiteral("erste Zeile\nzweite Zeile"));
    CHECK(source->text() == QStringLiteral("user folder: Wer - Lied.lrc · synced · 2 line(s)"));

    // another (unsynchronized) text replaces it; no text clears it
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

// S86 (request by Patrik): the text node selects the font from a list and
// has a check box Bold that stays in step with the number field Weight.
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
    CHECK(font->count() > 0);  // installed fonts
    // an imported name that is not installed here stays in place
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

// S86 (found by Patrik): Text, AVI and Comment were never in the effect palette —
// only the import could create them. Guard: every node type of the variant
// appears in EffectPalette.cpp, except the deliberately internal ones.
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
    // import log and placeholders for effects that are not implemented are created
    // only by the import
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
    CHECK(found > 85);  // protection against a test that silently checks nothing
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
        // Waves and shapes of Milkdrop share one field: the panel names the slot ("Wave 1 · Frame" -> waveFrame)
        const bool part = label.startsWith(QLatin1String("Wave ")) || label.startsWith(QLatin1String("Shape "));
        const QString slot = !part ? QString()
                                   : label.section(QLatin1Char(' '), 0, 0).toLower() + label.section(QLatin1Char(' '), 3, 3);
        CHECK_MESSAGE(slotScopeHtml(type, field, label, slot).contains(QLatin1String("Runs")),
                      "without a rate: " << field.toStdString() << " / " << label.toStdString());
        ++found;
    }
    CHECK(found > 200);  // the scan takes hold (status S85: about 250 calls)

    // the point slot names the unit of the module
    CHECK(slotScopeHtml(QStringLiteral("superScope"), QStringLiteral("pointCode"),
                        QStringLiteral("Point"))
              .contains(QLatin1String("point")));
    CHECK(slotScopeHtml(QStringLiteral("texerII"), QStringLiteral("pointCode"),
                        QStringLiteral("Point"))
              .contains(QLatin1String("sprite")));
    // counter-check: an unknown field gets no header
    CHECK(slotScopeHtml(QStringLiteral("clear"), QStringLiteral("gibtEsNicht"),
                        QStringLiteral("X"))
              .isEmpty());
}

// S129 (Hotkey_Konzept §9.5, decision by Patrik S60): the menu only displays the key
// of a hotkey action from the registry — Karaoke and Fullscreen —, a
// remapping appears in the menu immediately, and F11 triggers through the filter of
// the ShortcutManager instead of the menu action (one key, one truth).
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

    // --- the key stands after the tab character, it is not assigned in the menu
    CHECK(karaoke->text() == QStringLiteral("Karaoke\t") + display("Ctrl+K"));
    CHECK(full->text() == QStringLiteral("Fullscreen\t") + display("F11"));
    CHECK(karaoke->shortcut().isEmpty());
    CHECK(full->shortcut().isEmpty());

    // --- remapped: the menu follows; without a key no tab character; back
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

    // --- F11 triggers through the filter, exactly once
    QWidget anywhere;
    QKeyEvent f11(QEvent::KeyPress, Qt::Key_F11, Qt::NoModifier);
    QCoreApplication::sendEvent(&anywhere, &f11);
    QCoreApplication::processEvents();
    CHECK(fullScreen == 1);
}
