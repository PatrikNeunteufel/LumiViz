/**
 * @file test_LangSnapshotUi.cpp
 * @brief V1: every text of the interface, before and after the conversion of
 * the code to English (Englische_Codebasis_Plan.md §3.2)
 *
 * Opens the main window, every panel, the settings of every visualizer and of
 * every node of the effect chain, the editors of the loop with content, and the
 * dialogs. For each widget the texts, tool tips, shortcuts, lists and menus are
 * written to `LUMIVIZ_LANG_SNAPSHOT`; context menus and small dialogs come
 * through `UI/widgets/OperationHelp`. No window and no menu appears on the
 * screen. Not covered: text a widget paints itself (literals are compared in
 * the source, K3) and windows that only open by a click on a button (listed in
 * the plan).
 */

#include <doctest.h>

#include "LangSnapshot.hpp"
#include "LoopWithoutEngine.hpp"
#include "PackageInventory.hpp"
#include "UI/MainWindow.hpp"
#include "UI/dialogs/BackupDialogs.hpp"
#include "UI/dialogs/GradientEditorDialog.hpp"
#include "UI/dialogs/LyricsAlternativesDialog.hpp"
#include "UI/dialogs/PackageDialogs.hpp"
#include "UI/managers/ShortcutManager.hpp"
#include "UI/panels/ConfigPanel.hpp"
#include "UI/panels/EffectPalette.hpp"
#include "UI/panels/EffectPaletteWindow.hpp"
#include "UI/panels/MultiEffectPanel.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "UI/widgets/VisualizerWidget.hpp"
#include "composer/ComposerPanel.hpp"
#include "composer/CurveEditor.hpp"
#include "composer/LoudnessDialog.hpp"
#include "composer/MuteButton.hpp"
#include "composer/Session.hpp"
#include "core/DataBackup.hpp"
#include "core/Language.hpp"
#include "loop/ChordDialog.hpp"
#include "loop/ChordWindow.hpp"
#include "loop/RecordingWindow.hpp"
#include "loop/ClipEffectWindow.hpp"
#include "loop/DrumEditor.hpp"
#include "loop/ExportWindow.hpp"
#include "loop/ShapeWindow.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/InstrumentPalette.hpp"
#include "loop/KitWindow.hpp"
#include "loop/LatencyWindow.hpp"
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/MidiWindow.hpp"
#include "loop/WaveEditor.hpp"
#include "services/CommandBus.hpp"
#include "services/DialogRegistry.hpp"
#include "services/EventBus.hpp"
#include "services/PanelRegistry.hpp"
#include "services/ServiceContainer.hpp"
#include "services/VisualizerRegistry.hpp"
#include "services/events/UIEvents.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDialog>
#include <QFileSystemModel>
#include <QFontComboBox>
#include <QGroupBox>
#include <QHeaderView>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMetaProperty>
#include <QMouseEvent>
#include <QMutex>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QToolButton>
#include <QTreeWidget>

#include <algorithm>
#include <functional>
#include <map>
#include <memory>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace
{

using langsnapshot::Writer;

/// Texts of a widget, as Qt properties. Values of the machine (geometry, fonts) are not among them.
const char* const kTexts[] = {"windowTitle",     "text",   "title",  "toolTip",          "statusTip",      "whatsThis",
                              "placeholderText", "prefix", "suffix", "specialValueText", "accessibleName", "shortcut",
                              "currentText"};

QString classOf(const QObject& object) { return QString::fromLatin1(object.metaObject()->className()); }

/// Nothing of this test gets on the screen: a window that is about to be shown
/// is kept in memory. The show event comes before the native window. A popup
/// must not open at all, the program hands its menus to the observer; one that
/// does is a failure, because a stream of popups takes the focus from whoever
/// works at the computer. Under Windows a hook refuses the activation as well:
/// the native window of the main window took the focus although it was never
/// visible.
class NothingOnScreen : public QObject
{
public:
#ifdef Q_OS_WIN
    NothingOnScreen() : m_hook(SetWindowsHookExW(WH_CBT, &NothingOnScreen::refuse, nullptr, GetCurrentThreadId())) {}
    ~NothingOnScreen() override { UnhookWindowsHookEx(m_hook); }
    static LRESULT CALLBACK refuse(int code, WPARAM wParam, LPARAM lParam)
    {
        if (code == HCBT_ACTIVATE || code == HCBT_SETFOCUS) return 1;
        return CallNextHookEx(nullptr, code, wParam, lParam);
    }

private:
    HHOOK m_hook;

public:
#endif
    bool eventFilter(QObject* object, QEvent* event) override
    {
        if (event->type() == QEvent::Show)
            if (auto* widget = qobject_cast<QWidget*>(object); widget != nullptr && widget->isWindow())
            {
                widget->setAttribute(Qt::WA_DontShowOnScreen);
                QString what = classOf(*widget);
                if (widget->parent() != nullptr) what += QStringLiteral(" of ") + classOf(*widget->parent());
                if (!widget->actions().isEmpty()) what += QStringLiteral(": ") + widget->actions().front()->text();
                CHECK_MESSAGE(widget->windowType() != Qt::Popup, "a popup opened: " << what.toStdString());
            }
        return QObject::eventFilter(object, event);
    }
};

class Reader
{
public:
    explicit Reader(Writer& writer) : m_writer(writer)
    {
        lumi::ui::setMenuObserverForTests(
            [this](QMenu& menu) -> QAction*
            {
                readMenu(menu, m_context + QStringLiteral(" menu"));
                return nullptr;
            });
        lumi::ui::setDialogObserverForTests(
            [this](QDialog& dialog)
            {
                read(dialog, m_context + QStringLiteral(" dialog"));
                return static_cast<int>(QDialog::Rejected);
            });
    }
    ~Reader()
    {
        lumi::ui::setMenuObserverForTests({});
        lumi::ui::setDialogObserverForTests({});
    }
    Reader(const Reader&) = delete;
    Reader& operator=(const Reader&) = delete;

    /// The whole tree below `widget`.
    void read(QWidget& widget, const QString& key)
    {
        readOwn(widget, key);
        std::map<QString, int> numbers;
        for (QObject* child : widget.children())
        {
            const QString name = child->objectName();
            const QString cls = classOf(*child);
            const QString step = name.isEmpty() ? cls + QLatin1Char('#') + QString::number(numbers[cls]++)
                                                : cls + QLatin1Char('[') + name + QLatin1Char(']');
            if (auto* action = qobject_cast<QAction*>(child)) readAction(*action, key + QLatin1Char('/') + step);
            else if (auto* menu = qobject_cast<QMenu*>(child)) readMenu(*menu, key + QLatin1Char('/') + step);
            else if (auto* w = qobject_cast<QWidget*>(child)) read(*w, key + QLatin1Char('/') + step);
        }
    }

    /// The context menus of all widgets below `widget`: by event, by signal,
    /// and by the right button on what is painted.
    void readContextMenus(QWidget& widget, const QString& key)
    {
        QList<QPointer<QWidget>> all{&widget};
        for (QWidget* w : widget.findChildren<QWidget*>()) all << w;
        int number = 0;
        for (const QPointer<QWidget>& w : all)
        {
            ++number;
            // The standard menus of Qt's own classes are no texts of ours, and they would open.
            if (w.isNull() || qobject_cast<QMenu*>(w) || qobject_cast<QAbstractSpinBox*>(w) ||
                qobject_cast<QLineEdit*>(w) || classOf(*w).startsWith(QStringLiteral("ads::")) ||
                (classOf(*w).startsWith(QLatin1Char('Q')) && w->contextMenuPolicy() != Qt::CustomContextMenu))
                continue;
            const QString name = w->objectName().isEmpty() ? QString::number(number) : w->objectName();
            const QSize size = w->size();
            // What a large widget paints has menus of its own; a small one has one menu.
            // The key names the place, not the pixel: the size of a widget differs by a pixel from run to run.
            QList<std::pair<const char*, QPoint>> points{{"middle", QPoint(size.width() / 2, size.height() / 2)}};
            if (size.width() > 100 && size.height() > 60)
                points << std::pair{"upper left", QPoint(size.width() / 4, size.height() / 4)}
                       << std::pair{"upper right", QPoint(size.width() * 3 / 4, size.height() / 3)}
                       << std::pair{"corner", QPoint(8, 8)};
            if (w->contextMenuPolicy() == Qt::ActionsContextMenu)
            {
                // Qt itself would open a menu of the actions; they are read with the tree.
                for (const QAction* action : w->actions())
                    readAction(*action, key + QLatin1Char('/') + classOf(*w) + QLatin1Char('[') + name +
                                            QStringLiteral("] own action"));
                continue;
            }
            for (const auto& [place, at] : points)
            {
                if (w.isNull()) break;
                m_context = key + QStringLiteral("/") + classOf(*w) + QLatin1Char('[') + name + QStringLiteral("]@") +
                            QLatin1String(place);
                if (w->contextMenuPolicy() == Qt::CustomContextMenu) emit w->customContextMenuRequested(at);
                else
                {
                    QContextMenuEvent event(QContextMenuEvent::Mouse, at, w->mapToGlobal(at));
                    // Straight to this widget: sendEvent would pass it on to the parent, which has its own turn.
                    static_cast<QObject*>(w.data())->event(&event);
                }
            }
        }
        m_context.clear();
    }

private:
    void value(const QString& key, const char* what, const QString& text)
    {
        if (!text.isEmpty()) m_writer.line(key + QLatin1Char(' ') + QLatin1String(what), text);
    }

    void readOwn(QWidget& widget, const QString& key)
    {
        for (const char* property : kTexts)
        {
            // What a font list or a text field of the system shows depends on the machine.
            if (qobject_cast<QFontComboBox*>(&widget) != nullptr) break;
            const QVariant v = widget.property(property);
            if (v.isValid()) value(key, property, v.toString());
        }
        if (!widget.isEnabled()) value(key, "enabled", QStringLiteral("no"));
        if (widget.isHidden() && !widget.isWindow()) value(key, "hidden", QStringLiteral("yes"));
        if (const auto* text = qobject_cast<QPlainTextEdit*>(&widget)) value(key, "plainText", text->toPlainText());
        else if (const auto* rich = qobject_cast<QTextEdit*>(&widget)) value(key, "plainText", rich->toPlainText());
        if (const auto* tabs = qobject_cast<QTabWidget*>(&widget))
            for (int i = 0; i < tabs->count(); ++i)
            {
                value(key + QStringLiteral(" tab ") + QString::number(i), "text", tabs->tabText(i));
                value(key + QStringLiteral(" tab ") + QString::number(i), "toolTip", tabs->tabToolTip(i));
            }
        if (const auto* combo = qobject_cast<QComboBox*>(&widget);
            combo != nullptr && qobject_cast<QFontComboBox*>(&widget) == nullptr)
            readModel(combo->model(), key);
        else if (const auto* view = qobject_cast<QAbstractItemView*>(&widget);
                 view != nullptr && qobject_cast<QHeaderView*>(&widget) == nullptr)
            readModel(view->model(), key);
        QMenu* menu = nullptr;
        if (auto* push = qobject_cast<QPushButton*>(&widget)) menu = push->menu();
        if (auto* tool = qobject_cast<QToolButton*>(&widget)) menu = tool->menu();
        if (menu != nullptr && menu->parent() != &widget) readMenu(*menu, key + QStringLiteral(" menu"));
    }

    void readModel(const QAbstractItemModel* model, const QString& key)
    {
        if (model == nullptr || qobject_cast<const QFileSystemModel*>(model) != nullptr) return;
        for (int c = 0; c < model->columnCount(); ++c)
        {
            value(key + QStringLiteral(" head ") + QString::number(c), "text",
                  model->headerData(c, Qt::Horizontal, Qt::DisplayRole).toString());
            value(key + QStringLiteral(" head ") + QString::number(c), "toolTip",
                  model->headerData(c, Qt::Horizontal, Qt::ToolTipRole).toString());
        }
        readRows(*model, QModelIndex(), key + QStringLiteral(" item "));
    }

    void readRows(const QAbstractItemModel& model, const QModelIndex& parent, const QString& key)
    {
        for (int r = 0; r < model.rowCount(parent); ++r)
        {
            const QString row = key + QString::number(r);
            for (int c = 0; c < model.columnCount(parent); ++c)
            {
                const QModelIndex index = model.index(r, c, parent);
                const QString cell = c == 0 ? row : row + QLatin1Char('|') + QString::number(c);
                value(cell, "text", index.data(Qt::DisplayRole).toString());
                value(cell, "toolTip", index.data(Qt::ToolTipRole).toString());
            }
            if (const QModelIndex first = model.index(r, 0, parent); model.hasChildren(first))
                readRows(model, first, row + QLatin1Char('.'));
        }
    }

    void readAction(const QAction& action, const QString& key)
    {
        if (action.isSeparator()) return;
        value(key, "text", action.text());
        if (action.toolTip() != action.text()) value(key, "toolTip", action.toolTip());
        value(key, "shortcut", action.shortcut().toString(QKeySequence::PortableText));
        if (!action.isEnabled()) value(key, "enabled", QStringLiteral("no"));
        if (action.isCheckable())
            value(key, "checked", action.isChecked() ? QStringLiteral("yes") : QStringLiteral("no"));
    }

    void readMenu(QMenu& menu, const QString& key, int depth = 0)
    {
        if (depth > 6) return;
        emit menu.aboutToShow(); // some menus are filled only now
        value(key, "title", menu.title());
        int number = 0;
        for (QAction* action : menu.actions())
        {
            const QString step = key + QStringLiteral("/action#") + QString::number(number++);
            readAction(*action, step);
            if (action->menu() != nullptr) readMenu(*action->menu(), step, depth + 1);
        }
    }

    Writer& m_writer;
    QString m_context;
};

/// One application, own settings, everything offscreen.
struct Program
{
    int argc = 1;
    char arg0[17] = "IntegrationTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    langsnapshot::OwnUser user;
    NothingOnScreen nothing;
    explicit Program(const char* name) : user(QString::fromLatin1(name))
    {
        app.installEventFilter(&nothing);
        // `LUMIVIZ_LANG_SNAPSHOT_LANGUAGE=de` takes the same pictures of the German interface (german.py compares).
        namespace language = lumi::core::language;
        const language::Language wantedLanguage = language::fromCode(qEnvironmentVariable("LUMIVIZ_LANG_SNAPSHOT_LANGUAGE", "en"));
        REQUIRE(language::load(app, wantedLanguage));
        language::forgetWithoutTranslation();
    }
    /// V3: the keys of the settings written on the way. The values depend on the machine.
    ~Program()
    {
        Writer keys(QStringLiteral("ids_settings_") + QCoreApplication::applicationName() + QStringLiteral(".txt"));
        QStringList all = QSettings().allKeys();
        all.sort();
        for (const QString& key : all) keys.line(QStringLiteral("setting"), key);
        QStringList missing = lumi::core::language::withoutTranslation();
        missing.sort();
        if (!missing.isEmpty())
        {
            Writer texts(QStringLiteral("missing_") + QCoreApplication::applicationName() + QStringLiteral(".txt"));
            for (const QString& text : missing) texts.line(QStringLiteral("no German text"), text);
        }
    }
    Program(const Program&) = delete;
    Program& operator=(const Program&) = delete;
};

void show(QWidget& widget)
{
    widget.setAttribute(Qt::WA_DontShowOnScreen);
    widget.show();
    QCoreApplication::processEvents();
}

QString asset(const char* path)
{
    return langsnapshot::repository() + QStringLiteral("/asset/") + QString::fromUtf8(path);
}

/// A window, read as it is and with its context menus.
void snapshot(Reader& reader, QWidget& widget, const char* name)
{
    show(widget);
    const QString key = QString::fromUtf8(name);
    reader.read(widget, key);
    reader.readContextMenus(widget, key);
}

/// The services a panel asks for, without an audio engine.
void registerServices(ServiceContainer& services)
{
    services.registerInstance<IEventBus>(std::make_unique<EventBus>());
    services.registerSingleton<ICommandBus>([](ServiceContainer& c)
                                            { return std::make_unique<CommandBus>(c.tryResolve<IEventBus>()); });
    services.registerSingleton<ShortcutManager>([](ServiceContainer& c)
                                                { return std::make_unique<ShortcutManager>(c); });
}

} // namespace

TEST_SUITE("Lang snapshot")
{
    TEST_CASE("Lang snapshot V1: main window with all docks and menus")
    {
        if (!langsnapshot::wanted()) return;
        const Program program("Main");
        Writer writer(QStringLiteral("ui_main.txt"));
        {
            Reader reader(writer);
            MainWindow window;
            window.resize(1600, 1000);
            window.show();
            QCoreApplication::processEvents();
            reader.read(window, QStringLiteral("main"));
        }
        CHECK(writer.lines() > 500);
    }

    TEST_CASE("Lang snapshot V1: every panel on its own")
    {
        if (!langsnapshot::wanted()) return;
        const Program program("Panels");
        Writer writer(QStringLiteral("ui_panels.txt"));
        for (const PanelDescriptor& panel : PanelRegistry::instance().descriptors())
        {
            CAPTURE(panel.id);
            ServiceContainer services;
            registerServices(services);
            const std::unique_ptr<QWidget> widget = PanelRegistry::instance().create(panel.id, services);
            REQUIRE(widget != nullptr);
            widget->resize(900, 700);
            Reader reader(writer);
            snapshot(reader, *widget, panel.id.c_str());
        }
        CHECK(writer.lines() > 400);
    }

    TEST_CASE("Lang snapshot V1: settings of every visualizer")
    {
        if (!langsnapshot::wanted()) return;
        const Program program("Visualizers");
        Writer writer(QStringLiteral("ui_visualizers.txt"));
        std::vector<VisualizerDescriptor> all = VisualizerRegistry::instance().descriptors();
        std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.id < b.id; });
        REQUIRE(!all.empty());
        for (const VisualizerDescriptor& visualizer : all)
        {
            CAPTURE(visualizer.id);
            ServiceContainer services;
            registerServices(services);
            const std::unique_ptr<IVisualizer> instance = VisualizerRegistry::instance().create(visualizer.id);
            REQUIRE(instance != nullptr);
            QMutex mutex;
            ConfigPanel panel(services);
            panel.resize(500, 900);
            show(panel);
            services.tryResolve<IEventBus>()->publish(
                VisualizerChangedEvent(visualizer.id, visualizer.name, instance.get(), &mutex));
            QCoreApplication::processEvents();
            Reader reader(writer);
            snapshot(reader, panel, visualizer.id.c_str());
        }
        CHECK(writer.lines() > 300);
    }

    TEST_CASE("Lang snapshot V1: every node of the effect chain in its panel")
    {
        if (!langsnapshot::wanted()) return;
        const Program program("Nodes");
        Writer writer(QStringLiteral("ui_nodes.txt"));
        int nodes = 0;
        for (const lumi::ui::EffectType& type : lumi::ui::effectPalette())
        {
            if (type.make == nullptr || type.fromFile) continue;
            CAPTURE(type.name);
            ServiceContainer services;
            registerServices(services);
            MultiEffectVisualizer visualizer;
            lumi::multieffect::ChainNode root;
            root.params = lumi::multieffect::ListParams{};
            lumi::multieffect::ChainNode node;
            node.params = type.make();
            root.children.push_back(std::move(node));
            visualizer.setChain(std::move(root));
            QMutex mutex;
            MultiEffectPanel panel(services);
            panel.resize(500, 900);
            show(panel);
            services.tryResolve<IEventBus>()->publish(
                VisualizerChangedEvent("multieffect", "Multi Effect", static_cast<IVisualizer*>(&visualizer), &mutex));
            QCoreApplication::processEvents();
            QTreeWidget* tree = nullptr;
            for (QTreeWidget* t : panel.findChildren<QTreeWidget*>())
                if (dynamic_cast<ChainTreeWidget*>(t) != nullptr) tree = t;
            REQUIRE(tree != nullptr);
            REQUIRE(tree->topLevelItemCount() > 0);
            tree->setCurrentItem(tree->topLevelItem(0));
            QCoreApplication::processEvents();
            Reader reader(writer);
            snapshot(reader, panel, type.name);
            ++nodes;
        }
        CHECK(nodes > 60);
    }

    TEST_CASE("Lang snapshot V1: loop panel and its editors with content")
    {
        if (!langsnapshot::wanted()) return;
        const Program program("Loop");
        Writer writer(QStringLiteral("ui_loop.txt"));
        for (const char* file : {"loop/drums_demo.lvloop", "loop/lanes_demo.lvloop", "loop/tabs_demo.lvloop",
                                 "loop/effects_demo.lvloop", "loop/modelled_instruments/brass_demo.lvloop"})
        {
            CAPTURE(file);
            ServiceContainer services;
            registerServices(services);
            lumi::loop::LoopPanel panel(services);
            panel.resize(1200, 600);
            show(panel);
            REQUIRE(panel.load(asset(file)));
            QCoreApplication::processEvents();
            Reader reader(writer);
            const QString key = QFileInfo(QString::fromUtf8(file)).completeBaseName();
            snapshot(reader, panel, (key + QStringLiteral(" panel")).toUtf8());
            for (const lumi::loop::Pattern& pattern : panel.loop().pattern)
            {
                REQUIRE(panel.openEditor(pattern.name, false));
                QCoreApplication::processEvents();
                const QString part = key + QLatin1Char(' ') + pattern.name;
                QWidget* editor = panel.editor();
                if (pattern.kind == lumi::loop::PatternKind::Instrument) editor = panel.instrumentEditor();
                if (pattern.kind == lumi::loop::PatternKind::Wave) editor = panel.waveEditor();
                REQUIRE(editor != nullptr);
                snapshot(reader, *editor, (part + QLatin1Char(' ') + classOf(*editor)).toUtf8());
            }
        }
        CHECK(writer.lines() > 2000);
    }

    TEST_CASE("Lang snapshot V1: instrument creator for every method of sound")
    {
        if (!langsnapshot::wanted()) return;
        const Program program("Creator");
        Writer writer(QStringLiteral("ui_creator.txt"));
        for (const char* name : {"grand_piano", "marimba", "upright_piano", "clavinet_modal", "harpsichord",
                                 "bass_drum", "accordion", "trombone", "drum_kick", "cowbell", "guitar"})
        {
            const QString file = asset("loop/instruments/") + QString::fromLatin1(name) + QStringLiteral(".lvinst");
            if (!QFileInfo::exists(file))
            {
                writer.line(QString::fromLatin1(name), QStringLiteral("no such instrument"));
                continue;
            }
            CAPTURE(name);
            lumi::loop::Instrument instrument;
            REQUIRE(lumi::loop::loadInstrument(file, instrument));
            lumi::loop::InstrumentCreator creator;
            creator.resize(1200, 900);
            show(creator);
            creator.openInstrument(instrument);
            creator.startMeasurement();
            creator.waitForDistance(); // the level it shows; the harp alone would take 40 s
            QCoreApplication::processEvents();
            Reader reader(writer);
            snapshot(reader, creator, name);
        }
        CHECK(writer.lines() > 1000);
    }

    TEST_CASE("Lang snapshot V1: windows and dialogs")
    {
        if (!langsnapshot::wanted()) return;
        const Program program("Windows");
        QTemporaryDir temp;
        REQUIRE(temp.isValid());
        Writer writer(QStringLiteral("ui_windows.txt"));
        writer.hide(temp.path(), QStringLiteral("<case>"));
        const auto simple = [&writer](auto make, const char* name)
        {
            const auto window = make();
            Reader reader(writer);
            snapshot(reader, *window, name);
        };
        namespace lp = lumi::loop;
        simple([] { return std::make_unique<lp::ChordWindow>(); }, "chords");
        simple([] { return std::make_unique<lp::RecordingWindow>(); }, "record sample");
        simple([] { return std::make_unique<lp::ClipEffectWindow>(); }, "clip effects");
        simple([] { return std::make_unique<lp::DrumEditor>(); }, "drum editor");
        simple([] { return std::make_unique<lp::InstrumentEditor>(); }, "instrument editor");
        simple([] { return std::make_unique<lp::InstrumentCreator>(); }, "instrument creator");
        simple([] { return std::make_unique<lp::InstrumentPalette>(); }, "instruments");
        simple([] { return std::make_unique<lp::WaveEditor>(); }, "wave editor");
        simple([] { return std::make_unique<lp::LatencyWindow>(); }, "latency");
        simple([] { return std::make_unique<lp::ShapeWindow>(); }, "shape");
        simple([] { return std::make_unique<lumi::composer::CurveWindow>(); }, "curve");
        simple([] { return std::make_unique<lumi::composer::MuteProfileDialog>(); }, "mute profile");
        simple([] { return std::make_unique<lumi::ui::EffectPaletteWindow>(); }, "effect palette");
        simple(
            []
            {
                auto kits = std::make_unique<lp::KitWindow>();
                kits->openFile(QString());
                return kits;
            },
            "kits");
        simple(
            []
            {
                return std::make_unique<lp::ChordDialog>(lp::Chord{}, lp::StringSet{}, lp::Strum{}, 4,
                                                          lp::ChordPlayingStyle::Down);
            },
            "chord");
        QSettings settings(temp.filePath(QStringLiteral("settings.ini")), QSettings::IniFormat);
        simple([&] { return std::make_unique<lumi::ui::DataExportDialog>(temp.path(), nullptr, &settings); },
               "export data");
        {
            ServiceContainer services;
            registerServices(services);
            std::vector<DialogDescriptor> dialogs = DialogRegistry::instance().descriptors();
            std::sort(dialogs.begin(), dialogs.end(), [](const auto& a, const auto& b) { return a.id < b.id; });
            for (const DialogDescriptor& dialog : dialogs)
                simple([&] { return DialogRegistry::instance().create(dialog.id, services); }, dialog.id.c_str());
        }
        {
            const Inventory stock;
            writer.hide(stock.tmp.path(), QStringLiteral("<stock>"));
            simple(
                [&]
                {
                    return std::make_unique<lumi::ui::PublishDialog>(lumi::package::collect(stock.loopFile), nullptr,
                                                                     &settings);
                },
                "publish");
            simple([&] { return std::make_unique<lumi::ui::ImportPackageDialog>(packTitan(stock), nullptr, &settings); },
                   "import package");
        }
        {
            QFile file(asset("loop/midi/band_demo.mid"));
            REQUIRE(file.open(QIODevice::ReadOnly));
            const QByteArray bytes = file.readAll();
            const auto midi =
                lp::midi::readMidi(std::string_view(bytes.constData(), static_cast<std::size_t>(bytes.size())));
            REQUIRE(midi.has_value());
            simple([&] { return std::make_unique<lp::MidiWindow>(*midi, file.fileName()); }, "midi");
        }
        {
            lp::ExportRequest wish;
            REQUIRE(lp::loadLoop(asset("loop/effects_demo.lvloop"), wish.loop));
            for (const lp::ExportKind kind : {lp::ExportKind::Clip, lp::ExportKind::Loop})
            {
                wish.kind = kind;
                wish.clip = lp::ClipPlace{2, 4};
                simple(
                    [&]
                    {
                        return std::make_unique<lp::ExportWindow>(wish, QStringLiteral("effects_demo"),
                                                                   QStringLiteral("Keys"), lp::Decoder{});
                    },
                    kind == lp::ExportKind::Clip ? "export clip" : "export loop");
            }
        }
        {
            namespace backup = lumi::core::databackup;
            const QString user = temp.filePath(QStringLiteral("user"));
            backup::ExportSelection choice;
            for (const backup::Area& area : backup::areas())
            {
                choice.areas << area.id;
                const QString folder = user + QLatin1Char('/') + area.folder.front();
                REQUIRE(QDir().mkpath(folder));
                QFile file(folder + QStringLiteral("/one.txt"));
                REQUIRE(file.open(QIODevice::WriteOnly));
                file.write("1");
            }
            const QString archive = temp.filePath(QStringLiteral("all.lvdata"));
            REQUIRE(backup::exportData(user, choice, QJsonObject{}, archive, QStringLiteral("1.2.3")).ok);
            simple([&] { return std::make_unique<lumi::ui::DataImportDialog>(archive, user, nullptr, &settings); },
                   "import data");
            simple([&]
                   { return std::make_unique<lumi::ui::DataPerFileDialog>(backup::openFile(archive, user).areas); },
                   "import data per file");
        }
        {
            lumi::modules::ColorGradientModule gradient;
            simple([&] { return std::make_unique<lumi::ui::GradientEditorDialog>(&gradient); }, "gradient");
        }
        {
            TrackInfo track;
            track.title = "Song";
            track.artist = "Somebody";
            track.durationMs = 240000;
            LyricsAlternativesDialog::setSearchOnOpen(false); // no search on the net
            simple([&] { return std::make_unique<LyricsAlternativesDialog>(track, 11); }, "lyrics alternatives");
            LyricsAlternativesDialog::setSearchOnOpen(true);
        }
        CHECK(writer.lines() > 1000);
    }

    TEST_CASE("Lang snapshot V1: composer with a composition and its curves")
    {
        if (!langsnapshot::wanted()) return;
        const Program program("Composer");
        Writer writer(QStringLiteral("ui_composer.txt"));
        {
            ServiceContainer services;
            registerServices(services);
            VisualizerWidget widget(services);
            widget.resize(200, 150);
            widget.show();
            lumi::composer::ComposerPanel panel(services);
            panel.setVisualizerWindow(&widget);
            panel.resize(1200, 500);
            show(panel);
            REQUIRE(lumi::composer::Session::forWidget(widget).load(asset("sichttest/composer_B_viele.lvcomp")));
            QCoreApplication::processEvents();
            Reader reader(writer);
            snapshot(reader, panel, "composer");
            lumi::composer::LoudnessDialog loudness(lumi::composer::Session::forWidget(widget), nullptr,
                                                     [](const lumi::composer::Composition&, const QString&) {});
            snapshot(reader, loudness, "match loudness");
        }
        CHECK(writer.lines() > 100);
    }
}
