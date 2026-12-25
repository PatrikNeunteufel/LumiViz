/**
 ****************************************************************************************
 * @file   MultiEffectPanel.cpp
 * @brief  Implementation of the multi-effect chain tree editor (Roadmap 5.7b)
 *
 * @author LumiPulse Team
 * @date   July 2026
 * @version 0.1.0
 ****************************************************************************************
 */

#include "UI/panels/MultiEffectPanel.hpp"
#include "UI/widgets/OperationHelp.hpp"

#include "UI/panels/EelScriptEditing.hpp"                 // shared EEL editor toolkit
#include "UI/panels/EffectPalette.hpp"                    // Palettentabelle (S79)
#include "UI/panels/EffectPaletteWindow.hpp"              // Palettenfenster (S79)
#include "UI/panels/FieldDocs.hpp"                       // tooltip per field (§10)
#include "UI/panels/ParameterTree.hpp"                   // generic parameter tree (S72)
#include "UI/PresetLists.hpp"                           // favorites/recent in the chain menu (S93)
#include "UI/widgets/FileDrag.hpp"                       // preset files in the drag (S84)
#include "UI/widgets/GradientPresetDelegate.hpp"          // gradient combo previews
#include "UI/widgets/VisualizerWidget.hpp"
#include "composer/AppConnection.hpp"                      // Composer seam N16
#include "core/SearchFolders.hpp"                            // search folders for images (S116)
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/modules/SuperscopeModule.hpp"      // figure preset library (SSOT)
#include "visualizers/modules/ColorGradientModule.hpp"   // fractal palette presets
#include "visualizers/multieffect/ChainSerializer.hpp"  // effectTypeKey
#include "visualizers/milkdrop/MilkdropSerializer.hpp"    // Element-Presets (S83)
#include "visualizers/multieffect/NodePresetStore.hpp"  // presets per node
#include "visualizers/multieffect/TrailPresetStore.hpp" // trail presets in the chain (S92)
#include "visualizers/multieffect/ShadertoyImport.hpp"  // URL-/ID-Import (Strang S3)
#include "visualizers/multieffect/ShadertoyWrapper.hpp" // Starter-Shader (Strang S)
#include "visualizers/multieffect/MeshWarpWrapper.hpp"      // starter warp + clamping (G1)
#include "visualizers/multieffect/GpuParticlesWrapper.hpp"  // starter force field + clamping (G2)
#include "visualizers/multieffect/PixelFilterWrapper.hpp"   // starter filter (style filter, S70)
#include "visualizers/multieffect/IsfImport.hpp"            // ISF-Filter-Import (S72)
#include "visualizers/multieffect/IsfFilterWrapper.hpp"     // Starter-Shader ISF (S72)
#include "visualizers/multieffect/ScriptVariables.hpp"      // variable reference (SSOT, S79)
#include "visualizers/multieffect/TextTags.hpp"            // tag placeholders (S86)
#include "visualizers/multieffect/FieldBindings.hpp"        // modulatable (F4, S85)
#include "scripting/ScriptFormatter.hpp"                // Beautify cores (S69)
#include "shape/Contour.hpp"                             // Shape node: shapes and contours (S121)
#include <EelTranspiler.hpp>                            // Apply syntax probe EEL (S69)
#include <HlslTranspiler.hpp>                           // Apply syntax probe HLSL (S69)
#include "services/IEventBus.hpp"
#include "services/LiveVideoFeed.hpp"                   // videoSource: camera/test recordings (S70)
#include "services/events/UIEvents.hpp"
#include "UI/widgets/PresetTypeIcons.hpp"
#include "UI/widgets/PresetRow.hpp"                   // preset row of the chain (S89)
#include "UI/dialogs/LyricsAlternativesDialog.hpp"      // Lyrics: search for another version (S87)
#include "audio/LyricsSource.hpp"
#include "audio/LyricsOnline.hpp"                     // running track, block list (S87)
#include "core/Language.hpp"

#include <QCameraDevice>                                // videoSource: device list (S70)
#include <QMediaDevices>

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QFileDialog>
#include <QMessageBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QDropEvent>
#include <QMimeData>
#include <QComboBox>
#include <QSlider>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFont>
#include <QFontComboBox>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QSplitter>
#include <QStandardItemModel>
#include <QSyntaxHighlighter>
#include <QTextBrowser>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QListWidget>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QInputDialog>
#include <QLineEdit>
#include <QMenu>
#include <QMutex>
#include <QMutexLocker>
#include <QSignalBlocker>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPlainTextEdit>
#include <QPushButton>
#include <BasicLogger.h>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QPointer>
#include <QSpinBox>
#include <QTimer>
#include <QUrl>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <type_traits>
#include <variant>
#include <utility>

using lumi::core::language::trTable;

using namespace lumi::multieffect;
namespace ft = lumi::multieffect::fieldtable;  // F4: modulatable fields
using lumi::ui::EffectType;
using lumi::ui::MilkElement;
using lumi::ui::Origin;
using lumi::ui::effectPalette;
using lumi::ui::originForParams;
using lumi::ui::originIcon;
using lumi::ui::originToolTip;

namespace {

// --- Width contract of the panel (S78, requirement Patrik) ---------------------
// Every field has at least kFieldMinWidth, none gets wider than the panel,
// and at least kPanelMargin remains to the panel edge. Docs: MultiEffectPanel.md.
constexpr int kFieldMinWidth = 120;   ///< minimum width of every editor field
constexpr int kPanelMargin = 5;         ///< distance content <-> panel edge
/// Narrowest dock position: content width without margins/scroll bars (about twice the
/// field width, requirement Patrik S78 — label + field side by side).
constexpr int kPanelMinContent = 2 * kFieldMinWidth;
constexpr int kPageInnerMargin = 4;   ///< space between scroll frame and fields
constexpr int kComboCharacters = 3;      ///< combo minimum width in characters (rows of
                                         ///< combo + buttons must fit into 120 px)
constexpr int kTreeNameMin = 120;     ///< effect list: Name column
constexpr int kTreeTypeMin = 90;       ///< effect list: Type column
constexpr int kTreeDescriptionMin = 80;  ///< effect list: Description column

/// Size the combo not by its longest entry (Qt default) but
/// by kComboCharacters — otherwise file names, device ids or preset names would
/// make the page arbitrarily wide. The opened list still shows the entries
/// in full: it may be wider than the combo.
void limitCombo(QComboBox* combo)
{
    combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    combo->setMinimumContentsLength(kComboCharacters);
    QAbstractItemView* view = combo->view();
    view->setMinimumWidth(view->sizeHintForColumn(0) +
                          view->verticalScrollBar()->sizeHint().width());
}


/// Milkdrop display children (E1: Preset → Code · Waves · Shapes · Shader ·
/// Sprites): path segments >= this base are SECTIONS of the parent node,
/// not chain indices — nodeAtPath deliberately returns nullptr for them
/// (mutation protection). A section segment may be followed by an ELEMENT index
/// (N3.1/N3.3): [.., kMilkSectionBase+s, i] = element i of section s.
constexpr int kMilkSectionBase = 1000000;

/// Tree role with the nodeId of a chain item (S82) — key for the
/// expansion state across a rebuild (paths shift).
constexpr int kNodeIdRole = Qt::UserRole + 20;

/// Element sentinel below the Waves section: the BASIC waveform of the preset
/// (nWaveMode/fWaveAlpha/…). It always exists exactly once and is NOT an
/// index into preset.waves — cannot be deleted/cloned (Sichttest finding S43:
/// a visibly rendered wave must be findable in the editor).
constexpr int kMilkBasisWaveElement = kMilkSectionBase - 1;

/// Split a tree path into chain path + milk section/element (sentinels).
struct MilkPathInfo
{
    QList<int> nodePath;  ///< path to the chain node (without sentinels)
    /// 0=Code 1=Waves 2=Shapes 3=Shader-Warp 4=Sprites 5=Parameter
    /// 6=Shader-Comp (S66: Warp/Comp separate; the tree shows the pipeline order)
    int section = -1;
    int element = -1;     ///< element index within the section (or -1)
};

MilkPathInfo splitMilkPath(QList<int> p)
{
    MilkPathInfo r;
    if (p.size() >= 2 && p[p.size() - 2] >= kMilkSectionBase)
    {
        r.element = p.takeLast();
        r.section = p.takeLast() - kMilkSectionBase;
    }
    else if (!p.isEmpty() && p.last() >= kMilkSectionBase)
    {
        r.section = p.takeLast() - kMilkSectionBase;
    }
    r.nodePath = p;
    return r;
}

/// Depth rule helper (HG1): does the path lead THROUGH or TO a host group?
bool pathTouchesHostGroup(ChainNode& root, const QList<int>& path)
{
    ChainNode* walk = &root;
    if (walk->isHostGroup()) return true;
    for (int idx : path)
    {
        if (idx < 0 || idx >= static_cast<int>(walk->children.size())) return false;
        walk = &walk->children[static_cast<size_t>(idx)];
        if (walk->isHostGroup()) return true;
    }
    return false;
}

/// Smallest wavecode_N/shapecode_N index not yet occupied.
template <typename Vec>
int nextFreeMilkIndex(const Vec& vec)
{
    for (int idx = 0;; ++idx)
    {
        bool used = false;
        for (const auto& e : vec)
            if (e.index == idx) { used = true; break; }
        if (!used) return idx;
    }
}


QColor colorFromU32(uint32_t c)
{
    return QColor(static_cast<int>((c >> 16) & 0xFF), static_cast<int>((c >> 8) & 0xFF),
                  static_cast<int>(c & 0xFF));
}
uint32_t u32FromColor(const QColor& c)
{
    return (static_cast<uint32_t>(c.red()) << 16) |
           (static_cast<uint32_t>(c.green()) << 8) | static_cast<uint32_t>(c.blue());
}

/// Start folder of the image dialog: the first search folder from the settings
/// that exists (core/SearchFolders.hpp — the import uses the same list),
/// otherwise the home directory.
QString imageStartDir()
{
    for (const QString& dir : lumi::core::searchfolders::list())
        if (QFileInfo(dir).isDir()) return dir;
    return QDir::homePath();
}

// Since S53 the SuperScope figures have been files in
// `asset/nodepresets/superScope/` and go through the general
// preset row — the list and its dropdown have been dropped here.

// Likewise the templates for SuperScope 3D + 3D Camera (S48): since S83 in
// `asset/nodepresets/superScope3d/` and `.../camera3d/` as partial presets
// (only the scripts, for the scope also `pointCount`; decision Patrik E3a).

QVariantList pathToVariant(const QList<int>& path)
{
    QVariantList v;
    for (int i : path) v.append(i);
    return v;
}
QList<int> pathFromVariant(const QVariant& v)
{
    QList<int> path;
    for (const QVariant& e : v.toList()) path.append(e.toInt());
    return path;
}

// =============================================================================
// Script editing: shared toolkit (EelScriptEditing.hpp, extracted Session 40)
// =============================================================================

using lumi::scriptedit::EelHighlighter;
using lumi::scriptedit::builtinsHtml;
using lumi::scriptedit::fnRow;
using lumi::scriptedit::fnTable;
using lumi::scriptedit::highlightLegendHtml;
using lumi::scriptedit::openScriptEditor;
using lumi::scriptedit::refRow;
using lumi::scriptedit::showScriptReference;
using lumi::scriptedit::slotScopeHtml;

// Detect an `initCode` member generically, so nodeInitCode covers every effect
// type that has one without a per-type switch.
template <class T, class = void>
struct HasInit : std::false_type {};
template <class T>
struct HasInit<T, std::void_t<decltype(std::declval<const T&>().initCode)>>
    : std::true_type {};

QString nodeInitCode(const EffectParams& params)
{
    return std::visit(
        [](auto&& p) -> QString {
            using T = std::decay_t<decltype(p)>;
            if constexpr (HasInit<T>::value) return QString::fromStdString(p.initCode);
            else return QString();
        },
        params);
}

// Preset-global names (regNN / qN) written in a node's init code.
void addInitGlobalWrites(const QString& init, QSet<QString>& out)
{
    static const QRegularExpression re("\\b(reg\\d\\d|q\\d+)\\s*=(?![=<>])");
    auto it = re.globalMatch(init);
    while (it.hasNext()) out.insert(it.next().captured(1));
}

// Collect init-declared globals of every node EXCEPT `skip` (recursive).
void collectInitGlobalsExcept(const ChainNode& node, const ChainNode* skip,
                              QSet<QString>& out)
{
    if (&node != skip) addInitGlobalWrites(nodeInitCode(node.params), out);
    for (const ChainNode& child : node.children)
        collectInitGlobalsExcept(child, skip, out);
}


/// Categories of the script variables of THIS module for the highlighter (block F,
/// F5, S84) — from the same reference as the ⓘ page. Milkdrop stays global:
/// there every section has its own contract (b = blue in the wave code).
QHash<QString, lumi::scriptedit::SymCat> moduleCategories(const EffectParams& params)
{
    using lumi::scriptedit::SymCat;
    QHash<QString, SymCat> out;
    if (std::holds_alternative<MilkdropNodeParams>(params)) return out;
    const auto* table = lumi::multieffect::scriptVariables(params);
    if (table == nullptr) return out;
    const auto collectRows = [&out](const std::vector<lumi::multieffect::ScriptVar>& rows) {
        for (const auto& v : rows)
        {
            const std::string dir(v.dir);
            const SymCat cat = dir == "in"       ? SymCat::Input
                               : dir == "out"    ? SymCat::Output
                               : dir == "in/out" ? SymCat::InOut
                                                 : SymCat::None;
            if (cat == SymCat::None) continue;  // "own": belongs to the script
            for (const std::string& n : lumi::multieffect::splitScriptVarNames(v.names))
            {
                const QString name = QString::fromStdString(n);
                // the write protection of the global table (w, h, dt) stays in place
                if (lumi::scriptedit::symbolCategory(name) == SymCat::ReadOnly) continue;
                out.insert(name, cat);
            }
        }
    };
    collectRows(table->vars);
    collectRows(lumi::multieffect::scriptVarBaseRows(table->base));
    return out;
}

// Module-specific variable table — rendered from the SSOT in
// ScriptVariables.hpp (S79; previously a handwritten if-chain that showed
// "No dedicated variable reference" for about forty nodes).
/// Block F, F4 (S85): dialog of a field modulation. `m` in and out;
/// return value: 0 = cancelled, 1 = apply, 2 = remove.
int editModulation(QWidget* parent, const QString& fieldLabel, FieldModulation& m,
                         bool color)
{
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("modulationDialog"));
    dlg.setWindowTitle(QObject::tr("Modulation — %1").arg(fieldLabel));
    auto* form = new QFormLayout(&dlg);

    // F4b (S86): at a color field, "Target" selects what moves
    QComboBox* targetCombo = nullptr;
    if (color)
    {
        targetCombo = new QComboBox(&dlg);
        targetCombo->setObjectName(QStringLiteral("modTarget"));
        targetCombo->addItems({QObject::tr("Brightness"), QObject::tr("Hue"), QObject::tr("Red"),
                        QObject::tr("Green"), QObject::tr("Blue")});
        // ModTarget::Value (0) counts as brightness at color fields
        targetCombo->setCurrentIndex(std::max(0, static_cast<int>(m.target) - 1));
        targetCombo->setToolTip(QObject::tr("What moves: brightness or hue of the colour, or one "
                                     "channel. Hue has no effect on grey colours."));
        form->addRow(QObject::tr("Target"), targetCombo);
    }

    auto* source = new QComboBox(&dlg);
    source->setObjectName(QStringLiteral("modSource"));
    const QStringList names = {
        QObject::tr("Bass"),          QObject::tr("Mid"),          QObject::tr("Treble"),
        QObject::tr("Level"),         QObject::tr("Beat envelope"), QObject::tr("LFO sine"),
        QObject::tr("LFO triangle"),  QObject::tr("LFO saw"),      QObject::tr("LFO square"),
        QObject::tr("LFO random (sample & hold)")};
    source->addItems(names);
    source->setCurrentIndex(static_cast<int>(m.source));
    source->setToolTip(QObject::tr("Audio sources and the beat envelope move 0..1 (one-sided); "
                                   "LFOs swing -1..1 around the slider value."));
    form->addRow(QObject::tr("Source"), source);

    auto* depth = new QDoubleSpinBox(&dlg);
    depth->setObjectName(QStringLiteral("modDepth"));
    depth->setRange(-4.0, 4.0);
    depth->setSingleStep(0.05);
    depth->setDecimals(3);
    depth->setValue(m.depth);
    depth->setToolTip(
        color ? QObject::tr("How far: 1 = the full brightness or channel range, or one full "
                            "turn of the hue circle. Negative = inverted.")
              : QObject::tr("Share of the field's range (1 = full range, negative = "
                            "inverted). Fields without a known range: share of the "
                            "slider value. The result stays inside the range."));
    form->addRow(QObject::tr("Depth"), depth);

    auto* rate = new QDoubleSpinBox(&dlg);
    rate->setObjectName(QStringLiteral("modRate"));
    rate->setRange(0.0, 100.0);
    rate->setSingleStep(0.1);
    rate->setDecimals(3);
    rate->setSuffix(QStringLiteral(" Hz"));
    rate->setValue(m.rateHz);
    rate->setToolTip(QObject::tr("LFO speed in cycles per second (on the simulation clock)."));
    form->addRow(QObject::tr("Rate"), rate);

    // F4d (S86): LFO in time — length of one oscillation in beats, 0 = free rate
    auto* beats = new QDoubleSpinBox(&dlg);
    beats->setObjectName(QStringLiteral("modBeats"));
    beats->setRange(0.0, 256.0);
    beats->setSingleStep(0.5);
    beats->setDecimals(3);
    beats->setSuffix(QObject::tr(" beats"));
    beats->setSpecialValueText(QObject::tr("off (use Rate)"));
    beats->setValue(m.rateBeats);
    beats->setToolTip(QObject::tr("LFO in time with the music: one cycle lasts this many "
                                  "beats (4 = one bar, 0.5 = two per beat) and starts on a "
                                  "beat. Off: the free rate in Hz applies."));
    form->addRow(QObject::tr("Beat sync"), beats);

    auto* smooth = new QDoubleSpinBox(&dlg);
    smooth->setObjectName(QStringLiteral("modSmoothing"));
    smooth->setRange(0.0, 60.0);
    smooth->setSingleStep(0.05);
    smooth->setDecimals(3);
    smooth->setSuffix(QStringLiteral(" s"));
    smooth->setValue(m.smoothing);
    form->addRow(QObject::tr("Smoothing"), smooth);

    auto* active = new QCheckBox(&dlg);
    active->setObjectName(QStringLiteral("modActive"));
    active->setChecked(m.active);
    form->addRow(QObject::tr("Active"), active);

    // rate only for LFOs; for the beat, smoothing is called "Decay"
    const auto fitNow = [&, rate, beats, smooth, source, form]() {
        const auto q = static_cast<ModSource>(source->currentIndex());
        beats->setEnabled(isLfo(q));
        rate->setEnabled(isLfo(q) && beats->value() <= 0.0);
        smooth->setEnabled(!isLfo(q));
        if (QWidget* l = form->labelForField(smooth))
            if (auto* lbl = qobject_cast<QLabel*>(l))
                lbl->setText(q == ModSource::BeatEnvelope ? QObject::tr("Decay")
                                                        : QObject::tr("Smoothing"));
        smooth->setToolTip(q == ModSource::BeatEnvelope
                              ? QObject::tr("Time for the envelope to fall to about a third "
                                            "after a beat (0 = one frame).")
                              : QObject::tr("Smooths the audio value (time constant, 0 = "
                                            "none)."));
    };
    fitNow();
    QObject::connect(source, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg,
                     [fitNow](int) { fitNow(); });
    QObject::connect(beats, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg,
                     [fitNow](double) { fitNow(); });

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    auto* remove = buttons->addButton(QObject::tr("Remove"), QDialogButtonBox::DestructiveRole);
    remove->setObjectName(QStringLiteral("modRemove"));
    int result = 0;
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, [&] {
        result = 1;
        dlg.accept();
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(remove, &QPushButton::clicked, &dlg, [&] {
        result = 2;
        dlg.accept();
    });
    form->addRow(buttons);
    dlg.exec();
    if (result == 1)
    {
        m.source = static_cast<ModSource>(source->currentIndex());
        m.depth = depth->value();
        m.rateHz = rate->value();
        m.rateBeats = beats->value();
        m.smoothing = smooth->value();
        m.active = active->isChecked();
        m.target = targetCombo != nullptr ? static_cast<ModTarget>(targetCombo->currentIndex() + 1)
                                 : ModTarget::Value;
    }
    return result;
}

/// The meaning of a generated row (`meaningText` in ScriptVariables.cpp) is put together out of fixed pieces around
/// the names: each piece has its own entry.
static QString generatedMeaning(QString text)
{
    for (const char* piece : {"field `", " (index)", " (rounded)", " — takes effect from init/song/beat only (rebuilds)",
                              " — resets its running state when changed", "; old name `", "` still works"})
    {
        const QString english = QString::fromUtf8(piece);
        if (text.contains(english)) text.replace(english, trTable(english));
    }
    return text;
}

QString scriptReferenceHtml(const EffectParams& params)
{
    const char* title = effectTypeName(params);
    QString vars;
    const QString typeKey = lumi::multieffect::effectTypeKey(params);
    auto rowsOf = [&typeKey](const std::vector<lumi::multieffect::ScriptVar>& list) {
        QString rows;
        for (const auto& v : list)
        {
            if (v.field == nullptr)
            {
                rows += refRow(v.names, v.dir, v.range, v.meaning);
                continue;
            }
            // Block F (F5, S84): row generated from the field table — text from
            // the field tooltip (first sentence), backticks set as code.
            static const QRegularExpression kBacktick(QStringLiteral("`([^`]*)`"));
            QString text = generatedMeaning(QString::fromUtf8(v.meaning)).toHtmlEscaped();
            text.replace(kBacktick, QStringLiteral("<code>\\1</code>"));
            QString tip = lumi::multieffect::fielddocs::tooltip(typeKey, QString::fromUtf8(v.field));
            const int end = tip.indexOf(QStringLiteral(". "));
            if (end > 0) tip = tip.left(end + 1);
            if (!tip.isEmpty())
                text = tip.toHtmlEscaped().replace(kBacktick, QStringLiteral("<code>\\1</code>")) +
                       QStringLiteral("<br><small>") + text + QStringLiteral("</small>");
            rows += QStringLiteral("<tr><td><b>%1</b></td><td><i>%2</i></td><td>%3</td><td>%4</td></tr>")
                        .arg(QString::fromUtf8(v.names), trTable(v.dir), trTable(v.range), text);
        }
        return rows;
    };
    if (const auto* table = lumi::multieffect::scriptVariables(params))
    {
        vars = QObject::tr(
                   "<table cellspacing='0' cellpadding='4' "
                   "style='border-collapse:collapse'>"
                   "<tr><th align='left'>Name</th><th align='left'>Type</th>"
                   "<th align='left'>Range</th><th align='left'>Meaning</th></tr>%1</table>")
                   .arg(rowsOf(table->vars) +
                        rowsOf(lumi::multieffect::scriptVarBaseRows(table->base)));
    }
    else
    {
        vars = QObject::tr("<p><i>This module has no script slots.</i></p>");
    }

    const QString legend = highlightLegendHtml();
    return QObject::tr("<h2>%1 — script variables</h2>%2%3%4")
        .arg(QString::fromUtf8(title), vars, builtinsHtml(), legend);
}

/// Section-specific Milkdrop EEL reference (N3 follow-up, finding S42): the sets
/// follow the M2 script contract (state.cpp:267-512 / milkdropfs.cpp) — only
/// original variables, so that presets stay compatible with the real MilkDrop.
QString milkSectionReferenceHtml(int section)
{
    auto table = [](const QString& rows) {
        return QObject::tr(
                   "<table cellspacing='0' cellpadding='4' "
                   "style='border-collapse:collapse'>"
                   "<tr><th align='left'>Name</th><th align='left'>Type</th>"
                   "<th align='left'>Range</th><th align='left'>Meaning</th></tr>%1</table>")
            .arg(rows);
    };
    // Read-only inputs every milk slot sees (Original-Set — NO vol/beat vars!)
    const QString milkIn =
        refRow("time / fps / frame", "in", "s / Hz / n", "run time, frame rate, frame counter") +
        refRow("progress", "in", "0..1", "preset progress (host group / playlist driven)") +
        refRow("bass / mid / treb", "in", "~1", "band loudness relative to its long-term mean") +
        refRow("bass_att / mid_att / treb_att", "in", "~1", "attenuated (smoothed) variants") +
        refRow("meshx / meshy", "in", "grid", "warp mesh resolution") +
        refRow("aspectx / aspecty", "in", "ratio", "inverse aspect factors") +
        refRow("q1..q64", "in/out", "any", "frame→pixel/wave/shape channel (init snapshot contract)");
    const QString milkNote = QObject::tr(
        "<p><i>MilkDrop dialect: <code>int()</code> = floor, <code>rand(n)</code> "
        "is integer 0..n-1; <code>getosc/getspec</code> are AVS-only — do not "
        "use them if the preset should stay compatible with original "
        "MilkDrop.</i></p>");

    QString title;
    QString vars;
    switch (section)
    {
        default:
        case 0:  // Code: per_frame_init / per_frame / per_pixel
            title = QObject::tr("Milkdrop — per_frame / per_pixel");
            vars = table(
                milkIn +
                refRow("zoom / rot / warp", "in/out", "any", "warp controls (write in per_frame; per-vertex in per_pixel)") +
                refRow("cx / cy / dx / dy / sx / sy", "in/out", "any", "warp centre / push / stretch") +
                refRow("zoomexp", "in/out", ">0", "zoom exponent") +
                refRow("decay", "in/out", "0..1", "feedback decay") +
                refRow("gamma", "in/out", "0..8", "composite gamma (clamped like the original)") +
                refRow("echo_zoom / echo_alpha / echo_orient", "in/out", "0.001..1000 / 0..1 / 0..3", "video echo layer") +
                refRow("wave_mode", "in/out", "0..7", "basic waveform style") +
                refRow("wave_a / wave_r / wave_g / wave_b", "in/out", "0..1+", "waveform alpha / colour") +
                refRow("wave_x / wave_y / wave_mystery", "in/out", "0..1 / -1..1", "waveform placement / parameter") +
                refRow("wave_usedots / wave_thick / wave_additive / wave_brighten", "in/out", "0/1", "waveform flags") +
                refRow("ob_size, ob_r/g/b/a · ib_size, ib_r/g/b/a", "in/out", "0..1", "outer / inner border") +
                refRow("mv_x / mv_y / mv_dx / mv_dy / mv_l / mv_r / mv_g / mv_b / mv_a", "in/out", "any", "motion vector grid") +
                refRow("darken_center / wrap / invert / brighten / darken / solarize", "in/out", "0/1", "composite flags") +
                refRow("blur1_min..blur3_max", "in/out", "0..1", "blur pyramid ranges") +
                refRow("monitor", "in/out", "any", "persists across frames (debug scratch)") +
                refRow("drift_lin / drift_dir", "in/out", "px/frame / rad",
                       "LumiViz extra (Styling): linear drift strength / direction "
                       "(0 = right, π/2 = up). Acts only while its switch is on") +
                refRow("drift_rad / drift_ang / drift_cx / drift_cy", "in/out",
                       "px/frame / rad / 0..1", "LumiViz extra: radial drift strength, "
                       "angle (0 = out, π/2 = swirl ↺, π = in), centre (y: 0 = bottom)") +
                refRow("weich", "in/out", "0..1", "LumiViz extra: per-frame softening") +
                refRow("x / y / rad / ang", "in", "0..1 / rad", "per_pixel only: vertex position (rect + polar)"));
            break;
        case 1:  // Custom waves
            title = QObject::tr("Milkdrop — custom wave (init / per_frame / per_point)");
            vars = table(
                milkIn +
                refRow("t1..t8", "in/out", "any", "wave-local memory (frozen after init, reset each frame)") +
                refRow("r / g / b / a", "in/out", "0..1", "wave colour (per_point may vary it)") +
                refRow("samples", "in/out", "2..512", "sample count (frame code may change it)") +
                refRow("sample", "in", "0..1", "per_point: position along the wave") +
                refRow("value1 / value2", "in", "-1..1", "per_point: left / right channel sample") +
                refRow("x / y", "out", "0..1", "per_point: point position"));
            break;
        case 2:  // Custom shapes
            title = QObject::tr("Milkdrop — custom shape (init / per_frame)");
            vars = table(
                milkIn +
                refRow("t1..t8", "in/out", "any", "shape-local memory (frozen after init, reset each frame)") +
                refRow("x / y / rad / ang", "in/out", "0..1 / rad", "shape placement") +
                refRow("sides", "in/out", "3..100", "polygon sides") +
                refRow("instance / num_inst", "in", "0..n-1 / 1..1024", "instance index / count") +
                refRow("r / g / b / a", "in/out", "0..1", "centre colour") +
                refRow("r2 / g2 / b2 / a2", "in/out", "0..1", "edge colour") +
                refRow("border_r / g / b / a", "in/out", "0..1", "border colour") +
                refRow("thickoutline / textured / additive", "in/out", "0/1", "shape flags") +
                refRow("tex_zoom / tex_ang", "in/out", ">0 / rad", "texture mapping (textured=1 samples the previous frame)"));
            break;
        case 4:  // Sprites (per-frame code)
            title = QObject::tr("Milkdrop — sprite code (per frame)");
            vars = table(
                refRow("time", "in", "s", "sprite-local time (scaled by SpriteSpeed)") +
                refRow("x / y", "in/out", "0..1", "sprite centre (y grows downward like the original)") +
                refRow("sx / sy", "in/out", "any", "scale (negative mirrors)") +
                refRow("rot", "in/out", "rad", "rotation") +
                refRow("flipx / flipy", "in/out", "0/1", "mirror flags") +
                refRow("repeatx / repeaty", "in/out", ">0", "texture repeat") +
                refRow("blendmode", "in/out", "0..4", "alpha / decal / additive / srccolor / colorkey") +
                refRow("r / g / b / a", "in/out", "0..1", "tint / opacity") +
                refRow("burn", "in/out", "0..1", "burn-in into the feedback buffer") +
                refRow("done", "out", "0/1", "1 removes the sprite"));
            break;
    }
    return QStringLiteral("<h2>%1</h2>%2%3%4%5")
        .arg(title, vars, milkNote, builtinsHtml(), highlightLegendHtml());
}

/// HLSL reference for the warp/comp editors (finding S42: was missing entirely).
/// Mirrors the GLSL preamble of the host = counterpart of include.fx — only what
/// exists there stays compatible with the original.
QString milkShaderReferenceHtml()
{
    auto table = [](const QString& rows) {
        return QObject::tr(
                   "<table cellspacing='0' cellpadding='4' "
                   "style='border-collapse:collapse'>"
                   "<tr><th align='left'>Name</th><th align='left'>Type</th>"
                   "<th align='left'>Meaning</th></tr>%1</table>")
            .arg(rows);
    };
    auto row = [](const char* n, const char* t, const char* m) {
        return QStringLiteral("<tr><td><code>%1</code></td><td>%2</td><td>%3</td></tr>")
            .arg(QLatin1String(n), trTable(t), trTable(m));
    };
    const QString io = table(
        row("ret", "float3 (out)", "the pixel colour you write (shader_body result)") +
        row("uv / uv_orig", "float2", "0..1 screen position (comp) / mesh UV (warp)") +
        row("rad / ang", "float", "polar position (aspect-corrected)") +
        row("hue_shader", "float3", "fShader colour-wash corners, bilinear (comp; white in warp)"));
    const QString consts = table(
        row("time, fps, frame, progress", "float", "clock inputs") +
        row("bass, mid, treb, vol (+_att)", "float", "band loudness (~1 baseline)") +
        row("q1..q32", "float", "per_frame q values (script contract)") +
        row("rand_preset / rand_frame", "float4", "random per load / per frame") +
        row("roam_cos/sin, slow_roam_cos/sin", "float4", "slow drifting values") +
        row("aspect", "float4", "aspect factors (x, y, 1/x, 1/y)") +
        row("texsize", "float4", "w, h, 1/w, 1/h") +
        row("texsize_noise_lq/_lq_lite/_mq/_hq", "float4", "noise texture sizes") +
        row("blur1_min..blur3_max", "float", "blur range values"));
    const QString samplers = table(
        row("sampler_main (+_fc/_pc/_fw/_pw)", "sampler2D", "current image (filter/wrap variants)") +
        row("sampler_blur1..3", "sampler2D", "blur pyramid (use GetBlur1..3 to un-bias)") +
        row("sampler_noise_lq / _lq_lite / _mq / _hq", "sampler2D", "procedural noise (exact AddNoiseTex port)") +
        row("sampler_XY", "sampler2D", "custom texture XY.jpg/png next to the preset or in textures/"));
    const QString fns = table(
        row("tex2D(s, uv)", "float3/4", "texture fetch") +
        row("GetMain(uv) / GetPixel(uv)", "float3", "current image") +
        row("GetBlur1..3(uv)", "float3", "blur pyramid, range-decompressed") +
        row("lum(c)", "float", "luminance (0.32/0.49/0.29 weights)"));
    return QObject::tr(
               "<h2>Milkdrop — HLSL shader_body</h2>"
               "<p>Write the <code>shader_body</code> content only (HLSL "
               "ps_2/3 style); it is transpiled to GLSL. Loops, arrays, "
               "tex3D/noise volumes and <code>#if</code> are stage C3 — "
               "presets using them fall back to the MD1 path.</p>"
               "<h3>In / Out</h3>%1<h3>Constants</h3>%2<h3>Samplers</h3>%3"
               "<h3>Functions</h3>%4")
        .arg(io, consts, samplers, fns);
}

/// Reference of the Shadertoy node (strand S): uniform set, audio texture layout,
/// buffer semantics, LumiViz extras — the ⓘ page of the GLSL editors.
QString shadertoyReferenceHtml()
{
    auto table = [](const QString& rows) {
        return QObject::tr(
                   "<table cellspacing='0' cellpadding='4' "
                   "style='border-collapse:collapse'>"
                   "<tr><th align='left'>Name</th><th align='left'>Type</th>"
                   "<th align='left'>Meaning</th></tr>%1</table>")
            .arg(rows);
    };
    auto row = [](const char* n, const char* t, const char* m) {
        return QStringLiteral("<tr><td><code>%1</code></td><td>%2</td><td>%3</td></tr>")
            .arg(QLatin1String(n), trTable(t), trTable(m));
    };
    const QString uniforms = table(
        row("iResolution", "vec3", "resolution in pixels (x, y, 1)") +
        row("iTime", "float", "seconds since start (deterministic sim clock)") +
        row("iTimeDelta", "float", "seconds since the last frame") +
        row("iFrame", "int", "frames since (re)compilation") +
        row("iFrameRate", "float", "current frame rate") +
        row("iMouse", "vec4", "always 0 (no mouse in the node)") +
        row("iDate", "vec4", "deterministic: (2026, 1, 1, sim seconds)") +
        row("iSampleRate", "float", "44100") +
        row("iChannel0..3", "sampler2D", "channel bindings as set in the combos (see below)") +
        row("iChannelResolution[4]", "vec3", "resolution per channel (audio: 512x2)") +
        row("iChannelTime[4]", "float", "always 0 (video inputs come later)"));
    const QString audio = table(
        row("texture(iChannelN, vec2(f, 0.25)).x", "float 0..1",
            "FFT spectrum: f 0..1 = low..high (row 0 of the 512x2 texture)") +
        row("texture(iChannelN, vec2(t, 0.75)).x", "float 0..1",
            "waveform: 0.5 = zero line (row 1); t = sample position") +
        row("bass, mid, treb", "float", "LumiViz extra: band loudness (~0..1)") +
        row("vol, beat", "float", "LumiViz extra: level · beat pulse (0/1)"));
    return QObject::tr(
               "<h2>Shadertoy — mainImage(out vec4, in vec2)</h2>"
               "<p>GLSL (ES 3.0 compatible). <code>fragCoord</code> = pixel from "
               "bottom left; <code>fragCoord / iResolution.xy</code> = 0..1 UV. "
               "The alpha value is ignored in the image pass (the node's blend "
               "control applies); in buffer passes it is kept (RGBA32F).</p>"
               "<h3>Uniforms</h3>%1"
               "<h3>Audio (512×2 texture on the selected channel)</h3>%2"
               "<h3>Buffer A–D (multipass)</h3>"
               "<p>Buffers are the node's own render targets (RGBA32F, "
               "chain resolution), rendered every frame BEFORE the image pass in "
               "the order A→D. A channel pointing at its OWN or a LATER "
               "buffer reads the image of the PREVIOUS frame (feedback: "
               "trails, simulations, histories); a channel pointing at an "
               "EARLIER buffer reads that buffer's fresh image of this frame. "
               "Buffers that do not exist deliver black. When publishing "
               "on Shadertoy this matches the buffer tabs exactly.</p>"
               "<p style='color:#888'>LumiViz extras (bass/mid/treb/vol/beat) "
               "do NOT run on shadertoy.com — for portable shaders use only the "
               "audio texture.</p>")
        .arg(uniforms, audio);
}

/// Reference of the GPU particle node (strand G2, S69): force() contract +
/// uniforms + note on determinism — the ⓘ page of the force field editor.
QString gpuParticlesReferenceHtml()
{
    auto table = [](const QString& rows) {
        return QObject::tr(
                   "<table cellspacing='0' cellpadding='4' "
                   "style='border-collapse:collapse'>"
                   "<tr><th align='left'>Name</th><th align='left'>Type</th>"
                   "<th align='left'>Meaning</th></tr>%1</table>")
            .arg(rows);
    };
    auto row = [](const char* n, const char* t, const char* m) {
        return QStringLiteral("<tr><td><code>%1</code></td><td>%2</td><td>%3</td></tr>")
            .arg(QLatin1String(n), trTable(t), trTable(m));
    };
    const QString uniforms = table(
        row("uResolution", "vec2", "chain resolution in pixels") +
        row("uTime", "float", "seconds since start (deterministic sim clock)") +
        row("uDelta", "float", "seconds since the last frame") +
        row("bass, mid, treb", "float", "band loudness (~0..1)") +
        row("vol", "float", "overall level") +
        row("beat", "float", "beat pulse (0/1)"));
    return QObject::tr(
               "<h2>GPU Particles — vec2 kraft(vec2 pos, vec2 vel, float alter)</h2>"
               "<p>RENDER module (draws onto the chain image): tens of thousands "
               "of particles via instancing — the modern answer to the "
               "searchlight class. The optional GLSL force field returns an "
               "ADDITIONAL acceleration in UV/s² (on top of gravity and drag); "
               "<code>pos</code>/<code>vel</code> in UV and UV/s respectively, "
               "<code>alter</code> (age) runs 0..1 over the lifetime. Empty = "
               "gravity/drag only.</p>"
               "<h3>Uniforms</h3>%1"
               "<h3>Life cycle</h3>"
               "<p>Age and respawn are HASH-based without memory: every "
               "particle has a fixed phase and lifetime (±spread); at the end "
               "of its cycle it starts fresh at the spawn point — with a new "
               "random direction from the hash of the cycle. With the sim clock "
               "the run is fully reproducible (no rand()).</p>"
               "<h3>Controls</h3>"
               "<p><b>Count</b> rebuilds the state (fresh start). "
               "<b>Direction/Fan</b>: 0° = right, 90° = up; fan 360° "
               "= radial. <b>Drag</b> brakes exponentially. The "
               "parameter scripts (Init/Frame/Beat) can compute all motion "
               "controls per frame (<code>spawnx</code>, "
               "<code>speed</code>, <code>dir</code>, …).</p>")
        .arg(uniforms);
}

/// Reference of the mesh warp node (strand G1, S69): warp() contract + uniforms —
/// the ⓘ page of the GLSL editor.
QString meshWarpReferenceHtml()
{
    auto table = [](const QString& rows) {
        return QObject::tr(
                   "<table cellspacing='0' cellpadding='4' "
                   "style='border-collapse:collapse'>"
                   "<tr><th align='left'>Name</th><th align='left'>Type</th>"
                   "<th align='left'>Meaning</th></tr>%1</table>")
            .arg(rows);
    };
    auto row = [](const char* n, const char* t, const char* m) {
        return QStringLiteral("<tr><td><code>%1</code></td><td>%2</td><td>%3</td></tr>")
            .arg(QLatin1String(n), trTable(t), trTable(m));
    };
    const QString uniforms = table(
        row("uResolution", "vec2", "chain resolution in pixels") +
        row("uTime", "float", "seconds since start (deterministic sim clock)") +
        row("uDelta", "float", "seconds since the last frame") +
        row("uFrame", "int", "frames since (re)compilation") +
        row("bass, mid, treb", "float", "band loudness (~0..1)") +
        row("vol", "float", "overall level") +
        row("beat", "float", "beat pulse (0/1)"));
    return QObject::tr(
               "<h2>Mesh Warp — vec2 warp(vec2 uv)</h2>"
               "<p>GLSL function that runs per GRID VERTEX in the vertex shader "
               "(the GPU answer to the Movement class — modern rule set). "
               "<code>uv</code> is the grid position 0..1; the return value is "
               "the SOURCE UV at which the current chain image is sampled "
               "(MilkDrop warp semantics: the grid stays, the source "
               "moves). Identity <code>return uv;</code> = passthrough.</p>"
               "<h3>Uniforms</h3>%1"
               "<h3>Controls</h3>"
               "<p><b>Grid X/Y</b>: resolution of the warp grid — between "
               "the vertices values are interpolated linearly; coarse grids make "
               "the warp angular (usable as a stylistic device). <b>Mix</b>: share "
               "of the warped image (1 = replace). <b>Wrap</b>: repeat source UVs "
               "outside 0..1 instead of clamping.</p>"
               "<p style='color:#888'>Without Clear/Decay in the chain the warp "
               "feeds back on its own previous image (feedback) — intended for trails, "
               "otherwise put a Clear/Fadeout node in front.</p>")
        .arg(uniforms);
}

/// Reference of the pixel filter node (style filter strand, S70): filter() contract
/// + uniforms — the ⓘ page of the GLSL editor.
QString pixelFilterReferenceHtml()
{
    auto table = [](const QString& rows) {
        return QObject::tr(
                   "<table cellspacing='0' cellpadding='4' "
                   "style='border-collapse:collapse'>"
                   "<tr><th align='left'>Name</th><th align='left'>Type</th>"
                   "<th align='left'>Meaning</th></tr>%1</table>")
            .arg(rows);
    };
    auto row = [](const char* n, const char* t, const char* m) {
        return QStringLiteral("<tr><td><code>%1</code></td><td>%2</td><td>%3</td></tr>")
            .arg(QLatin1String(n), trTable(t), trTable(m));
    };
    const QString uniforms = table(
        row("uTex", "sampler2D", "the current chain image (for neighbour sampling)") +
        row("uResolution", "vec2", "chain resolution in pixels") +
        row("uTime", "float", "seconds since start (deterministic sim clock)") +
        row("uDelta", "float", "seconds since the last frame") +
        row("uFrame", "int", "frames since (re)compilation") +
        row("bass, mid, treb", "float", "band loudness (~0..1)") +
        row("vol", "float", "overall level") +
        row("beat", "float", "beat pulse (0/1)"));
    return QObject::tr(
               "<h2>Pixel Filter — vec4 farbe(vec2 uv, vec4 src)</h2>"
               "<p>GLSL function that runs per PIXEL in the fragment shader — the "
               "scriptable style filter module (comic, posterize, halftone, "
               "CRT/VHS, Kuwahara …). <code>uv</code> is the pixel position "
               "0..1, <code>src</code> the source pixel; neighbours are fetched with "
               "<code>texture(uTex, uv + …)</code> (edge strokes!). Identity "
               "<code>return src;</code> = passthrough. The filter acts on "
               "the WHOLE chain image below it — video, camera, scopes, "
               "MilkDrop alike. (<code>filter</code> itself is a reserved "
               "word in GLSL — hence <code>farbe</code>, German for colour.)</p>"
               "<h3>Uniforms</h3>%1"
               "<h3>Controls</h3>"
               "<p><b>Mix</b>: share of the filtered image (1 = replace); "
               "audio-reactive too via the parameter script <code>mixamount</code>."
               "</p>"
               "<p style='color:#888'>One node = ONE pass. Stack several filters "
               "as several nodes in the chain (reorderable); "
               "true multipass looks (blur pyramids etc.) run through the "
               "Shadertoy node with Buffer A–D.</p>")
        .arg(uniforms);
}

/// Reference of the ISF filter node (S83). Previously both ISF editors showed the
/// pixel filter page — with `uTex` and `color()`, which do not exist in ISF.
QString isfReferenceHtml()
{
    auto table = [](const QString& rows) {
        return QObject::tr(
                   "<table cellspacing='0' cellpadding='4' "
                   "style='border-collapse:collapse'>"
                   "<tr><th align='left'>Name</th><th align='left'>Type</th>"
                   "<th align='left'>Meaning</th></tr>%1</table>")
            .arg(rows);
    };
    auto row = [](const char* n, const char* t, const char* m) {
        return QStringLiteral("<tr><td><code>%1</code></td><td>%2</td><td>%3</td></tr>")
            .arg(QString::fromUtf8(n), trTable(t), trTable(m));
    };
    const QString language = table(
        row("RENDERSIZE", "vec2", "size of the target in pixels") +
        row("TIME, TIMEDELTA", "float", "seconds since start / since the last frame") +
        row("FRAMEINDEX", "int", "frames since (re)compilation") +
        row("PASSINDEX", "int", "number of the pass (multipass)") +
        row("isf_FragNormCoord", "vec2", "pixel position 0..1") +
        row("IMG_THIS_PIXEL(img)", "vec4", "image input at this position") +
        row("IMG_NORM_PIXEL(img, uv)", "vec4", "image input at uv (0..1)") +
        row("IMG_PIXEL(img, px)", "vec4", "image input at pixel coordinate") +
        row("IMG_SIZE(img)", "vec2", "size of an image input"));
    const QString extras = table(
        row("getosc(band, breite, kanal) / getspec(…)", "float", "LumiViz: waveform / spectrum as in AVS (band 0..1; breite = width, kanal = channel)") +
        row("bass, mid, treb, vol, beat", "float", "LumiViz: band level · beat pulse"));
    return QObject::tr(
               "<h2>ISF Filter — void main()</h2>"
               "<p>Interactive Shader Format: the code runs unchanged. "
               "Image inputs and controls are declared in the JSON header of the <code>.fs</code> and "
               "reach the node via <b>Import ISF file…</b> — the code "
               "here uses them by their name (<code>inputImage</code> …). A "
               "fresh node has no image input.</p>"
               "<h3>ISF language</h3>%1<h3>LumiViz extras</h3>%2"
               "<h3>Vertex (.vs)</h3>"
               "<p>Optional. <code>isf_vertShaderInit()</code> sets position and "
               "coordinate; after that the shader may precompute its own varyings "
               "(neighbour coordinates). Empty = default.</p>")
        .arg(language, extras);
}

} // namespace

QStringList ChainTreeWidget::mimeTypes() const
{
    QStringList types = QTreeWidget::mimeTypes();
    types << QString::fromUtf8(lumi::ui::kPaletteMime) << QStringLiteral("text/uri-list");
    return types;
}

namespace {
/// Path of the LAST Milkdrop node in tree order (deep ones first), empty =
/// none. Target of a Milkdrop element dropped onto the empty area (S80).
QList<int> lastMilkdropPath(const ChainNode& node, const QList<int>& filePath = {})
{
    QList<int> matches;
    if (!filePath.isEmpty() && std::holds_alternative<MilkdropNodeParams>(node.params))
        matches = filePath;
    for (size_t i = 0; i < node.children.size(); ++i)
    {
        const QList<int> kind =
            lastMilkdropPath(node.children[i], filePath + QList<int>{static_cast<int>(i)});
        if (!kind.isEmpty()) matches = kind;
    }
    return matches;
}

/// Own rows, a palette entry or preset files (S84) — otherwise
/// (rows of foreign trees, other files) the chain tree accepts nothing.
bool chainAccepts(const QDropEvent* event, const QObject* self)
{
    return event->source() == self ||
           event->mimeData()->hasFormat(QString::fromUtf8(lumi::ui::kPaletteMime)) ||
           !lumi::ui::presetFiles(event->mimeData()).isEmpty();
}
}  // namespace

void ChainTreeWidget::dragEnterEvent(QDragEnterEvent* event)
{
    if (!chainAccepts(event, this)) { event->ignore(); return; }
    QTreeWidget::dragEnterEvent(event);
}

void ChainTreeWidget::dragMoveEvent(QDragMoveEvent* event)
{
    if (!chainAccepts(event, this)) { event->ignore(); return; }
    QTreeWidget::dragMoveEvent(event);  // sets the insertion indicator
    // From the palette it is always a copy, own rows are always moved.
    if (event->isAccepted())
        event->setDropAction(event->source() == this ? Qt::MoveAction : Qt::CopyAction);
}

void ChainTreeWidget::dropEvent(QDropEvent* event)
{
    if (!chainAccepts(event, this)) { event->ignore(); return; }
    QTreeWidgetItem* target = itemAt(event->position().toPoint());
    ChainDrop where = ChainDrop::Viewport;
    switch (dropIndicatorPosition())  // protected enum: only readable in-subclass
    {
        case QAbstractItemView::OnItem:     where = ChainDrop::OnItem; break;
        case QAbstractItemView::AboveItem:  where = ChainDrop::Above;  break;
        case QAbstractItemView::BelowItem:  where = ChainDrop::Below;  break;
        case QAbstractItemView::OnViewport: where = ChainDrop::Viewport; break;
    }
    const QString paletteMime = QString::fromUtf8(lumi::ui::kPaletteMime);
    if (event->mimeData()->hasFormat(paletteMime))
    {
        bool ok = false;
        const int index = event->mimeData()->data(paletteMime).toInt(&ok);
        if (ok && onPaletteDrop) onPaletteDrop(index, target, where);
    }
    else if (event->source() != this)
    {
        const QStringList files = lumi::ui::presetFiles(event->mimeData());
        if (!files.isEmpty() && onFileDrop) onFileDrop(files, target, where);
    }
    else
    {
        QTreeWidgetItem* src = currentItem();  // single-selection: dragged == current
        if (onDrop && src != nullptr) onDrop(src, target, where);
    }
    // Consume without calling the base: the chain owns ordering and the tree is
    // rebuilt from it, so the view must not move items on its own. IgnoreAction
    // (not MoveAction) stops QAbstractItemView::startDrag from also deleting the
    // source rows after our rebuild already replaced every item.
    event->setDropAction(Qt::IgnoreAction);
    event->accept();
}

void ChainTreeWidget::configureDragDrop()
{
    setSelectionMode(QAbstractItemView::ExtendedSelection);  // Shift/Ctrl multi
    setDragEnabled(true);
    setAcceptDrops(true);
    setDropIndicatorShown(true);
    // DragDrop instead of InternalMove (S79): only then does the tree also accept entries
    // from the palette window. Own rows are still moved
    // (dropEvent), never copied.
    setDragDropMode(QAbstractItemView::DragDrop);
    setDefaultDropAction(Qt::MoveAction);
}

void ChainTreeWidget::keyPressEvent(QKeyEvent* event)
{
    if ((event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) &&
        onDeleteKey)
    {
        onDeleteKey();
        event->accept();
        return;
    }
    QTreeWidget::keyPressEvent(event);
}

void ChainTreeWidget::setColumnMinimums(const QList<int>& minimums)
{
    m_columnMinimums = minimums;
    // fitColumns stretches the last column itself — stretchLastSection would
    // compress it down to minimumSectionSize and undercut the minimum width.
    header()->setStretchLastSection(false);
    connect(header(), &QHeaderView::sectionResized, this,
            [this](int, int, int) { fitColumns(); });
    fitColumns();
}

void ChainTreeWidget::resizeEvent(QResizeEvent* event)
{
    QTreeWidget::resizeEvent(event);
    fitColumns();
}

void ChainTreeWidget::fitColumns()
{
    const int count = std::min(static_cast<int>(m_columnMinimums.size()), columnCount());
    if (m_fitting || count == 0) return;
    m_fitting = true;
    QHeaderView* h = header();
    const int last = count - 1;
    int occupied = 0;
    for (int c = 0; c < last; ++c)
    {
        if (h->sectionSize(c) < m_columnMinimums[c])
            h->resizeSection(c, m_columnMinimums[c]);
        occupied += h->sectionSize(c);
    }
    // The last column fills the rest; if that is not enough for its minimum,
    // the tree gets wider than its viewport — then it scrolls (scroll bar of its own).
    const int rest = viewport()->width() - occupied;
    const int targetCombo = std::max(m_columnMinimums[last], rest);
    if (h->sectionSize(last) != targetCombo) h->resizeSection(last, targetCombo);
    m_fitting = false;
}

MultiEffectPanel::MultiEffectPanel(ServiceContainer& services, QWidget* parent)
    : PanelBase(services, "multieffect_chain", tr("Effect Chain"), parent)
{
    setupUI();
    connectToActiveVisualizer();
}

MultiEffectPanel::MultiEffectPanel(ServiceContainer& services, KaraokeLyrics, QWidget* parent)
    : PanelBase(services, "karaoke_lyrics_editor", tr("Karaoke Lyrics"), parent)
{
    m_treeKind = Tree::Karaoke;
    m_fixedPath = {0};  // child 0 of the layer = its lyrics node
    setupUI();
    // No tree, no toolbar: the shape of the layer is fixed
    for (QWidget* w : {static_cast<QWidget*>(m_addButton), static_cast<QWidget*>(m_removeButton),
                       static_cast<QWidget*>(m_cloneButton), static_cast<QWidget*>(m_upButton),
                       static_cast<QWidget*>(m_downButton), static_cast<QWidget*>(m_tree)})
        w->hide();
    m_hint->setText(tr("The karaoke layer works with the \"Multi Effect\" visualizer."));
    setUpKaraokeSaving();
    connectToActiveVisualizer();
}

MultiEffectPanel::MultiEffectPanel(ServiceContainer& services, KaraokeTrail, QWidget* parent)
    : PanelBase(services, "karaoke_trail_editor", tr("Karaoke Trail"), parent)
{
    m_treeKind = Tree::KaraokeTrail;
    setupUI();
    m_hint->setText(tr("The karaoke layer works with the \"Multi Effect\" visualizer."));
    m_addButton->setToolTip(tr("Open the palette of modules allowed in the trail "
                               "(they transform or colour the trail image)"));
    setUpKaraokeSaving();
    connectToActiveVisualizer();
}

void MultiEffectPanel::setUpKaraokeSaving()
{
    // Collect edits and write them to the store shortly afterwards — not under the
    // render mutex and not at every slider step
    m_karaokeSaveTimer = new QTimer(this);
    m_karaokeSaveTimer->setSingleShot(true);
    m_karaokeSaveTimer->setInterval(300);
    connect(m_karaokeSaveTimer, &QTimer::timeout, this, &MultiEffectPanel::saveKaraokeNow);
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        if (m_karaokeSaveTimer->isActive()) saveKaraokeNow();
    });
}

bool MultiEffectPanel::chainShowsLyrics()
{
    if (m_host == nullptr || m_mutex == nullptr) return false;
    QMutexLocker lock(m_mutex);
    return m_host->chainShowsLyrics();
}

void MultiEffectPanel::rereadTree()
{
    m_presetMarkers.clear();
    rebuildTree();
    clearPropertyEditor();
    showFixedNode();
}

bool MultiEffectPanel::rootOn()
{
    if (m_host == nullptr || m_mutex == nullptr) return false;
    QMutexLocker lock(m_mutex);
    return rootNode().enabled;
}

void MultiEffectPanel::setRootOn(bool on)
{
    if (m_host == nullptr || m_mutex == nullptr) return;
    QMutexLocker lock(m_mutex);
    rootNode().enabled = on;
    recompile();
}

bool MultiEffectPanel::isFixedTrail(const QList<int>& path)
{
    if (m_treeKind != Tree::KaraokeTrail || path.size() != 1) return false;
    const ChainNode* n = nodeAtPath(path);
    return n != nullptr && std::holds_alternative<LyricsTrailParams>(n->params);
}

void MultiEffectPanel::arrangeKaraokeTrail()
{
    if (m_treeKind != Tree::KaraokeTrail || m_host == nullptr) return;
    auto& children = rootNode().children;
    // the (last) Lyrics Trail of the top level moves to the end
    for (std::size_t i = children.size(); i-- > 0;)
    {
        if (!std::holds_alternative<LyricsTrailParams>(children[i].params)) continue;
        std::rotate(children.begin() + static_cast<std::ptrdiff_t>(i),
                    children.begin() + static_cast<std::ptrdiff_t>(i) + 1, children.end());
        break;
    }
}

void MultiEffectPanel::showFixedNode()
{
    if (m_fixedPath.isEmpty() || m_host == nullptr) return;
    selectByPath(m_fixedPath);  // triggers building the editor
}

void MultiEffectPanel::saveKaraokeNow()
{
    if (m_karaokeSaveTimer != nullptr) m_karaokeSaveTimer->stop();
    const QString file = MultiEffectVisualizer::karaokeStore();
    if (!file.isEmpty()) (void)saveKaraoke(file);
}

bool MultiEffectPanel::saveKaraoke(const QString& file)
{
    if (m_host == nullptr || m_mutex == nullptr) return false;
    ChainNode copy;
    {
        QMutexLocker lock(m_mutex);
        copy = m_host->karaokeChain();
    }
    QDir().mkpath(QFileInfo(file).absolutePath());
    return saveChainToFile(copy, file);  // outside the render mutex
}

bool MultiEffectPanel::loadKaraoke(const QString& file, QStringList* report)
{
    if (m_host == nullptr || m_mutex == nullptr) return false;
    {
        QMutexLocker lock(m_mutex);
        if (!m_host->loadKaraokeFile(file, report)) return false;
    }
    m_presetMarkers.clear();
    rebuildTree();
    clearPropertyEditor();
    showFixedNode();
    saveKaraokeNow();
    return true;
}

void MultiEffectPanel::karaokeDefaults()
{
    if (m_host == nullptr || m_mutex == nullptr) return;
    {
        QMutexLocker lock(m_mutex);
        m_host->setKaraokeDefaults();
    }
    m_presetMarkers.clear();
    rebuildTree();
    clearPropertyEditor();
    showFixedNode();
    saveKaraokeNow();
}

void MultiEffectPanel::setupUI()
{
    // Outer scroll area (S78, requirement Patrik): the fields shrink with the
    // dock down to kFieldMinWidth; if the dock gets even narrower, the
    // whole content scrolls sideways — from the labels to the fields. The dock
    // itself goes down to kFieldMinWidth. Tree and editor each scroll vertically
    // by themselves, hence only horizontally here.
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* outerScroll = new QScrollArea(this);
    outerScroll->setFrameShape(QFrame::NoFrame);
    outerScroll->setWidgetResizable(true);
    outerScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    outerScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    auto* content = new QWidget();
    outerScroll->setWidget(content);
    outer->addWidget(outerScroll);
    // The minimum width of the panel (one field + margins) is set by
    // updateMinimumWidth as soon as the frame dimensions are known.

    auto* root = new QVBoxLayout(content);
    // Margin to the panel: tree, toolbar and editor keep at least kPanelMargin
    // distance — no outer margin anywhere else.
    root->setContentsMargins(kPanelMargin, kPanelMargin, kPanelMargin, kPanelMargin);

    m_hint = new QLabel(tr("Select the \"Multi Effect\" visualizer to edit its chain."),
                        this);
    m_hint->setWordWrap(true);
    root->addWidget(m_hint);

    // Preset row (S89, task Patrik): running preset, favorites, recently
    // used, Load…/Save/Save As… — the same paths as menu File and Effect
    // Browser (the window asks the confirmation about unsaved changes).
    if (m_treeKind == Tree::Chain)
    {
        using lumi::ui::PresetLists;
        m_presetRow = new lumi::ui::PresetRow(lumi::ui::PresetKind::Chain, this);
        m_presetRow->setRunning(PresetLists::runningChainPreset());
        // S93 (request Patrik): start a new preset quickly — the same path
        // as File → New Effect Chain, including the confirmation of the window
        m_presetRow->setNewEntry(tr("+ New empty effect chain"));
        connect(m_presetRow, &lumi::ui::PresetRow::fresh, this, [this] {
            if (IEventBus* bus = eventBus()) bus->publish(NewEffectChainEvent{});
        });
        root->addWidget(m_presetRow);
        connect(m_presetRow, &lumi::ui::PresetRow::loadFile, this, [this](const QString& filePath) {
            IEventBus* bus = eventBus();
            if (bus == nullptr) return;
            switch (lumi::ui::presetFileKind(filePath))
            {
                case lumi::ui::PresetFileKind::Avs:
                    bus->publish(ImportAvsPresetEvent{filePath.toStdString()});
                    break;
                case lumi::ui::PresetFileKind::Milk:
                    bus->publish(ImportMilkPresetEvent{filePath.toStdString()});
                    break;
                case lumi::ui::PresetFileKind::Chain:
                    bus->publish(LoadEffectChainEvent{filePath.toStdString()});
                    break;
            }
        });
        connect(m_presetRow, &lumi::ui::PresetRow::loadDialog, this, [this] {
            // S91: the row lists every preset (Favorites, Recent) — the
            // dialog therefore offers .avs and .milk too
            IEventBus* bus = eventBus();
            if (bus == nullptr) return;
            LoadEffectChainEvent ev;
            ev.anyPreset = true;
            bus->publish(ev);
        });
        connect(m_presetRow, &lumi::ui::PresetRow::savePreset, this, [this](bool saveAs) {
            if (IEventBus* bus = eventBus()) bus->publish(SaveEffectChainEvent{saveAs});
        });
        connect(m_presetRow, &lumi::ui::PresetRow::listsChanged, this, [this] {
            if (IEventBus* bus = eventBus()) bus->publish(PresetListsChangedEvent{});
        });
        // the star after the name: twice per second, only while the panel is visible
        auto* bar = new QTimer(this);
        bar->setInterval(500);
        connect(bar, &QTimer::timeout, this, [this] {
            if (!isVisible() || m_host == nullptr || m_mutex == nullptr) return;
            bool changed = false;
            {
                QMutexLocker lock(m_mutex);
                changed = m_host->chainProbablyChanged();
            }
            m_presetRow->setChanged(changed);
        });
        bar->start();
    }

    // Toolbar: palette (+) / remove / clone / up / down. Since S79 the Add combo
    // is a window of its own (EffectPaletteWindow).
    auto* toolbar = new QHBoxLayout();

    auto makeButton = [this](const QString& text, const QString& tip) {
        auto* b = new QToolButton(this);
        b->setText(text);
        b->setToolTip(tip);
        return b;
    };
    m_addButton = makeButton("+", tr("Open the effect palette (search, filter, add or "
                                     "drag effects into the chain)"));
    m_removeButton = makeButton("-", tr("Remove selected"));
    m_cloneButton = makeButton(QString::fromUtf8("⧉"), tr("Clone selected (with its subtree)"));
    m_upButton = makeButton(QString::fromUtf8("↑"),
                            tr("Move up (at the top edge: out of the list, "
                               "placed before it)"));
    m_downButton = makeButton(QString::fromUtf8("↓"),
                              tr("Move down (at the bottom edge: out of the "
                                 "list, placed after it)"));
    toolbar->addWidget(m_addButton);
    toolbar->addWidget(m_removeButton);
    toolbar->addWidget(m_cloneButton);
    toolbar->addWidget(m_upButton);
    toolbar->addWidget(m_downButton);
    toolbar->addStretch();
    root->addLayout(toolbar);

    m_tree = new ChainTreeWidget(this);
    m_tree->setHeaderLabels({tr("Name"), QString(), tr("Type"), tr("Description")});
    m_tree->setColumnCount(4);
    m_tree->setColumnWidth(0, 160);
    m_tree->setColumnWidth(1, 30);  // narrow eye toggle column (col 1)
    m_tree->setColumnWidth(2, 110);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::Fixed);
    // Decision 2a (S78): minimum widths per column; if there is not enough room,
    // the tree scrolls with its own scroll bar, the panel stays as it is.
    m_tree->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_tree->setColumnMinimums({kTreeNameMin, 30, kTreeTypeMin, kTreeDescriptionMin});
    // Column 0 (Name) is the tree column: show the expand decoration + a clear
    // per-level indent so nested Effect Lists read as nested across levels.
    m_tree->setRootIsDecorated(true);
    m_tree->setIndentation(18);
    m_tree->setEditTriggers(QAbstractItemView::DoubleClicked |
                            QAbstractItemView::EditKeyPressed);
    // Drag & drop re-parents/reorders effects (into / out of groups). We handle
    // the drop ourselves (onDrop) and rebuild from the model.
    m_tree->configureDragDrop();
    // S92: context menu — trail presets into the chain and out of it. Only in the
    // tree of the chain; the layer has its own row in the karaoke panel.
    if (m_treeKind == Tree::Chain)
    {
        m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(m_tree, &QWidget::customContextMenuRequested, this, [this](const QPoint& p) {
            if (m_host == nullptr) return;
            QList<int> path;
            if (QTreeWidgetItem* item = m_tree->itemAt(p))
            {
                m_tree->setCurrentItem(item);
                path = pathFromVariant(item->data(0, Qt::UserRole));
            }
            QMenu menu(this);
            fillChainMenu(menu, path);
            if (!menu.isEmpty()) lumi::ui::showMenu(menu, m_tree->viewport()->mapToGlobal(p));
        });
    }
    m_tree->onDrop = [this](QTreeWidgetItem* s, QTreeWidgetItem* t, ChainDrop w) {
        onDropRequested(s, t, w);
    };
    m_tree->onPaletteDrop = [this](int idx, QTreeWidgetItem* t, ChainDrop w) {
        onPaletteDrop(idx, t, w);
    };
    m_tree->onFileDrop = [this](const QStringList& files, QTreeWidgetItem* t, ChainDrop w) {
        onPresetFileDrop(files, t, w);
    };
    m_tree->onDeleteKey = [this] { onRemove(); };

    m_propScroll = new QScrollArea(this);
    m_propScroll->setWidgetResizable(true);
    // Never sideways here: the page follows the viewport width, and
    // updateMinimumWidth keeps the viewport at least as wide as the
    // page. The outer scroll area scrolls sideways — ONE scroll bar for the panel.
    m_propScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_propContainer = new QWidget();
    m_propLayout = new QVBoxLayout(m_propContainer);
    m_propLayout->setContentsMargins(kPageInnerMargin, kPageInnerMargin,
                                     kPageInnerMargin, kPageInnerMargin);
    m_propLayout->setAlignment(Qt::AlignTop);
    m_propScroll->setWidget(m_propContainer);

    // Division tree/property editor adjustable (S66, request Patrik):
    // vertical splitter instead of fixed 50:50 stretches; the position is
    // remembered in QSettings and restored at the next build-up.
    auto* split = new QSplitter(Qt::Vertical, this);
    split->setChildrenCollapsible(false);
    split->addWidget(m_tree);
    split->addWidget(m_propScroll);
    split->setStretchFactor(0, 1);
    split->setStretchFactor(1, 1);
    // The tabs of the karaoke panel remember their position separately from the chain
    const QString splitKey = m_treeKind == Tree::Chain ? QStringLiteral("multieffect/chainSplitter")
                                                   : QStringLiteral("karaoke/trailSplitter");
    {
        const QByteArray state = QSettings().value(splitKey).toByteArray();
        if (!state.isEmpty()) split->restoreState(state);
    }
    connect(split, &QSplitter::splitterMoved, this, [split, splitKey]() {
        QSettings().setValue(splitKey, split->saveState());
    });
    root->addWidget(split, 1);

    // Narrowest dock position = kPanelMinContent including margins (requirement Patrik
    // S78: about twice the field width — room for label + field); what is
    // wider is reached by scrolling sideways. Set it NOW, not
    // queued: Qt-ADS reads the minimum when inserting into the dock and does not
    // notice later changes (Sichttest S78: otherwise dock down to 0 px).
    setMinimumWidth(kPanelMinContent + editorFrame() + 2 * kPanelMargin);

    // No fixed content width any more (until S77: 420 at the panel). The width below which
    // sideways scrolling starts results from toolbar and editor page (S78).
    updateMinimumWidth();

    connect(m_addButton, &QToolButton::clicked, this, &MultiEffectPanel::openPalette);
    connect(m_removeButton, &QToolButton::clicked, this, &MultiEffectPanel::onRemove);
    connect(m_cloneButton, &QToolButton::clicked, this, &MultiEffectPanel::onClone);
    connect(m_upButton, &QToolButton::clicked, this, [this] { onMove(-1); });
    connect(m_downButton, &QToolButton::clicked, this, [this] { onMove(1); });
    connect(m_tree, &QTreeWidget::itemChanged, this, &MultiEffectPanel::onItemChanged);
    connect(m_tree, &QTreeWidget::itemSelectionChanged, this,
            &MultiEffectPanel::onSelectionChanged);
}

void MultiEffectPanel::connectToActiveVisualizer()
{
    // Find the current visualizer through the widget hierarchy (like ConfigPanel).
    if (auto* window = this->window())
    {
        if (auto* viz = window->findChild<VisualizerWidget*>())
        {
            setHost(dynamic_cast<MultiEffectVisualizer*>(viz->visualizer()),
                    &viz->renderMutex());
        }
    }
    if (auto* bus = eventBus())
    {
        m_eventSubscriptions.push_back(bus->subscribeScoped<VisualizerChangedEvent>(
            [this](const VisualizerChangedEvent& e) {
                // Composer seam N16: the karaoke layer belongs to the app. Where
                // the Composer attaches Effect Chain (to a clip, to nothing)
                // does not concern its editors — they stay where they are.
                if (m_treeKind != Tree::Chain && lumi::composer::isReportingBinding()) return;
                setHost(dynamic_cast<MultiEffectVisualizer*>(
                            static_cast<IVisualizer*>(e.visualizerPtr)),
                        e.renderMutex);
            }));
        // S169: our visualizer is dying (its window was closed) — let go, otherwise
        // the live display of a field reads from a dead host
        m_eventSubscriptions.push_back(bus->subscribeScoped<VisualizerGoneEvent>([this](const VisualizerGoneEvent& e) {
            if (m_mutex != nullptr && e.renderMutex == m_mutex) setHost(nullptr, nullptr);
        }));
        if (m_presetRow != nullptr)  // S89: preset row of the chain
        {
            m_eventSubscriptions.push_back(bus->subscribeScoped<CurrentPresetChangedEvent>(
                [this](const CurrentPresetChangedEvent& e) {
                    m_presetRow->setChanged(false);
                    m_presetRow->setRunning(QString::fromStdString(e.path));
                }));
            m_eventSubscriptions.push_back(bus->subscribeScoped<PresetListsChangedEvent>(
                [this](const PresetListsChangedEvent&) { m_presetRow->refresh(); }));
        }
        // The chain was replaced externally (AVS import / preset load) — rebuild.
        m_eventSubscriptions.push_back(bus->subscribeScoped<EffectChainChangedEvent>(
            [this](const EffectChainChangedEvent&) {
                m_cameraDialogShown = false;  // a new chain may ask anew (S70)
                // the karaoke layer does not change through a chain change
                if (m_treeKind != Tree::Chain) return;
                rebuildTree();
                clearPropertyEditor();
            }));
    }
}

void MultiEffectPanel::setHost(MultiEffectVisualizer* host, QMutex* mutex)
{
    m_host = host;
    m_mutex = mutex;
    m_cameraDialogShown = false;  // new host = new chain, ask anew (S70)
    const bool active = m_host != nullptr;
    m_hint->setVisible(!active);
    m_tree->setEnabled(active);
    // "+" stays usable: the palette can be browsed even without a chain,
    // only the inserting waits for the visualizer.
    m_active = active;
    if (m_palette != nullptr) m_palette->setInsertEnabled(active);
    m_removeButton->setEnabled(active);
    m_cloneButton->setEnabled(active);
    m_upButton->setEnabled(active);
    m_downButton->setEnabled(active);
    rebuildTree();
    clearPropertyEditor();
    showFixedNode();
}

// =============================================================================
// Tree <-> chain
// =============================================================================

namespace
{
/// Expansion key of a tree item (S82): the nodeId of the node (stable across
/// recompiling, unlike the path) or, for Milkdrop sections,
/// parent key + section. Empty = not an item that can be remembered.
QString expansionKey(const QTreeWidgetItem* item)
{
    const QVariant id = item->data(0, kNodeIdRole);
    if (id.isValid()) return QStringLiteral("n%1").arg(id.toULongLong());
    if (item->parent() == nullptr) return QString();
    const QString parent = expansionKey(item->parent());
    if (parent.isEmpty()) return QString();
    return parent + QStringLiteral("/") + item->text(0);
}

void collectCollapsed(const QTreeWidgetItem* item, QSet<QString>& collapsed)
{
    if (item->childCount() > 0 && !item->isExpanded())
    {
        const QString k = expansionKey(item);
        if (!k.isEmpty()) collapsed.insert(k);
    }
    for (int i = 0; i < item->childCount(); ++i) collectCollapsed(item->child(i), collapsed);
}

void applyCollapsed(QTreeWidgetItem* item, const QSet<QString>& collapsed)
{
    if (item->childCount() > 0 && collapsed.contains(expansionKey(item)))
        item->setExpanded(false);
    for (int i = 0; i < item->childCount(); ++i) applyCollapsed(item->child(i), collapsed);
}
}  // namespace

void MultiEffectPanel::rebuildTree(bool keepExpansionState)
{
    // Preserve collapsed containers across the rebuild (finding Patrik S82:
    // "Switch to this group" expanded the whole chain again). New
    // nodes and a freshly loaded chain still come expanded.
    QSet<QString> collapsed;
    if (keepExpansionState)
    {
        for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
            collectCollapsed(m_tree->topLevelItem(i), collapsed);
    }

    m_updating = true;
    m_tree->clear();
    if (m_host != nullptr && m_mutex != nullptr)
    {
        QMutexLocker lock(m_mutex);
        const ChainNode& root = rootNode();
        for (int i = 0; i < static_cast<int>(root.children.size()); ++i)
        {
            addTreeItem(nullptr, root.children[i], {i});
        }
    }
    m_tree->expandAll();
    if (!collapsed.isEmpty())
    {
        for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
            applyCollapsed(m_tree->topLevelItem(i), collapsed);
    }
    m_updating = false;
    // Camera permission dialog queued AFTER the build-up (no modal dialog in the middle
    // of the tree rebuild) — asks only if the chain contains a camera source.
    QMetaObject::invokeMethod(
        this, [this] { checkCameraPermission(); }, Qt::QueuedConnection);
}

namespace
{
/// Does the chain (recursively) contain a camera source with a selected device?
bool chainHasCameraSource(const ChainNode& node)
{
    if (const auto* p = std::get_if<VideoSourceParams>(&node.params))
    {
        if (node.enabled && p->source == 1 && !p->cameraId.empty()) return true;
    }
    for (const ChainNode& child : node.children)
    {
        if (chainHasCameraSource(child)) return true;
    }
    return false;
}
}  // namespace

void MultiEffectPanel::checkCameraPermission()
{
    auto& feed = lumi::services::LiveVideoFeed::instance();
    if (m_host == nullptr || m_mutex == nullptr) return;
    if (feed.cameraAllowed() || m_cameraDialogShown) return;
    bool hasCamera = false;
    {
        QMutexLocker lock(m_mutex);
        hasCamera = chainHasCameraSource(rootNode());
    }
    if (!hasCamera) return;
    m_cameraDialogShown = true;  // ask only once per loaded chain
    // ONLY fullscreen exception (decision Patrik S70): the dialog appears
    // above fullscreen too — the parent is the ACTIVE window (the panel may
    // be hidden there) and the dialog is always on top.
    QWidget* parent = QApplication::activeWindow() != nullptr
                          ? QApplication::activeWindow()
                          : static_cast<QWidget*>(this);
    QMessageBox prompt(QMessageBox::Question, tr("Camera source in preset"),
                      tr("This preset contains a camera source. Cameras "
                         "never start automatically — allow it for this app run "
                         "now?\n\n(Windows may then ask for camera "
                         "permission. Without permission the "
                         "video node stays black.)"),
                      QMessageBox::Yes | QMessageBox::No, parent);
    prompt.setWindowFlag(Qt::WindowStaysOnTopHint, true);
    if (prompt.exec() == QMessageBox::Yes) feed.allowCamera();
}

void MultiEffectPanel::addTreeItem(QTreeWidgetItem* parentItem, const ChainNode& node,
                                   QList<int> path)
{
    auto* item = new QTreeWidgetItem();
    // Column 0 = name (the tree column: gets the expand arrow + per-level indent,
    // so nesting stays visible); 1 = eye toggle (widget); 2 = type; 3 = desc.
    item->setText(0, QString::fromStdString(
                         node.displayName.empty() ? effectTypeName(node.params)
                                                  : node.displayName));
    item->setText(2, QString::fromStdString(effectTypeName(node.params)));
    // Origin icon on the type column (AVS / MilkDrop / LumiViz).
    if (!lumi::ui::presetIconDir().isEmpty())
    {
        const Origin origin = originForParams(node.params);
        item->setIcon(2, originIcon(origin));
        item->setToolTip(2, originToolTip(origin));
        // S92 (idea Patrik): an Effect List with a Lyrics Trail in it is
        // a trail list — it carries the icon of the trail presets
        if (lumi::multieffect::trailpresets::isTrailList(node))
        {
            item->setIcon(2, lumi::ui::presetTypeIcon(lumi::ui::PresetIconKind::Trail));
            item->setToolTip(2, tr("Trail list: an Effect List with a Lyrics Trail in it. "
                                   "Right-click to save it as a trail preset for the karaoke "
                                   "layer."));
        }
    }
    item->setText(3, QString::fromStdString(node.description));
    item->setFlags((item->flags() | Qt::ItemIsEditable | Qt::ItemIsDragEnabled |
                    Qt::ItemIsDropEnabled));
    item->setData(0, Qt::UserRole, pathToVariant(path));
    if (node.nodeId != 0) item->setData(0, kNodeIdRole, QVariant::fromValue(node.nodeId));

    if (parentItem != nullptr) parentItem->addChild(item);
    else m_tree->addTopLevelItem(item);

    // Eye toggle (hide/show like the stage previews) in its own narrow column so
    // it never fights the tree indentation. Toggling `enabled` is not structural,
    // so no rebuild is needed and the captured path stays valid.
    auto* eye = new QToolButton(m_tree);
    eye->setCheckable(true);
    eye->setAutoRaise(true);
    eye->setChecked(node.enabled);
    eye->setText(node.enabled ? QString::fromUtf8("\xF0\x9F\x91\x81")   // 👁
                              : QString::fromUtf8("\xE2\x80\x94"));      // —
    eye->setToolTip(tr("Show / hide this effect"));
    connect(eye, &QToolButton::toggled, this, [this, eye, path](bool on) {
        eye->setText(on ? QString::fromUtf8("\xF0\x9F\x91\x81")
                        : QString::fromUtf8("\xE2\x80\x94"));
        setNodeEnabled(path, on);
    });
    m_tree->setItemWidget(item, 1, eye);

    // Preset reference (S82): do NOT show the content — it is borrowed, any
    // change to it would be lost on saving. The path instead.
    if (node.isReference())
    {
        const QString source =
            QString::fromStdString(std::get<HostGroupParams>(node.params).sourceFile);
        item->setText(2, tr("Preset Reference"));
        item->setToolTip(0, tr("Preset reference to %1 — %2 nodes, read fresh from the "
                               "file on load (not saved)")
                                .arg(source)
                                .arg(node.children.size()));
        item->setFlags(item->flags() & ~Qt::ItemIsDropEnabled);
    }
    else if (node.isContainer())  // Lists + host groups (HG1)
    {
        for (int i = 0; i < static_cast<int>(node.children.size()); ++i)
        {
            QList<int> childPath = path;
            childPath.append(i);
            addTreeItem(item, node.children[i], childPath);
        }
    }

    // Milkdrop mega node (N2, decision E1; N3 Session 42): display children
    // Preset → Code · Waves · Shapes · Shader · Sprites. Section and
    // element items are mere navigation items (sentinel paths, not
    // editable/draggable/droppable) — the editor shows the selected section or
    // the selected element; +/-/⧉ of the toolbar act on elements (N3.1).
    if (const auto* milk = std::get_if<MilkdropNodeParams>(&node.params))
    {
        int wavesOn = 0;
        int shapesOn = 0;
        int spritesOn = 0;
        for (const auto& w : milk->preset.waves)
            if (w.enabled) ++wavesOn;
        for (const auto& s : milk->preset.shapes)
            if (s.enabled) ++shapesOn;
        for (const auto& sp : milk->preset.sprites)
            if (sp.enabled) ++spritesOn;
        // Display order = render pipeline (S66, decision Patrik):
        // Parameters (frame) at the very top, then the stages in frame order —
        // Code → Warp → Shapes → Waves → Comp → Sprites (overlay last).
        // The SECTION id (second field) stays stable: 0=Code 1=Waves
        // 2=Shapes 3=Shader-Warp 4=Sprites 5=Parameter 6=Shader-Comp — paths,
        // editor dispatch and toolbar logic depend on the id, not on the
        // tree position. Mere display: the pipeline itself is fixed.
        // Waves section label: the basic wave only counts if it is on
        // (switchable since S76 — the blank pipeline starts without it).
        const auto wavesLabel = [this](bool basisOn, int custom) {
            return basisOn ? tr("Waves (base + %1 custom active)").arg(custom)
                           : tr("Waves (%1 custom active)").arg(custom);
        };
        const QList<QPair<int, QString>> sections = {
            {5, tr("Parameters (base values)")},
            {0, tr("Code (per_frame / per_pixel)")},
            {3, tr("Shader Warp (HLSL)")},
            {2, tr("Shapes (%1 active)").arg(shapesOn)},
            {1, wavesLabel(milk->preset.basicWaveEnabled, wavesOn)},
            {6, tr("Shader Comp (HLSL)")},
            {4, tr("Sprites (%1 active)").arg(spritesOn)}};
        const bool haveMilkIcons = !lumi::ui::presetIconDir().isEmpty();
        const QIcon& milkIcon =
            lumi::ui::presetTypeIcon(lumi::ui::PresetIconKind::MilkDrop);

        // Eye toggle for wave/shape/sprite elements + basic waveform (S43,
        // Sichttest finding; generalized in S76): mirrors `enabled` like the
        // node eye — mutation via mutate() (renderMutex + recompile) +
        // revision bump. syncMilkEyes updates labels/counters/eye text —
        // ONE logic for both directions (eye and panel checkbox, SSOT);
        // the enabled toggle is not structural, no rebuild.
        auto addMilkEye = [this, path](QTreeWidgetItem* el, int sectionIdx,
                                       int elementIdx, bool on) {
            auto* eye = new QToolButton(m_tree);
            eye->setCheckable(true);
            eye->setAutoRaise(true);
            eye->setChecked(on);
            eye->setText(on ? QString::fromUtf8("\xF0\x9F\x91\x81")   // 👁
                            : QString::fromUtf8("\xE2\x80\x94"));      // —
            eye->setToolTip(tr("Show / hide this element"));
            connect(eye, &QToolButton::toggled, this,
                    [this, el, path, sectionIdx, elementIdx](bool v) {
                        mutate(path, [&](ChainNode& n) {
                            auto* m = std::get_if<MilkdropNodeParams>(&n.params);
                            if (m == nullptr) return;
                            auto apply = [&](auto& vec) {
                                if (elementIdx >= 0 &&
                                    elementIdx < static_cast<int>(vec.size()))
                                {
                                    vec[static_cast<std::size_t>(elementIdx)]
                                        .enabled = v;
                                    ++m->revision;
                                }
                            };
                            if (sectionIdx == 1)
                            {
                                if (elementIdx == kMilkBasisWaveElement)
                                {
                                    m->preset.basicWaveEnabled = v;
                                    ++m->revision;
                                }
                                else apply(m->preset.waves);
                            }
                            else if (sectionIdx == 2) apply(m->preset.shapes);
                            else if (sectionIdx == 4) apply(m->preset.sprites);
                        });
                        syncMilkEyes(path);
                        // update the editor checkbox "... active" if it is visible
                        if (m_tree->currentItem() == el)
                            buildPropertyEditor(currentPath());
                    });
            m_tree->setItemWidget(el, 1, eye);
        };

        for (const auto& [s, label] : sections)
        {
            auto* sec = new QTreeWidgetItem(item);
            sec->setText(0, label);
            sec->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
            if (haveMilkIcons) sec->setIcon(2, milkIcon);  // type column (S43)
            QList<int> secPath = path;
            secPath.append(kMilkSectionBase + s);
            sec->setData(0, Qt::UserRole, pathToVariant(secPath));

            // Element children (N3.1/N3.3): one selectable item per
            // wave/shape/sprite — path = [.., section sentinel, element index]
            auto addElement = [&](int elementIdx,
                                  const QString& label) -> QTreeWidgetItem* {
                auto* el = new QTreeWidgetItem(sec);
                el->setText(0, label);
                el->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
                if (haveMilkIcons) el->setIcon(2, milkIcon);
                QList<int> elPath = secPath;
                elPath.append(elementIdx);
                el->setData(0, Qt::UserRole, pathToVariant(elPath));
                return el;
            };
            if (s == 1)
            {
                // Basic waveform first: it always exists exactly once and
                // needs a visible editor entry — since S76 with an
                // eye of its own (basicWaveEnabled) instead of always rendering.
                const bool basisOn = milk->preset.basicWaveEnabled;
                auto* basisEl = addElement(
                    kMilkBasisWaveElement,
                    tr("Base waveform") +
                        (basisOn ? QString() : tr(" (off)")));
                addMilkEye(basisEl, 1, kMilkBasisWaveElement, basisOn);
                for (int i = 0; i < static_cast<int>(milk->preset.waves.size()); ++i)
                {
                    const auto& w = milk->preset.waves[i];
                    auto* el = addElement(
                        i, tr("Wave %1%2")
                               .arg(w.index)
                               .arg(w.enabled ? QString() : tr(" (off)")));
                    addMilkEye(el, 1, i, w.enabled);
                }
            }
            else if (s == 2)
            {
                for (int i = 0; i < static_cast<int>(milk->preset.shapes.size()); ++i)
                {
                    const auto& sh = milk->preset.shapes[i];
                    auto* el = addElement(
                        i, tr("Shape %1%2")
                               .arg(sh.index)
                               .arg(sh.enabled ? QString() : tr(" (off)")));
                    addMilkEye(el, 2, i, sh.enabled);
                }
            }
            else if (s == 4)
            {
                for (int i = 0; i < static_cast<int>(milk->preset.sprites.size()); ++i)
                {
                    const auto& sp = milk->preset.sprites[i];
                    const QString base =
                        tr("Sprite %1 — %2")
                            .arg(sp.index)
                            .arg(QString::fromStdString(sp.imageName));
                    auto* el = addElement(
                        i, base + (sp.enabled ? QString() : tr(" (off)")));
                    addMilkEye(el, 4, i, sp.enabled);
                }
            }
        }
    }
}

// The bound tree (KE2): the effect chain or the karaoke layer. ALL
// accesses of the panel to the tree go through here — never directly via m_host.
ChainNode& MultiEffectPanel::rootNode()
{
    if (m_treeKind == Tree::Chain) return m_host->chain();
    ChainNode& layer = m_host->karaokeChain();
    // Trail mode: the trail list (child 1) is the root of this panel
    if (m_treeKind == Tree::KaraokeTrail && layer.children.size() >= 2) return layer.children[1];
    return layer;
}

void MultiEffectPanel::recompile()
{
    if (m_treeKind != Tree::Chain)
    {
        (void)m_host->recompileKaraoke();
        if (m_karaokeSaveTimer != nullptr) m_karaokeSaveTimer->start();
    }
    else
        (void)m_host->recompileChain();
}

void MultiEffectPanel::setTree(Tree tree)
{
    if (m_treeKind == tree) return;
    m_treeKind = tree;
    m_presetMarkers.clear();
    rebuildTree();
    clearPropertyEditor();
}

ChainNode* MultiEffectPanel::nodeAtPath(const QList<int>& path)
{
    if (m_host == nullptr) return nullptr;
    ChainNode* node = &rootNode();
    for (int idx : path)
    {
        if (idx < 0 || idx >= static_cast<int>(node->children.size())) return nullptr;
        node = &node->children[static_cast<size_t>(idx)];
    }
    return node;
}

QString MultiEffectPanel::originHeaderFor(const QList<int>& path)
{
    ImportOrigin h;
    {
        QMutexLocker lock(m_mutex);
        const ChainNode* n = nodeAtPath(path);
        if (n == nullptr) return {};
        const ImportOrigin* q = originOf(n->params);
        if (q == nullptr) return {};
        h = *q;  // Copy: the header is built outside the lock
    }
    return lumi::scriptedit::originHeader(QString::fromStdString(h.name),
                                          QString::fromStdString(h.author),
                                          QString::fromStdString(h.url),
                                          QString::fromStdString(h.license));
}

QList<int> MultiEffectPanel::currentPath() const
{
    auto* item = m_tree->currentItem();
    if (item == nullptr) return {};
    return pathFromVariant(item->data(0, Qt::UserRole));
}

// =============================================================================
// Mutations
// =============================================================================

namespace
{
// View of a preset row — definition at addPresetRow (S83).
QJsonObject readView(const ChainNode& n, int section, int element);
}  // namespace

void MultiEffectPanel::mutate(const QList<int>& path,
                              const std::function<void(ChainNode&)>& fn,
                              bool changesPreset)
{
    if (m_host == nullptr || m_mutex == nullptr) return;
    QStringList changed;
    {
        QMutexLocker lock(m_mutex);
        ChainNode* node = nodeAtPath(path);
        if (node == nullptr) return;
        // Compare only clean preset markers of this node (node + Milkdrop elements)
        // before/after: fields emit editingFinished even without a
        // change (focus change). If a marker is "(unsaved)", its
        // comparison is skipped — so this costs nothing while dragging a slider.
        std::vector<std::pair<QString, QJsonObject>> previous;
        if (changesPreset)
            for (auto it = m_presetMarkers.cbegin(); it != m_presetMarkers.cend(); ++it)
                if (it->nodeId == node->nodeId && !it->changed)
                    previous.emplace_back(it.key(),
                                        readView(*node, it->section, it->element));
        fn(*node);
        for (const auto& [key, json] : previous)
        {
            const PresetMarker& m = m_presetMarkers[key];
            if (readView(*node, m.section, m.element) != json) changed.append(key);
        }
        recompile();
    }
    for (const QString& key : changed) markPresetChanged(key);
    // Refresh the affected item's label (name/clamps may have changed).
    // Do NOT rename milk section/element items (sentinel paths) — they
    // carry their own labels, not the node name.
    if (auto* item = m_tree->currentItem())
    {
        const QList<int> itemPath = pathFromVariant(item->data(0, Qt::UserRole));
        for (int seg : itemPath)
            if (seg >= kMilkSectionBase) return;
        QMutexLocker lock(m_mutex);
        if (ChainNode* node = nodeAtPath(path))
        {
            m_updating = true;
            item->setText(0, QString::fromStdString(
                                 node->displayName.empty()
                                     ? effectTypeName(node->params)
                                     : node->displayName));
            m_updating = false;
        }
    }
}

void MultiEffectPanel::mutateStructure(const std::function<void()>& fn)
{
    if (m_host == nullptr || m_mutex == nullptr) return;
    {
        QMutexLocker lock(m_mutex);
        fn();
        arrangeKaraokeTrail();  // only in trail mode: the Lyrics Trail stays last
        recompile();
    }
    rebuildTree(/*keepExpansionState=*/true);
    clearPropertyEditor();
    showFixedNode();
}

// =============================================================================
// Trail presets in the chain (S92)
// =============================================================================

bool MultiEffectPanel::insertTrailPreset(const QString& name, const QList<int>& targetCombo)
{
    namespace tp = lumi::multieffect::trailpresets;
    if (m_host == nullptr || m_mutex == nullptr || m_treeKind != Tree::Chain) return false;
    const tp::Entry e = tp::find(name);
    ChainNode list;
    if (e.path.isEmpty() || !tp::load(e.path, list, nullptr)) return false;
    ChainNode fresh = tp::forChain(std::move(list), e.name);

    // where to: as when inserting from the palette (onAddEffect) — a
    // Milkdrop section means its node
    const QList<int> sel = splitMilkPath(targetCombo).nodePath;
    QList<int> parentPath;
    int pos = -1;  // -1 = append
    {
        QMutexLocker lock(m_mutex);
        const ChainNode* target = nodeAtPath(sel);
        if (target != nullptr && target->acceptsChildren())
        {
            parentPath = sel;
        }
        else if (!sel.isEmpty())
        {
            parentPath = sel;
            pos = parentPath.takeLast() + 1;
        }
    }
    QList<int> newPath;
    mutateStructure([&] {
        ChainNode* parent = nodeAtPath(parentPath);
        if (parent == nullptr) return;
        const int count = static_cast<int>(parent->children.size());
        const int at = (pos < 0 || pos > count) ? count : pos;
        parent->children.insert(parent->children.begin() + at, std::move(fresh));
        newPath = parentPath;
        newPath << at;
    });
    if (newPath.isEmpty()) return false;
    selectByPath(newPath);
    buildPropertyEditor(newPath);
    return true;
}

bool MultiEffectPanel::insertPresetLink(const QString& file, const QList<int>& targetCombo)
{
    if (m_host == nullptr || m_mutex == nullptr || m_treeKind != Tree::Chain) return false;
    if (file.isEmpty()) return false;
    // The palette entry "Preset Reference…" is the one way to create a
    // reference (like onPresetFileDrop) — here it is only given the file.
    const auto& palette = effectPalette();
    int linkIndex = -1;
    for (size_t i = 0; i < palette.size() && linkIndex < 0; ++i)
        if (palette[i].fromFile && palette[i].asReference) linkIndex = static_cast<int>(i);
    if (linkIndex < 0) return false;

    // where to: like insertTrailPreset — into a list, otherwise below
    const QList<int> sel = splitMilkPath(targetCombo).nodePath;
    QList<int> parentPath;
    int pos = -1;  // -1 = append
    {
        QMutexLocker lock(m_mutex);
        const ChainNode* target = nodeAtPath(sel);
        if (target != nullptr && target->acceptsChildren())
        {
            parentPath = sel;
        }
        else if (!sel.isEmpty())
        {
            parentPath = sel;
            pos = parentPath.takeLast() + 1;
        }
    }
    return insertPaletteNode(linkIndex, parentPath, pos, file);
}

bool MultiEffectPanel::saveAsTrailPreset(const QList<int>& path, const QString& name)
{
    namespace tp = lumi::multieffect::trailpresets;
    if (m_host == nullptr || m_mutex == nullptr || path.isEmpty()) return false;
    ChainNode copy;
    {
        QMutexLocker lock(m_mutex);
        const ChainNode* n = nodeAtPath(path);
        if (n == nullptr || !std::holds_alternative<ListParams>(n->params)) return false;
        copy = *n;
    }
    return tp::save(name, copy, nullptr);  // outside the render mutex
}

namespace
{
/// File dialog for the image of a Milkdrop sprite; remembers the folder.
/// Empty = cancelled.
QString selectSpriteImage(QWidget* parent)
{
    QSettings settings;
    const QString key = QStringLiteral("milkdrop/spriteDir");
    const QString file = QFileDialog::getOpenFileName(
        parent, QObject::tr("Sprite Image"), settings.value(key).toString(),
        QObject::tr("Images (*.png *.jpg *.jpeg *.jfif *.bmp);;All files (*)"));
    if (!file.isEmpty()) settings.setValue(key, QFileInfo(file).absolutePath());
    return file;
}
}  // namespace

void MultiEffectPanel::fillChainMenu(QMenu& menu, const QList<int>& click)
{
    namespace tp = lumi::multieffect::trailpresets;
    if (m_host == nullptr || m_mutex == nullptr || m_treeKind != Tree::Chain) return;
    // The right-click can be on a section or an element of a
    // Milkdrop node — for everything concerning the chain, the
    // node itself counts.
    const QList<int> milkAnchor = click;
    const QList<int> path = splitMilkPath(click).nodePath;
    bool isList = false;
    bool isMilkdrop = false;
    QString listName;
    if (!path.isEmpty())
    {
        QMutexLocker lock(m_mutex);
        const ChainNode* n = nodeAtPath(path);
        isList = n != nullptr && std::holds_alternative<ListParams>(n->params);
        isMilkdrop = n != nullptr && std::holds_alternative<MilkdropNodeParams>(n->params);
        if (isList) listName = QString::fromStdString(n->displayName);
    }
    if (isMilkdrop)
    {
        // S93 (request Patrik): wave, shape and sprite without the detour via
        // dropdown and "+" — the new one is marked afterwards.
        QAction* wave = menu.addAction(tr("Add custom wave"));
        wave->setObjectName(QStringLiteral("chainMenuMilkWave"));
        connect(wave, &QAction::triggered, this, [this, milkAnchor] {
            (void)insertMilkElementAt(MilkElement::Wave, milkAnchor);
        });
        QAction* shape = menu.addAction(tr("Add custom shape"));
        shape->setObjectName(QStringLiteral("chainMenuMilkShape"));
        connect(shape, &QAction::triggered, this, [this, milkAnchor] {
            (void)insertMilkElementAt(MilkElement::Shape, milkAnchor);
        });
        QAction* sprite = menu.addAction(tr("Add sprite…"));
        sprite->setObjectName(QStringLiteral("chainMenuMilkSprite"));
        sprite->setToolTip(tr("Asks for the image file and adds a sprite that shows it."));
        connect(sprite, &QAction::triggered, this, [this, milkAnchor] {
            const QString image = selectSpriteImage(this);
            if (!image.isEmpty()) (void)insertMilkElementAt(MilkElement::Sprite, milkAnchor, image);
        });
        menu.setToolTipsVisible(true);
        menu.addSeparator();
    }
    // S93 (request Patrik): the favorites and the most recently used modules of the
    // palette — without opening the palette window. A Milkdrop element
    // (Custom Wave …) only works at a Milkdrop node.
    {
        using lumi::ui::EffectPaletteWindow;
        QMenu* module = menu.addMenu(tr("Add module"));
        module->setObjectName(QStringLiteral("chainMenuAddModule"));
        module->setToolTipsVisible(true);
        const auto fill = [this, module, path, milkAnchor, isMilkdrop](const QString& title,
                                                                        const QList<int>& indices) {
            if (indices.isEmpty()) return;
            module->addSection(title);
            for (int index : indices)
            {
                const EffectType& type = effectPalette()[static_cast<size_t>(index)];
                const bool milkElement = type.milkElement != MilkElement::None;
                QAction* a = module->addAction(QString::fromUtf8(type.name));
                a->setObjectName(QStringLiteral("chainMenuAddModuleEntry"));
                a->setEnabled(!milkElement || isMilkdrop);
                a->setToolTip(milkElement && !isMilkdrop
                                  ? tr("Needs a Milkdrop node — right-click one.")
                                  : trTable(type.summary));
                const QList<int> targetCombo = milkElement ? milkAnchor : path;
                connect(a, &QAction::triggered, this,
                        [this, index, targetCombo] { (void)insertModule(index, targetCombo); });
            }
        };
        fill(tr("Favorites"), EffectPaletteWindow::savedFavorites());
        fill(tr("Recently used"), EffectPaletteWindow::savedRecent());
        if (!module->isEmpty()) module->addSeparator();
        QAction* all = module->addAction(tr("All modules…"));
        all->setObjectName(QStringLiteral("chainMenuAddModuleAll"));
        all->setToolTip(tr("Opens the module palette. Mark favorites there with the star."));
        connect(all, &QAction::triggered, this, [this] { openPalette(); });
    }
    // S93 (decision Patrik 2a): favorites and most recently used presets as a
    // preset reference at the click position — the preset row above LOADS them,
    // here they go INTO the chain.
    {
        using lumi::ui::PresetKind;
        using lumi::ui::PresetLists;
        QMenu* presets = menu.addMenu(tr("Add preset"));
        presets->setObjectName(QStringLiteral("chainMenuAddPreset"));
        presets->setToolTipsVisible(true);
        const QStringList favorites = PresetLists::favorites(PresetKind::Chain);
        const QStringList mostRecent = PresetLists::mostRecent(PresetKind::Chain);
        const auto fill = [this, presets, path](const QString& title, const QStringList& files) {
            if (files.isEmpty()) return;
            presets->addSection(title);
            for (const QString& file : files)
            {
                QAction* a = presets->addAction(QFileInfo(file).completeBaseName());
                a->setObjectName(QStringLiteral("chainMenuAddPresetEntry"));
                const bool present = QFileInfo::exists(file);
                a->setEnabled(present);
                a->setToolTip(present ? tr("Adds this preset as a preset reference:\n%1")
                                       .arg(QDir::toNativeSeparators(file))
                                 : tr("File not found:\n%1").arg(QDir::toNativeSeparators(file)));
                connect(a, &QAction::triggered, this,
                        [this, file, path] { (void)insertPresetLink(file, path); });
            }
        };
        fill(tr("Favorites"), favorites);
        fill(tr("Recent"), mostRecent);
        if (favorites.isEmpty() && mostRecent.isEmpty())
        {
            QAction* empty = presets->addAction(tr("(no favorites or recent presets yet)"));
            empty->setEnabled(false);
        }
    }
    if (isList)
    {
        QAction* a = menu.addAction(tr("Save as trail preset…"));
        a->setObjectName(QStringLiteral("chainMenuSaveTrail"));
        a->setToolTip(tr("Saves this Effect List with everything in it as a trail preset for the "
                         "karaoke layer (Karaoke panel, tab Lyrics Trail)."));
        connect(a, &QAction::triggered, this, [this, path, listName] {
            bool ok = false;
            const QString name = QInputDialog::getText(
                this, tr("Save Trail Preset"), tr("Name:"), QLineEdit::Normal,
                listName.isEmpty() ? tr("My Trail") : listName, &ok);
            if (!ok) return;
            const auto present = lumi::multieffect::trailpresets::find(
                lumi::multieffect::nodepresets::sanitize(name));
            if (!present.path.isEmpty() && !present.builtin &&
                QMessageBox::question(this, tr("Save Trail Preset"),
                                      tr("\"%1\" exists. Overwrite it?").arg(present.name)) !=
                    QMessageBox::Yes)
                return;
            if (!saveAsTrailPreset(path, name))
                QMessageBox::warning(this, tr("Save Trail Preset"),
                                     tr("Could not save \"%1\".").arg(name));
        });
    }
    const std::vector<tp::Entry> all = tp::list();
    if (all.empty()) return;
    QMenu* insertMenu = menu.addMenu(tr("Add trail preset"));
    insertMenu->setObjectName(QStringLiteral("chainMenuAddTrail"));
    insertMenu->setToolTipsVisible(true);
    bool tick = false;
    for (const tp::Entry& e : all)
    {
        if (!e.builtin && !tick && !insertMenu->isEmpty())
        {
            insertMenu->addSeparator();
            tick = true;
        }
        QAction* a = insertMenu->addAction(e.name);
        a->setObjectName(QStringLiteral("chainMenuAddTrailEntry"));
        a->setToolTip(tr("Adds the trail preset as an Effect List (output: Additive). It follows "
                         "the first Lyrics node of the chain; place it before that node."));
        const QString name = e.name;
        connect(a, &QAction::triggered, this,
                [this, name, path] { (void)insertTrailPreset(name, path); });
    }
}

void MultiEffectPanel::openPalette()
{
    if (m_palette == nullptr)
    {
        m_palette = new lumi::ui::EffectPaletteWindow(this);
        connect(m_palette, &lumi::ui::EffectPaletteWindow::addRequested, this,
                &MultiEffectPanel::onAddEffect);
    }
    if (m_treeKind == Tree::KaraokeTrail)
        m_palette->setParentFilter(&lumi::ui::karaokeTrailAllowed,
                                            tr("Karaoke Trail Palette"));
    m_palette->setInsertEnabled(m_active);
    m_palette->present();
}

void MultiEffectPanel::onAddEffect(int paletteIndex)
{
    (void)insertModule(paletteIndex, currentPath());
}

bool MultiEffectPanel::insertModule(int paletteIndex, const QList<int>& sel)
{
    if (m_host == nullptr) return false;
    const auto& palette = effectPalette();
    if (paletteIndex < 0 || paletteIndex >= static_cast<int>(palette.size())) return false;
    const EffectType& chosen = palette[static_cast<size_t>(paletteIndex)];
    if (chosen.isHeader()) return false;  // category title, not an insertable effect

    bool ok = false;
    if (chosen.milkElement != MilkElement::None)
    {
        ok = insertMilkElement(paletteIndex, sel);
    }
    else
    {
        // Where the new node goes (requirement Patrik S55):
        //   marked list / host group -> into it as the LAST element
        //   marked effect            -> directly BELOW it, in its list
        //   nothing marked           -> at the end of the root list
        // Previously, in the last two cases it always ended up at the very bottom of
        // the root — so with a nested chain far away from the
        // place one is working at.
        QList<int> parentPath;
        int pos = -1;  // -1 = append
        {
            QMutexLocker lock(m_mutex);
            const ChainNode* target = nodeAtPath(sel);
            if (target != nullptr && target->acceptsChildren())  // not a reference (S82)
            {
                parentPath = sel;
            }
            else if (!sel.isEmpty())
            {
                parentPath = sel;
                pos = parentPath.takeLast() + 1;
            }
        }
        ok = insertPaletteNode(paletteIndex, parentPath, pos);
    }
    if (!ok) return false;
    // "Recently used" belongs to the palette; if its window has never been opened
    // (inserting via the context menu, S93), the list is maintained directly.
    if (m_palette != nullptr)
        m_palette->noteUsed(paletteIndex);
    else
        lumi::ui::EffectPaletteWindow::rememberUsed(paletteIndex);
    return true;
}

void MultiEffectPanel::onPaletteDrop(int paletteIndex, QTreeWidgetItem* target,
                                     ChainDrop where)
{
    if (m_host == nullptr) return;
    const auto& palette = effectPalette();
    if (paletteIndex < 0 || paletteIndex >= static_cast<int>(palette.size())) return;
    QList<int> targetPath;
    if (target != nullptr) targetPath = pathFromVariant(target->data(0, Qt::UserRole));

    // Like onDropRequested: insert only after the dropEvent of the tree — otherwise the
    // rebuild would delete items that the drag machinery still touches.
    QMetaObject::invokeMethod(
        this,
        [this, paletteIndex, targetPath, where] {
            const EffectType& chosen = effectPalette()[static_cast<size_t>(paletteIndex)];
            bool ok = false;
            if (chosen.milkElement != MilkElement::None)
            {
                // Wave/shape/sprite: the target must be a Milkdrop node (or
                // one of its sections/elements) — otherwise nothing happens.
                // Empty area (finding S80): what is meant is the Milkdrop node
                // directly above, i.e. the last one in tree order. Previously
                // the element was silently lost there; only "directly below the
                // last row" happened to hit its Sprites section.
                QList<int> anchor = targetPath;
                if (anchor.isEmpty() || where == ChainDrop::Viewport)
                {
                    QMutexLocker lock(m_mutex);
                    anchor = lastMilkdropPath(rootNode());
                }
                ok = insertMilkElement(paletteIndex, anchor);
            }
            else
            {
                QList<int> parentPath;
                int pos = -1;
                dropPlace(targetPath, where, parentPath, pos);
                ok = insertPaletteNode(paletteIndex, parentPath, pos);
            }
            if (ok && m_palette != nullptr) m_palette->noteUsed(paletteIndex);
        },
        Qt::QueuedConnection);
}

void MultiEffectPanel::dropPlace(const QList<int>& targetPath, ChainDrop where,
                               QList<int>& parentPath, int& pos)
{
    // Target on a Milkdrop section/element: the node is meant.
    const MilkPathInfo mp = splitMilkPath(targetPath);
    const QList<int> targetCombo = mp.nodePath;
    const ChainDrop dropPlace = mp.section >= 0 ? ChainDrop::Below : where;

    // The same rules as when moving (moveNodesLocked).
    parentPath.clear();
    pos = -1;
    if (targetCombo.isEmpty() || dropPlace == ChainDrop::Viewport) return;
    QMutexLocker lock(m_mutex);
    const ChainNode* tnode = nodeAtPath(targetCombo);
    parentPath = targetCombo;
    const int idx = parentPath.takeLast();
    if (dropPlace == ChainDrop::OnItem && tnode != nullptr && tnode->acceptsChildren())
        parentPath = targetCombo;  // into it, at the end
    else if (dropPlace == ChainDrop::Above)
        pos = idx;
    else
        pos = idx + 1;
}

void MultiEffectPanel::onPresetFileDrop(const QStringList& files, QTreeWidgetItem* target,
                                        ChainDrop where)
{
    if (m_host == nullptr || files.isEmpty()) return;
    if (m_treeKind != Tree::Chain) return;  // presets belong in the chain, not in the layer
    // The palette entry "Preset Reference…" is the one way to create a
    // reference — the drop only gives it the file (no file dialog).
    const auto& palette = effectPalette();
    int linkIndex = -1;
    for (size_t i = 0; i < palette.size() && linkIndex < 0; ++i)
        if (palette[i].fromFile && palette[i].asReference) linkIndex = static_cast<int>(i);
    if (linkIndex < 0) return;
    QList<int> targetPath;
    if (target != nullptr) targetPath = pathFromVariant(target->data(0, Qt::UserRole));

    // Like onPaletteDrop: insert only after the dropEvent of the tree.
    QMetaObject::invokeMethod(
        this,
        [this, files, linkIndex, targetPath, where] {
            QList<int> parentPath;
            int pos = -1;
            dropPlace(targetPath, where, parentPath, pos);
            for (const QString& file : files)
            {
                // The first failure (depth rule, unreadable file) ends the
                // drag — otherwise the same message would appear once per file.
                if (!insertPaletteNode(linkIndex, parentPath, pos, file)) break;
                if (pos >= 0) ++pos;
            }
        },
        Qt::QueuedConnection);
}

bool MultiEffectPanel::insertPaletteNode(int paletteIndex, const QList<int>& parentPath,
                                         int pos, const QString& file)
{
    const EffectType& chosen = effectPalette()[static_cast<size_t>(paletteIndex)];
    if (chosen.make == nullptr) return false;
    // Trail of the karaoke layer (KE3): only what is allowed — even if the entry
    // is dragged over from the palette window of the chain
    if (m_treeKind == Tree::KaraokeTrail && !lumi::ui::karaokeTrailAllowed(chosen)) return false;
    ChainNode fresh;
    fresh.params = chosen.make();

    if (chosen.fromFile)
    {
        // Depth rule BEFORE the file dialog — otherwise one selects a file for nothing
        {
            QMutexLocker lock(m_mutex);
            if (pathTouchesHostGroup(rootNode(), parentPath))
            {
                QMessageBox::information(
                    this, tr("Preset as Group"),
                    tr("A host group cannot sit inside a host group "
                       "(depth rule) — please select a position outside every group."));
                return false;
            }
        }
        QString source = file;  // empty = file dialog
        std::vector<ChainNode> content;
        if (!loadPresetGroup(source, content)) return false;
        fresh.children = std::move(content);
        fresh.displayName = QFileInfo(source).completeBaseName().toStdString();
        auto& hg = std::get<HostGroupParams>(fresh.params);
        hg.sourceFile = source.toStdString();
        hg.verweis = chosen.asReference;  // Preset reference: only the path is saved
    }

    QList<int> newPath;
    mutateStructure([&] {
        ChainNode* parent = nodeAtPath(parentPath);
        if (parent == nullptr) return;

        // Depth rule (HG1, design §5.1): do not insert a host group into a
        // host group — neither directly nor into a list below it.
        // What is checked is the INSERTION PLACE, not the selection: since the new
        // node can end up beside a marked effect, those are two
        // different things.
        if (fresh.isHostGroup() && pathTouchesHostGroup(rootNode(), parentPath)) return;

        const int count = static_cast<int>(parent->children.size());
        const int at = (pos < 0 || pos > count) ? count : pos;
        parent->children.insert(parent->children.begin() + at, std::move(fresh));
        newPath = parentPath;
        newPath << at;
    });

    // Mark the new node AND build its editor. Without this the selection stayed on the old node, and the
    // new one could only be edited after clicking away and back once (finding by Patrik, S55).
    // `buildPropertyEditor` in addition, because `mutateStructure` rebuilds the tree and calls
    // `clearPropertyEditor()` while doing so — whether `setCurrentItem` triggers a selection signal
    // afterwards depends on whether the tree has already restored the old selection. The call is idempotent.
    if (newPath.isEmpty()) return false;
    selectByPath(newPath);
    buildPropertyEditor(newPath);
    return true;
}

bool MultiEffectPanel::loadPresetGroup(QString& file, std::vector<ChainNode>& outContent)
{
    const QString title = tr("Preset as Group");
    if (file.isEmpty())
    {
        QSettings settings;
        const QString key = QStringLiteral("effectPalette/presetGroupDir");
        file = QFileDialog::getOpenFileName(
            this, title, settings.value(key).toString(),
            tr("Presets (*.avs *.milk *.lvfx *.lvfx2);;AVS Presets (*.avs);;"
               "MilkDrop Presets (*.milk);;LumiViz Effect Chains (*.lvfx *.lvfx2)"));
        if (file.isEmpty()) return false;
        settings.setValue(key, QFileInfo(file).absolutePath());
    }

    ChainNode tree;
    QStringList report;
    if (!MultiEffectVisualizer::buildPresetTree(file, tree, &report))
    {
        QString text = tr("Could not load:\n%1").arg(file);
        if (!report.isEmpty()) text += QStringLiteral("\n\n") + report.join('\n');
        QMessageBox::warning(this, title, text);
        return false;
    }
    // Depth rule: the source itself may contain groups — they are degraded to an Effect List
    // when compiling (as in the .lvfx import)
    if (chainHasHostGroup(tree))
    {
        QMessageBox::information(
            this, title,
            tr("The source itself contains host groups — inside this "
               "group they run as Effect Lists (depth rule)."));
    }
    // "ℹ" lines are mere confirmations — report real problems only
    QStringList problems;
    for (const QString& row : report)
    {
        if (!row.startsWith(QStringLiteral("ℹ"))) problems.append(row);
    }
    if (!problems.isEmpty())
    {
        QMessageBox::information(this, title,
                                 tr("Loaded, with notes:\n\n%1").arg(problems.join('\n')));
    }
    outContent = MultiEffectVisualizer::presetGroupChildren(std::move(tree));
    return true;
}

bool MultiEffectPanel::insertMilkElement(int paletteIndex, const QList<int>& anchorPath)
{
    const EffectType& chosen = effectPalette()[static_cast<size_t>(paletteIndex)];
    return insertMilkElementAt(chosen.milkElement, anchorPath);
}

bool MultiEffectPanel::insertMilkElementAt(MilkElement kind, const QList<int>& anchorPath,
                                           const QString& image)
{
    if (m_treeKind != Tree::Chain) return false;  // the karaoke layer has no Milkdrop nodes
    if (m_host == nullptr || m_mutex == nullptr) return false;
    // Milkdrop node content (N3.1/N3.3): ends up in the PresetState of the Milkdrop node
    // (or of its section/element), not in the chain.
    const MilkPathInfo mp = splitMilkPath(anchorPath);
    QList<int> newSel;
    mutateStructure([&] {
        ChainNode* node = nodeAtPath(mp.nodePath);
        auto* milk = node ? std::get_if<MilkdropNodeParams>(&node->params) : nullptr;
        if (milk == nullptr) return;  // Target is not a Milkdrop node
        auto& preset = milk->preset;
        switch (kind)
        {
            case MilkElement::Wave:
            {
                if (preset.waves.size() >= 16) return;  // MD3-Superset-Cap
                lumi::milkdrop::WaveState w;
                w.index = nextFreeMilkIndex(preset.waves);
                w.enabled = true;  // freshly created = meant to be visible
                preset.waves.push_back(std::move(w));
                ++milk->revision;
                newSel = mp.nodePath;
                newSel << (kMilkSectionBase + 1) << static_cast<int>(preset.waves.size()) - 1;
                break;
            }
            case MilkElement::Shape:
            {
                if (preset.shapes.size() >= 16) return;
                lumi::milkdrop::ShapeState s;
                s.index = nextFreeMilkIndex(preset.shapes);
                s.enabled = true;
                preset.shapes.push_back(std::move(s));
                ++milk->revision;
                newSel = mp.nodePath;
                newSel << (kMilkSectionBase + 2) << static_cast<int>(preset.shapes.size()) - 1;
                break;
            }
            case MilkElement::Sprite:
            {
                lumi::milkdrop::SpriteState sp;
                sp.index = nextFreeMilkIndex(preset.sprites);
                sp.imageName = QDir::fromNativeSeparators(image).toStdString();
                preset.sprites.push_back(std::move(sp));
                ++milk->revision;
                newSel = mp.nodePath;
                newSel << (kMilkSectionBase + 4) << static_cast<int>(preset.sprites.size()) - 1;
                break;
            }
            default: break;
        }
    });
    if (newSel.isEmpty()) return false;
    selectByPath(newSel);
    return true;
}

void MultiEffectPanel::onRemove()
{
    const QList<QList<int>> paths = selectedPaths();
    if (paths.isEmpty()) return;  // never remove the root
    if (m_treeKind == Tree::KaraokeTrail && m_mutex != nullptr)
    {
        // the Lyrics Trail at the end of the list is fixed (KE3)
        QMutexLocker lock(m_mutex);
        for (const QList<int>& p : paths)
            if (isFixedTrail(p)) return;
    }

    // Milk elements (N3.1/N3.3): remove the selected waves/shapes/sprites.
    // Section items themselves cannot be deleted.
    {
        const MilkPathInfo first = splitMilkPath(paths.first());
        if (first.section >= 0 && first.element >= 0)
        {
            QList<int> idxs;
            for (const QList<int>& pth : paths)
            {
                const MilkPathInfo mp = splitMilkPath(pth);
                if (mp.section == first.section && mp.element >= 0 &&
                    mp.element != kMilkBasisWaveElement &&  // Base stays
                    mp.nodePath == first.nodePath)
                {
                    idxs.append(mp.element);
                }
            }
            if (idxs.isEmpty()) return;  // e.g. only the base waveform selected
            std::sort(idxs.begin(), idxs.end(), std::greater<int>());
            mutateStructure([&] {
                ChainNode* node = nodeAtPath(first.nodePath);
                auto* milk =
                    node ? std::get_if<MilkdropNodeParams>(&node->params) : nullptr;
                if (milk == nullptr) return;
                auto eraseAt = [](auto& vec, int idx) {
                    if (idx >= 0 && idx < static_cast<int>(vec.size()))
                    {
                        vec.erase(vec.begin() + idx);
                        return true;
                    }
                    return false;
                };
                bool removed = false;
                for (int idx : idxs)
                {
                    if (first.section == 1)
                        removed |= eraseAt(milk->preset.waves, idx);
                    else if (first.section == 2)
                        removed |= eraseAt(milk->preset.shapes, idx);
                    else if (first.section == 4)
                        removed |= eraseAt(milk->preset.sprites, idx);
                }
                if (removed) ++milk->revision;
            });
            return;
        }
        if (first.section >= 0) return;  // Section item: remove nothing
    }

    QList<int> parentPath = paths.first();
    parentPath.removeLast();
    QList<int> idxs;
    for (const QList<int>& p : paths) idxs.append(p.last());
    std::sort(idxs.begin(), idxs.end(), std::greater<int>());  // erase high -> low
    mutateStructure([&] {
        ChainNode* parent = nodeAtPath(parentPath);
        if (parent == nullptr) return;
        for (int idx : idxs)
            if (idx >= 0 && idx < static_cast<int>(parent->children.size()))
                parent->children.erase(parent->children.begin() + idx);
    });
}

void MultiEffectPanel::onClone()
{
    const QList<int> path = currentPath();
    if (path.isEmpty()) return;  // root is not clonable
    if (m_treeKind == Tree::KaraokeTrail && m_mutex != nullptr)
    {
        QMutexLocker lock(m_mutex);
        if (isFixedTrail(path)) return;  // there is exactly one Lyrics Trail (KE3)
    }

    // Milk elements (N3.1/N3.3): duplicate wave/shape/sprite (inserted
    // directly behind, fresh index). Section items cannot be cloned.
    {
        const MilkPathInfo mp = splitMilkPath(path);
        if (mp.section >= 0)
        {
            if (mp.element < 0) return;
            if (mp.element == kMilkBasisWaveElement) return;  // Basis: 1x fix
            QList<int> newSel;
            mutateStructure([&] {
                ChainNode* node = nodeAtPath(mp.nodePath);
                auto* milk =
                    node ? std::get_if<MilkdropNodeParams>(&node->params) : nullptr;
                if (milk == nullptr) return;
                auto cloneAt = [&](auto& vec, std::size_t cap) {
                    const int e = mp.element;
                    if (e < 0 || e >= static_cast<int>(vec.size())) return false;
                    if (cap > 0 && vec.size() >= cap) return false;
                    auto copy = vec[static_cast<std::size_t>(e)];
                    copy.index = nextFreeMilkIndex(vec);
                    vec.insert(vec.begin() + e + 1, std::move(copy));
                    return true;
                };
                bool ok = false;
                if (mp.section == 1) ok = cloneAt(milk->preset.waves, 16);
                else if (mp.section == 2) ok = cloneAt(milk->preset.shapes, 16);
                else if (mp.section == 4) ok = cloneAt(milk->preset.sprites, 0);
                if (ok)
                {
                    ++milk->revision;
                    newSel = mp.nodePath;
                    newSel << (kMilkSectionBase + mp.section) << (mp.element + 1);
                }
            });
            if (!newSel.isEmpty()) selectByPath(newSel);
            return;
        }
    }

    QList<int> finalPath;
    mutateStructure([&] {
        QList<int> parentPath = path;
        const int idx = parentPath.takeLast();
        ChainNode* parent = nodeAtPath(parentPath);
        if (parent == nullptr || idx < 0 ||
            idx >= static_cast<int>(parent->children.size()))
        {
            return;
        }
        ChainNode copy = parent->children[static_cast<size_t>(idx)];  // deep copy
        // Fresh identities: compileChain only assigns to nodeId==0, so a copied
        // (non-zero) id would collide with the original -> zero the whole subtree.
        std::function<void(ChainNode&)> clearIds = [&](ChainNode& n) {
            n.nodeId = 0;
            for (ChainNode& c : n.children) clearIds(c);
        };
        clearIds(copy);
        parent->children.insert(parent->children.begin() + idx + 1, std::move(copy));
        finalPath = parentPath;
        finalPath.append(idx + 1);
    });
    if (!finalPath.isEmpty()) selectByPath(finalPath);
}

void MultiEffectPanel::onMove(int delta)
{
    const QList<QList<int>> paths = selectedPaths();
    if (paths.isEmpty()) return;
    QList<int> parentPath = paths.first();
    parentPath.removeLast();
    QList<int> idxs;
    for (const QList<int>& p : paths) idxs.append(p.last());
    std::sort(idxs.begin(), idxs.end());
    const int count = static_cast<int>(idxs.size());
    const int minI = idxs.first();
    const bool contiguous = (idxs.last() - minI + 1 == count);

    QList<QList<int>> newSel;
    mutateStructure([&] {
        ChainNode* parent = nodeAtPath(parentPath);
        if (parent == nullptr) return;
        const int n = static_cast<int>(parent->children.size());

        // Leaving a container (S66, finding by Patrik: if the Effect List is at the very bottom, "behind it at
        // parent level" can hardly be hit by a drop): at the EDGE of the siblings ↑/↓ moves the block one level
        // OUT — before or behind the parent container. Whole levels only, never out of the root; moving in
        // still works by dropping ONTO the container.
        const bool atEdge = contiguous && !parentPath.isEmpty() &&
                            ((delta < 0 && minI == 0) ||
                             (delta > 0 && idxs.last() == n - 1));
        if (atEdge)
        {
            QList<int> grandPath = parentPath;
            const int parentIdx = grandPath.takeLast();
            ChainNode* grand = nodeAtPath(grandPath);
            if (grand == nullptr) return;
            std::vector<ChainNode> picked;
            for (int i : idxs)
                picked.push_back(std::move(parent->children[static_cast<size_t>(i)]));
            for (int j = count - 1; j >= 0; --j)
                parent->children.erase(parent->children.begin() + idxs[j]);
            const int insertAt = delta < 0 ? parentIdx : parentIdx + 1;
            for (int k = 0; k < count; ++k)
                grand->children.insert(grand->children.begin() + insertAt + k,
                                       std::move(picked[static_cast<size_t>(k)]));
            for (int k = 0; k < count; ++k)
            {
                QList<int> np = grandPath;
                np.append(insertAt + k);
                newSel.append(np);
            }
            return;
        }

        const int newBase = std::clamp(minI + delta, 0, n - count);
        if (newBase == minI && contiguous) return;  // already there, can't move

        const QSet<int> sel(idxs.begin(), idxs.end());
        std::vector<ChainNode> picked, rest;
        for (int i = 0; i < n; ++i)
        {
            if (sel.contains(i))
                picked.push_back(std::move(parent->children[static_cast<size_t>(i)]));
            else
                rest.push_back(std::move(parent->children[static_cast<size_t>(i)]));
        }
        std::vector<ChainNode> result;
        result.reserve(static_cast<size_t>(n));
        for (int i = 0; i < newBase; ++i)
            result.push_back(std::move(rest[static_cast<size_t>(i)]));
        for (ChainNode& node : picked) result.push_back(std::move(node));
        for (int i = newBase; i < static_cast<int>(rest.size()); ++i)
            result.push_back(std::move(rest[static_cast<size_t>(i)]));
        parent->children = std::move(result);

        for (int k = 0; k < count; ++k)
        {
            QList<int> np = parentPath;
            np.append(newBase + k);
            newSel.append(np);
        }
    });
    if (!newSel.isEmpty()) selectPaths(newSel);
}

void MultiEffectPanel::setNodeEnabled(const QList<int>& path, bool enabled)
{
    if (m_host == nullptr || m_mutex == nullptr) return;
    QMutexLocker lock(m_mutex);
    if (ChainNode* node = nodeAtPath(path))
    {
        node->enabled = enabled;
        recompile();  // no structural change -> paths stay valid
    }
}

// --- Drag & drop re-parenting ------------------------------------------------

void MultiEffectPanel::onDropRequested(QTreeWidgetItem* src, QTreeWidgetItem* target,
                                       ChainDrop where)
{
    if (src == nullptr) return;
    const QList<int> srcPath = pathFromVariant(src->data(0, Qt::UserRole));
    if (srcPath.isEmpty()) return;
    QList<int> targetPath;
    if (target != nullptr) targetPath = pathFromVariant(target->data(0, Qt::UserRole));

    // Move the whole (same-level) selection as a block; if the dragged item is
    // not part of the selection, move just it.
    QList<QList<int>> srcPaths = selectedPaths();
    bool srcInSel = false;
    for (const QList<int>& p : srcPaths) if (p == srcPath) srcInSel = true;
    if (!srcInSel) srcPaths = {srcPath};

    // Defer the actual move: we are inside the tree's own dropEvent, and the
    // rebuild would delete the items the drag machinery still touches. Paths are
    // value copies, so they survive the queued hop.
    QMetaObject::invokeMethod(
        this,
        [this, srcPaths, targetPath, where] {
            QList<QList<int>> finalPaths;
            bool moved = false;
            mutateStructure(
                [&] { moved = moveNodesLocked(srcPaths, targetPath, where, finalPaths); });
            // After moving, the same double step as when inserting (see onAdd, finding by Patrik, S55): mark AND
            // build the editor. `selectPaths` sets the selection under `m_selecting`, with the selection signal
            // muted — the following `setCurrentItem` then only changes the current item and no longer triggers a
            // signal. That is why the moved node could only be edited after clicking away and back once (finding by
            // Patrik, S56, the same cause as with adding back then).
            if (moved)
            {
                selectPaths(finalPaths);
                buildPropertyEditor(currentPath());
            }
        },
        Qt::QueuedConnection);
}

bool MultiEffectPanel::moveNodesLocked(const QList<QList<int>>& srcPaths,
                                       const QList<int>& targetPath, ChainDrop where,
                                       QList<QList<int>>& finalPaths)
{
    if (m_host == nullptr || srcPaths.isEmpty()) return false;
    if (srcPaths.size() == 1)  // single node: the well-tested path
    {
        QList<int> fp;
        if (!moveNodeLocked(srcPaths.first(), targetPath, where, fp)) return false;
        finalPaths.append(fp);
        return true;
    }

    // All selected share one parent (enforced by the selection constraint).
    QList<int> srcParentPath = srcPaths.first();
    srcParentPath.removeLast();
    QList<int> srcIdxs;
    for (const QList<int>& p : srcPaths) srcIdxs.append(p.last());
    std::sort(srcIdxs.begin(), srcIdxs.end());

    // Resolve the destination parent + index (same rules as moveNodeLocked).
    QList<int> dstParentPath;
    int dstIndex = 0;
    if (targetPath.isEmpty() || where == ChainDrop::Viewport)
    {
        dstIndex = static_cast<int>(rootNode().children.size());
    }
    else
    {
        QList<int> targetParentPath = targetPath;
        const int targetIdx = targetParentPath.takeLast();
        if (where == ChainDrop::OnItem)
        {
            ChainNode* tnode = nodeAtPath(targetPath);
            if (tnode != nullptr && tnode->acceptsChildren())
            {
                dstParentPath = targetPath;
                dstIndex = static_cast<int>(tnode->children.size());
            }
            else { dstParentPath = targetParentPath; dstIndex = targetIdx + 1; }
        }
        else if (where == ChainDrop::Above) { dstParentPath = targetParentPath; dstIndex = targetIdx; }
        else { dstParentPath = targetParentPath; dstIndex = targetIdx + 1; }
    }

    // Never drop the block into one of its own subtrees.
    for (const QList<int>& sp : srcPaths)
    {
        const bool intoSub = dstParentPath.size() >= sp.size() &&
                             dstParentPath.mid(0, sp.size()) == sp;
        if (dstParentPath == sp || intoSub) return false;
    }

    // Depth rule (HG1): do not drag subtrees WITH a host group into a group.
    if (pathTouchesHostGroup(rootNode(), dstParentPath))
    {
        for (const QList<int>& sp : srcPaths)
        {
            ChainNode* srcNode = nodeAtPath(sp);
            if (srcNode != nullptr && chainHasHostGroup(*srcNode)) return false;
        }
    }

    ChainNode* srcParent = nodeAtPath(srcParentPath);
    if (srcParent == nullptr) return false;
    for (int i : srcIdxs)
        if (i < 0 || i >= static_cast<int>(srcParent->children.size())) return false;

    // Extract (asc) then erase (desc) from the source.
    std::vector<ChainNode> picked;
    for (int i : srcIdxs)
        picked.push_back(std::move(srcParent->children[static_cast<size_t>(i)]));
    for (int j = static_cast<int>(srcIdxs.size()) - 1; j >= 0; --j)
        srcParent->children.erase(srcParent->children.begin() + srcIdxs[j]);

    // Adjust the destination for the removals.
    const int sp = static_cast<int>(srcParentPath.size());
    if (dstParentPath == srcParentPath)
    {
        int before = 0;
        for (int i : srcIdxs) if (i < dstIndex) ++before;
        dstIndex -= before;
    }
    else if (dstParentPath.size() > sp && dstParentPath.mid(0, sp) == srcParentPath)
    {
        int shift = 0;
        for (int i : srcIdxs) if (i < dstParentPath[sp]) ++shift;
        dstParentPath[sp] -= shift;
    }

    ChainNode* dstParent = nodeAtPath(dstParentPath);
    if (dstParent == nullptr)
    {
        dstParent = &rootNode();
        dstParentPath = {};
        dstIndex = static_cast<int>(dstParent->children.size());
    }
    dstIndex = std::clamp(dstIndex, 0, static_cast<int>(dstParent->children.size()));
    for (int k = 0; k < static_cast<int>(picked.size()); ++k)
        dstParent->children.insert(dstParent->children.begin() + dstIndex + k,
                                   std::move(picked[static_cast<size_t>(k)]));

    for (int k = 0; k < static_cast<int>(picked.size()); ++k)
    {
        QList<int> np = dstParentPath;
        np.append(dstIndex + k);
        finalPaths.append(np);
    }
    return true;
}

bool MultiEffectPanel::moveNodeLocked(const QList<int>& srcPath,
                                      const QList<int>& targetPath, ChainDrop where,
                                      QList<int>& finalPath)
{
    if (m_host == nullptr || srcPath.isEmpty()) return false;

    QList<int> srcParentPath = srcPath;
    const int srcIdx = srcParentPath.takeLast();

    // --- Resolve the destination (parent path + insertion index) -------------
    QList<int> dstParentPath;
    int dstIndex = 0;
    if (targetPath.isEmpty() || where == ChainDrop::Viewport)
    {
        dstParentPath = {};  // dropped on empty space -> end of root
        dstIndex = static_cast<int>(rootNode().children.size());
    }
    else
    {
        QList<int> targetParentPath = targetPath;
        const int targetIdx = targetParentPath.takeLast();
        if (where == ChainDrop::OnItem)
        {
            ChainNode* tnode = nodeAtPath(targetPath);
            if (tnode != nullptr && tnode->acceptsChildren())
            {
                dstParentPath = targetPath;  // drop INTO the group (append)
                dstIndex = static_cast<int>(tnode->children.size());
            }
            else  // onto a leaf -> place right after it
            {
                dstParentPath = targetParentPath;
                dstIndex = targetIdx + 1;
            }
        }
        else if (where == ChainDrop::Above)
        {
            dstParentPath = targetParentPath;
            dstIndex = targetIdx;
        }
        else  // ChainDrop::Below
        {
            dstParentPath = targetParentPath;
            dstIndex = targetIdx + 1;
        }
    }

    // --- Guards: no self-drop / into own subtree, and no no-op ---------------
    const int sp = static_cast<int>(srcParentPath.size());
    const bool intoSubtree = dstParentPath.size() >= srcPath.size() &&
                             dstParentPath.mid(0, srcPath.size()) == srcPath;
    if (dstParentPath == srcPath || intoSubtree) return false;
    if (dstParentPath == srcParentPath && (dstIndex == srcIdx || dstIndex == srcIdx + 1))
    {
        return false;  // dropped back onto its own slot
    }

    // Depth rule (HG1): do not drag a subtree WITH a host group into a group.
    if (pathTouchesHostGroup(rootNode(), dstParentPath))
    {
        ChainNode* srcNode = nodeAtPath(srcPath);
        if (srcNode != nullptr && chainHasHostGroup(*srcNode)) return false;
    }

    // --- Extract from source, then insert (adjust dst for the removal) -------
    ChainNode* srcParent = nodeAtPath(srcParentPath);
    if (srcParent == nullptr || srcIdx < 0 ||
        srcIdx >= static_cast<int>(srcParent->children.size()))
    {
        return false;
    }
    ChainNode moved = std::move(srcParent->children[static_cast<size_t>(srcIdx)]);
    srcParent->children.erase(srcParent->children.begin() + srcIdx);

    // The erase shifts indices at/after srcIdx within srcParent's vector.
    if (dstParentPath.size() > sp && dstParentPath.mid(0, sp) == srcParentPath &&
        dstParentPath[sp] > srcIdx)
    {
        dstParentPath[sp] -= 1;  // dst lives under a sibling that shifted down
    }
    else if (dstParentPath == srcParentPath && dstIndex > srcIdx)
    {
        dstIndex -= 1;
    }

    ChainNode* dstParent = nodeAtPath(dstParentPath);
    if (dstParent == nullptr)
    {
        // Should not happen after the guards; fall back to root append.
        dstParent = &rootNode();
        dstParentPath = {};
        dstIndex = static_cast<int>(dstParent->children.size());
    }
    dstIndex = std::clamp(dstIndex, 0, static_cast<int>(dstParent->children.size()));
    dstParent->children.insert(dstParent->children.begin() + dstIndex, std::move(moved));

    finalPath = dstParentPath;
    finalPath.append(dstIndex);
    return true;
}

QTreeWidgetItem* MultiEffectPanel::itemAtPath(const QList<int>& path) const
{
    if (path.isEmpty()) return nullptr;
    QTreeWidgetItem* item = m_tree->topLevelItem(path[0]);
    for (int i = 1; i < path.size() && item != nullptr; ++i)
    {
        const int seg = path[i];
        const bool inMilk = seg >= kMilkSectionBase || path[i - 1] >= kMilkSectionBase;
        if (inMilk)
        {
            // Milk sections/elements sit at any child position (after possible
            // chain children) — search via the stored UserRole path
            QTreeWidgetItem* found = nullptr;
            for (int c = 0; c < item->childCount(); ++c)
            {
                const QList<int> childPath =
                    pathFromVariant(item->child(c)->data(0, Qt::UserRole));
                if (childPath.size() == i + 1 && childPath.last() == seg)
                {
                    found = item->child(c);
                    break;
                }
            }
            item = found;
        }
        else
        {
            item = item->child(seg);
        }
    }
    return item;
}

void MultiEffectPanel::selectByPath(const QList<int>& path)
{
    if (QTreeWidgetItem* item = itemAtPath(path))
    {
        m_tree->setCurrentItem(item);
        m_tree->scrollToItem(item);
    }
}

void MultiEffectPanel::syncMilkEyes(const QList<int>& nodePath)
{
    // Copy the state under the mutex — the UI work happens afterwards.
    bool basisOn = true;
    struct Elem
    {
        int index;
        bool enabled;
        QString name;  // sprites only (image name in the label)
    };
    std::vector<Elem> waves;
    std::vector<Elem> shapes;
    std::vector<Elem> sprites;
    {
        QMutexLocker lock(m_mutex);
        const ChainNode* n = nodeAtPath(nodePath);
        const auto* m = n ? std::get_if<MilkdropNodeParams>(&n->params) : nullptr;
        if (m == nullptr) return;
        basisOn = m->preset.basicWaveEnabled;
        for (const auto& w : m->preset.waves)
            waves.push_back({w.index, w.enabled, {}});
        for (const auto& s : m->preset.shapes)
            shapes.push_back({s.index, s.enabled, {}});
        for (const auto& sp : m->preset.sprites)
            sprites.push_back({sp.index, sp.enabled,
                               QString::fromStdString(sp.imageName)});
    }

    const auto setEye = [this](QTreeWidgetItem* el, bool on) {
        auto* eye = qobject_cast<QToolButton*>(m_tree->itemWidget(el, 1));
        if (eye == nullptr) return;
        const QSignalBlocker blocker(eye);  // no mutating back
        eye->setChecked(on);
        eye->setText(on ? QString::fromUtf8("\xF0\x9F\x91\x81")   // 👁
                        : QString::fromUtf8("\xE2\x80\x94"));      // —
    };
    const auto elemItem = [this, &nodePath](int section,
                                            int element) -> QTreeWidgetItem* {
        QList<int> p = nodePath;
        p << (kMilkSectionBase + section) << element;
        return itemAtPath(p);
    };
    const auto sectionItem = [this, &nodePath](int section) -> QTreeWidgetItem* {
        QList<int> p = nodePath;
        p << (kMilkSectionBase + section);
        return itemAtPath(p);
    };
    const auto out = [this](bool on) {
        return on ? QString() : tr(" (off)");
    };

    m_updating = true;
    int wavesOn = 0;
    if (QTreeWidgetItem* el = elemItem(1, kMilkBasisWaveElement))
    {
        el->setText(0, tr("Base waveform") + out(basisOn));
        setEye(el, basisOn);
    }
    for (int i = 0; i < static_cast<int>(waves.size()); ++i)
    {
        if (waves[static_cast<std::size_t>(i)].enabled) ++wavesOn;
        if (QTreeWidgetItem* el = elemItem(1, i))
        {
            const Elem& w = waves[static_cast<std::size_t>(i)];
            el->setText(0, tr("Wave %1").arg(w.index) + out(w.enabled));
            setEye(el, w.enabled);
        }
    }
    if (QTreeWidgetItem* sec = sectionItem(1))
        sec->setText(0, basisOn
                            ? tr("Waves (base + %1 custom active)").arg(wavesOn)
                            : tr("Waves (%1 custom active)").arg(wavesOn));

    int shapesOn = 0;
    for (int i = 0; i < static_cast<int>(shapes.size()); ++i)
    {
        if (shapes[static_cast<std::size_t>(i)].enabled) ++shapesOn;
        if (QTreeWidgetItem* el = elemItem(2, i))
        {
            const Elem& s = shapes[static_cast<std::size_t>(i)];
            el->setText(0, tr("Shape %1").arg(s.index) + out(s.enabled));
            setEye(el, s.enabled);
        }
    }
    if (QTreeWidgetItem* sec = sectionItem(2))
        sec->setText(0, tr("Shapes (%1 active)").arg(shapesOn));

    int spritesOn = 0;
    for (int i = 0; i < static_cast<int>(sprites.size()); ++i)
    {
        if (sprites[static_cast<std::size_t>(i)].enabled) ++spritesOn;
        if (QTreeWidgetItem* el = elemItem(4, i))
        {
            const Elem& sp = sprites[static_cast<std::size_t>(i)];
            el->setText(0, tr("Sprite %1 — %2").arg(sp.index).arg(sp.name) +
                               out(sp.enabled));
            setEye(el, sp.enabled);
        }
    }
    if (QTreeWidgetItem* sec = sectionItem(4))
        sec->setText(0, tr("Sprites (%1 active)").arg(spritesOn));
    m_updating = false;
}

void MultiEffectPanel::renameLocked(ChainNode& n, std::string fresh)
{
    if (!n.isHostGroup() || m_host == nullptr)
    {
        n.displayName = std::move(fresh);
        return;
    }
    // Host group (S82): the name is the ID for the Host Switcher — keep it unique
    // (taken → next free counter) and carry it into every switcher list like an
    // IDE refactoring
    if (fresh.empty()) fresh = effectTypeName(n.params);
    const std::string old = n.displayName;
    const std::string free = freeHostGroupName(rootNode(), fresh, &n);
    n.displayName = free;
    if (old != free) (void)renameHostGroupInSwitchers(rootNode(), old, free);
}

void MultiEffectPanel::onItemChanged(QTreeWidgetItem* item, int column)
{
    if (m_updating || item == nullptr) return;
    const QList<int> path = pathFromVariant(item->data(0, Qt::UserRole));
    if (column == 0)
    {
        // Column 0 is the editable name (enable lives on the eye toggle now).
        const std::string name = item->text(0).toStdString();
        mutate(path, [&](ChainNode& n) { renameLocked(n, name); },
               /*changesPreset=*/false);
    }
    else if (column == 3)
    {
        const std::string desc = item->text(3).toStdString();
        mutate(path, [&](ChainNode& n) { n.description = desc; },
               /*changesPreset=*/false);
    }
}

void MultiEffectPanel::onSelectionChanged()
{
    enforceSameLevelSelection();
    buildPropertyEditor(currentPath());
}

QList<QList<int>> MultiEffectPanel::selectedPaths() const
{
    QList<QList<int>> out;
    const QList<QTreeWidgetItem*> items = m_tree->selectedItems();
    for (QTreeWidgetItem* it : items)
    {
        const QList<int> p = pathFromVariant(it->data(0, Qt::UserRole));
        if (!p.isEmpty()) out.append(p);
    }
    if (out.isEmpty())
    {
        const QList<int> cur = currentPath();
        if (!cur.isEmpty()) out.append(cur);
    }
    std::sort(out.begin(), out.end(), [](const QList<int>& a, const QList<int>& b) {
        for (int i = 0; i < a.size() && i < b.size(); ++i)
            if (a[i] != b[i]) return a[i] < b[i];
        return a.size() < b.size();
    });
    return out;
}

void MultiEffectPanel::enforceSameLevelSelection()
{
    if (m_selecting) return;
    QTreeWidgetItem* anchor = m_tree->currentItem();
    if (anchor == nullptr) return;
    QList<int> anchorParent = pathFromVariant(anchor->data(0, Qt::UserRole));
    if (anchorParent.isEmpty()) return;
    anchorParent.removeLast();  // the effect-list level of the anchor

    m_selecting = true;
    for (QTreeWidgetItem* it : m_tree->selectedItems())
    {
        QList<int> p = pathFromVariant(it->data(0, Qt::UserRole));
        QList<int> parent = p;
        if (!parent.isEmpty()) parent.removeLast();
        if (p.isEmpty() || parent != anchorParent) it->setSelected(false);
    }
    m_selecting = false;
}

void MultiEffectPanel::selectPaths(const QList<QList<int>>& paths)
{
    m_selecting = true;
    m_tree->clearSelection();
    QTreeWidgetItem* last = nullptr;
    for (const QList<int>& p : paths)
    {
        if (QTreeWidgetItem* it = itemAtPath(p))
        {
            it->setSelected(true);
            last = it;
        }
    }
    m_selecting = false;
    if (last != nullptr)
    {
        m_tree->setCurrentItem(last);
        m_tree->scrollToItem(last);
    }
}

// =============================================================================
// Property editor
// =============================================================================

void MultiEffectPanel::clearPropertyEditor()
{
    // Delete the whole editor page at once — deleting just layout items left the
    // nested QFormLayout's widgets alive (they stacked up → overlap + lag).
    delete m_propPage;
    m_propPage = nullptr;
    updateMinimumWidth();
}

#if defined(_MSC_VER)
#pragma warning(push)
// The per-type `else if (auto* p = std::get_if<...>)` chain intentionally
// reuses `p` in mutually-exclusive branches — harmless shadowing.
#pragma warning(disable : 4456)
#endif
void MultiEffectPanel::addImageRow(
    QFormLayout* form, const QList<int>& path, const std::string& filename,
    const std::string& imageData,
    std::function<void(ChainNode&, std::string, std::string)> set)
{
    // Image nodes (Picture · Picture II · Texer · Texer II) carry the image embedded as base64, so that an
    // .lvfx chain stands on its own. Until S53 the panel only showed WHETHER that had worked — nothing could
    // be selected (Patrik's requirement from S50, brought forward here).
    auto* row = new QWidget(m_propContainer);
    auto* hl = new QHBoxLayout(row);
    hl->setContentsMargins(0, 0, 0, 0);

    const bool embedded = !imageData.empty();
    auto* label = new QLabel(row);
    label->setWordWrap(true);
    label->setText(embedded
                       ? tr("✓ %1 (embedded, %2 KB)")
                             .arg(QString::fromStdString(filename).isEmpty()
                                      ? tr("(no name)")
                                      : QFileInfo(QString::fromStdString(filename))
                                            .fileName(),
                                  QString::number(imageData.size() * 3 / 4096))
                       : (filename.empty()
                              ? tr("⚠ no image")
                              : tr("⚠ not found: %1")
                                    .arg(QString::fromStdString(filename))));

    auto* chooseBtn = new QToolButton(row);
    chooseBtn->setText(tr("Choose…"));
    chooseBtn->setToolTip(tr("Pick an image file; it is embedded into the chain "
                             "so the preset stays self-contained."));
    connect(chooseBtn, &QToolButton::clicked, this, [this, path, set]() {
        const QString file = QFileDialog::getOpenFileName(
            this, tr("Choose image"), imageStartDir(),
            tr("Images (*.bmp *.jpg *.jpeg *.png *.gif);;All files (*)"));
        if (file.isEmpty()) return;
        QFile f(file);
        if (!f.open(QIODevice::ReadOnly))
        {
            QMessageBox::warning(this, tr("Image"),
                                 tr("Could not read:\n%1").arg(file));
            return;
        }
        const std::string data = f.readAll().toBase64().toStdString();
        f.close();
        const std::string name = QFileInfo(file).fileName().toStdString();
        mutate(path, [&](ChainNode& n) { set(n, name, data); });
        QMetaObject::invokeMethod(
            this, [this, path] { buildPropertyEditor(path); }, Qt::QueuedConnection);
    });

    auto* clearBtn = new QToolButton(row);
    clearBtn->setText(tr("Clear"));
    clearBtn->setToolTip(tr("Drop the embedded image (the node then draws nothing)"));
    clearBtn->setEnabled(embedded || !filename.empty());
    connect(clearBtn, &QToolButton::clicked, this, [this, path, set]() {
        mutate(path, [&](ChainNode& n) { set(n, std::string{}, std::string{}); });
        QMetaObject::invokeMethod(
            this, [this, path] { buildPropertyEditor(path); }, Qt::QueuedConnection);
    });

    hl->addWidget(label, 1);
    hl->addWidget(chooseBtn);
    hl->addWidget(clearBtn);
    form->addRow(tr("Image"), row);
}

void MultiEffectPanel::addKernelGrid(QFormLayout* form, const QList<int>& path,
                                     const std::array<int, 49>& kernel)
{
    // 7x7 lattice (r_convolution): one spin box per cell, center highlighted.
    // Until S53 the kernel was not reachable at all — imported presets carried
    // it, but it could never be adjusted.
    auto* grid = new QWidget(m_propContainer);
    auto* gl = new QGridLayout(grid);
    gl->setContentsMargins(0, 0, 0, 0);
    gl->setSpacing(2);

    for (int i = 0; i < 49; ++i)
    {
        auto* cell = new QSpinBox(grid);
        cell->setRange(-9999, 9999);
        cell->setValue(kernel[static_cast<std::size_t>(i)]);
        cell->setButtonSymbols(QAbstractSpinBox::NoButtons);
        cell->setAlignment(Qt::AlignCenter);
        cell->setMinimumWidth(38);
        if (i == 24)  // center = the pixel itself
        {
            QFont f = cell->font();
            f.setBold(true);
            cell->setFont(f);
            cell->setToolTip(tr("Centre tap — the pixel itself"));
        }
        connect(cell, QOverload<int>::of(&QSpinBox::valueChanged), this,
                [this, path, i](int v) {
                    mutate(path, [&](ChainNode& n) {
                        std::get<ConvolutionParams>(n.params)
                            .kernel[static_cast<std::size_t>(i)] = v;
                    });
                });
        gl->addWidget(cell, i / 7, i % 7);
    }

    auto* resetBtn = new QToolButton(grid);
    resetBtn->setText(tr("Identity"));
    resetBtn->setToolTip(tr("Reset to the neutral kernel (centre 1, rest 0)"));
    connect(resetBtn, &QToolButton::clicked, this, [this, path]() {
        mutate(path, [](ChainNode& n) {
            auto& k = std::get<ConvolutionParams>(n.params).kernel;
            k.fill(0);
            k[24] = 1;
        });
        QMetaObject::invokeMethod(
            this, [this, path] { buildPropertyEditor(path); }, Qt::QueuedConnection);
    });
    gl->addWidget(resetBtn, 7, 0, 1, 7);

    grid->setToolTip(tr("7×7 convolution kernel (row-major). The weighted sum is "
                        "divided by 'Scale' and shifted by 'Bias'."));
    form->addRow(tr("Kernel"), grid);
}

void MultiEffectPanel::addGradientStops(QFormLayout* form, const QList<int>& path,
                                        const std::vector<int>& stopPos,
                                        const std::vector<uint32_t>& stopColor)
{
    // Nodes of the color map: position 0..255 + color. Both vectors
    // run in parallel — every change keeps them equally long.
    auto* box = new QWidget(m_propContainer);
    auto* vl = new QVBoxLayout(box);
    vl->setContentsMargins(0, 0, 0, 0);
    vl->setSpacing(2);

    const int count = static_cast<int>(std::min(stopPos.size(), stopColor.size()));
    for (int si = 0; si < count; ++si)
    {
        auto* rowW = new QWidget(box);
        auto* rl = new QHBoxLayout(rowW);
        rl->setContentsMargins(0, 0, 0, 0);

        auto* pos = new QSpinBox(rowW);
        pos->setRange(0, 255);
        pos->setValue(stopPos[static_cast<std::size_t>(si)]);
        pos->setToolTip(tr("Input value this stop sits at (0..255)"));
        connect(pos, QOverload<int>::of(&QSpinBox::valueChanged), this,
                [this, path, si](int v) {
                    mutate(path, [&](ChainNode& n) {
                        auto& ps = std::get<ColorMapParams>(n.params).stopPos;
                        if (si < static_cast<int>(ps.size()))
                            ps[static_cast<std::size_t>(si)] = v;
                    });
                });

        const uint32_t initC = stopColor[static_cast<std::size_t>(si)];
        auto* sw = new QPushButton(rowW);
        sw->setFixedSize(40, 20);
        sw->setStyleSheet(QString("background:%1").arg(colorFromU32(initC).name()));
        connect(sw, &QPushButton::clicked, this, [this, path, si, initC, sw]() {
            const QColor picked = QColorDialog::getColor(colorFromU32(initC), this);
            if (!picked.isValid()) return;
            const uint32_t c = u32FromColor(picked);
            sw->setStyleSheet(QString("background:%1").arg(picked.name()));
            mutate(path, [&](ChainNode& n) {
                auto& cs = std::get<ColorMapParams>(n.params).stopColor;
                if (si < static_cast<int>(cs.size()))
                    cs[static_cast<std::size_t>(si)] = c;
            });
        });

        auto* del = new QToolButton(rowW);
        del->setText(QString::fromUtf8("−"));
        del->setToolTip(tr("Remove this stop"));
        connect(del, &QToolButton::clicked, this, [this, path, si]() {
            mutate(path, [&](ChainNode& n) {
                auto& p = std::get<ColorMapParams>(n.params);
                if (si < static_cast<int>(p.stopPos.size()))
                    p.stopPos.erase(p.stopPos.begin() + si);
                if (si < static_cast<int>(p.stopColor.size()))
                    p.stopColor.erase(p.stopColor.begin() + si);
            });
            QMetaObject::invokeMethod(
                this, [this, path] { buildPropertyEditor(path); }, Qt::QueuedConnection);
        });

        rl->addWidget(pos);
        rl->addWidget(sw);
        rl->addWidget(del);
        rl->addStretch(1);
        vl->addWidget(rowW);
    }

    auto* addBtn = new QToolButton(box);
    addBtn->setText(tr("+ stop"));
    connect(addBtn, &QToolButton::clicked, this, [this, path]() {
        mutate(path, [](ChainNode& n) {
            auto& p = std::get<ColorMapParams>(n.params);
            // Append behind the last node — only for readability:
            // `buildColorMapLut` sorts and clamps by itself anyway.
            const int last = p.stopPos.empty() ? -1 : p.stopPos.back();
            p.stopPos.push_back(std::min(255, last + 32));
            p.stopColor.push_back(0xFFFFFF);
        });
        QMetaObject::invokeMethod(
            this, [this, path] { buildPropertyEditor(path); }, Qt::QueuedConnection);
    });
    vl->addWidget(addBtn);

    box->setToolTip(tr("Gradient stops: input position 0..255 and its colour. The "
                       "host interpolates a 256-entry lookup table between them; "
                       "the order in this list does not matter (stops are sorted "
                       "when the table is built)."));
    form->addRow(tr("Gradient stops"), box);
}

bool MultiEffectPanel::askPresetToSave(const QStringList& all, QString& outName,
                                       QStringList& outFields)
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Save preset"));
    auto* lay = new QVBoxLayout(&dlg);

    lay->addWidget(new QLabel(tr("Name:"), &dlg));
    auto* nameEdit = new QLineEdit(&dlg);
    lay->addWidget(nameEdit);

    lay->addWidget(new QLabel(
        tr("Fields to store — unchecked ones stay untouched when the preset is "
           "loaded (that is how a figure keeps the node's colour):"),
        &dlg));

    // One check box per field; the list comes generically from the serializer
    // (node: `nodeToJson`, Milkdrop element: `waveToJson` …).
    auto* listWidget = new QListWidget(&dlg);
    for (const QString& key : all)
    {
        auto* item = new QListWidgetItem(key, listWidget);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Checked);
    }
    listWidget->setMinimumHeight(180);
    lay->addWidget(listWidget, 1);

    auto* toggleRow = new QHBoxLayout();
    auto* allBtn = new QPushButton(tr("All"), &dlg);
    auto* noneBtn = new QPushButton(tr("None"), &dlg);
    toggleRow->addWidget(allBtn);
    toggleRow->addWidget(noneBtn);
    toggleRow->addStretch(1);
    lay->addLayout(toggleRow);
    const auto setAll = [listWidget](Qt::CheckState state) {
        for (int i = 0; i < listWidget->count(); ++i)
            listWidget->item(i)->setCheckState(state);
    };
    connect(allBtn, &QPushButton::clicked, &dlg,
            [setAll] { setAll(Qt::Checked); });
    connect(noneBtn, &QPushButton::clicked, &dlg,
            [setAll] { setAll(Qt::Unchecked); });

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                         &dlg);
    lay->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() != QDialog::Accepted) return false;
    outName = nameEdit->text().trimmed();
    if (outName.isEmpty()) return false;

    outFields.clear();
    for (int i = 0; i < listWidget->count(); ++i)
        if (listWidget->item(i)->checkState() == Qt::Checked)
            outFields.append(listWidget->item(i)->text());
    if (outFields.isEmpty())
    {
        QMessageBox::warning(this, tr("Save preset"),
                             tr("A preset without a single field would do nothing "
                                "when loaded."));
        return false;
    }
    return true;
}

namespace
{
/// State row of the preset combo (index 0): "(none)" without a name, otherwise the
/// edited preset.
QString presetStatusText(const QString& changedPreset)
{
    return changedPreset.isEmpty()
               ? MultiEffectPanel::tr("(none)")
               : MultiEffectPanel::tr("(unsaved) – %1").arg(changedPreset);
}

// --- View of a preset row (S83) -------------------------------------------
//
// A preset row applies to the whole node (section < 0) or to a part
// of a Milkdrop node: section 1 = Custom Wave, 2 = Custom Shape, 4 = Sprite
// (`element` = index in the respective vector, counted as in splitMilkPath) or
// the sections 0 = Code and 5 = Parameters (`element` = -1).

/// Type key of the view (empty = no preset path).
QString viewTypeKey(const EffectParams& params, int section)
{
    namespace np = lumi::multieffect::nodepresets;
    switch (section)
    {
    case -1: return effectTypeKey(params);
    case 1: return QString::fromLatin1(np::kMilkWave);
    case 2: return QString::fromLatin1(np::kMilkShape);
    case 4: return QString::fromLatin1(np::kMilkSprite);
    case 0: return QString::fromLatin1(np::kMilkCode);
    case 5: return QString::fromLatin1(np::kMilkParams);
    default: return {};
    }
}

/// Fields of the Milkdrop sections Code (0) and Parameters (5) from the
/// preset document. Parameters = all scalar fields EXCEPT code, shaders,
/// element lists and meta — that is base values, base waveform, styling,
/// the "previous" switches, ruleset.
QJsonObject readMilkSection(const lumi::milkdrop::PresetState& preset, int section)
{
    const QJsonObject all =
        lumi::milkdrop::presetToJson(preset).value(QStringLiteral("preset")).toObject();
    static const QStringList kCode = {QStringLiteral("perFrameInit"),
                                      QStringLiteral("perFrame"), QStringLiteral("perPixel")};
    QJsonObject o;
    if (section == 0)
    {
        for (const QString& k : kCode) o[k] = all.value(k);
        return o;
    }
    static const QStringList kNoParameters = {
        QStringLiteral("warpShader"), QStringLiteral("compShader"), QStringLiteral("waves"),
        QStringLiteral("shapes"),     QStringLiteral("sprites"),    QStringLiteral("name"),
        QStringLiteral("generation"), QStringLiteral("psVersion")};
    o = all;
    for (const QString& k : kCode + kNoParameters) o.remove(k);
    return o;
}

/// The fields of the view, WITHOUT the frame (node: type/name/description/enabled/
/// children, element: index/enabled) — exactly what a file carries.
/// Empty = the element does not exist (any more).
QJsonObject readView(const ChainNode& n, int section, int element)
{
    namespace md = lumi::milkdrop;
    QJsonObject o;
    if (section < 0)
    {
        o = nodeToJson(n);
        for (const QString& frame : lumi::multieffect::nodepresets::nodeFrameKeys())
            o.remove(frame);
        return o;
    }
    const auto* mp = std::get_if<MilkdropNodeParams>(&n.params);
    if (mp == nullptr) return {};
    if (section == 0 || section == 5) return readMilkSection(mp->preset, section);
    if (element < 0) return {};
    const auto e = static_cast<std::size_t>(element);
    if (section == 1 && e < mp->preset.waves.size()) o = md::waveToJson(mp->preset.waves[e]);
    else if (section == 2 && e < mp->preset.shapes.size())
        o = md::shapeToJson(mp->preset.shapes[e]);
    else if (section == 4 && e < mp->preset.sprites.size())
        o = md::spriteToJson(mp->preset.sprites[e]);
    else return {};
    o.remove(QStringLiteral("index"));
    o.remove(QStringLiteral("enabled"));
    return o;
}

/// Writes `jsonFields` back into the view; the frame stays as it is.
void writeView(ChainNode& n, int section, int element, const QJsonObject& jsonFields,
                    QStringList* report)
{
    namespace md = lumi::milkdrop;
    if (section < 0)
    {
        QJsonObject o = jsonFields;
        o[QStringLiteral("type")] = effectTypeKey(n.params);
        n.params = nodeFromJson(o, report).params;
        // The song slot belongs to the node, not to the params (S82) — readView
        // returns it as well, so it must be written back here too (S87: otherwise a
        // preset with a song script lost exactly that script).
        if (jsonFields.contains(QStringLiteral("songCode")))
            n.songCode = jsonFields.value(QStringLiteral("songCode")).toString().toStdString();
        return;
    }
    auto* mp = std::get_if<MilkdropNodeParams>(&n.params);
    if (mp == nullptr) return;
    if (section == 0 || section == 5)
    {
        // Over the whole preset document: the fields of the section on top,
        // everything else (waves, shaders, name …) travels along unchanged.
        QJsonObject doc = md::presetToJson(mp->preset);
        QJsonObject pr = doc.value(QStringLiteral("preset")).toObject();
        for (auto it = jsonFields.constBegin(); it != jsonFields.constEnd(); ++it)
            pr[it.key()] = it.value();
        doc[QStringLiteral("preset")] = pr;
        mp->preset = md::presetFromJson(doc, report);
        ++mp->revision;
        return;
    }
    if (element < 0) return;
    const auto e = static_cast<std::size_t>(element);
    const auto oversampling = [&jsonFields](QJsonObject o) {
        for (auto it = jsonFields.constBegin(); it != jsonFields.constEnd(); ++it)
            o[it.key()] = it.value();
        return o;
    };
    if (section == 1 && e < mp->preset.waves.size())
        mp->preset.waves[e] = md::waveFromJson(oversampling(md::waveToJson(mp->preset.waves[e])));
    else if (section == 2 && e < mp->preset.shapes.size())
        mp->preset.shapes[e] = md::shapeFromJson(oversampling(md::shapeToJson(mp->preset.shapes[e])));
    else if (section == 4 && e < mp->preset.sprites.size())
        mp->preset.sprites[e] =
            md::spriteFromJson(oversampling(md::spriteToJson(mp->preset.sprites[e])));
    else return;
    ++mp->revision;  // like milkOf: the renderer only takes over new revisions
}

QString markerKey(std::uint64_t nodeId, int section, int element)
{
    return QStringLiteral("%1/%2/%3").arg(nodeId).arg(section).arg(element);
}
}  // namespace

void MultiEffectPanel::markPresetChanged(const QString& key)
{
    auto it = m_presetMarkers.find(key);
    if (it == m_presetMarkers.end() || it->changed) return;
    it->changed = true;
    if (m_presetCombo == nullptr || m_presetComboKey != key) return;
    const QSignalBlocker blocker(m_presetCombo.data());
    m_presetCombo->setItemText(0, presetStatusText(it->name));
    m_presetCombo->setCurrentIndex(0);
}

void MultiEffectPanel::addPresetRow(QFormLayout* form, const QList<int>& path,
                                    const QList<int>& rawPath, const EffectParams& params,
                                    int section, int element)
{
    namespace np = lumi::multieffect::nodepresets;
    const QString typeKey = viewTypeKey(params, section);
    if (typeKey.isEmpty()) return;

    std::uint64_t nodeId = 0;
    {
        QMutexLocker lock(m_mutex);
        const ChainNode* node = nodeAtPath(path);
        if (node == nullptr) return;
        // Base wave & co. are not elements with a field set of their own.
        if (section >= 0 && readView(*node, section, element).isEmpty()) return;
        nodeId = node->nodeId;
    }
    const QString key = markerKey(nodeId, section, element);
    // Rebuild via the FULL tree path — otherwise the editor would leave
    // the element view after loading.
    const auto rebuild = [this, rawPath] {
        QMetaObject::invokeMethod(
            this, [this, rawPath] { buildPropertyEditor(rawPath); }, Qt::QueuedConnection);
    };

    auto* row = new QWidget(m_propContainer);
    auto* hl = new QHBoxLayout(row);
    hl->setContentsMargins(0, 0, 0, 0);

    const std::vector<np::Entry> entries = np::list(typeKey);
    const auto entryNamed = [entries](const QString& name) {
        if (name.isEmpty()) return -1;
        for (std::size_t i = 0; i < entries.size(); ++i)
            if (entries[i].name == name) return static_cast<int>(i);
        return -1;
    };
    // Marker of the view (S83): forget a preset that has been deleted in the
    // meantime, otherwise the combo would show a name without a file.
    PresetMarker marker = m_presetMarkers.value(key);
    const int markerIdx = entryNamed(marker.name);
    if (markerIdx < 0 && !marker.name.isEmpty())
    {
        m_presetMarkers.remove(key);
        marker = {};
    }

    auto* combo = new QComboBox(row);
    combo->setObjectName(QStringLiteral("knotenPreset"));
    // Index 0 = state without a matching entry: "(none)" or, as soon as a
    // loaded preset has been edited, "(unsaved) – Name".
    combo->addItem(presetStatusText(marker.changed ? marker.name : QString()));
    for (const np::Entry& e : entries)
        combo->addItem(e.builtin ? e.name : e.name + QStringLiteral(" *"));
    {
        const QSignalBlocker blocker(combo);
        combo->setCurrentIndex(markerIdx >= 0 && !marker.changed ? markerIdx + 1 : 0);
    }
    m_presetCombo = combo;
    m_presetComboKey = key;
    combo->setToolTip(section < 0
                          ? tr("Named parameter sets for this node type (* = your own). "
                               "Loading replaces every stored field including the scripts.")
                          : tr("Named parameter sets for this element type (* = your own). "
                               "Loading replaces every stored field including the scripts."));

    auto* saveBtn = new QToolButton(row);
    // Icon instead of "Save as…" (S78): the row must be able to shrink to
    // kFieldMinWidth — combo + two icon buttons fit, text does not.
    saveBtn->setText(QString::fromUtf8("💾"));
    saveBtn->setToolTip(tr("Save as… — store the current parameters under a name"));
    auto* delBtn = new QToolButton(row);
    delBtn->setObjectName(QStringLiteral("knotenPresetLoeschen"));
    delBtn->setText(QString::fromUtf8("🗑"));
    delBtn->setToolTip(tr("Delete the selected preset (your own only)"));
    // Target of the deletion: the selected entry; for "(unsaved) – Name" the
    // preset the state originates from.
    const auto targetEntry = [this, combo, key, entryNamed]() {
        const int i = combo->currentIndex() - 1;
        return i >= 0 ? i : entryNamed(m_presetMarkers.value(key).name);
    };
    const auto deletable = [entries](int i) {
        return i >= 0 && i < static_cast<int>(entries.size()) &&
               !entries[static_cast<std::size_t>(i)].builtin;
    };
    delBtn->setEnabled(deletable(targetEntry()));

    hl->addWidget(combo, 1);
    hl->addWidget(saveBtn);
    hl->addWidget(delBtn);

    connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this, path, section, element, nodeId, key, typeKey, entries, delBtn,
             targetEntry, deletable, rebuild](int idx) {
                delBtn->setEnabled(deletable(targetEntry()));
                const int i = idx - 1;  // Index 0 is the state row
                if (i < 0 || i >= static_cast<int>(entries.size())) return;
                const np::Entry& e = entries[static_cast<std::size_t>(i)];

                // Fresh from the model: the file is laid ON TOP, a partial preset (figure)
                // leaves the remaining fields as they are.
                QJsonObject jsonFields;
                {
                    QMutexLocker lock(m_mutex);
                    const ChainNode* node = nodeAtPath(path);
                    if (node == nullptr) return;
                    jsonFields = readView(*node, section, element);
                }
                QStringList report;
                if (!np::loadJson(e.path, typeKey, jsonFields, &report))
                {
                    // Dialog directly (like ConfigPanel): panels can only be operated in
                    // windowed mode — the full-screen rule from S52
                    // (MainWindow::reportProblem) does not apply here.
                    QMessageBox::warning(
                        this, tr("Preset"),
                        tr("Preset '%1' could not be loaded.\n%2")
                            .arg(e.name, report.join(QLatin1Char('\n'))));
                    return;
                }
                // One mutation: under renderMutex + recompileChain. No undo —
                // the chain panel is not attached to the CommandBus.
                mutate(path, [&](ChainNode& n) {
                    writeView(n, section, element, jsonFields, &report);
                });
                // After mutate: that has just set the marker to changed.
                m_presetMarkers[key] = PresetMarker{e.name, false, nodeId, section, element};
                // All values have changed — rebuild the editor (not from within
                // the signal, otherwise the widget dies beneath us).
                rebuild();
            });

    connect(saveBtn, &QToolButton::clicked, this,
            [this, path, section, element, nodeId, key, typeKey, rebuild]() {
                // Read fresh from the model: the editor's snapshot dates from when it was
                // built, control movements made since then are missing in it.
                QJsonObject jsonFields;
                {
                    QMutexLocker lock(m_mutex);
                    const ChainNode* node = nodeAtPath(path);
                    if (node == nullptr) return;
                    jsonFields = readView(*node, section, element);
                }
                QStringList all = jsonFields.keys();
                all.sort(Qt::CaseInsensitive);

                QString name;
                QStringList fields;
                if (!askPresetToSave(all, name, fields)) return;

                QString written;
                if (!np::saveJson(name, typeKey, jsonFields, fields, &written))
                {
                    QMessageBox::warning(this, tr("Preset"),
                                         tr("Preset '%1' could not be saved.").arg(name));
                    return;
                }
                // The file name is sanitized (sanitize) — the combo lists it that way.
                m_presetMarkers[key] = PresetMarker{
                    QFileInfo(written).completeBaseName(), false, nodeId, section, element};
                rebuild();
            });

    connect(delBtn, &QToolButton::clicked, this,
            [this, key, entries, targetEntry, deletable, rebuild]() {
                const int i = targetEntry();
                if (!deletable(i)) return;
                const np::Entry& e = entries[static_cast<std::size_t>(i)];
                if (QMessageBox::question(
                        this, tr("Delete preset"),
                        tr("Delete the preset '%1' for good?").arg(e.name)) !=
                    QMessageBox::Yes)
                    return;
                if (!np::remove(e))
                {
                    QMessageBox::warning(
                        this, tr("Preset"),
                        tr("Preset '%1' could not be deleted.").arg(e.name));
                    return;
                }
                if (m_presetMarkers.value(key).name == e.name)
                    m_presetMarkers.remove(key);
                rebuild();
            });

    form->addRow(tr("Preset"), row);
}

void MultiEffectPanel::buildPropertyEditor(const QList<int>& rawPath)
{
    clearPropertyEditor();
    if (m_host == nullptr || rawPath.isEmpty()) return;

    // Split the Milkdrop section/element (display children) off the real chain path:
    // all mutation lambdas below capture the cleaned `path` —
    // sentinels never reach nodeAtPath. milkElem >= 0 = single-element view.
    const MilkPathInfo milkPath = splitMilkPath(rawPath);
    const int milkSection = milkPath.section;
    const int milkElem = milkPath.element;
    if (milkPath.nodePath.isEmpty()) return;
    const QList<int> path = milkPath.nodePath;

    EffectParams params;
    std::string nodeName;
    std::string nodeDesc;
    std::string nodeSong;
    bool nodeScriptsActive = true;
    std::vector<FieldModulation> nodeMods;  // F4 (S85)
    bool nodeModsActive = true;
    uint64_t nodeId = 0;
    {
        QMutexLocker lock(m_mutex);
        ChainNode* node = nodeAtPath(path);
        if (node == nullptr) return;
        params = node->params;
        nodeName = node->displayName;
        nodeDesc = node->description;
        nodeSong = node->songCode;
        nodeScriptsActive = node->scriptsActive;
        nodeMods = node->mods;
        nodeModsActive = node->modsActive;
        nodeId = node->nodeId;
    }

    m_propPage = new QWidget(m_propContainer);
    auto* form = new QFormLayout(m_propPage);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    // Label and field stay side by side; if the dock is too narrow,
    // one scrolls from the labels to the fields (S78, Patrik's requirement).
    // The outer margin comes from m_propLayout, not from here.
    form->setRowWrapPolicy(QFormLayout::DontWrapRows);
    form->setContentsMargins(0, 0, 0, 0);

    // Presets (Knoten-Parameter-Konzept §3, stage 1): one row for EVERY node type — the store works via
    // effectTypeKey + nodeToJson and does not know a single type by name. Only in the real node view:
    // Milkdrop sections/elements are navigation items without params of their own.
    if (milkSection < 0 && milkElem < 0) addPresetRow(form, path, rawPath, params);
    // Milkdrop elements (S83, Patrik's decision E3a): type keys of their own,
    // milkWave/milkShape/milkSprite — only in the single view.
    else if (milkElem >= 0) addPresetRow(form, path, rawPath, params, milkSection, milkElem);
    // Milkdrop sections Code and Parameters (S83, Patrik's request): per_frame/
    // per_pixel templates and settings such as styling/"previous" switches.
    else if (milkSection == 0 || milkSection == 5)
        addPresetRow(form, path, rawPath, params, milkSection, -1);

    // Editable name + free-text description (commit on Enter / focus-out).
    auto addLine = [&](const QString& label, const QString& value,
                       std::function<void(ChainNode&, std::string)> set) {
        auto* edit = new QLineEdit(value, m_propPage);
        connect(edit, &QLineEdit::editingFinished, this, [this, path, set, edit]() {
            const std::string t = edit->text().toStdString();
            // Name/description: not part of a node preset
            mutate(path, [&](ChainNode& n) { set(n, t); },
                   /*changesPreset=*/false);
        });
        form->addRow(label, edit);
    };
    addLine(tr("Name"), QString::fromStdString(nodeName),
            [this](ChainNode& n, std::string v) { renameLocked(n, v); });
    addLine(tr("Description"), QString::fromStdString(nodeDesc),
            [](ChainNode& n, std::string v) { n.description = std::move(v); });

    // Switch "Script active" (S83, Patrik's decision E1a): ONE field on the node
    // for all types with EEL slots. The Effect List keeps its "Use list
    // code" (AVS field), Milkdrop has its scripts in the preset.
    if (milkSection < 0 && milkElem < 0 && hasScriptSwitch(params))
    {
        auto* box = new QCheckBox(m_propContainer);
        box->setObjectName(QStringLiteral("scriptsActive"));
        box->setChecked(nodeScriptsActive);
        const QString tip =
            tr("Off: the node runs as if its script slots (Init/Frame/Beat/Point, "
               "Song) were empty. The code stays stored; shaders are not affected.");
        box->setToolTip(tip);
        connect(box, &QCheckBox::toggled, this, [this, path](bool v) {
            // Frame of the node, not part of a preset
            mutate(path, [v](ChainNode& n) { n.scriptsActive = v; },
                   /*changesPreset=*/false);
        });
        form->addRow(tr("Script active"), box);
        if (QWidget* l = form->labelForField(box)) l->setToolTip(tip);
    }

    // Switch "Modulation active" (F4, S85, decision E5): a node switch of its own
    // next to "Script active" — visible as soon as the node carries
    // modulations (set by the "~" button on the field row).
    if (milkSection < 0 && milkElem < 0 && !nodeMods.empty())
    {
        auto* box = new QCheckBox(m_propContainer);
        box->setObjectName(QStringLiteral("modulationActive"));
        box->setChecked(nodeModsActive);
        const QString tip = tr("Off: all modulations of this node rest, every field shows its "
                               "slider value. The modulations stay stored.");
        box->setToolTip(tip);
        connect(box, &QCheckBox::toggled, this, [this, path](bool v) {
            mutate(path, [v](ChainNode& n) { n.modsActive = v; },
                   /*changesPreset=*/false);
        });
        form->addRow(tr("Modulation active"), box);
        if (QWidget* l = form->labelForField(box)) l->setToolTip(tip);
    }

    // --- row helpers (each connects to a typed mutation) ---------------------
    //
    // Every field row passes its FIELD NAME as the first argument (§10). It is the key into the generated
    // table `FieldDocs.cpp`, whose texts come from the Doxygen comments on the `…Params` fields — so the text
    // exists in exactly one place, and a field without an explanation is noticed by the guard, not by the
    // user. The name is deliberately not the label: labels are translated and freely worded.
    const QString fieldTypeKey = effectTypeKey(params);
    auto addRow = [&](const char* field, const QString& label, QWidget* widget,
                      const QString& explicitTip = QString()) {
        const QString tip =
            explicitTip.isEmpty()
                ? fielddocs::tooltip(fieldTypeKey, QLatin1String(field))
                : explicitTip;
        if (!tip.isEmpty()) widget->setToolTip(tip);
        // Field name as objectName (S83): tests and probes find the field
        // by its contract name instead of by its position in the form.
        if (widget->objectName().isEmpty()) widget->setObjectName(QLatin1String(field));
        // Block F, F4 (S85): modulatable fields get a "~" button on the right
        // (highlighted when assigned) and the live display of the
        // modulated value. Only in the real node view.
        const ft::Type* modType = ft::type(params);
        const ft::Field* modField =
            modType != nullptr ? ft::fieldByJson(*modType, field) : nullptr;
        if (milkSection < 0 && milkElem < 0 && modField != nullptr &&
            ft::canModulate(*modType, *modField))
        {
            const std::string fieldName(field);
            const bool isColor = modField->kind == ft::Kind::Color;  // F4b (S86)
            auto* row = new QWidget(m_propPage);
            auto* hl = new QHBoxLayout(row);
            hl->setContentsMargins(0, 0, 0, 0);
            hl->setSpacing(4);
            hl->addWidget(widget, 1);
            auto* live = new QLabel(row);
            live->setObjectName(QStringLiteral("modLive_") + QLatin1String(field));
            live->setToolTip(tr("Current value with modulation"));
            QFont tiny = live->font();
            tiny.setPointSizeF(tiny.pointSizeF() * 0.85);
            live->setFont(tiny);
            hl->addWidget(live);
            auto* button = new QToolButton(row);
            button->setObjectName(QStringLiteral("mod_") + QLatin1String(field));
            button->setText(QStringLiteral("~"));
            button->setCheckable(true);
            bool occupied = false;
            for (const FieldModulation& m : nodeMods) occupied = occupied || m.field == fieldName;
            button->setChecked(occupied);
            button->setToolTip(tr("Modulate this field without a formula (audio, beat or LFO)"));
            hl->addWidget(button);
            // QPointer: mutate can rebuild the page, then the button is gone
            connect(button, &QToolButton::clicked, this,
                    [this, path, fieldName, label, isColor,
                     button = QPointer<QToolButton>(button)](bool) {
                        FieldModulation m;
                        m.field = fieldName;
                        bool present = false;
                        {
                            QMutexLocker lock(m_mutex);
                            if (const ChainNode* n = nodeAtPath(path))
                                for (const FieldModulation& x : n->mods)
                                    if (x.field == fieldName)
                                    {
                                        m = x;
                                        present = true;
                                    }
                        }
                        const int e = editModulation(this, label, m, isColor);
                        if (e == 1)
                        {
                            mutate(path, [&](ChainNode& n) {
                                for (FieldModulation& x : n.mods)
                                    if (x.field == fieldName)
                                    {
                                        x = m;
                                        return;
                                    }
                                n.mods.push_back(m);
                            }, /*changesPreset=*/false);
                        }
                        else if (e == 2 && present)
                        {
                            mutate(path, [&](ChainNode& n) {
                                std::erase_if(n.mods, [&](const FieldModulation& x) {
                                    return x.field == fieldName;
                                });
                            }, /*changesPreset=*/false);
                        }
                        if (button) button->setChecked(e == 1 || (e == 0 && present));
                    });
            // Live display: only reads what the runtime computes anyway (~10 Hz)
            auto* clock = new QTimer(row);
            clock->setInterval(100);
            connect(clock, &QTimer::timeout, live, [this, live, nodeId, fieldName, isColor]() {
                if (m_host == nullptr || m_mutex == nullptr) return;
                std::optional<double> w;
                {
                    QMutexLocker lock(m_mutex);
                    w = m_host->modulatedValue(nodeId, fieldName);
                }
                if (!w)
                    live->setText(QString());
                else if (isColor)  // color: as #RRGGBB
                    live->setText(QStringLiteral("→ #%1").arg(
                        static_cast<uint>(*w) & 0xFFFFFFu, 6, 16, QLatin1Char('0')));
                else
                    live->setText(QStringLiteral("→ %1").arg(*w, 0, 'g', 4));
            });
            clock->start();
            widget = row;
        }
        form->addRow(label, widget);
        // The hint belongs on the label too — whoever does not understand the name
        // hovers there first, not over the control.
        if (!tip.isEmpty())
            if (QWidget* l = form->labelForField(widget)) l->setToolTip(tip);
    };
    auto addInt = [&](const char* field, const QString& label, int value, int lo,
                      int hi, std::function<void(ChainNode&, int)> set,
                      const QString& tip = QString()) {
        auto* spin = new QSpinBox(m_propContainer);
        spin->setRange(lo, hi);
        spin->setValue(value);
        connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), this,
                [this, path, set](int v) {
                    mutate(path, [&](ChainNode& n) { set(n, v); });
                });
        addRow(field, label, spin, tip);
    };
    auto addDouble = [&](const char* field, const QString& label, double value,
                         double lo, double hi, double step,
                         std::function<void(ChainNode&, double)> set,
                         const QString& tip = QString()) {
        auto* spin = new QDoubleSpinBox(m_propContainer);
        spin->setRange(lo, hi);
        spin->setSingleStep(step);
        spin->setDecimals(3);
        spin->setValue(value);
        connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
                [this, path, set](double v) {
                    mutate(path, [&](ChainNode& n) { set(n, v); });
                });
        addRow(field, label, spin, tip);
    };
    // `after` runs AFTER the mutation, outside the lock — for UI follow-ups
    // such as syncMilkEyes (SSOT: the tree eye follows the panel check box, S76).
    auto addBool = [&](const char* field, const QString& label, bool value,
                       std::function<void(ChainNode&, bool)> set,
                       const QString& tip = QString(),
                       std::function<void()> after = {}) {
        auto* box = new QCheckBox(m_propContainer);
        box->setChecked(value);
        connect(box, &QCheckBox::toggled, this, [this, path, set, after](bool v) {
            mutate(path, [&](ChainNode& n) { set(n, v); });
            if (after) after();
        });
        addRow(field, label, box, tip);
    };
    auto addColor = [&](const char* field, const QString& label, uint32_t value,
                        std::function<void(ChainNode&, uint32_t)> set) {
        auto* btn = new QPushButton(m_propContainer);
        auto paint = [btn](uint32_t c) {
            btn->setText(QString("#%1").arg(c, 6, 16, QChar('0')).toUpper());
            btn->setStyleSheet(QString("background:%1").arg(colorFromU32(c).name()));
        };
        paint(value);
        connect(btn, &QPushButton::clicked, this, [this, path, set, paint, value]() {
            const QColor picked = QColorDialog::getColor(colorFromU32(value), this);
            if (!picked.isValid()) return;
            const uint32_t c = u32FromColor(picked);
            paint(c);
            mutate(path, [&](ChainNode& n) { set(n, c); });
        });
        addRow(field, label, btn);
    };
    // Like addDouble, but for CLASS A values: the default is the value of the
    // reference renderer, every deviation measurably moves the image away from AVS.
    // The row says so (Patrik's decision §8.4) — otherwise one cannot tell later
    // from a preset why it is out of line in the calibration.
    auto addRefDouble = [&](const char* field, const QString& label, double value,
                            double lo, double hi, double step, double reference,
                            int decimals,
                            std::function<void(ChainNode&, double)> set) {
        auto* spin = new QDoubleSpinBox(m_propContainer);
        spin->setRange(lo, hi);
        spin->setSingleStep(step);
        spin->setDecimals(decimals);
        spin->setValue(value);
        auto* lbl = new QLabel(label, m_propContainer);
        const auto mark = [lbl, label, reference](double v) {
            const bool off = std::abs(v - reference) > 1e-6;
            lbl->setText(off ? label + QStringLiteral(" ⚠") : label);
            lbl->setToolTip(off ? tr("Differs from the AVS reference value (%1) — "
                                     "this node no longer matches the original.")
                                      .arg(reference)
                                : tr("AVS reference value"));
        };
        mark(value);
        connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
                [this, path, set, mark](double v) {
                    mark(v);
                    mutate(path, [&](ChainNode& n) { set(n, v); });
                });
        // Here the label carries the reference hint, which changes with the
        // value (⚠) — so the §10 text only goes on the control.
        const QString tip = fielddocs::tooltip(fieldTypeKey, QLatin1String(field));
        if (!tip.isEmpty()) spin->setToolTip(tip);
        form->addRow(lbl, spin);
    };
    // Hint row for CLASS A nodes with a parameter script. The ⚠ on the
    // controls only sees FIXED deviations — it cannot know what a frame script
    // computes. That is why the node says so here of its own accord.
    auto addReferenceNote = [&](bool scripted) {
        auto* note = new QLabel(m_propContainer);
        note->setWordWrap(true);
        note->setText(scripted
                          ? tr("⚠ This node mirrors AVS line by line. Its script "
                               "recomputes the values every frame — the reference "
                               "match no longer holds.")
                          : tr("This node mirrors AVS line by line. A script here "
                               "departs from the reference."));
        form->addRow(note);
    };
    auto addEnum = [&](const char* field, const QString& label, int index,
                       const QStringList& items,
                       std::function<void(ChainNode&, int)> set) {
        auto* combo = new QComboBox(m_propContainer);
        combo->addItems(items);
        combo->setCurrentIndex(index);
        connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this, path, set](int v) {
                    mutate(path, [&](ChainNode& n) { set(n, v); });
                });
        addRow(field, label, combo);
    };
    // Color table: one color field per entry plus add/remove. Access to the vector comes in as a function,
    // so that EVERY node with a palette shares the same row (SuperScope, Metaballs 3D, Tentacles 3D) —
    // changing the length means rebuilding the editor, hence the deferred call.
    auto addColorTable = [&](const char* field, const QString& label,
                             const std::vector<uint32_t>& colors,
                             std::function<std::vector<uint32_t>&(ChainNode&)> access,
                             const QString& toolTip) {
        auto* colorsWidget = new QWidget(m_propContainer);
        // Grid instead of a row (S78): N color fields in ONE row made the
        // page wider with every color. One wrap per kColorsPerRow, the
        // +/− buttons in a row of their own below.
        constexpr int kColorsPerRow = 4;  // 4x24 + 3x3 < kFieldMinWidth
        auto* grid = new QGridLayout(colorsWidget);
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setSpacing(3);
        for (int ci = 0; ci < static_cast<int>(colors.size()); ++ci)
        {
            const uint32_t initC = colors[static_cast<size_t>(ci)];
            auto* sw = new QPushButton(colorsWidget);
            sw->setFixedSize(24, 20);
            sw->setStyleSheet(QString("background:%1").arg(colorFromU32(initC).name()));
            connect(sw, &QPushButton::clicked, this,
                    [this, path, ci, initC, sw, access]() {
                        const QColor picked =
                            QColorDialog::getColor(colorFromU32(initC), this);
                        if (!picked.isValid()) return;
                        const uint32_t c = u32FromColor(picked);
                        sw->setStyleSheet(QString("background:%1").arg(picked.name()));
                        mutate(path, [&](ChainNode& n) {
                            std::vector<uint32_t>& cs = access(n);
                            if (ci < static_cast<int>(cs.size()))
                                cs[static_cast<size_t>(ci)] = c;
                        });
                    });
            grid->addWidget(sw, ci / kColorsPerRow, ci % kColorsPerRow);
        }
        auto* addC = new QToolButton(colorsWidget);
        addC->setText("+");
        addC->setToolTip(tr("Add color"));
        connect(addC, &QToolButton::clicked, this, [this, path, access]() {
            mutate(path, [&](ChainNode& n) { access(n).push_back(0xFFFFFF); });
            QMetaObject::invokeMethod(
                this, [this, path] { buildPropertyEditor(path); }, Qt::QueuedConnection);
        });
        auto* delC = new QToolButton(colorsWidget);
        delC->setText(QString::fromUtf8("−"));
        delC->setToolTip(tr("Remove last color"));
        connect(delC, &QToolButton::clicked, this, [this, path, access]() {
            mutate(path, [&](ChainNode& n) {
                std::vector<uint32_t>& cs = access(n);
                if (!cs.empty()) cs.pop_back();
            });
            QMetaObject::invokeMethod(
                this, [this, path] { buildPropertyEditor(path); }, Qt::QueuedConnection);
        });
        auto* buttons = new QHBoxLayout();
        buttons->addWidget(addC);
        buttons->addWidget(delC);
        buttons->addStretch();
        const int rows = (static_cast<int>(colors.size()) + kColorsPerRow - 1) /
                           kColorsPerRow;
        grid->addLayout(buttons, rows, 0, 1, kColorsPerRow);
        grid->setColumnStretch(kColorsPerRow, 1);  // fields left-aligned
        addRow(field, label, colorsWidget, toolTip);
    };
    // Milkdrop sections replace the reference at the bottom with their original set
    // (finding S42: a generic table did not properly fit any slot)
    QString scriptRef = scriptReferenceHtml(params);
    const QHash<QString, lumi::scriptedit::SymCat> symbolCategories = moduleCategories(params);

    // Global conflict set: globals this node's init declares that another node's
    // init also declares (Skript_Variablen_Konzept §6.3) — flagged red in init.
    QSet<QString> initConflicts;
    {
        QSet<QString> cur, others;
        addInitGlobalWrites(nodeInitCode(params), cur);
        if (!cur.isEmpty() && m_host != nullptr && m_mutex != nullptr)
        {
            QMutexLocker lock(m_mutex);
            const ChainNode* node = nodeAtPath(path);
            collectInitGlobalsExcept(rootNode(), node, others);
        }
        for (const QString& g : cur)
            if (others.contains(g)) initConflicts.insert(g);
    }

    // Origin of a foreign import (S72) — ONE row for EVERY node capable of import, no longer only for
    // Shadertoy. Display only: the fields belong to the import, they are not changed by hand. Without a
    // visible license, foreign shaders slip unnoticed into `.lvfx` files that are passed on (Patrik's
    // requirement, S71).
    auto addOrigin = [&](const ImportOrigin& h) {
        if (h.empty()) return;
        const QString name = h.name.empty() ? tr("(untitled)")
                                            : QString::fromStdString(h.name);
        const QString autor = h.author.empty() ? tr("unknown")
                                               : QString::fromStdString(h.author);
        const QString license = h.license.empty()
                                   ? tr("unknown")
                                   : QString::fromStdString(h.license);
        QString text = tr("%1 by %2 — licence: %3").arg(name, autor, license);
        if (!h.url.empty())
            text += QStringLiteral("\n") + QString::fromStdString(h.url);
        auto* meta = new QLabel(text, m_propContainer);
        meta->setWordWrap(true);
        meta->setTextInteractionFlags(Qt::TextBrowserInteraction);
        meta->setToolTip(tr("Origin of the imported content. This licence applies "
                            "when passing the preset on."));
        form->addRow(meta);
    };

    auto addScript = [&](const char* field, const QString& label,
                         const std::string& value,
                         std::function<void(ChainNode&, std::string)> set,
                         const QString& hint = QString(),
                         const QString& slot = QString()) {
        const bool isInit = QLatin1String(field) == QLatin1String("initCode") ||
                            QLatin1String(field) == QLatin1String("perFrameInit");
        const QSet<QString> conflicts = isInit ? initConflicts : QSet<QString>{};
        // S85: the ⓘ page starts with the timing of THIS slot
        const QString slotRef =
            slotScopeHtml(fieldTypeKey, QLatin1String(field), label, slot) + scriptRef;
        auto* edit = new QPlainTextEdit(m_propContainer);
        edit->setPlainText(QString::fromStdString(value));
        edit->setPlaceholderText(tr("EEL expression"));
        edit->setLineWrapMode(QPlainTextEdit::NoWrap);
        edit->setMinimumHeight(54);
        edit->setMaximumHeight(200);  // taller inline; full editing via Expand
        QFont mono(QStringLiteral("Consolas"));
        mono.setStyleHint(QFont::Monospace);
        edit->setFont(mono);
        new EelHighlighter(edit->document(), conflicts, symbolCategories);
        connect(edit, &QPlainTextEdit::textChanged, this, [this, path, set, edit]() {
            const std::string text = edit->toPlainText().toStdString();
            mutate(path, [&](ChainNode& n) { set(n, text); });
        });

        // Header: label + reference (ⓘ) and expand-to-large-editor (⤢) buttons.
        auto* header = new QWidget(m_propContainer);
        auto* hl = new QHBoxLayout(header);
        hl->setContentsMargins(0, 0, 0, 0);
        auto* headerRow = new QLabel(label, header);
        headerRow->setToolTip(hint);  // empty = the hint of the box (field table) applies
        hl->addWidget(headerRow);
        hl->addStretch(1);
        auto* varsBtn = new QToolButton(header);
        varsBtn->setText(QString::fromUtf8("ⓘ"));  // ⓘ
        varsBtn->setToolTip(tr("Show this module's script variables"));
        auto* expandBtn = new QToolButton(header);
        expandBtn->setText(QString::fromUtf8("⤢"));  // ⤢
        expandBtn->setToolTip(tr("Expand to a large, resizable editor"));
        hl->addWidget(varsBtn);
        hl->addWidget(expandBtn);
        connect(varsBtn, &QToolButton::clicked, this,
                [this, slotRef]() { showScriptReference(this, slotRef); });
        // Large editor with Apply/Beautify (S69): Apply writes into the inline field
        // (textChanged -> mutate -> recompileChain) and probes the EEL syntax
        // synchronously in the dialect of the node (Milkdrop vs. AVS — eel.div limit).
        const bool milkDialect = fieldTypeKey == QLatin1String("milkdrop");
        connect(expandBtn, &QToolButton::clicked, this,
                [this, edit, label, slotRef, conflicts, milkDialect, symbolCategories]() {
                    lumi::scriptedit::ScriptEditorHooks hooks;
                    hooks.moduleCategories = symbolCategories;
                    hooks.apply = [edit, milkDialect](const QString& t) -> QString {
                        edit->setPlainText(t);  // textChanged -> mutate
                        const auto probe = lumi::eel::transpile(
                            t.toStdString(), milkDialect
                                                 ? lumi::eel::Dialect::Milkdrop
                                                 : lumi::eel::Dialect::Avs);
                        return probe.ok ? QString()
                                        : QString::fromStdString(probe.error);
                    };
                    hooks.beautify = [](const QString& t) {
                        return QString::fromStdString(lumi::scripting::beautifyEel(
                            t.toStdString(),
                            lumi::scriptedit::formatOptionsFromSettings()));
                    };
                    QString out;
                    if (openScriptEditor(this, label, edit->toPlainText(), slotRef,
                                         out, conflicts, /*eelHighlight=*/true,
                                         hooks))
                    {
                        edit->setPlainText(out);  // triggers textChanged -> mutate
                    }
                });

        auto* box = new QWidget(m_propContainer);
        auto* v = new QVBoxLayout(box);
        v->setContentsMargins(0, 0, 0, 0);
        v->addWidget(header);
        v->addWidget(edit);
        // A script row builds its label itself (with ⓘ/⤢) and takes up the whole
        // width — there is no label column here to which `addRow` could attach the
        // hint. So directly onto the box: field and heading then both show it.
        const QString tip = fielddocs::tooltip(fieldTypeKey, QLatin1String(field));
        if (!tip.isEmpty()) box->setToolTip(tip);
        form->addRow(box);
    };
    auto addGradient = [&](const char* field, const QString& label,
                           const std::string& value,
                           std::function<void(ChainNode&, std::string)> set) {
        auto* combo = new QComboBox(m_propContainer);
        lumi::modules::ColorGradientModule grad;
        for (const std::string& name : grad.presetNames())
            combo->addItem(QString::fromStdString(name));
        combo->setCurrentText(QString::fromStdString(value));
        connect(combo, &QComboBox::currentTextChanged, this,
                [this, path, set](const QString& t) {
                    const std::string name = t.toStdString();
                    mutate(path, [&](ChainNode& n) { set(n, name); });
                });
        addRow(field, label, combo);
    };
    auto addText = [&](const char* field, const QString& label,
                       const std::string& value,
                       std::function<void(ChainNode&, std::string)> set,
                       const QString& tip = QString()) {
        auto* edit = new QLineEdit(QString::fromStdString(value), m_propContainer);
        connect(edit, &QLineEdit::editingFinished, this, [this, path, set, edit]() {
            const std::string t = edit->text().toStdString();
            mutate(path, [&](ChainNode& n) { set(n, t); });
        });
        addRow(field, label, edit, tip);
    };
    // Font selection list (S86, Patrik's request): all installed fonts, still
    // freely editable — imported presets carry names that need not be installed
    // here. Empty = default font. Text and Lyrics nodes.
    auto addFontFace = [&](const char* field, const QString& label, const std::string& value,
                           std::function<void(ChainNode&, std::string)> set) {
        auto* font = new QFontComboBox(m_propContainer);
        font->setEditable(true);
        font->setInsertPolicy(QComboBox::NoInsert);
        font->lineEdit()->setPlaceholderText(tr("(default font)"));
        {
            const QSignalBlocker rest(font);
            if (value.empty())
            {
                font->setCurrentIndex(-1);
                font->clearEditText();
            }
            else
            {
                font->setCurrentText(QString::fromStdString(value));
            }
        }
        const auto apply = [this, path, set](const QString& name) {
            const std::string v = name.trimmed().toStdString();
            mutate(path, [&](ChainNode& n) { set(n, v); });
        };
        connect(font, &QComboBox::textActivated, this, apply);
        connect(font->lineEdit(), &QLineEdit::editingFinished, this,
                [font, apply]() { apply(font->currentText()); });
        addRow(field, label, font);
    };
    // Foreign-language code editor (GLSL, strand S): like addScript with ⓘ reference
    // and ⤢ large editor, but WITHOUT the EEL highlighter (wrong coloring) and
    // with a freely selectable reference page + tooltip. `exportName` (S69) =
    // file name suggestion `preset_name.module.glsl` for Import…/Export…
    // `templateKey` (S83) = `<contract>[/<velocityLevel>]`: the part before the `/` is the
    // shader contract, the whole is the key of the shader templates.
    auto addCodeEditor = [&](const QString& label, const std::string& value,
                             const QString& placeholder, const QString& refHtml,
                             const QString& toolTip, int minHeight,
                             const QString& exportName,
                             const QString& templateKey,
                             std::function<void(ChainNode&, std::string)> set) {
        auto* edit = new QPlainTextEdit(m_propContainer);
        edit->setPlainText(QString::fromStdString(value));
        edit->setPlaceholderText(placeholder);
        edit->setLineWrapMode(QPlainTextEdit::NoWrap);
        edit->setMinimumHeight(minHeight);
        edit->setMaximumHeight(minHeight * 3);
        QFont mono(QStringLiteral("Consolas"));
        mono.setStyleHint(QFont::Monospace);
        edit->setFont(mono);
        connect(edit, &QPlainTextEdit::textChanged, this, [this, path, set, edit]() {
            const std::string text = edit->toPlainText().toStdString();
            mutate(path, [&](ChainNode& n) { set(n, text); });
        });
        auto* header = new QWidget(m_propContainer);
        auto* hl = new QHBoxLayout(header);
        hl->setContentsMargins(0, 0, 0, 0);
        hl->addWidget(new QLabel(label, header));
        hl->addStretch(1);
        auto* refBtn = new QToolButton(header);
        refBtn->setText(QString::fromUtf8("ⓘ"));
        refBtn->setToolTip(tr("Show reference (uniforms, audio, buffers)"));
        auto* expandBtn = new QToolButton(header);
        expandBtn->setText(QString::fromUtf8("⤢"));
        expandBtn->setToolTip(tr("Open in large, resizable editor"));
        hl->addWidget(refBtn);
        hl->addWidget(expandBtn);
        connect(refBtn, &QToolButton::clicked, this,
                [this, refHtml]() { showScriptReference(this, refHtml); });
        // Large editor with Apply/Beautify (S69): GLSL only compiles in the
        // render thread — the dialog polls for the driver error of the node
        // afterwards (#line 1: line numbers of the user code, as in the panel).
        connect(expandBtn, &QToolButton::clicked, this,
                [this, edit, label, refHtml, path, exportName, templateKey]() {
                    lumi::scriptedit::ScriptEditorHooks hooks;
                    hooks.exportFileName = exportName;
                    hooks.contractKey = templateKey.section(QLatin1Char('/'), 0, 0);
                    hooks.templateKey = templateKey;
                    // Fetch the origin NOW, not when the row is built: an import made
                    // in the meantime should appear in the export (S72).
                    hooks.originHeader = originHeaderFor(path);
                    hooks.apply = [edit](const QString& t) -> QString {
                        edit->setPlainText(t);  // textChanged -> mutate
                        return {};
                    };
                    hooks.pollError = [this, path]() -> QString {
                        if (m_host == nullptr || m_mutex == nullptr) return {};
                        uint64_t nodeId = 0;
                        {
                            QMutexLocker lock(m_mutex);
                            if (ChainNode* n = nodeAtPath(path)) nodeId = n->nodeId;
                        }
                        return QString::fromStdString(m_host->shadertoyError(nodeId))
                            .left(600);
                    };
                    hooks.beautify = [](const QString& t) {
                        return QString::fromStdString(lumi::scripting::beautifyGlsl(
                            t.toStdString(),
                            lumi::scriptedit::formatOptionsFromSettings()));
                    };
                    QString out;
                    if (openScriptEditor(this, label, edit->toPlainText(), refHtml,
                                         out, {}, /*eelHighlight=*/false, hooks))
                    {
                        edit->setPlainText(out);  // triggers textChanged -> mutate
                    }
                });
        auto* box = new QWidget(m_propContainer);
        auto* v = new QVBoxLayout(box);
        v->setContentsMargins(0, 0, 0, 0);
        v->addWidget(header);
        v->addWidget(edit);
        if (!toolTip.isEmpty()) box->setToolTip(toolTip);
        form->addRow(box);
    };

    const QStringList kBlendNames = {"Ignore", "Replace", "50/50", "Maximum",
                                     "Additive", "Sub 1-2", "Sub 2-1", "EveryLine",
                                     "EveryPixel", "XOR", "Adjustable", "Multiply",
                                     "Buffer", "Minimum"};

    // --- per-type fields -----------------------------------------------------
    if (auto* p = std::get_if<ListParams>(&params))
    {
        addBool("clearEveryFrame", tr("Clear each frame"), p->clearEveryFrame,
                [](ChainNode& n, bool v) { std::get<ListParams>(n.params).clearEveryFrame = v; });
        addEnum("blendIn", tr("Blend In"), static_cast<int>(p->blendIn), trTable(kBlendNames),
                [](ChainNode& n, int v) { std::get<ListParams>(n.params).blendIn = static_cast<BlendMode>(v); });
        addEnum("blendOut", tr("Blend Out"), static_cast<int>(p->blendOut), trTable(kBlendNames),
                [](ChainNode& n, int v) { std::get<ListParams>(n.params).blendOut = static_cast<BlendMode>(v); });
        addInt("inAdjustAlpha", tr("In Alpha"), p->inAdjustAlpha, 0, 255,
               [](ChainNode& n, int v) { std::get<ListParams>(n.params).inAdjustAlpha = v; });
        addInt("outAdjustAlpha", tr("Out Alpha"), p->outAdjustAlpha, 0, 255,
               [](ChainNode& n, int v) { std::get<ListParams>(n.params).outAdjustAlpha = v; });
        // Only relevant when the matching blend is "Buffer": pool slot + invert.
        addInt("bufferIn", tr("In Buffer"), p->bufferIn, 0, 7,
               [](ChainNode& n, int v) { std::get<ListParams>(n.params).bufferIn = v; });
        addInt("bufferOut", tr("Out Buffer"), p->bufferOut, 0, 7,
               [](ChainNode& n, int v) { std::get<ListParams>(n.params).bufferOut = v; });
        addBool("bufferInInvert", tr("In Buffer invert"), p->bufferInInvert,
                [](ChainNode& n, bool v) { std::get<ListParams>(n.params).bufferInInvert = v; });
        addBool("bufferOutInvert", tr("Out Buffer invert"), p->bufferOutInvert,
                [](ChainNode& n, bool v) { std::get<ListParams>(n.params).bufferOutInvert = v; });
        addBool("onBeatRender", tr("OnBeat render"), p->onBeatRender,
                [](ChainNode& n, bool v) { std::get<ListParams>(n.params).onBeatRender = v; });
        addInt("onBeatFrames", tr("OnBeat frames"), p->onBeatFrames, 1, 200,
               [](ChainNode& n, int v) { std::get<ListParams>(n.params).onBeatFrames = v; });
        addBool("useCode", tr("Use list code"), p->useCode,
                [](ChainNode& n, bool v) { std::get<ListParams>(n.params).useCode = v; });
        addScript("initCode", tr("Init code"), p->initCode,
                  [](ChainNode& n, std::string v) { std::get<ListParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame code"), p->frameCode,
                  [](ChainNode& n, std::string v) { std::get<ListParams>(n.params).frameCode = std::move(v); });
    }
    else if (auto* p = std::get_if<ClearParams>(&params))
    {
        addColor("color", tr("Color"), p->color, [](ChainNode& n, uint32_t v) { std::get<ClearParams>(n.params).color = v; });
        addBool("onlyFirst", tr("Only first frame"), p->onlyFirst, [](ChainNode& n, bool v) { std::get<ClearParams>(n.params).onlyFirst = v; });
        const QStringList kClearBlendNames = {tr("Replace"), tr("Additive"),
                                              tr("50/50"), tr("Line blend")};
        addEnum("blend", tr("Blend"), p->blend, kClearBlendNames, [](ChainNode& n, int v) { std::get<ClearParams>(n.params).blend = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<ClearParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<ClearParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<ClearParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<FadeoutParams>(&params))
    {
        addInt("fadeLen", tr("Fade length"), p->fadeLen, 0, 92, [](ChainNode& n, int v) { std::get<FadeoutParams>(n.params).fadeLen = v; });
        addColor("color", tr("Target color"), p->color, [](ChainNode& n, uint32_t v) { std::get<FadeoutParams>(n.params).color = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<FadeoutParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<FadeoutParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<FadeoutParams>(n.params).beatCode = std::move(v); });
    }
    else if (std::holds_alternative<InvertParams>(params))
    {
        form->addRow(new QLabel(tr("(no parameters)"), m_propContainer));
    }
    else if (auto* p = std::get_if<BrightnessParams>(&params))
    {
        addInt("red", tr("Red"), p->red, -4096, 4096, [](ChainNode& n, int v) { std::get<BrightnessParams>(n.params).red = v; });
        addInt("green", tr("Green"), p->green, -4096, 4096, [](ChainNode& n, int v) { std::get<BrightnessParams>(n.params).green = v; });
        addInt("blue", tr("Blue"), p->blue, -4096, 4096, [](ChainNode& n, int v) { std::get<BrightnessParams>(n.params).blue = v; });
        addBool("exclude", tr("Exclude color"), p->exclude, [](ChainNode& n, bool v) { std::get<BrightnessParams>(n.params).exclude = v; });
        addColor("color", tr("Exclude"), p->color, [](ChainNode& n, uint32_t v) { std::get<BrightnessParams>(n.params).color = v; });
        addInt("distance", tr("Distance"), p->distance, 0, 255, [](ChainNode& n, int v) { std::get<BrightnessParams>(n.params).distance = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<BrightnessParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<BrightnessParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<BrightnessParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<FastBrightnessParams>(&params))
    {
        addEnum("dir", tr("Mode"), p->dir, trTable(QStringList{"x2", "x0.5", "off"}), [](ChainNode& n, int v) { std::get<FastBrightnessParams>(n.params).dir = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<FastBrightnessParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<FastBrightnessParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<FastBrightnessParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<BlurParams>(&params))
    {
        addEnum("strength", tr("Strength"), p->strength - 1, trTable(QStringList{"Light", "Normal", "Heavy"}),
                [](ChainNode& n, int v) { std::get<BlurParams>(n.params).strength = v + 1; });
        addBool("roundUp", tr("Round up"), p->roundUp, [](ChainNode& n, bool v) { std::get<BlurParams>(n.params).roundUp = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<BlurParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<BlurParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<BlurParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<MirrorParams>(&params))
    {
        auto setModeBit = [](int bit) {
            return [bit](ChainNode& n, bool v) {
                int& m = std::get<MirrorParams>(n.params).mode;
                m = v ? (m | bit) : (m & ~bit);
            };
        };
        addBool("mode", tr("Top -> Bottom"), (p->mode & 1) != 0, setModeBit(1));
        addBool("mode", tr("Bottom -> Top"), (p->mode & 2) != 0, setModeBit(2));
        addBool("mode", tr("Left -> Right"), (p->mode & 4) != 0, setModeBit(4));
        addBool("mode", tr("Right -> Left"), (p->mode & 8) != 0, setModeBit(8));
        addBool("onBeatRandom", tr("OnBeat random"), p->onBeatRandom, [](ChainNode& n, bool v) { std::get<MirrorParams>(n.params).onBeatRandom = v; });
        addBool("smooth", tr("Smooth transition"), p->smooth, [](ChainNode& n, bool v) { std::get<MirrorParams>(n.params).smooth = v; });
        addInt("slower", tr("Slower (frames/step)"), p->slower, 1, 16, [](ChainNode& n, int v) { std::get<MirrorParams>(n.params).slower = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<MirrorParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<MirrorParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<MirrorParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<OnBeatClearParams>(&params))
    {
        addColor("color", tr("Color"), p->color, [](ChainNode& n, uint32_t v) { std::get<OnBeatClearParams>(n.params).color = v; });
        addInt("everyNBeats", tr("Every N beats"), p->everyNBeats, 1, 100, [](ChainNode& n, int v) { std::get<OnBeatClearParams>(n.params).everyNBeats = v; });
        addBool("blend", tr("Blend (50/50)"), p->blend, [](ChainNode& n, bool v) { std::get<OnBeatClearParams>(n.params).blend = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<OnBeatClearParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<OnBeatClearParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<OnBeatClearParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<ColorfadeParams>(&params))
    {
        addInt("faderR", tr("Fader R"), p->faderR, -32, 32, [](ChainNode& n, int v) { std::get<ColorfadeParams>(n.params).faderR = v; });
        addInt("faderG", tr("Fader G"), p->faderG, -32, 32, [](ChainNode& n, int v) { std::get<ColorfadeParams>(n.params).faderG = v; });
        addInt("faderB", tr("Fader B"), p->faderB, -32, 32, [](ChainNode& n, int v) { std::get<ColorfadeParams>(n.params).faderB = v; });
        addInt("beatFaderR", tr("Beat Fader R"), p->beatFaderR, -32, 32, [](ChainNode& n, int v) { std::get<ColorfadeParams>(n.params).beatFaderR = v; });
        addInt("beatFaderG", tr("Beat Fader G"), p->beatFaderG, -32, 32, [](ChainNode& n, int v) { std::get<ColorfadeParams>(n.params).beatFaderG = v; });
        addInt("beatFaderB", tr("Beat Fader B"), p->beatFaderB, -32, 32, [](ChainNode& n, int v) { std::get<ColorfadeParams>(n.params).beatFaderB = v; });
        addInt("onBeatFrames", tr("Beat frames"), p->onBeatFrames, 1, 200, [](ChainNode& n, int v) { std::get<ColorfadeParams>(n.params).onBeatFrames = v; });
        addBool("slowFade", tr("Slow fade"), p->slowFade, [](ChainNode& n, bool v) { std::get<ColorfadeParams>(n.params).slowFade = v; });
        addBool("onBeatRandom", tr("Random on beat"), p->onBeatRandom, [](ChainNode& n, bool v) { std::get<ColorfadeParams>(n.params).onBeatRandom = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<ColorfadeParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<ColorfadeParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<ColorfadeParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<ColorModifierParams>(&params))
    {
        addBool("recompute", tr("Recompute/frame"), p->recompute, [](ChainNode& n, bool v) { std::get<ColorModifierParams>(n.params).recompute = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<ColorModifierParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<ColorModifierParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<ColorModifierParams>(n.params).beatCode = std::move(v); });
        addScript("levelCode", tr("Level"), p->levelCode, [](ChainNode& n, std::string v) { std::get<ColorModifierParams>(n.params).levelCode = std::move(v); });
    }
    else if (auto* p = std::get_if<MovementParams>(&params))
    {
        addBool("rectCoords", tr("Rect coords"), p->rectCoords, [](ChainNode& n, bool v) { std::get<MovementParams>(n.params).rectCoords = v; });
        addBool("wrap", tr("Wrap"), p->wrap, [](ChainNode& n, bool v) { std::get<MovementParams>(n.params).wrap = v; });
        addBool("blend", tr("Blend (50/50)"), p->blend, [](ChainNode& n, bool v) { std::get<MovementParams>(n.params).blend = v; });
        addBool("subpixel", tr("Bilinear filtering"), p->subpixel,
                [](ChainNode& n, bool v) { std::get<MovementParams>(n.params).subpixel = v; },
                tr("Intermediate values when sampling — in the preset the field is "
                   "called `subpixel`, the AVS dialog shows the same label. "
                   "Off: the nearest pixel, hard edges. On: the "
                   "four neighbours blended like AVS BLEND4, smooth transitions — "
                   "visible mainly when stretching and squeezing."));
        const QStringList kSourceMappedNames = {tr("Off"), tr("On (scatter)"),
                                                tr("Off, toggle on beat"),
                                                tr("On, toggle on beat")};
        addEnum("sourceMapped", tr("Source mapped"), p->sourceMapped, kSourceMappedNames, [](ChainNode& n, int v) { std::get<MovementParams>(n.params).sourceMapped = v; });
        // r_trans builtins WITHOUT eval_desc: pure pixel index remappings for which
        // there is no d/r formula. If one is selected, the point code is not
        // evaluated (S35).
        addEnum("builtinRemap", tr("Builtin remap"), p->builtinRemap == 7 ? 2 : p->builtinRemap,
                {tr("Off (use code)"), tr("Slight fuzzify"), tr("Blocky partial out")},
                [](ChainNode& n, int v) {
                    std::get<MovementParams>(n.params).builtinRemap =
                        v == 2 ? 7 : v;  // 0 · 1 · 7 are the real values
                });
        addScript("code", tr("Point code"), p->code, [](ChainNode& n, std::string v) { std::get<MovementParams>(n.params).code = std::move(v); });
        // Finding by Patrik (S53, movement3b.lvfx): a beat reversal in the point code
        // can NOT take effect here — for two reasons. The editor announces it, otherwise
        // the next person runs into it again.
        {
            auto* note = new QLabel(
                tr("Movement builds a STATIC table: the point code runs once per "
                   "size/text change, not per frame (like AVS r_trans). A value "
                   "that changes over time — a beat counter, say — cannot move "
                   "the image here. Use Dynamic Movement for that: it evaluates "
                   "every frame and has Init/Frame/Beat/Point in one script."),
                m_propContainer);
            note->setWordWrap(true);
            form->addRow(note);
        }
    }
    else if (auto* p = std::get_if<DynamicMovementParams>(&params))
    {
        addInt("xres", tr("Grid X"), p->xres, 2, 256, [](ChainNode& n, int v) { std::get<DynamicMovementParams>(n.params).xres = v; });
        addInt("yres", tr("Grid Y"), p->yres, 2, 256, [](ChainNode& n, int v) { std::get<DynamicMovementParams>(n.params).yres = v; });
        addBool("rectCoords", tr("Rect coords"), p->rectCoords, [](ChainNode& n, bool v) { std::get<DynamicMovementParams>(n.params).rectCoords = v; });
        addBool("wrap", tr("Wrap"), p->wrap, [](ChainNode& n, bool v) { std::get<DynamicMovementParams>(n.params).wrap = v; });
        addBool("blend", tr("Blend (alpha)"), p->blend, [](ChainNode& n, bool v) { std::get<DynamicMovementParams>(n.params).blend = v; });
        addBool("nomove", tr("No move"), p->nomove, [](ChainNode& n, bool v) { std::get<DynamicMovementParams>(n.params).nomove = v; });
        addBool("subpixel", tr("Bilinear filtering"), p->subpixel,
                [](ChainNode& n, bool v) { std::get<DynamicMovementParams>(n.params).subpixel = v; },
                tr("Intermediate values when sampling — in the preset the field is "
                   "called `subpixel`, the AVS dialog shows the same label. "
                   "Off: the nearest pixel, hard edges. On: the "
                   "four neighbours blended like AVS BLEND4, smooth transitions — "
                   "visible mainly when stretching and squeezing."));
        addInt("buffern", tr("Source buffer (0 = frame)"), p->buffern, 0, 8, [](ChainNode& n, int v) { std::get<DynamicMovementParams>(n.params).buffern = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<DynamicMovementParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<DynamicMovementParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<DynamicMovementParams>(n.params).beatCode = std::move(v); });
        addScript("pointCode", tr("Point"), p->pointCode, [](ChainNode& n, std::string v) { std::get<DynamicMovementParams>(n.params).pointCode = std::move(v); });
    }
    else if (auto* p = std::get_if<DynamicShiftParams>(&params))
    {
        addBool("blend", tr("Blend (50/50)"), p->blend, [](ChainNode& n, bool v) { std::get<DynamicShiftParams>(n.params).blend = v; });
        addBool("subpixel", tr("Bilinear filtering"), p->subpixel,
                [](ChainNode& n, bool v) { std::get<DynamicShiftParams>(n.params).subpixel = v; },
                tr("Intermediate values when sampling — in the preset the field is "
                   "called `subpixel`, the AVS dialog shows the same label. "
                   "Off: the nearest pixel, hard edges. On: the "
                   "four neighbours blended like AVS BLEND4, smooth transitions — "
                   "visible mainly when stretching and squeezing."));
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<DynamicShiftParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame (x,y shift)"), p->frameCode, [](ChainNode& n, std::string v) { std::get<DynamicShiftParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<DynamicShiftParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<DynamicDistanceModifierParams>(&params))
    {
        addBool("blend", tr("Blend (50/50)"), p->blend, [](ChainNode& n, bool v) { std::get<DynamicDistanceModifierParams>(n.params).blend = v; });
        addBool("subpixel", tr("Bilinear filtering"), p->subpixel,
                [](ChainNode& n, bool v) { std::get<DynamicDistanceModifierParams>(n.params).subpixel = v; },
                tr("Intermediate values when sampling — in the preset the field is "
                   "called `subpixel`, the AVS dialog shows the same label. "
                   "Off: the nearest pixel, hard edges. On: the "
                   "four neighbours blended like AVS BLEND4, smooth transitions — "
                   "visible mainly when stretching and squeezing."));
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<DynamicDistanceModifierParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<DynamicDistanceModifierParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<DynamicDistanceModifierParams>(n.params).beatCode = std::move(v); });
        addScript("pixelCode", tr("Pixel (d in/out)"), p->pixelCode, [](ChainNode& n, std::string v) { std::get<DynamicDistanceModifierParams>(n.params).pixelCode = std::move(v); });
    }
    else if (auto* p = std::get_if<MovingParticleParams>(&params))
    {
        addColor("color", tr("Color"), p->color, [](ChainNode& n, uint32_t v) { std::get<MovingParticleParams>(n.params).color = v; });
        addInt("maxDistance", tr("Max distance"), p->maxDistance, 1, 256, [](ChainNode& n, int v) { std::get<MovingParticleParams>(n.params).maxDistance = v; });
        addInt("size", tr("Size"), p->size, 1, 128, [](ChainNode& n, int v) { std::get<MovingParticleParams>(n.params).size = v; });
        addInt("size2", tr("On-beat size"), p->size2, 1, 128, [](ChainNode& n, int v) { std::get<MovingParticleParams>(n.params).size2 = v; });
        addBool("onBeatSize", tr("Resize on beat"), p->onBeatSize, [](ChainNode& n, bool v) { std::get<MovingParticleParams>(n.params).onBeatSize = v; });
        addRefDouble("spring", tr("Spring"), p->spring, 0.0, 0.1, 0.001, 0.004, 4, [](ChainNode& n, double v) { std::get<MovingParticleParams>(n.params).spring = static_cast<float>(v); });
        addRefDouble("damping", tr("Damping"), p->damping, 0.8, 1.0, 0.001, 0.991, 4, [](ChainNode& n, double v) { std::get<MovingParticleParams>(n.params).damping = static_cast<float>(v); });
        addReferenceNote(!p->initCode.empty() || !p->frameCode.empty() || !p->beatCode.empty());
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<MovingParticleParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<MovingParticleParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<MovingParticleParams>(n.params).beatCode = std::move(v); });
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50", "Line"}), [](ChainNode& n, int v) { std::get<MovingParticleParams>(n.params).blend = v; });
    }
    else if (auto* p = std::get_if<ColorMapParams>(&params))
    {
        addEnum("key", tr("Input"), p->key, trTable(QStringList{"Red", "Green", "Blue", "(R+G+B)/2", "Max", "(R+G+B)/3"}), [](ChainNode& n, int v) { std::get<ColorMapParams>(n.params).key = v; });
        addEnum("blendMode", tr("Blend"), p->blendMode, trTable(QStringList{"Replace", "Additive", "Maximum", "Minimum", "50/50", "Sub d-s", "Sub s-d", "Multiply", "XOR", "Adjustable"}), [](ChainNode& n, int v) { std::get<ColorMapParams>(n.params).blendMode = v; });
        addInt("adjustBlend", tr("Adjustable"), p->adjustBlend, 0, 255, [](ChainNode& n, int v) { std::get<ColorMapParams>(n.params).adjustBlend = v; });
        addGradientStops(form, path, p->stopPos, p->stopColor);
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<ColorMapParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<ColorMapParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<ColorMapParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<BufferBlendParams>(&params))
    {
        const QStringList bufs{"Buffer 1", "Buffer 2", "Buffer 3", "Buffer 4", "Buffer 5", "Buffer 6", "Buffer 7", "Buffer 8", "Current"};
        addEnum("bufferA", tr("Buffer A"), p->bufferA, trTable(bufs), [](ChainNode& n, int v) { std::get<BufferBlendParams>(n.params).bufferA = v; });
        addEnum("bufferB", tr("Buffer B"), p->bufferB, trTable(bufs), [](ChainNode& n, int v) { std::get<BufferBlendParams>(n.params).bufferB = v; });
        addEnum("mode", tr("Mode"), p->mode, trTable(QStringList{"Replace", "Additive", "Maximum", "50/50", "Sub A-B", "Sub B-A", "Multiply", "Adjustable", "XOR", "Minimum", "Abs diff"}), [](ChainNode& n, int v) { std::get<BufferBlendParams>(n.params).mode = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<BufferBlendParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<BufferBlendParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<BufferBlendParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<JherikoGlobalParams>(&params))
    {
        form->addRow(new QLabel(tr("The variable-set module: declare preset-global "
                                   "variables (reg00…reg99, gmegabuf) in Init; other "
                                   "effects can read them. Re-declaring a global that "
                                   "another node's Init already sets is flagged red."),
                                m_propContainer));
        addEnum("loadMode", tr("Load"), p->loadMode, trTable(QStringList{"None", "Once", "Code control", "Every frame"}), [](ChainNode& n, int v) { std::get<JherikoGlobalParams>(n.params).loadMode = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<JherikoGlobalParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<JherikoGlobalParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<JherikoGlobalParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<ColorClipParams>(&params))
    {
        addEnum("mode", tr("Mode"), p->mode - 1, trTable(QStringList{"Below", "Above", "Near"}), [](ChainNode& n, int v) { std::get<ColorClipParams>(n.params).mode = v + 1; });
        addColor("clipColor", tr("Threshold"), p->clipColor, [](ChainNode& n, uint32_t v) { std::get<ColorClipParams>(n.params).clipColor = v; });
        addColor("outColor", tr("Replace with"), p->outColor, [](ChainNode& n, uint32_t v) { std::get<ColorClipParams>(n.params).outColor = v; });
        addInt("distance", tr("Distance"), p->distance, 0, 255, [](ChainNode& n, int v) { std::get<ColorClipParams>(n.params).distance = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<ColorClipParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<ColorClipParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<ColorClipParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<UniqueToneParams>(&params))
    {
        addColor("color", tr("Tone"), p->color, [](ChainNode& n, uint32_t v) { std::get<UniqueToneParams>(n.params).color = v; });
        addBool("invert", tr("Invert"), p->invert, [](ChainNode& n, bool v) { std::get<UniqueToneParams>(n.params).invert = v; });
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50"}), [](ChainNode& n, int v) { std::get<UniqueToneParams>(n.params).blend = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<UniqueToneParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<UniqueToneParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<UniqueToneParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<InterleaveParams>(&params))
    {
        addInt("x", tr("X spacing"), p->x, 0, 512, [](ChainNode& n, int v) { std::get<InterleaveParams>(n.params).x = v; });
        addInt("y", tr("Y spacing"), p->y, 0, 512, [](ChainNode& n, int v) { std::get<InterleaveParams>(n.params).y = v; });
        addColor("color", tr("Color"), p->color, [](ChainNode& n, uint32_t v) { std::get<InterleaveParams>(n.params).color = v; });
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50"}), [](ChainNode& n, int v) { std::get<InterleaveParams>(n.params).blend = v; });
        addBool("onBeat", tr("On beat"), p->onBeat, [](ChainNode& n, bool v) { std::get<InterleaveParams>(n.params).onBeat = v; });
        addInt("x2", tr("Beat X"), p->x2, 0, 512, [](ChainNode& n, int v) { std::get<InterleaveParams>(n.params).x2 = v; });
        addInt("y2", tr("Beat Y"), p->y2, 0, 512, [](ChainNode& n, int v) { std::get<InterleaveParams>(n.params).y2 = v; });
        addInt("beatDuration", tr("Beat duration"), p->beatDuration, 1, 100, [](ChainNode& n, int v) { std::get<InterleaveParams>(n.params).beatDuration = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<InterleaveParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<InterleaveParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<InterleaveParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<ConvolutionParams>(&params))
    {
        addEnum("edgeMode", tr("Edge"), p->edgeMode, trTable(QStringList{"Extend", "Wrap"}), [](ChainNode& n, int v) { std::get<ConvolutionParams>(n.params).edgeMode = v; });
        addBool("absolute", tr("Absolute"), p->absolute, [](ChainNode& n, bool v) { std::get<ConvolutionParams>(n.params).absolute = v; });
        addBool("twoPass", tr("Two pass"), p->twoPass, [](ChainNode& n, bool v) { std::get<ConvolutionParams>(n.params).twoPass = v; });
        addInt("bias", tr("Bias"), p->bias, -255, 255, [](ChainNode& n, int v) { std::get<ConvolutionParams>(n.params).bias = v; });
        addInt("scale", tr("Scale"), p->scale, 1, 1000, [](ChainNode& n, int v) { std::get<ConvolutionParams>(n.params).scale = v; });
        addKernelGrid(form, path, p->kernel);
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<ConvolutionParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<ConvolutionParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<ConvolutionParams>(n.params).beatCode = std::move(v); });
    }
    else if (std::holds_alternative<NormaliseParams>(params))
    {
        auto* info = new QLabel(tr("Auto-levels — no parameters"), m_propContainer);
        info->setWordWrap(true);
        form->addRow(info);
    }
    else if (auto* p = std::get_if<MultiFilterParams>(&params))
    {
        addEnum("effect", tr("Effect"), p->effect, trTable(QStringList{"Chrome", "Double chrome", "Triple chrome", "Infinite root"}), [](ChainNode& n, int v) { std::get<MultiFilterParams>(n.params).effect = v; });
        addBool("onBeat", tr("On beat only"), p->onBeat, [](ChainNode& n, bool v) { std::get<MultiFilterParams>(n.params).onBeat = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<MultiFilterParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<MultiFilterParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<MultiFilterParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<AddBordersParams>(&params))
    {
        addColor("color", tr("Color"), p->color, [](ChainNode& n, uint32_t v) { std::get<AddBordersParams>(n.params).color = v; });
        addInt("size", tr("Size"), p->size, 0, 200, [](ChainNode& n, int v) { std::get<AddBordersParams>(n.params).size = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<AddBordersParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<AddBordersParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<AddBordersParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<SimpleScopeParams>(&params))
    {
        addEnum("mode", tr("Mode"), p->mode,
                trTable(QStringList{"Solid analyzer", "Line analyzer", "Line scope", "Solid scope",
                 "Dot analyzer", "Dot scope"}),
                [](ChainNode& n, int v) { std::get<SimpleScopeParams>(n.params).mode = v; });
        addEnum("channel", tr("Channel"), p->channel, trTable(QStringList{"Left", "Right", "Center"}), [](ChainNode& n, int v) { std::get<SimpleScopeParams>(n.params).channel = v; });
        addEnum("position", tr("Position"), p->position, trTable(QStringList{"Top", "Bottom", "Center"}), [](ChainNode& n, int v) { std::get<SimpleScopeParams>(n.params).position = v; });
        addColorTable("colors", 
            tr("Color table"), p->colors,
            [](ChainNode& n) -> std::vector<uint32_t>& {
                return std::get<SimpleScopeParams>(n.params).colors;
            },
            tr("AVS color table — the scope cycles through these over time."));
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<SimpleScopeParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<SimpleScopeParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<SimpleScopeParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<BassSpinParams>(&params))
    {
        addBool("left", tr("Left"), p->left, [](ChainNode& n, bool v) { std::get<BassSpinParams>(n.params).left = v; });
        addBool("right", tr("Right"), p->right, [](ChainNode& n, bool v) { std::get<BassSpinParams>(n.params).right = v; });
        addColor("colorLeft", tr("Left color"), p->colorLeft, [](ChainNode& n, uint32_t v) { std::get<BassSpinParams>(n.params).colorLeft = v; });
        addColor("colorRight", tr("Right color"), p->colorRight, [](ChainNode& n, uint32_t v) { std::get<BassSpinParams>(n.params).colorRight = v; });
        addEnum("mode", tr("Mode"), p->mode, trTable(QStringList{"Lines", "Filled"}), [](ChainNode& n, int v) { std::get<BassSpinParams>(n.params).mode = v; });
        addRefDouble("smoothing", tr("Smoothing"), p->smoothing, 0.0, 1.0, 0.05, 0.7, 3, [](ChainNode& n, double v) { std::get<BassSpinParams>(n.params).smoothing = static_cast<float>(v); });
        addRefDouble("spinStep", tr("Spin step"), p->spinStep, 0.0, 3.14, 0.01, static_cast<double>(3.14159f / 6.0f), 4, [](ChainNode& n, double v) { std::get<BassSpinParams>(n.params).spinStep = static_cast<float>(v); });
        addReferenceNote(!p->initCode.empty() || !p->frameCode.empty() || !p->beatCode.empty());
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<BassSpinParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<BassSpinParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<BassSpinParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<OscStarParams>(&params))
    {
        addEnum("channel", tr("Channel"), p->channel, trTable(QStringList{"Left", "Right", "Center"}), [](ChainNode& n, int v) { std::get<OscStarParams>(n.params).channel = v; });
        addEnum("position", tr("Position"), p->position, trTable(QStringList{"Left", "Right", "Center"}), [](ChainNode& n, int v) { std::get<OscStarParams>(n.params).position = v; });
        addInt("size", tr("Size"), p->size, 0, 16, [](ChainNode& n, int v) { std::get<OscStarParams>(n.params).size = v; });
        addInt("rot", tr("Rotation"), p->rot, 0, 16, [](ChainNode& n, int v) { std::get<OscStarParams>(n.params).rot = v; });
        addInt("spokes", tr("Spokes"), p->spokes, 1, 64, [](ChainNode& n, int v) { std::get<OscStarParams>(n.params).spokes = v; });
        addDouble("rotScale", tr("Rotation scale"), p->rotScale, 0.0, 1.0, 0.005, [](ChainNode& n, double v) { std::get<OscStarParams>(n.params).rotScale = static_cast<float>(v); });
        addDouble("amplitude", tr("Amplitude"), p->amplitude, 0.0, 4.0, 0.05, [](ChainNode& n, double v) { std::get<OscStarParams>(n.params).amplitude = static_cast<float>(v); });
        addColorTable("colors", 
            tr("Color table"), p->colors,
            [](ChainNode& n) -> std::vector<uint32_t>& {
                return std::get<OscStarParams>(n.params).colors;
            },
            tr("AVS color table — cycled over time."));
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<OscStarParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<OscStarParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<OscStarParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<OscRingParams>(&params))
    {
        addEnum("source", tr("Source"), p->source, trTable(QStringList{"Waveform", "Spectrum"}), [](ChainNode& n, int v) { std::get<OscRingParams>(n.params).source = v; });
        addEnum("channel", tr("Channel"), p->channel, trTable(QStringList{"Left", "Right", "Center"}), [](ChainNode& n, int v) { std::get<OscRingParams>(n.params).channel = v; });
        addEnum("position", tr("Position"), p->position, trTable(QStringList{"Left", "Right", "Center"}), [](ChainNode& n, int v) { std::get<OscRingParams>(n.params).position = v; });
        addInt("size", tr("Size"), p->size, 0, 16, [](ChainNode& n, int v) { std::get<OscRingParams>(n.params).size = v; });
        addInt("segments", tr("Segments"), p->segments, 3, 1024, [](ChainNode& n, int v) { std::get<OscRingParams>(n.params).segments = v; });
        addDouble("baseScale", tr("Base radius"), p->baseScale, 0.0, 2.0, 0.05, [](ChainNode& n, double v) { std::get<OscRingParams>(n.params).baseScale = static_cast<float>(v); });
        addDouble("audioScale", tr("Audio radius"), p->audioScale, 0.0, 4.0, 0.05, [](ChainNode& n, double v) { std::get<OscRingParams>(n.params).audioScale = static_cast<float>(v); });
        addColorTable("colors", 
            tr("Color table"), p->colors,
            [](ChainNode& n) -> std::vector<uint32_t>& {
                return std::get<OscRingParams>(n.params).colors;
            },
            tr("AVS color table — cycled over time."));
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<OscRingParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<OscRingParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<OscRingParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<RotatingStarsParams>(&params))
    {
        addInt("points", tr("Points"), p->points, 2, 64, [](ChainNode& n, int v) { std::get<RotatingStarsParams>(n.params).points = v; });
        addInt("skip", tr("Skip (2 = pentagram)"), p->skip, 1, 32, [](ChainNode& n, int v) { std::get<RotatingStarsParams>(n.params).skip = v; });
        addInt("stars", tr("Stars"), p->stars, 1, 16, [](ChainNode& n, int v) { std::get<RotatingStarsParams>(n.params).stars = v; });
        addDouble("rotSpeed", tr("Rotation speed"), p->rotSpeed, -1.0, 1.0, 0.01, [](ChainNode& n, double v) { std::get<RotatingStarsParams>(n.params).rotSpeed = static_cast<float>(v); });
        addDouble("orbit", tr("Orbit radius"), p->orbit, 0.0, 2.0, 0.05, [](ChainNode& n, double v) { std::get<RotatingStarsParams>(n.params).orbit = static_cast<float>(v); });
        addDouble("baseRadius", tr("Base size"), p->baseRadius, 0.0, 2.0, 0.01, [](ChainNode& n, double v) { std::get<RotatingStarsParams>(n.params).baseRadius = static_cast<float>(v); });
        addDouble("audioGain", tr("Audio gain"), p->audioGain, 0.0, 8.0, 0.05, [](ChainNode& n, double v) { std::get<RotatingStarsParams>(n.params).audioGain = static_cast<float>(v); });
        addInt("bandLo", tr("Band from"), p->bandLo, 0, 575, [](ChainNode& n, int v) { std::get<RotatingStarsParams>(n.params).bandLo = v; });
        addInt("bandHi", tr("Band to (exclusive)"), p->bandHi, 1, 576, [](ChainNode& n, int v) { std::get<RotatingStarsParams>(n.params).bandHi = v; });
        addColorTable("colors", 
            tr("Color table"), p->colors,
            [](ChainNode& n) -> std::vector<uint32_t>& {
                return std::get<RotatingStarsParams>(n.params).colors;
            },
            tr("AVS color table — cycled over time."));
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<RotatingStarsParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<RotatingStarsParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<RotatingStarsParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<PictureParams>(&params))
    {
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50"}), [](ChainNode& n, int v) { std::get<PictureParams>(n.params).blend = v; });
        addBool("keepAspect", tr("Keep aspect"), p->keepAspect, [](ChainNode& n, bool v) { std::get<PictureParams>(n.params).keepAspect = v; });
        addImageRow(form, path, p->filename, p->imageData,
                    [](ChainNode& n, std::string f, std::string d) {
                        auto& q = std::get<PictureParams>(n.params);
                        q.filename = std::move(f);
                        q.imageData = std::move(d);
                    });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<PictureParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<PictureParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<PictureParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<PictureIIParams>(&params))
    {
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50"}), [](ChainNode& n, int v) { std::get<PictureIIParams>(n.params).blend = v; });
        addImageRow(form, path, p->filename, p->imageData,
                    [](ChainNode& n, std::string f, std::string d) {
                        auto& q = std::get<PictureIIParams>(n.params);
                        q.filename = std::move(f);
                        q.imageData = std::move(d);
                    });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<PictureIIParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<PictureIIParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<PictureIIParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<TexerParams>(&params))
    {
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive"}), [](ChainNode& n, int v) { std::get<TexerParams>(n.params).blend = v; });
        addInt("particles", tr("Particles"), p->particles, 1, 4096, [](ChainNode& n, int v) { std::get<TexerParams>(n.params).particles = v; });
        addImageRow(form, path, p->filename, p->imageData,
                    [](ChainNode& n, std::string f, std::string d) {
                        auto& q = std::get<TexerParams>(n.params);
                        q.filename = std::move(f);
                        q.imageData = std::move(d);
                    });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<TexerParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<TexerParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<TexerParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<TexerIIParams>(&params))
    {
        addBool("colorFiltering", tr("Color filtering"), p->colorFiltering, [](ChainNode& n, bool v) { std::get<TexerIIParams>(n.params).colorFiltering = v; });
        addBool("resizing", tr("Resizing"), p->resizing, [](ChainNode& n, bool v) { std::get<TexerIIParams>(n.params).resizing = v; });
        addBool("wrapAround", tr("Wrap around"), p->wrapAround, [](ChainNode& n, bool v) { std::get<TexerIIParams>(n.params).wrapAround = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<TexerIIParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<TexerIIParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<TexerIIParams>(n.params).beatCode = std::move(v); });
        addScript("pointCode", tr("Point (x,y,sizex,sizey,rgb)"), p->pointCode, [](ChainNode& n, std::string v) { std::get<TexerIIParams>(n.params).pointCode = std::move(v); });
        addImageRow(form, path, p->filename, p->imageData,
                    [](ChainNode& n, std::string f, std::string d) {
                        auto& q = std::get<TexerIIParams>(n.params);
                        q.filename = std::move(f);
                        q.imageData = std::move(d);
                    });
    }
    else if (auto* p = std::get_if<TriangleParams>(&params))
    {
        // Filled is the reference state (S51) — wireframe is a deliberate
        // deviation from AVS and therefore NOT the default.
        addBool("filled", tr("Filled (AVS)"), p->filled, [](ChainNode& n, bool v) { std::get<TriangleParams>(n.params).filled = v; });
        addDouble("lineWidth", tr("Edge width (wireframe)"), p->lineWidth, 1.0, 20.0, 0.5, [](ChainNode& n, double v) { std::get<TriangleParams>(n.params).lineWidth = static_cast<float>(v); });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<TriangleParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame (set n)"), p->frameCode, [](ChainNode& n, std::string v) { std::get<TriangleParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<TriangleParams>(n.params).beatCode = std::move(v); });
        addScript("pointCode", tr("Point (x1..y3,rgb)"), p->pointCode, [](ChainNode& n, std::string v) { std::get<TriangleParams>(n.params).pointCode = std::move(v); });
    }
    else if (auto* p = std::get_if<BlitterFeedbackParams>(&params))
    {
        addInt("scale", tr("Scale (32 = off, <32 in, >32 out)"), p->scale, 0, 256, [](ChainNode& n, int v) { std::get<BlitterFeedbackParams>(n.params).scale = v; });
        addInt("scale2", tr("Beat scale"), p->scale2, 0, 256, [](ChainNode& n, int v) { std::get<BlitterFeedbackParams>(n.params).scale2 = v; });
        addBool("onBeat", tr("On beat"), p->onBeat, [](ChainNode& n, bool v) { std::get<BlitterFeedbackParams>(n.params).onBeat = v; });
        addBool("blend", tr("Blend (50/50)"), p->blend, [](ChainNode& n, bool v) { std::get<BlitterFeedbackParams>(n.params).blend = v; });
        addBool("subpixel", tr("Bilinear filtering"), p->subpixel,
                [](ChainNode& n, bool v) { std::get<BlitterFeedbackParams>(n.params).subpixel = v; },
                tr("Intermediate values when sampling — in the preset the field is "
                   "called `subpixel`, the AVS dialog shows the same label. "
                   "Off: the nearest pixel, hard edges. On: the "
                   "four neighbours blended like AVS BLEND4, smooth transitions — "
                   "visible mainly when stretching and squeezing."));
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<BlitterFeedbackParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<BlitterFeedbackParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<BlitterFeedbackParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<RotoBlitterParams>(&params))
    {
        addInt("zoomScale", tr("Zoom scale (31 = off)"), p->zoomScale, 0, 256, [](ChainNode& n, int v) { std::get<RotoBlitterParams>(n.params).zoomScale = v; });
        addInt("zoomScale2", tr("Beat zoom scale"), p->zoomScale2, 0, 256, [](ChainNode& n, int v) { std::get<RotoBlitterParams>(n.params).zoomScale2 = v; });
        addInt("rotDir", tr("Rotation (32 = off, deg/frame +32)"), p->rotDir, 0, 64, [](ChainNode& n, int v) { std::get<RotoBlitterParams>(n.params).rotDir = v; });
        addBool("blend", tr("Blend (50/50)"), p->blend, [](ChainNode& n, bool v) { std::get<RotoBlitterParams>(n.params).blend = v; });
        addBool("beatReverse", tr("Beat reverse"), p->beatReverse, [](ChainNode& n, bool v) { std::get<RotoBlitterParams>(n.params).beatReverse = v; });
        addInt("beatReverseSpeed", tr("Reverse speed"), p->beatReverseSpeed, 0, 8, [](ChainNode& n, int v) { std::get<RotoBlitterParams>(n.params).beatReverseSpeed = v; });
        addBool("beatZoomJump", tr("Beat zoom jump"), p->beatZoomJump, [](ChainNode& n, bool v) { std::get<RotoBlitterParams>(n.params).beatZoomJump = v; });
        addBool("subpixel", tr("Bilinear filtering"), p->subpixel,
                [](ChainNode& n, bool v) { std::get<RotoBlitterParams>(n.params).subpixel = v; },
                tr("Intermediate values when sampling — in the preset the field is "
                   "called `subpixel`, the AVS dialog shows the same label. "
                   "Off: the nearest pixel, hard edges. On: the "
                   "four neighbours blended like AVS BLEND4, smooth transitions — "
                   "visible mainly when stretching and squeezing."));
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<RotoBlitterParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<RotoBlitterParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<RotoBlitterParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<BufferSaveParams>(&params))
    {
        addInt("slot", tr("Buffer slot"), p->slot, 0, 7, [](ChainNode& n, int v) { std::get<BufferSaveParams>(n.params).slot = v; });
        const QStringList kDirNames = {tr("Save"), tr("Restore"),
                                       tr("Alternate (save first)"),
                                       tr("Alternate (restore first)")};
        addEnum("dir", tr("Direction"), p->dir, kDirNames, [](ChainNode& n, int v) { std::get<BufferSaveParams>(n.params).dir = v; });
        addEnum("blend", tr("Blend"), static_cast<int>(p->blend), trTable(kBlendNames), [](ChainNode& n, int v) { std::get<BufferSaveParams>(n.params).blend = static_cast<BlendMode>(v); });
        addInt("adjustAlpha", tr("Blend alpha"), p->adjustAlpha, 0, 255, [](ChainNode& n, int v) { std::get<BufferSaveParams>(n.params).adjustAlpha = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<BufferSaveParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<BufferSaveParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<BufferSaveParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<CustomBpmParams>(&params))
    {
        addBool("arbitrary", tr("Arbitrary"), p->arbitrary, [](ChainNode& n, bool v) { std::get<CustomBpmParams>(n.params).arbitrary = v; });
        addInt("arbitraryMs", tr("Interval (ms)"), p->arbitraryMs, 1, 5000, [](ChainNode& n, int v) { std::get<CustomBpmParams>(n.params).arbitraryMs = v; });
        addBool("skip", tr("Skip"), p->skip, [](ChainNode& n, bool v) { std::get<CustomBpmParams>(n.params).skip = v; });
        addInt("skipCount", tr("Skip count"), p->skipCount, 1, 16, [](ChainNode& n, int v) { std::get<CustomBpmParams>(n.params).skipCount = v; });
        addBool("invert", tr("Invert"), p->invert, [](ChainNode& n, bool v) { std::get<CustomBpmParams>(n.params).invert = v; });
        // `skipfirst`: the first N beats are swallowed, the skip counter does
        // NOT advance meanwhile (r_bpm.cpp:148).
        addInt("skipFirst", tr("Skip first N beats"), p->skipFirst, 0, 64, [](ChainNode& n, int v) { std::get<CustomBpmParams>(n.params).skipFirst = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<CustomBpmParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<CustomBpmParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<CustomBpmParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<SuperScopeParams>(&params))
    {
        // The "Figure" dropdown that used to be here has been DROPPED (S53): the
        // figures are now files in `asset/nodepresets/superScope/`
        // and go through the general "Preset" row at the very top — one
        // preset list instead of two side by side (Patrik's requirement).
        addInt("pointCount", tr("Point count"), p->pointCount, 1, 4096, [](ChainNode& n, int v) { std::get<SuperScopeParams>(n.params).pointCount = v; });
        addEnum("renderMode", tr("Draw mode"), p->renderMode, trTable(QStringList{"Dots", "Lines", "Thick"}), [](ChainNode& n, int v) { std::get<SuperScopeParams>(n.params).renderMode = v; });
        addDouble("lineWidth", tr("Line width"), p->lineWidth, 1.0, 20.0, 0.5, [](ChainNode& n, double v) { std::get<SuperScopeParams>(n.params).lineWidth = static_cast<float>(v); });
        addDouble("dotSize", tr("Dot size"), p->dotSize, 1.0, 50.0, 1.0, [](ChainNode& n, double v) { std::get<SuperScopeParams>(n.params).dotSize = static_cast<float>(v); });
        addEnum("audioChannel", tr("Channel"), p->audioChannel, trTable(QStringList{"Left", "Right", "Mono", "Mid", "Side"}), [](ChainNode& n, int v) { std::get<SuperScopeParams>(n.params).audioChannel = v; });
        addBool("spectrumSource", tr("Spectrum source (v)"), p->spectrumSource,
                [](ChainNode& n, bool v) { std::get<SuperScopeParams>(n.params).spectrumSource = v; });
        addEnum("lineBlend", tr("Line blend"), p->lineBlend,
                trTable(QStringList{"Replace", "Additive", "Maximum", "50/50", "Sub (fb-c)",
                 "Sub (c-fb)", "Multiply", "Adjustable", "XOR (~Add)", "Minimum"}),
                [](ChainNode& n, int v) { std::get<SuperScopeParams>(n.params).lineBlend = v; });

        // --- Color: gradient (per point) x table (cycled) combined by mode ----
        // The base color pre-seeds red/green/blue before the point code, which
        // may keep, modulate (red=red*v) or override it (AVS r_sscope).
        {
            auto* modeCombo = new QComboBox(m_propContainer);
            modeCombo->addItems({tr("Gradient (per point)"), tr("Color table (cycled)"),
                                 tr("Additive (both)"), tr("Multiply (both)"),
                                 tr("Average (both)")});
            modeCombo->setCurrentIndex(std::clamp(p->colorBlend, 0, 4));
            modeCombo->setToolTip(
                tr("Base color for red/green/blue before the point code runs; the "
                   "code may keep, modulate or override it."));
            connect(modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                    [this, path](int v) {
                        mutate(path, [&](ChainNode& n) {
                            std::get<SuperScopeParams>(n.params).colorBlend = v;
                        });
                    });
            form->addRow(tr("Color mode"), modeCombo);
        }
        {
            const std::vector<std::string> gradNames = m_gradientPreview.presetNames();
            auto* gradCombo = new QComboBox(m_propContainer);
            gradCombo->setMinimumHeight(28);  // room for the preview strip
            int curGrad = 0;
            for (int gi = 0; gi < static_cast<int>(gradNames.size()); ++gi)
            {
                gradCombo->addItem(QString::fromStdString(gradNames[static_cast<size_t>(gi)]));
                if (gradNames[static_cast<size_t>(gi)] == p->gradientPreset) curGrad = gi;
            }
            // Preview delegate: draws each preset's gradient strip beside its name.
            auto* delegate = new lumi::ui::GradientPresetDelegate(gradCombo);
            delegate->setGradientModule(&m_gradientPreview);
            gradCombo->setItemDelegate(delegate);
            gradCombo->setCurrentIndex(curGrad);
            connect(gradCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                    [this, path, gradNames](int gi) {
                        if (gi < 0 || gi >= static_cast<int>(gradNames.size())) return;
                        const std::string name = gradNames[static_cast<size_t>(gi)];
                        mutate(path, [&](ChainNode& n) {
                            std::get<SuperScopeParams>(n.params).gradientPreset = name;
                        });
                    });
            form->addRow(tr("Gradient"), gradCombo);
        }
        addInt("colorCycleFrames", tr("Cycle frames"), p->colorCycleFrames, 1, 600, [](ChainNode& n, int v) { std::get<SuperScopeParams>(n.params).colorCycleFrames = v; });
        // AVS color table: cycled over time in the "Color table"/blend modes.
        addColorTable("colors", 
            tr("Color table"), p->colors,
            [](ChainNode& n) -> std::vector<uint32_t>& {
                return std::get<SuperScopeParams>(n.params).colors;
            },
            tr("AVS color table — the scope cycles through these over time in "
               "the Color table / blend modes (one step every 'Cycle frames')."));

        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<SuperScopeParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<SuperScopeParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<SuperScopeParams>(n.params).beatCode = std::move(v); });
        addScript("pointCode", tr("Point"), p->pointCode, [](ChainNode& n, std::string v) { std::get<SuperScopeParams>(n.params).pointCode = std::move(v); });
    }
    else if (auto* p = std::get_if<MosaicParams>(&params))
    {
        addInt("quality", tr("Quality"), p->quality, 1, 100, [](ChainNode& n, int v) { std::get<MosaicParams>(n.params).quality = v; });
        addInt("quality2", tr("OnBeat quality"), p->quality2, 1, 100, [](ChainNode& n, int v) { std::get<MosaicParams>(n.params).quality2 = v; });
        addBool("onBeat", tr("On beat"), p->onBeat, [](ChainNode& n, bool v) { std::get<MosaicParams>(n.params).onBeat = v; });
        addInt("durationFrames", tr("Duration (frames)"), p->durationFrames, 1, 200, [](ChainNode& n, int v) { std::get<MosaicParams>(n.params).durationFrames = v; });
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50"}), [](ChainNode& n, int v) { std::get<MosaicParams>(n.params).blend = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<MosaicParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<MosaicParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<MosaicParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<GrainParams>(&params))
    {
        addInt("amount", tr("Amount"), p->amount, 0, 100, [](ChainNode& n, int v) { std::get<GrainParams>(n.params).amount = v; });
        addBool("staticGrain", tr("Static"), p->staticGrain, [](ChainNode& n, bool v) { std::get<GrainParams>(n.params).staticGrain = v; });
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50"}), [](ChainNode& n, int v) { std::get<GrainParams>(n.params).blend = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<GrainParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<GrainParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<GrainParams>(n.params).beatCode = std::move(v); });
    }
    else if (std::get_if<ScatterParams>(&params) != nullptr)
    {
        auto* info = new QLabel(tr("Per-pixel random displacement (no parameters)."), m_propPage);
        info->setWordWrap(true);
        form->addRow(info);
    }
    else if (std::get_if<WaterParams>(&params) != nullptr)
    {
        auto* info = new QLabel(tr("Water ripple — neighbour average minus the previous frame (no parameters)."), m_propPage);
        info->setWordWrap(true);
        form->addRow(info);
    }
    else if (auto* p = std::get_if<BumpParams>(&params))
    {
        addInt("depth", tr("Depth"), p->depth, 0, 100, [](ChainNode& n, int v) { std::get<BumpParams>(n.params).depth = v; });
        addBool("invert", tr("Invert"), p->invert, [](ChainNode& n, bool v) { std::get<BumpParams>(n.params).invert = v; });
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50"}), [](ChainNode& n, int v) { std::get<BumpParams>(n.params).blend = v; });
        addBool("onBeat", tr("On beat"), p->onBeat, [](ChainNode& n, bool v) { std::get<BumpParams>(n.params).onBeat = v; });
        addInt("depth2", tr("Beat depth"), p->depth2, 0, 100, [](ChainNode& n, int v) { std::get<BumpParams>(n.params).depth2 = v; });
        addInt("durationFrames", tr("Duration (frames)"), p->durationFrames, 1, 200, [](ChainNode& n, int v) { std::get<BumpParams>(n.params).durationFrames = v; });
        addBool("oldStyle", tr("Old-style x,y (0..100)"), p->oldStyle, [](ChainNode& n, bool v) { std::get<BumpParams>(n.params).oldStyle = v; });
        addInt("buffern", tr("Depth buffer (0 = frame)"), p->buffern, 0, 8, [](ChainNode& n, int v) { std::get<BumpParams>(n.params).buffern = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<BumpParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame (light x,y)"), p->frameCode, [](ChainNode& n, std::string v) { std::get<BumpParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<BumpParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<WaterBumpParams>(&params))
    {
        addInt("density", tr("Density (damping)"), p->density, 1, 12, [](ChainNode& n, int v) { std::get<WaterBumpParams>(n.params).density = v; });
        addInt("depth", tr("Drop depth"), p->depth, 0, 2000, [](ChainNode& n, int v) { std::get<WaterBumpParams>(n.params).depth = v; });
        addDouble("displaceScale", tr("Refraction"), p->displaceScale, 0.0, 40.0, 0.5, [](ChainNode& n, double v) { std::get<WaterBumpParams>(n.params).displaceScale = static_cast<float>(v); });
        addBool("randomDrop", tr("Random drop"), p->randomDrop, [](ChainNode& n, bool v) { std::get<WaterBumpParams>(n.params).randomDrop = v; });
        addEnum("dropX", tr("Drop X"), p->dropX, trTable(QStringList{"Near", "Mid", "Far"}), [](ChainNode& n, int v) { std::get<WaterBumpParams>(n.params).dropX = v; });
        addEnum("dropY", tr("Drop Y"), p->dropY, trTable(QStringList{"Near", "Mid", "Far"}), [](ChainNode& n, int v) { std::get<WaterBumpParams>(n.params).dropY = v; });
        addInt("dropRadius", tr("Drop radius"), p->dropRadius, 1, 200, [](ChainNode& n, int v) { std::get<WaterBumpParams>(n.params).dropRadius = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<WaterBumpParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<WaterBumpParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<WaterBumpParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<InterferencesParams>(&params))
    {
        addInt("points", tr("Points"), p->points, 1, 8, [](ChainNode& n, int v) { std::get<InterferencesParams>(n.params).points = v; });
        addInt("distance", tr("Distance"), p->distance, 0, 255, [](ChainNode& n, int v) { std::get<InterferencesParams>(n.params).distance = v; });
        addInt("alpha", tr("Alpha"), p->alpha, 0, 255, [](ChainNode& n, int v) { std::get<InterferencesParams>(n.params).alpha = v; });
        addInt("rotation", tr("Rotation"), p->rotation, 0, 255, [](ChainNode& n, int v) { std::get<InterferencesParams>(n.params).rotation = v; });
        addInt("rotationInc", tr("Rotation/frame"), p->rotationInc, -64, 64, [](ChainNode& n, int v) { std::get<InterferencesParams>(n.params).rotationInc = v; });
        addBool("rgb", tr("RGB split"), p->rgb, [](ChainNode& n, bool v) { std::get<InterferencesParams>(n.params).rgb = v; });
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50"}), [](ChainNode& n, int v) { std::get<InterferencesParams>(n.params).blend = v; });
        addBool("onBeat", tr("On beat"), p->onBeat, [](ChainNode& n, bool v) { std::get<InterferencesParams>(n.params).onBeat = v; });
        addInt("distance2", tr("Beat distance"), p->distance2, 0, 255, [](ChainNode& n, int v) { std::get<InterferencesParams>(n.params).distance2 = v; });
        addInt("alpha2", tr("Beat alpha"), p->alpha2, 0, 255, [](ChainNode& n, int v) { std::get<InterferencesParams>(n.params).alpha2 = v; });
        addInt("rotationInc2", tr("Beat rotation/frame"), p->rotationInc2, -64, 64, [](ChainNode& n, int v) { std::get<InterferencesParams>(n.params).rotationInc2 = v; });
        addDouble("speed", tr("Beat speed"), p->speed, 0.01, 2.0, 0.01, [](ChainNode& n, double v) { std::get<InterferencesParams>(n.params).speed = static_cast<float>(v); });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<InterferencesParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<InterferencesParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<InterferencesParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<FyrewurXParams>(&params))
    {
        addInt("sparks", tr("Sparks per burst"), p->sparks, 1, 1024, [](ChainNode& n, int v) { std::get<FyrewurXParams>(n.params).sparks = v; });
        addDouble("speed", tr("Speed"), p->speed, 0.05, 5.0, 0.05, [](ChainNode& n, double v) { std::get<FyrewurXParams>(n.params).speed = static_cast<float>(v); });
        addDouble("gravity", tr("Gravity"), p->gravity, 0.0, 10.0, 0.1, [](ChainNode& n, double v) { std::get<FyrewurXParams>(n.params).gravity = static_cast<float>(v); });
        addDouble("lifeSeconds", tr("Life (s)"), p->lifeSeconds, 0.1, 10.0, 0.1, [](ChainNode& n, double v) { std::get<FyrewurXParams>(n.params).lifeSeconds = static_cast<float>(v); });
        addDouble("dotSize", tr("Spark size"), p->dotSize, 1.0, 32.0, 0.5, [](ChainNode& n, double v) { std::get<FyrewurXParams>(n.params).dotSize = static_cast<float>(v); });
        addDouble("hueDrift", tr("Hue drift"), p->hueDrift, 0.0, 6.0, 0.1, [](ChainNode& n, double v) { std::get<FyrewurXParams>(n.params).hueDrift = static_cast<float>(v); });
        addDouble("burstSpread", tr("Burst spread"), p->burstSpread, 0.0, 3.0, 0.05, [](ChainNode& n, double v) { std::get<FyrewurXParams>(n.params).burstSpread = static_cast<float>(v); });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<FyrewurXParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<FyrewurXParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<FyrewurXParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<Metaballs3DParams>(&params))
    {
        // Behavioral replica (S52): only the color table comes from the preset, the
        // geometry is the host's own — so ALL numbers here are freely adjustable.
        // Limits as in the renderer/serializer (count 1..16).
        addInt("count", tr("Balls"), p->count, 1, 16, [](ChainNode& n, int v) { std::get<Metaballs3DParams>(n.params).count = v; });
        addDouble("radius", tr("Radius"), p->radius, 0.01, 1.0, 0.01, [](ChainNode& n, double v) { std::get<Metaballs3DParams>(n.params).radius = static_cast<float>(v); });
        addDouble("speed", tr("Speed"), p->speed, 0.0, 5.0, 0.05, [](ChainNode& n, double v) { std::get<Metaballs3DParams>(n.params).speed = static_cast<float>(v); });
        addDouble("threshold", tr("Threshold"), p->threshold, 0.05, 8.0, 0.05, [](ChainNode& n, double v) { std::get<Metaballs3DParams>(n.params).threshold = static_cast<float>(v); });
        addEnum("blend", tr("Blend"), p->blend, {tr("Replace"), tr("Additive"), tr("50/50")}, [](ChainNode& n, int v) { std::get<Metaballs3DParams>(n.params).blend = v; });
        addDouble("spread", tr("Orbit spread"), p->spread, 0.0, 4.0, 0.05, [](ChainNode& n, double v) { std::get<Metaballs3DParams>(n.params).spread = static_cast<float>(v); });
        addDouble("depth", tr("Depth"), p->depth, 0.2, 6.0, 0.05, [](ChainNode& n, double v) { std::get<Metaballs3DParams>(n.params).depth = static_cast<float>(v); });
        addDouble("phase", tr("Phase per ball"), p->phase, 0.0, 6.3, 0.05, [](ChainNode& n, double v) { std::get<Metaballs3DParams>(n.params).phase = static_cast<float>(v); });
        addColorTable("colors", 
            tr("Color table"), p->colors,
            [](ChainNode& n) -> std::vector<uint32_t>& {
                return std::get<Metaballs3DParams>(n.params).colors;
            },
            tr("Palette from the preset — ball i takes entry i (white if empty)."));
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<Metaballs3DParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<Metaballs3DParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<Metaballs3DParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<Tentacles3DParams>(&params))
    {
        addInt("count", tr("Tentacles"), p->count, 1, 16, [](ChainNode& n, int v) { std::get<Tentacles3DParams>(n.params).count = v; });
        addInt("segments", tr("Segments"), p->segments, 2, 256, [](ChainNode& n, int v) { std::get<Tentacles3DParams>(n.params).segments = v; });
        addDouble("length", tr("Length"), p->length, 0.05, 2.0, 0.05, [](ChainNode& n, double v) { std::get<Tentacles3DParams>(n.params).length = static_cast<float>(v); });
        addDouble("thickness", tr("Thickness (px)"), p->thickness, 1.0, 64.0, 0.5, [](ChainNode& n, double v) { std::get<Tentacles3DParams>(n.params).thickness = static_cast<float>(v); });
        addDouble("speed", tr("Speed"), p->speed, 0.0, 5.0, 0.05, [](ChainNode& n, double v) { std::get<Tentacles3DParams>(n.params).speed = static_cast<float>(v); });
        addEnum("blend", tr("Blend"), p->blend, {tr("Replace"), tr("Additive"), tr("50/50")}, [](ChainNode& n, int v) { std::get<Tentacles3DParams>(n.params).blend = v; });
        addDouble("sway", tr("Sway"), p->sway, 0.0, 4.0, 0.05, [](ChainNode& n, double v) { std::get<Tentacles3DParams>(n.params).sway = static_cast<float>(v); });
        addDouble("waves", tr("Waves"), p->waves, 0.0, 20.0, 0.1, [](ChainNode& n, double v) { std::get<Tentacles3DParams>(n.params).waves = static_cast<float>(v); });
        addDouble("taper", tr("Taper (0 = even)"), p->taper, 0.0, 1.0, 0.05, [](ChainNode& n, double v) { std::get<Tentacles3DParams>(n.params).taper = static_cast<float>(v); });
        addColorTable("colors", 
            tr("Color table"), p->colors,
            [](ChainNode& n) -> std::vector<uint32_t>& {
                return std::get<Tentacles3DParams>(n.params).colors;
            },
            tr("Palette from the preset — tentacle i takes entry i (white if empty)."));
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<Tentacles3DParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<Tentacles3DParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<Tentacles3DParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<StarfieldParams>(&params))
    {
        addColor("color", tr("Color"), p->color, [](ChainNode& n, uint32_t v) { std::get<StarfieldParams>(n.params).color = v; });
        addInt("maxStars", tr("Stars"), p->maxStars, 1, 8192, [](ChainNode& n, int v) { std::get<StarfieldParams>(n.params).maxStars = v; });
        addDouble("warpSpeed", tr("Warp speed"), p->warpSpeed, 0.1, 50.0, 0.5, [](ChainNode& n, double v) { std::get<StarfieldParams>(n.params).warpSpeed = static_cast<float>(v); });
        addBool("onBeat", tr("On beat"), p->onBeat, [](ChainNode& n, bool v) { std::get<StarfieldParams>(n.params).onBeat = v; });
        addDouble("beatSpeed", tr("Beat speed"), p->beatSpeed, 0.1, 50.0, 0.5, [](ChainNode& n, double v) { std::get<StarfieldParams>(n.params).beatSpeed = static_cast<float>(v); });
        addInt("durationFrames", tr("Duration (frames)"), p->durationFrames, 1, 200, [](ChainNode& n, int v) { std::get<StarfieldParams>(n.params).durationFrames = v; });
        const QStringList kStarBlendNames = {tr("Replace"), tr("Additive"), tr("50/50")};
        addEnum("blend", tr("Blend"), p->blend, kStarBlendNames, [](ChainNode& n, int v) { std::get<StarfieldParams>(n.params).blend = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<StarfieldParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<StarfieldParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<StarfieldParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<TimescopeParams>(&params))
    {
        addColor("color", tr("Color"), p->color, [](ChainNode& n, uint32_t v) { std::get<TimescopeParams>(n.params).color = v; });
        addInt("bands", tr("Bands"), p->bands, 1, 576, [](ChainNode& n, int v) { std::get<TimescopeParams>(n.params).bands = v; });
        addEnum("channel", tr("Channel"), p->channel, trTable(QStringList{"Left", "Right", "Center"}), [](ChainNode& n, int v) { std::get<TimescopeParams>(n.params).channel = v; });
        addBool("useChannel", tr("Apply channel"), p->useChannel, [](ChainNode& n, bool v) { std::get<TimescopeParams>(n.params).useChannel = v; });
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50", "Line (SRM)"}), [](ChainNode& n, int v) { std::get<TimescopeParams>(n.params).blend = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<TimescopeParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<TimescopeParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<TimescopeParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<DotGridParams>(&params))
    {
        addInt("spacing", tr("Spacing"), p->spacing, 2, 128, [](ChainNode& n, int v) { std::get<DotGridParams>(n.params).spacing = v; });
        addInt("xMove", tr("X move"), p->xMove, -1024, 1024, [](ChainNode& n, int v) { std::get<DotGridParams>(n.params).xMove = v; });
        addInt("yMove", tr("Y move"), p->yMove, -1024, 1024, [](ChainNode& n, int v) { std::get<DotGridParams>(n.params).yMove = v; });
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50", "Line (SRM)"}), [](ChainNode& n, int v) { std::get<DotGridParams>(n.params).blend = v; });
        addColorTable("colors", 
            tr("Color table"), p->colors,
            [](ChainNode& n) -> std::vector<uint32_t>& {
                return std::get<DotGridParams>(n.params).colors;
            },
            tr("AVS color table — the dots cycle through these over time."));
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<DotGridParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<DotGridParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<DotGridParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<DotPlaneParams>(&params))
    {
        addInt("rotVel", tr("Rotation speed"), p->rotVel, -50, 50, [](ChainNode& n, int v) { std::get<DotPlaneParams>(n.params).rotVel = v; });
        addInt("angle", tr("Angle"), p->angle, -90, 90, [](ChainNode& n, int v) { std::get<DotPlaneParams>(n.params).angle = v; });
        addDouble("startRotation", tr("Start rotation"), p->startRotation, 0.0, 360.0, 1.0, [](ChainNode& n, double v) { std::get<DotPlaneParams>(n.params).startRotation = static_cast<float>(v); });
        addRefDouble("camDistance", tr("Camera distance"), p->camDistance, 50.0, 2000.0, 10.0, 400.0, 1, [](ChainNode& n, double v) { std::get<DotPlaneParams>(n.params).camDistance = static_cast<float>(v); });
        addRefDouble("settle", tr("Settle"), p->settle, 0.0, 2.0, 0.01, 0.15, 3, [](ChainNode& n, double v) { std::get<DotPlaneParams>(n.params).settle = static_cast<float>(v); });
        for (int i = 0; i < 5; ++i)
            addColor("colors", tr("Color %1").arg(i + 1), p->colors[i], [i](ChainNode& n, uint32_t v) { std::get<DotPlaneParams>(n.params).colors[i] = v; });
        addReferenceNote(!p->initCode.empty() || !p->frameCode.empty() || !p->beatCode.empty());
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<DotPlaneParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<DotPlaneParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<DotPlaneParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<DotFountainParams>(&params))
    {
        addInt("rotVel", tr("Rotation speed"), p->rotVel, -50, 50, [](ChainNode& n, int v) { std::get<DotFountainParams>(n.params).rotVel = v; });
        addInt("angle", tr("Angle"), p->angle, -90, 90, [](ChainNode& n, int v) { std::get<DotFountainParams>(n.params).angle = v; });
        addDouble("startRotation", tr("Start rotation"), p->startRotation, 0.0, 360.0, 1.0, [](ChainNode& n, double v) { std::get<DotFountainParams>(n.params).startRotation = static_cast<float>(v); });
        for (int i = 0; i < 5; ++i)
            addColor("colors", tr("Color %1").arg(i + 1), p->colors[i], [i](ChainNode& n, uint32_t v) { std::get<DotFountainParams>(n.params).colors[i] = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<DotFountainParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<DotFountainParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<DotFountainParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<ChannelShiftParams>(&params))
    {
        addEnum("mode", tr("Mode"), p->mode, trTable(QStringList{"RGB", "RBG", "GBR", "GRB", "BRG", "BGR"}), [](ChainNode& n, int v) { std::get<ChannelShiftParams>(n.params).mode = v; });
        addBool("onBeat", tr("On beat (random)"), p->onBeat, [](ChainNode& n, bool v) { std::get<ChannelShiftParams>(n.params).onBeat = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<ChannelShiftParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<ChannelShiftParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<ChannelShiftParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<ColorReductionParams>(&params))
    {
        addInt("levels", tr("Levels (bits)"), p->levels, 1, 8, [](ChainNode& n, int v) { std::get<ColorReductionParams>(n.params).levels = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<ColorReductionParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<ColorReductionParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<ColorReductionParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<MultiplierParams>(&params))
    {
        addEnum("mode", tr("Factor"), p->mode, trTable(QStringList{"Saturate", "x8", "x4", "x2", "x0.5", "x0.25", "x0.125", "Keep"}), [](ChainNode& n, int v) { std::get<MultiplierParams>(n.params).mode = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<MultiplierParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<MultiplierParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<MultiplierParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<VideoDelayParams>(&params))
    {
        addInt("delay", tr("Delay"), p->delay, 1, 128, [](ChainNode& n, int v) { std::get<VideoDelayParams>(n.params).delay = v; });
        addBool("useBeats", tr("In beats"), p->useBeats, [](ChainNode& n, bool v) { std::get<VideoDelayParams>(n.params).useBeats = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<VideoDelayParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<VideoDelayParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<VideoDelayParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<MultiDelayParams>(&params))
    {
        addEnum("mode", tr("Mode"), p->mode, trTable(QStringList{"None", "Input (write)", "Output (read)"}), [](ChainNode& n, int v) { std::get<MultiDelayParams>(n.params).mode = v; });
        addInt("buffer", tr("Buffer"), p->buffer, 0, 5, [](ChainNode& n, int v) { std::get<MultiDelayParams>(n.params).buffer = v; });
        addInt("delay", tr("Delay"), p->delay, 1, 128, [](ChainNode& n, int v) { std::get<MultiDelayParams>(n.params).delay = v; });
        addBool("useBeats", tr("In beats"), p->useBeats, [](ChainNode& n, bool v) { std::get<MultiDelayParams>(n.params).useBeats = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<MultiDelayParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<MultiDelayParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<MultiDelayParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<Fractal2DParams>(&params))
    {
        addEnum("ftype", tr("Type"), p->type,
                trTable(QStringList{"Mandelbrot", "Julia", "Burning Ship", "Tricorn", "Multibrot",
                 "Newton", "Phoenix", "Magnet", "Nova"}),
                [](ChainNode& n, int v) { std::get<Fractal2DParams>(n.params).type = v; });
        addDouble("centerX", tr("Center X"), p->centerX, -4.0, 4.0, 0.01, [](ChainNode& n, double v) { std::get<Fractal2DParams>(n.params).centerX = static_cast<float>(v); });
        addDouble("centerY", tr("Center Y"), p->centerY, -4.0, 4.0, 0.01, [](ChainNode& n, double v) { std::get<Fractal2DParams>(n.params).centerY = static_cast<float>(v); });
        addDouble("zoom", tr("Zoom"), p->zoom, 0.001, 100000.0, 0.1, [](ChainNode& n, double v) { std::get<Fractal2DParams>(n.params).zoom = static_cast<float>(v); });
        addDouble("rotation", tr("Rotation"), p->rotation, -6.2832, 6.2832, 0.05, [](ChainNode& n, double v) { std::get<Fractal2DParams>(n.params).rotation = static_cast<float>(v); });
        addInt("maxIter", tr("Max iterations"), p->maxIter, 1, 2048, [](ChainNode& n, int v) { std::get<Fractal2DParams>(n.params).maxIter = v; });
        addDouble("juliaX", tr("Julia X"), p->juliaX, -2.0, 2.0, 0.001, [](ChainNode& n, double v) { std::get<Fractal2DParams>(n.params).juliaX = static_cast<float>(v); });
        addDouble("juliaY", tr("Julia Y"), p->juliaY, -2.0, 2.0, 0.001, [](ChainNode& n, double v) { std::get<Fractal2DParams>(n.params).juliaY = static_cast<float>(v); });
        addDouble("power", tr("Power"), p->power, 1.0, 16.0, 0.1, [](ChainNode& n, double v) { std::get<Fractal2DParams>(n.params).power = static_cast<float>(v); });
        addDouble("escapeR", tr("Escape R^2"), p->escapeR, 1.0, 1024.0, 1.0, [](ChainNode& n, double v) { std::get<Fractal2DParams>(n.params).escapeR = static_cast<float>(v); });
        addBool("smooth", tr("Smooth colour"), p->smooth, [](ChainNode& n, bool v) { std::get<Fractal2DParams>(n.params).smooth = v; });
        addDouble("colorScale", tr("Colour scale"), p->colorScale, 0.001, 4.0, 0.005, [](ChainNode& n, double v) { std::get<Fractal2DParams>(n.params).colorScale = static_cast<float>(v); });
        addDouble("colorCycle", tr("Colour cycle"), p->colorCycle, -4.0, 4.0, 0.05, [](ChainNode& n, double v) { std::get<Fractal2DParams>(n.params).colorCycle = static_cast<float>(v); });
        addColor("insideColor", tr("Inside colour"), p->insideColor, [](ChainNode& n, uint32_t v) { std::get<Fractal2DParams>(n.params).insideColor = v; });
        {
            auto* combo = new QComboBox(m_propContainer);
            lumi::modules::ColorGradientModule grad;
            for (const std::string& name : grad.presetNames())
                combo->addItem(QString::fromStdString(name));
            combo->setCurrentText(QString::fromStdString(p->gradientPreset));
            connect(combo, &QComboBox::currentTextChanged, this,
                    [this, path](const QString& t) {
                        const std::string name = t.toStdString();
                        mutate(path, [&](ChainNode& n) {
                            std::get<Fractal2DParams>(n.params).gradientPreset = name;
                        });
                    });
            form->addRow(tr("Palette"), combo);
        }
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50"}), [](ChainNode& n, int v) { std::get<Fractal2DParams>(n.params).blend = v; });
        addScript("initCode", tr("Init code"), p->initCode, [](ChainNode& n, std::string v) { std::get<Fractal2DParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame code"), p->frameCode, [](ChainNode& n, std::string v) { std::get<Fractal2DParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat code"), p->beatCode, [](ChainNode& n, std::string v) { std::get<Fractal2DParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<DomainWarpParams>(&params))
    {
        addInt("octaves", tr("Octaves"), p->octaves, 1, 10, [](ChainNode& n, int v) { std::get<DomainWarpParams>(n.params).octaves = v; });
        addDouble("lacunarity", tr("Lacunarity"), p->lacunarity, 1.0, 4.0, 0.05, [](ChainNode& n, double v) { std::get<DomainWarpParams>(n.params).lacunarity = static_cast<float>(v); });
        addDouble("gain", tr("Gain"), p->gain, 0.0, 1.0, 0.02, [](ChainNode& n, double v) { std::get<DomainWarpParams>(n.params).gain = static_cast<float>(v); });
        addDouble("scale", tr("Scale"), p->scale, 0.1, 32.0, 0.1, [](ChainNode& n, double v) { std::get<DomainWarpParams>(n.params).scale = static_cast<float>(v); });
        addDouble("warp", tr("Warp"), p->warp, 0.0, 8.0, 0.05, [](ChainNode& n, double v) { std::get<DomainWarpParams>(n.params).warp = static_cast<float>(v); });
        addDouble("warpScale", tr("Warp scale"), p->warpScale, 0.1, 8.0, 0.05, [](ChainNode& n, double v) { std::get<DomainWarpParams>(n.params).warpScale = static_cast<float>(v); });
        addDouble("speed", tr("Speed"), p->speed, -4.0, 4.0, 0.02, [](ChainNode& n, double v) { std::get<DomainWarpParams>(n.params).speed = static_cast<float>(v); });
        addDouble("offsetX", tr("Offset X"), p->offsetX, -32.0, 32.0, 0.1, [](ChainNode& n, double v) { std::get<DomainWarpParams>(n.params).offsetX = static_cast<float>(v); });
        addDouble("offsetY", tr("Offset Y"), p->offsetY, -32.0, 32.0, 0.1, [](ChainNode& n, double v) { std::get<DomainWarpParams>(n.params).offsetY = static_cast<float>(v); });
        addDouble("colorScale", tr("Colour scale"), p->colorScale, 0.01, 8.0, 0.05, [](ChainNode& n, double v) { std::get<DomainWarpParams>(n.params).colorScale = static_cast<float>(v); });
        addDouble("colorCycle", tr("Colour cycle"), p->colorCycle, -4.0, 4.0, 0.05, [](ChainNode& n, double v) { std::get<DomainWarpParams>(n.params).colorCycle = static_cast<float>(v); });
        {
            auto* combo = new QComboBox(m_propContainer);
            lumi::modules::ColorGradientModule grad;
            for (const std::string& name : grad.presetNames())
                combo->addItem(QString::fromStdString(name));
            combo->setCurrentText(QString::fromStdString(p->gradientPreset));
            connect(combo, &QComboBox::currentTextChanged, this,
                    [this, path](const QString& t) {
                        const std::string name = t.toStdString();
                        mutate(path, [&](ChainNode& n) {
                            std::get<DomainWarpParams>(n.params).gradientPreset = name;
                        });
                    });
            form->addRow(tr("Palette"), combo);
        }
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50"}), [](ChainNode& n, int v) { std::get<DomainWarpParams>(n.params).blend = v; });
        addScript("initCode", tr("Init code"), p->initCode, [](ChainNode& n, std::string v) { std::get<DomainWarpParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame code"), p->frameCode, [](ChainNode& n, std::string v) { std::get<DomainWarpParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat code"), p->beatCode, [](ChainNode& n, std::string v) { std::get<DomainWarpParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<SetRenderModeParams>(&params))
    {
        form->addRow(new QLabel(tr("Sets line width + blend for the render effects that follow."), m_propContainer));
        addBool("overrideBlend", tr("Override blend"), p->enabled, [](ChainNode& n, bool v) { std::get<SetRenderModeParams>(n.params).enabled = v; });
        addInt("lineWidth", tr("Line width"), p->lineWidth, 0, 255, [](ChainNode& n, int v) { std::get<SetRenderModeParams>(n.params).lineWidth = v; });
        addEnum("lineBlend", tr("Line blend"), p->lineBlend,
                trTable(QStringList{"Replace", "Additive", "Maximum", "50/50", "Sub (fb-c)",
                 "Sub (c-fb)", "Multiply", "Adjustable", "XOR (~Add)", "Minimum"}),
                [](ChainNode& n, int v) { std::get<SetRenderModeParams>(n.params).lineBlend = v; });
        addInt("adjustAlpha", tr("Adjustable alpha"), p->adjustAlpha, 0, 255, [](ChainNode& n, int v) { std::get<SetRenderModeParams>(n.params).adjustAlpha = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<SetRenderModeParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<SetRenderModeParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<SetRenderModeParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<RenderScaleParams>(&params))
    {
        form->addRow(new QLabel(tr("Renders the whole chain at window/divisor and "
                                   "upscales — the classic Winamp pixel-doubling "
                                   "look (AVS effects use fixed pixel sizes)."),
                                m_propContainer));
        addInt("divisor", tr("Divisor (window / N)"), p->divisor, 1, 8, [](ChainNode& n, int v) { std::get<RenderScaleParams>(n.params).divisor = v; });
        addEnum("filter", tr("Upscale filter"), p->filter, trTable(QStringList{"Nearest (chunky)", "Linear (smooth)"}),
                [](ChainNode& n, int v) { std::get<RenderScaleParams>(n.params).filter = v; });
    }
    else if (auto* p = std::get_if<BloomParams>(&params))
    {
        form->addRow(new QLabel(tr("Additive glow: downsample, separable 25-tap "
                                   "gaussian, add back (the \"Lights\" bloom — "
                                   "threshold 0 = reference). Display-only by "
                                   "default: the glow is mixed in at present "
                                   "time and never feeds back into the chain "
                                   "(uncheck for glow trails — accumulates in "
                                   "feedback chains!)."),
                                m_propContainer));
        addBool("post", tr("Display only (post)"), p->post, [](ChainNode& n, bool v) { std::get<BloomParams>(n.params).post = v; });
        addInt("downsample", tr("Downsample (1/2^n)"), p->downsample, 0, 4, [](ChainNode& n, int v) { std::get<BloomParams>(n.params).downsample = v; });
        addInt("radius", tr("Radius (sigma px)"), p->radius, 1, 32, [](ChainNode& n, int v) { std::get<BloomParams>(n.params).radius = v; });
        addDouble("intensity", tr("Intensity"), p->intensity, 0.0, 8.0, 0.1, [](ChainNode& n, double v) { std::get<BloomParams>(n.params).intensity = static_cast<float>(v); });
        addDouble("threshold", tr("Threshold"), p->threshold, 0.0, 1.0, 0.05, [](ChainNode& n, double v) { std::get<BloomParams>(n.params).threshold = static_cast<float>(v); });
        addBool("vignette", tr("Vignette"), p->vignette, [](ChainNode& n, bool v) { std::get<BloomParams>(n.params).vignette = v; });
        addDouble("vignetteStrength", tr("Vignette strength"), p->vignetteStrength, 0.0, 1.0, 0.05, [](ChainNode& n, double v) { std::get<BloomParams>(n.params).vignetteStrength = static_cast<float>(v); });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<BloomParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<BloomParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<BloomParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<Camera3DParams>(&params))
    {
        form->addRow(new QLabel(tr("Sets the 3D camera for the following 3D "
                                   "modules (per-frame state, like Set Render "
                                   "Mode). Scripts may override px..pz, tx..tz, "
                                   "fov, roll, fogstart, fogend."),
                                m_propContainer));

        addDouble("px", tr("Position X"), p->px, -1000.0, 1000.0, 0.1, [](ChainNode& n, double v) { std::get<Camera3DParams>(n.params).px = static_cast<float>(v); });
        addDouble("py", tr("Position Y"), p->py, -1000.0, 1000.0, 0.1, [](ChainNode& n, double v) { std::get<Camera3DParams>(n.params).py = static_cast<float>(v); });
        addDouble("pz", tr("Position Z"), p->pz, -1000.0, 1000.0, 0.1, [](ChainNode& n, double v) { std::get<Camera3DParams>(n.params).pz = static_cast<float>(v); });
        addDouble("tx", tr("Target X"), p->tx, -1000.0, 1000.0, 0.1, [](ChainNode& n, double v) { std::get<Camera3DParams>(n.params).tx = static_cast<float>(v); });
        addDouble("ty", tr("Target Y"), p->ty, -1000.0, 1000.0, 0.1, [](ChainNode& n, double v) { std::get<Camera3DParams>(n.params).ty = static_cast<float>(v); });
        addDouble("tz", tr("Target Z"), p->tz, -1000.0, 1000.0, 0.1, [](ChainNode& n, double v) { std::get<Camera3DParams>(n.params).tz = static_cast<float>(v); });
        addDouble("fov", tr("FOV (deg)"), p->fov, 1.0, 179.0, 1.0, [](ChainNode& n, double v) { std::get<Camera3DParams>(n.params).fov = static_cast<float>(v); });
        addDouble("roll", tr("Roll (deg)"), p->roll, -360.0, 360.0, 1.0, [](ChainNode& n, double v) { std::get<Camera3DParams>(n.params).roll = static_cast<float>(v); });
        addDouble("fogStart", tr("Fog start"), p->fogStart, 0.0, 1000.0, 0.5, [](ChainNode& n, double v) { std::get<Camera3DParams>(n.params).fogStart = static_cast<float>(v); });
        addDouble("fogEnd", tr("Fog end"), p->fogEnd, 0.0, 1000.0, 0.5, [](ChainNode& n, double v) { std::get<Camera3DParams>(n.params).fogEnd = static_cast<float>(v); });
        addColor("fogColor", tr("Fog color"), p->fogColor, [](ChainNode& n, uint32_t v) { std::get<Camera3DParams>(n.params).fogColor = v; });
        addScript("initCode", tr("Init code"), p->initCode, [](ChainNode& n, std::string v) { std::get<Camera3DParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame code"), p->frameCode, [](ChainNode& n, std::string v) { std::get<Camera3DParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat code"), p->beatCode, [](ChainNode& n, std::string v) { std::get<Camera3DParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<SuperScope3DParams>(&params))
    {
        form->addRow(new QLabel(tr("Scripted 3D point cloud: the point code "
                                   "writes x, y, z in WORLD units (y+ = up), "
                                   "plus size, red/green/blue, skip. Uses the "
                                   "active 3D camera (or the built-in default), "
                                   "drawn as additive soft sprites."),
                                m_propContainer));

        addInt("pointCount", tr("Points (n)"), p->pointCount, 1, 4096, [](ChainNode& n, int v) { std::get<SuperScope3DParams>(n.params).pointCount = v; });
        addEnum("renderMode", tr("Draw mode"), p->renderMode, trTable(QStringList{"Soft sprites", "Lines"}),
                [](ChainNode& n, int v) { std::get<SuperScope3DParams>(n.params).renderMode = v; });
        addDouble("size", tr("Default size (world)"), p->size, 0.0001, 100.0, 0.01, [](ChainNode& n, double v) { std::get<SuperScope3DParams>(n.params).size = static_cast<float>(v); });
        addDouble("falloff", tr("Sprite falloff (k)"), p->falloff, 0.5, 32.0, 0.5, [](ChainNode& n, double v) { std::get<SuperScope3DParams>(n.params).falloff = static_cast<float>(v); });
        addEnum("audioChannel", tr("Audio channel (v)"), p->audioChannel, trTable(QStringList{"Left", "Right", "Mono"}),
                [](ChainNode& n, int v) { std::get<SuperScope3DParams>(n.params).audioChannel = v; });
        addBool("spectrumSource", tr("v from spectrum"), p->spectrumSource, [](ChainNode& n, bool v) { std::get<SuperScope3DParams>(n.params).spectrumSource = v; });
        addScript("initCode", tr("Init code"), p->initCode, [](ChainNode& n, std::string v) { std::get<SuperScope3DParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame code"), p->frameCode, [](ChainNode& n, std::string v) { std::get<SuperScope3DParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat code"), p->beatCode, [](ChainNode& n, std::string v) { std::get<SuperScope3DParams>(n.params).beatCode = std::move(v); });
        addScript("pointCode", tr("Point code"), p->pointCode, [](ChainNode& n, std::string v) { std::get<SuperScope3DParams>(n.params).pointCode = std::move(v); });
    }
    else if (auto* p = std::get_if<Terrain3DParams>(&params))
    {
        form->addRow(new QLabel(tr("Heightfield after the \"Lights\" recipe: "
                                   "procedural base, spectrum as radial rings, "
                                   "spring relaxation. Scripts see the height "
                                   "grid as megabuf(gy*res+gx); the point code "
                                   "colors grid dots (i, gx, gy, h given)."),
                                m_propContainer));
        addInt("resolution", tr("Resolution"), p->resolution, 8, 128, [](ChainNode& n, int v) { std::get<Terrain3DParams>(n.params).resolution = v; });
        addDouble("extent", tr("Extent (world)"), p->extent, 0.1, 100.0, 0.5, [](ChainNode& n, double v) { std::get<Terrain3DParams>(n.params).extent = static_cast<float>(v); });
        addDouble("baseAmp", tr("Base amplitude"), p->baseAmp, 0.0, 10.0, 0.05, [](ChainNode& n, double v) { std::get<Terrain3DParams>(n.params).baseAmp = static_cast<float>(v); });
        addDouble("yOffset", tr("Y offset"), p->yOffset, -100.0, 100.0, 0.1, [](ChainNode& n, double v) { std::get<Terrain3DParams>(n.params).yOffset = static_cast<float>(v); });
        addDouble("ringAmp", tr("Spectrum rings"), p->ringAmp, 0.0, 10.0, 0.1, [](ChainNode& n, double v) { std::get<Terrain3DParams>(n.params).ringAmp = static_cast<float>(v); });
        addDouble("relax", tr("Relax (spring)"), p->relax, 0.0, 1.0, 0.02, [](ChainNode& n, double v) { std::get<Terrain3DParams>(n.params).relax = static_cast<float>(v); });
        addDouble("flatten", tr("Flatten"), p->flatten, 0.0, 1.0, 0.05, [](ChainNode& n, double v) { std::get<Terrain3DParams>(n.params).flatten = static_cast<float>(v); });
        addBool("drawMesh", tr("Draw mesh"), p->drawMesh, [](ChainNode& n, bool v) { std::get<Terrain3DParams>(n.params).drawMesh = v; });
        addColor("meshColor", tr("Mesh color"), p->meshColor, [](ChainNode& n, uint32_t v) { std::get<Terrain3DParams>(n.params).meshColor = v; });
        addBool("drawDots", tr("Draw dots"), p->drawDots, [](ChainNode& n, bool v) { std::get<Terrain3DParams>(n.params).drawDots = v; });
        addDouble("dotSize", tr("Dot size (world)"), p->dotSize, 0.0001, 10.0, 0.005, [](ChainNode& n, double v) { std::get<Terrain3DParams>(n.params).dotSize = static_cast<float>(v); });
        addDouble("falloff", tr("Sprite falloff (k)"), p->falloff, 0.5, 32.0, 0.5, [](ChainNode& n, double v) { std::get<Terrain3DParams>(n.params).falloff = static_cast<float>(v); });
        addColor("colorLow", tr("Color (valley)"), p->colorLow, [](ChainNode& n, uint32_t v) { std::get<Terrain3DParams>(n.params).colorLow = v; });
        addColor("colorHigh", tr("Color (peak)"), p->colorHigh, [](ChainNode& n, uint32_t v) { std::get<Terrain3DParams>(n.params).colorHigh = v; });
        addScript("initCode", tr("Init code"), p->initCode, [](ChainNode& n, std::string v) { std::get<Terrain3DParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame code"), p->frameCode, [](ChainNode& n, std::string v) { std::get<Terrain3DParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat code"), p->beatCode, [](ChainNode& n, std::string v) { std::get<Terrain3DParams>(n.params).beatCode = std::move(v); });
        addScript("pointCode", tr("Point code"), p->pointCode, [](ChainNode& n, std::string v) { std::get<Terrain3DParams>(n.params).pointCode = std::move(v); });
    }
    else if (auto* p = std::get_if<GlowOrbsParams>(&params))
    {
        form->addRow(new QLabel(tr("Low-poly glow orbs with two-color gradient, "
                                   "beat flash and halo (the \"Lights\" orbs). "
                                   "Point code runs PER ORB (i = orb index) and "
                                   "may set x,y,z, radius, sx,sy,sz, red/green/"
                                   "blue, red2/green2/blue2, flash."),
                                m_propContainer));
        addInt("orbCount", tr("Orbs (n)"), p->orbCount, 1, 64, [](ChainNode& n, int v) { std::get<GlowOrbsParams>(n.params).orbCount = v; });
        addDouble("haloScale", tr("Halo scale"), p->haloScale, 1.0, 10.0, 0.1, [](ChainNode& n, double v) { std::get<GlowOrbsParams>(n.params).haloScale = static_cast<float>(v); });
        addDouble("haloIntensity", tr("Halo intensity"), p->haloIntensity, 0.0, 4.0, 0.1, [](ChainNode& n, double v) { std::get<GlowOrbsParams>(n.params).haloIntensity = static_cast<float>(v); });
        addDouble("falloff", tr("Halo falloff (k)"), p->falloff, 0.5, 32.0, 0.5, [](ChainNode& n, double v) { std::get<GlowOrbsParams>(n.params).falloff = static_cast<float>(v); });
        addScript("initCode", tr("Init code"), p->initCode, [](ChainNode& n, std::string v) { std::get<GlowOrbsParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame code"), p->frameCode, [](ChainNode& n, std::string v) { std::get<GlowOrbsParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat code"), p->beatCode, [](ChainNode& n, std::string v) { std::get<GlowOrbsParams>(n.params).beatCode = std::move(v); });
        addScript("pointCode", tr("Point code"), p->pointCode, [](ChainNode& n, std::string v) { std::get<GlowOrbsParams>(n.params).pointCode = std::move(v); });
    }
    else if (auto* p = std::get_if<Fractal3DParams>(&params))
    {
        addEnum("ftype", tr("Type"), p->type, trTable(QStringList{"Mandelbulb", "Mandelbox", "Menger", "Quaternion-Julia", "KIFS"}), [](ChainNode& n, int v) { std::get<Fractal3DParams>(n.params).type = v; });
        addDouble("yaw", tr("Yaw"), p->yaw, -6.2832, 6.2832, 0.05, [](ChainNode& n, double v) { std::get<Fractal3DParams>(n.params).yaw = static_cast<float>(v); });
        addDouble("pitch", tr("Pitch"), p->pitch, -1.5, 1.5, 0.05, [](ChainNode& n, double v) { std::get<Fractal3DParams>(n.params).pitch = static_cast<float>(v); });
        addDouble("dist", tr("Distance"), p->dist, 0.5, 12.0, 0.1, [](ChainNode& n, double v) { std::get<Fractal3DParams>(n.params).dist = static_cast<float>(v); });
        addDouble("fov", tr("FOV"), p->fov, 0.3, 3.0, 0.05, [](ChainNode& n, double v) { std::get<Fractal3DParams>(n.params).fov = static_cast<float>(v); });
        addDouble("power", tr("Power"), p->power, 1.0, 16.0, 0.1, [](ChainNode& n, double v) { std::get<Fractal3DParams>(n.params).power = static_cast<float>(v); });
        addDouble("scale", tr("Scale"), p->scale, -4.0, 4.0, 0.05, [](ChainNode& n, double v) { std::get<Fractal3DParams>(n.params).scale = static_cast<float>(v); });
        addDouble("fold", tr("Fold"), p->fold, 0.1, 4.0, 0.05, [](ChainNode& n, double v) { std::get<Fractal3DParams>(n.params).fold = static_cast<float>(v); });
        addInt("maxSteps", tr("Max steps"), p->maxSteps, 8, 512, [](ChainNode& n, int v) { std::get<Fractal3DParams>(n.params).maxSteps = v; });
        addInt("maxIter", tr("DE iterations"), p->maxIter, 1, 64, [](ChainNode& n, int v) { std::get<Fractal3DParams>(n.params).maxIter = v; });
        addDouble("juliaX", tr("Julia X"), p->juliaX, -2.0, 2.0, 0.01, [](ChainNode& n, double v) { std::get<Fractal3DParams>(n.params).juliaX = static_cast<float>(v); });
        addDouble("juliaY", tr("Julia Y"), p->juliaY, -2.0, 2.0, 0.01, [](ChainNode& n, double v) { std::get<Fractal3DParams>(n.params).juliaY = static_cast<float>(v); });
        addDouble("juliaZ", tr("Julia Z"), p->juliaZ, -2.0, 2.0, 0.01, [](ChainNode& n, double v) { std::get<Fractal3DParams>(n.params).juliaZ = static_cast<float>(v); });
        addDouble("juliaW", tr("Julia W"), p->juliaW, -2.0, 2.0, 0.01, [](ChainNode& n, double v) { std::get<Fractal3DParams>(n.params).juliaW = static_cast<float>(v); });
        addDouble("lightYaw", tr("Light yaw"), p->lightYaw, -6.2832, 6.2832, 0.05, [](ChainNode& n, double v) { std::get<Fractal3DParams>(n.params).lightYaw = static_cast<float>(v); });
        addDouble("lightPitch", tr("Light pitch"), p->lightPitch, -1.5, 1.5, 0.05, [](ChainNode& n, double v) { std::get<Fractal3DParams>(n.params).lightPitch = static_cast<float>(v); });
        addDouble("ambient", tr("Ambient"), p->ambient, 0.0, 1.0, 0.02, [](ChainNode& n, double v) { std::get<Fractal3DParams>(n.params).ambient = static_cast<float>(v); });
        addBool("ao", tr("AO"), p->ao, [](ChainNode& n, bool v) { std::get<Fractal3DParams>(n.params).ao = v; });
        addDouble("colorScale", tr("Colour scale"), p->colorScale, 0.01, 8.0, 0.05, [](ChainNode& n, double v) { std::get<Fractal3DParams>(n.params).colorScale = static_cast<float>(v); });
        addDouble("colorCycle", tr("Colour cycle"), p->colorCycle, -4.0, 4.0, 0.05, [](ChainNode& n, double v) { std::get<Fractal3DParams>(n.params).colorCycle = static_cast<float>(v); });
        addColor("background", tr("Background"), p->background, [](ChainNode& n, uint32_t v) { std::get<Fractal3DParams>(n.params).background = v; });
        addGradient("gradientPreset", tr("Palette"), p->gradientPreset, [](ChainNode& n, std::string v) { std::get<Fractal3DParams>(n.params).gradientPreset = std::move(v); });
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50"}), [](ChainNode& n, int v) { std::get<Fractal3DParams>(n.params).blend = v; });
        addScript("initCode", tr("Init code"), p->initCode, [](ChainNode& n, std::string v) { std::get<Fractal3DParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame code"), p->frameCode, [](ChainNode& n, std::string v) { std::get<Fractal3DParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat code"), p->beatCode, [](ChainNode& n, std::string v) { std::get<Fractal3DParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<LyapunovParams>(&params))
    {
        addText("sequence", tr("Sequence"), p->sequence, [](ChainNode& n, std::string v) { std::get<LyapunovParams>(n.params).sequence = std::move(v); });
        addDouble("aMin", tr("a min"), p->aMin, 0.0, 4.0, 0.01, [](ChainNode& n, double v) { std::get<LyapunovParams>(n.params).aMin = static_cast<float>(v); });
        addDouble("aMax", tr("a max"), p->aMax, 0.0, 4.0, 0.01, [](ChainNode& n, double v) { std::get<LyapunovParams>(n.params).aMax = static_cast<float>(v); });
        addDouble("bMin", tr("b min"), p->bMin, 0.0, 4.0, 0.01, [](ChainNode& n, double v) { std::get<LyapunovParams>(n.params).bMin = static_cast<float>(v); });
        addDouble("bMax", tr("b max"), p->bMax, 0.0, 4.0, 0.01, [](ChainNode& n, double v) { std::get<LyapunovParams>(n.params).bMax = static_cast<float>(v); });
        addInt("warmup", tr("Warmup"), p->warmup, 0, 2000, [](ChainNode& n, int v) { std::get<LyapunovParams>(n.params).warmup = v; });
        addInt("iterations", tr("Iterations"), p->iterations, 1, 4000, [](ChainNode& n, int v) { std::get<LyapunovParams>(n.params).iterations = v; });
        addColor("negColor", tr("Ordered colour"), p->negColor, [](ChainNode& n, uint32_t v) { std::get<LyapunovParams>(n.params).negColor = v; });
        addDouble("colorScale", tr("Colour scale"), p->colorScale, 0.01, 8.0, 0.05, [](ChainNode& n, double v) { std::get<LyapunovParams>(n.params).colorScale = static_cast<float>(v); });
        addDouble("colorCycle", tr("Colour cycle"), p->colorCycle, -4.0, 4.0, 0.05, [](ChainNode& n, double v) { std::get<LyapunovParams>(n.params).colorCycle = static_cast<float>(v); });
        addGradient("gradientPreset", tr("Palette"), p->gradientPreset, [](ChainNode& n, std::string v) { std::get<LyapunovParams>(n.params).gradientPreset = std::move(v); });
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50"}), [](ChainNode& n, int v) { std::get<LyapunovParams>(n.params).blend = v; });
        addScript("initCode", tr("Init code"), p->initCode, [](ChainNode& n, std::string v) { std::get<LyapunovParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame code"), p->frameCode, [](ChainNode& n, std::string v) { std::get<LyapunovParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat code"), p->beatCode, [](ChainNode& n, std::string v) { std::get<LyapunovParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<KleinianParams>(&params))
    {
        addInt("p", tr("p"), p->p, 3, 20, [](ChainNode& n, int v) { std::get<KleinianParams>(n.params).p = v; });
        addInt("q", tr("q"), p->q, 3, 20, [](ChainNode& n, int v) { std::get<KleinianParams>(n.params).q = v; });
        addInt("iterations", tr("Iterations"), p->iterations, 1, 200, [](ChainNode& n, int v) { std::get<KleinianParams>(n.params).iterations = v; });
        addDouble("morph", tr("Morph"), p->morph, -6.2832, 6.2832, 0.05, [](ChainNode& n, double v) { std::get<KleinianParams>(n.params).morph = static_cast<float>(v); });
        addDouble("zoom", tr("Zoom"), p->zoom, 0.1, 8.0, 0.05, [](ChainNode& n, double v) { std::get<KleinianParams>(n.params).zoom = static_cast<float>(v); });
        addDouble("rotation", tr("Rotation"), p->rotation, -6.2832, 6.2832, 0.05, [](ChainNode& n, double v) { std::get<KleinianParams>(n.params).rotation = static_cast<float>(v); });
        addDouble("colorScale", tr("Colour scale"), p->colorScale, 0.01, 8.0, 0.05, [](ChainNode& n, double v) { std::get<KleinianParams>(n.params).colorScale = static_cast<float>(v); });
        addDouble("colorCycle", tr("Colour cycle"), p->colorCycle, -4.0, 4.0, 0.05, [](ChainNode& n, double v) { std::get<KleinianParams>(n.params).colorCycle = static_cast<float>(v); });
        addGradient("gradientPreset", tr("Palette"), p->gradientPreset, [](ChainNode& n, std::string v) { std::get<KleinianParams>(n.params).gradientPreset = std::move(v); });
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50"}), [](ChainNode& n, int v) { std::get<KleinianParams>(n.params).blend = v; });
        addScript("initCode", tr("Init code"), p->initCode, [](ChainNode& n, std::string v) { std::get<KleinianParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame code"), p->frameCode, [](ChainNode& n, std::string v) { std::get<KleinianParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat code"), p->beatCode, [](ChainNode& n, std::string v) { std::get<KleinianParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<FractalZoomerParams>(&params))
    {
        addEnum("ftype", tr("Type"), p->type, trTable(QStringList{"Mandelbrot", "Julia", "Burning Ship"}), [](ChainNode& n, int v) { std::get<FractalZoomerParams>(n.params).type = v; });
        addDouble("centerX", tr("Center X"), p->centerX, -2.0, 2.0, 0.0001, [](ChainNode& n, double v) { std::get<FractalZoomerParams>(n.params).centerX = static_cast<float>(v); });
        addDouble("centerY", tr("Center Y"), p->centerY, -2.0, 2.0, 0.0001, [](ChainNode& n, double v) { std::get<FractalZoomerParams>(n.params).centerY = static_cast<float>(v); });
        addDouble("juliaX", tr("Julia X"), p->juliaX, -2.0, 2.0, 0.001, [](ChainNode& n, double v) { std::get<FractalZoomerParams>(n.params).juliaX = static_cast<float>(v); });
        addDouble("juliaY", tr("Julia Y"), p->juliaY, -2.0, 2.0, 0.001, [](ChainNode& n, double v) { std::get<FractalZoomerParams>(n.params).juliaY = static_cast<float>(v); });
        addInt("maxIter", tr("Max iterations"), p->maxIter, 1, 2048, [](ChainNode& n, int v) { std::get<FractalZoomerParams>(n.params).maxIter = v; });
        addDouble("zoomSpeed", tr("Zoom speed"), p->zoomSpeed, 0.9, 1.2, 0.001, [](ChainNode& n, double v) { std::get<FractalZoomerParams>(n.params).zoomSpeed = static_cast<float>(v); });
        addDouble("rotationSpeed", tr("Rotation speed"), p->rotationSpeed, -0.2, 0.2, 0.001, [](ChainNode& n, double v) { std::get<FractalZoomerParams>(n.params).rotationSpeed = static_cast<float>(v); });
        addDouble("feedback", tr("Feedback"), p->feedback, 0.0, 1.0, 0.02, [](ChainNode& n, double v) { std::get<FractalZoomerParams>(n.params).feedback = static_cast<float>(v); });
        addDouble("colorScale", tr("Colour scale"), p->colorScale, 0.001, 4.0, 0.005, [](ChainNode& n, double v) { std::get<FractalZoomerParams>(n.params).colorScale = static_cast<float>(v); });
        addDouble("colorCycle", tr("Colour cycle"), p->colorCycle, -4.0, 4.0, 0.05, [](ChainNode& n, double v) { std::get<FractalZoomerParams>(n.params).colorCycle = static_cast<float>(v); });
        addColor("insideColor", tr("Inside colour"), p->insideColor, [](ChainNode& n, uint32_t v) { std::get<FractalZoomerParams>(n.params).insideColor = v; });
        addGradient("gradientPreset", tr("Palette"), p->gradientPreset, [](ChainNode& n, std::string v) { std::get<FractalZoomerParams>(n.params).gradientPreset = std::move(v); });
        addScript("initCode", tr("Init code"), p->initCode, [](ChainNode& n, std::string v) { std::get<FractalZoomerParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame code"), p->frameCode, [](ChainNode& n, std::string v) { std::get<FractalZoomerParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat code"), p->beatCode, [](ChainNode& n, std::string v) { std::get<FractalZoomerParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<StrangeAttractorParams>(&params))
    {
        addEnum("ftype", tr("Type"), p->type, trTable(QStringList{"Lorenz", "Clifford", "De Jong", "Aizawa"}), [](ChainNode& n, int v) { std::get<StrangeAttractorParams>(n.params).type = v; });
        addDouble("a", tr("a"), p->a, -3.0, 3.0, 0.01, [](ChainNode& n, double v) { std::get<StrangeAttractorParams>(n.params).a = static_cast<float>(v); });
        addDouble("b", tr("b"), p->b, -3.0, 3.0, 0.01, [](ChainNode& n, double v) { std::get<StrangeAttractorParams>(n.params).b = static_cast<float>(v); });
        addDouble("c", tr("c"), p->c, -3.0, 3.0, 0.01, [](ChainNode& n, double v) { std::get<StrangeAttractorParams>(n.params).c = static_cast<float>(v); });
        addDouble("d", tr("d"), p->d, -3.0, 3.0, 0.01, [](ChainNode& n, double v) { std::get<StrangeAttractorParams>(n.params).d = static_cast<float>(v); });
        addInt("points", tr("Points"), p->points, 1, 100000, [](ChainNode& n, int v) { std::get<StrangeAttractorParams>(n.params).points = v; });
        addDouble("scale", tr("Scale"), p->scale, 0.01, 4.0, 0.01, [](ChainNode& n, double v) { std::get<StrangeAttractorParams>(n.params).scale = static_cast<float>(v); });
        addDouble("rotation", tr("Rotation"), p->rotation, -6.2832, 6.2832, 0.05, [](ChainNode& n, double v) { std::get<StrangeAttractorParams>(n.params).rotation = static_cast<float>(v); });
        addDouble("rotationSpeed", tr("Rotation speed"), p->rotationSpeed, -2.0, 2.0, 0.02, [](ChainNode& n, double v) { std::get<StrangeAttractorParams>(n.params).rotationSpeed = static_cast<float>(v); });
        addColor("color", tr("Color"), p->color, [](ChainNode& n, uint32_t v) { std::get<StrangeAttractorParams>(n.params).color = v; });
        addBool("useGradient", tr("Use gradient"), p->useGradient, [](ChainNode& n, bool v) { std::get<StrangeAttractorParams>(n.params).useGradient = v; });
        addGradient("gradientPreset", tr("Palette"), p->gradientPreset, [](ChainNode& n, std::string v) { std::get<StrangeAttractorParams>(n.params).gradientPreset = std::move(v); });
        addDouble("dotSize", tr("Dot size"), p->dotSize, 1.0, 32.0, 0.5, [](ChainNode& n, double v) { std::get<StrangeAttractorParams>(n.params).dotSize = static_cast<float>(v); });
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50"}), [](ChainNode& n, int v) { std::get<StrangeAttractorParams>(n.params).blend = v; });
        addScript("initCode", tr("Init code"), p->initCode, [](ChainNode& n, std::string v) { std::get<StrangeAttractorParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame code"), p->frameCode, [](ChainNode& n, std::string v) { std::get<StrangeAttractorParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat code"), p->beatCode, [](ChainNode& n, std::string v) { std::get<StrangeAttractorParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<FlameParams>(&params))
    {
        addEnum("variation", tr("Variation"), p->variation, trTable(QStringList{"Linear", "Sinusoidal", "Spherical", "Swirl", "Horseshoe"}), [](ChainNode& n, int v) { std::get<FlameParams>(n.params).variation = v; });
        addInt("functions", tr("Functions"), p->functions, 2, 4, [](ChainNode& n, int v) { std::get<FlameParams>(n.params).functions = v; });
        addInt("points", tr("Points"), p->points, 1, 200000, [](ChainNode& n, int v) { std::get<FlameParams>(n.params).points = v; });
        addDouble("scale", tr("Scale"), p->scale, 0.05, 4.0, 0.02, [](ChainNode& n, double v) { std::get<FlameParams>(n.params).scale = static_cast<float>(v); });
        addDouble("rotation", tr("Rotation"), p->rotation, -6.2832, 6.2832, 0.05, [](ChainNode& n, double v) { std::get<FlameParams>(n.params).rotation = static_cast<float>(v); });
        addDouble("rotationSpeed", tr("Rotation speed"), p->rotationSpeed, -2.0, 2.0, 0.02, [](ChainNode& n, double v) { std::get<FlameParams>(n.params).rotationSpeed = static_cast<float>(v); });
        addGradient("gradientPreset", tr("Palette"), p->gradientPreset, [](ChainNode& n, std::string v) { std::get<FlameParams>(n.params).gradientPreset = std::move(v); });
        addDouble("dotSize", tr("Dot size"), p->dotSize, 1.0, 16.0, 0.5, [](ChainNode& n, double v) { std::get<FlameParams>(n.params).dotSize = static_cast<float>(v); });
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50"}), [](ChainNode& n, int v) { std::get<FlameParams>(n.params).blend = v; });
        addScript("initCode", tr("Init code"), p->initCode, [](ChainNode& n, std::string v) { std::get<FlameParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame code"), p->frameCode, [](ChainNode& n, std::string v) { std::get<FlameParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat code"), p->beatCode, [](ChainNode& n, std::string v) { std::get<FlameParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<ReactionDiffusionParams>(&params))
    {
        addDouble("feed", tr("Feed"), p->feed, 0.0, 0.1, 0.001, [](ChainNode& n, double v) { std::get<ReactionDiffusionParams>(n.params).feed = static_cast<float>(v); });
        addDouble("kill", tr("Kill"), p->kill, 0.0, 0.1, 0.001, [](ChainNode& n, double v) { std::get<ReactionDiffusionParams>(n.params).kill = static_cast<float>(v); });
        addDouble("diffA", tr("Diffuse A"), p->diffA, 0.0, 2.0, 0.02, [](ChainNode& n, double v) { std::get<ReactionDiffusionParams>(n.params).diffA = static_cast<float>(v); });
        addDouble("diffB", tr("Diffuse B"), p->diffB, 0.0, 2.0, 0.02, [](ChainNode& n, double v) { std::get<ReactionDiffusionParams>(n.params).diffB = static_cast<float>(v); });
        addInt("stepsPerFrame", tr("Steps/frame"), p->stepsPerFrame, 1, 64, [](ChainNode& n, int v) { std::get<ReactionDiffusionParams>(n.params).stepsPerFrame = v; });
        addBool("seedOnBeat", tr("Seed on beat"), p->seedOnBeat, [](ChainNode& n, bool v) { std::get<ReactionDiffusionParams>(n.params).seedOnBeat = v; });
        addDouble("colorScale", tr("Colour scale"), p->colorScale, 0.01, 8.0, 0.05, [](ChainNode& n, double v) { std::get<ReactionDiffusionParams>(n.params).colorScale = static_cast<float>(v); });
        addDouble("colorCycle", tr("Colour cycle"), p->colorCycle, -4.0, 4.0, 0.05, [](ChainNode& n, double v) { std::get<ReactionDiffusionParams>(n.params).colorCycle = static_cast<float>(v); });
        addGradient("gradientPreset", tr("Palette"), p->gradientPreset, [](ChainNode& n, std::string v) { std::get<ReactionDiffusionParams>(n.params).gradientPreset = std::move(v); });
        addEnum("blend", tr("Blend"), p->blend, trTable(QStringList{"Replace", "Additive", "50/50"}), [](ChainNode& n, int v) { std::get<ReactionDiffusionParams>(n.params).blend = v; });
        addScript("initCode", tr("Init code"), p->initCode, [](ChainNode& n, std::string v) { std::get<ReactionDiffusionParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame code"), p->frameCode, [](ChainNode& n, std::string v) { std::get<ReactionDiffusionParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat code"), p->beatCode, [](ChainNode& n, std::string v) { std::get<ReactionDiffusionParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<ShadertoyParams>(&params))
    {
        // Shadertoy node (strand S, S65): code in the mainImage convention, one
        // fragment pass. Origin (S3 import) is display only.
        addOrigin(p->origin);

        // Compile errors of the render host: thanks to `#line 1` in the wrapper, the
        // driver logs carry the line numbers of the USER code. Updates when the
        // editor is rebuilt (click the node again).
        uint64_t stNodeId = 0;
        {
            QMutexLocker lock(m_mutex);
            if (ChainNode* n = nodeAtPath(path)) stNodeId = n->nodeId;
        }
        const std::string stErr =
            m_host != nullptr ? m_host->shadertoyError(stNodeId) : std::string();
        if (!stErr.empty())
        {
            auto* err = new QLabel(
                tr("⚠ Compile error:\n%1")
                    .arg(QString::fromStdString(stErr).left(600)),
                m_propContainer);
            err->setWordWrap(true);
            err->setStyleSheet(QStringLiteral("color:#d08080"));
            form->addRow(err);
        }

        // --- URL/ID import (S3): official API, GET ONLY at the push of a button -----
        {
            auto* row = new QWidget(m_propContainer);
            auto* hl = new QHBoxLayout(row);
            hl->setContentsMargins(0, 0, 0, 0);
            auto* urlEdit = new QLineEdit(row);
            urlEdit->setPlaceholderText(
                tr("https://www.shadertoy.com/view/... or ID"));
            if (!p->origin.url.empty())
                urlEdit->setText(QString::fromStdString(p->origin.url));
            // Icon instead of "Import" (S78): like every field, the row must be able to
            // shrink to kFieldMinWidth; the text is in the tooltip.
            auto* importBtn = new QToolButton(row);
            importBtn->setText(QString::fromUtf8("⤓"));
            importBtn->setToolTip(
                tr("Import: loads the shader through the official API (visibility "
                   "'public+api' only). Needs an API key (field below)."));
            auto* openBtn = new QToolButton(row);
            openBtn->setText(QStringLiteral("🌐"));
            openBtn->setToolTip(
                tr("Open Shadertoy in the browser — this shader's page, "
                   "otherwise shadertoy.com for browsing."));
            hl->addWidget(urlEdit, 1);
            hl->addWidget(importBtn);
            hl->addWidget(openBtn);
            form->addRow(tr("Shadertoy URL / ID"), row);

            const std::string nodeUrl = p->origin.url;
            connect(openBtn, &QToolButton::clicked, this, [urlEdit, nodeUrl]() {
                // Field content wins (freshly pasted URL), otherwise the
                // node metadata, otherwise the home page
                const QString typed = urlEdit->text().trimmed();
                const QString id = lumi::shadertoy::extractShaderId(typed);
                QUrl target(QStringLiteral("https://www.shadertoy.com/"));
                if (!id.isEmpty())
                    target = QUrl(QStringLiteral("https://www.shadertoy.com/view/") + id);
                else if (!nodeUrl.empty())
                    target = QUrl(QString::fromStdString(nodeUrl));
                QDesktopServices::openUrl(target);
            });

            auto* keyEdit = new QLineEdit(row->parentWidget());
            keyEdit->setEchoMode(QLineEdit::Password);
            keyEdit->setPlaceholderText(tr("Shadertoy API key (stored locally)"));
            {
                QSettings settings;
                keyEdit->setText(
                    settings.value(QStringLiteral("shadertoy/apiKey")).toString());
            }
            keyEdit->setToolTip(
                tr("Free at shadertoy.com → Profile → Apps. Stored ONLY "
                   "locally (QSettings) — never in the preset or repo."));
            connect(keyEdit, &QLineEdit::editingFinished, this, [keyEdit]() {
                QSettings settings;
                settings.setValue(QStringLiteral("shadertoy/apiKey"),
                                  keyEdit->text().trimmed());
            });
            form->addRow(tr("API key"), keyEdit);

            connect(importBtn, &QToolButton::clicked, this,
                    [this, path, urlEdit, keyEdit]() {
                        const QString id =
                            lumi::shadertoy::extractShaderId(urlEdit->text());
                        if (id.isEmpty())
                        {
                            QMessageBox::warning(
                                this, tr("Shadertoy import"),
                                tr("No shader ID recognised — enter a URL in the form "
                                   "shadertoy.com/view/<ID> or the ID itself."));
                            return;
                        }
                        const QString key = keyEdit->text().trimmed();
                        if (key.isEmpty())
                        {
                            QMessageBox::warning(
                                this, tr("Shadertoy import"),
                                tr("API key missing. Create one for free: "
                                   "shadertoy.com → Profile → Apps, then enter "
                                   "it here (stays local)."));
                            return;
                        }
                        if (m_netManager == nullptr)
                        {
                            m_netManager = new QNetworkAccessManager(this);
                            m_netManager->setTransferTimeout(10000);
                        }
                        QNetworkRequest req(lumi::shadertoy::apiRequestUrl(id, key));
                        QNetworkReply* reply = m_netManager->get(req);
                        connect(reply, &QNetworkReply::finished, this,
                                [this, path, id, reply]() {
                                    reply->deleteLater();
                                    if (reply->error() != QNetworkReply::NoError)
                                    {
                                        QMessageBox::warning(
                                            this, tr("Shadertoy import"),
                                            tr("Network error: %1")
                                                .arg(reply->errorString()));
                                        return;
                                    }
                                    const auto result = lumi::shadertoy::parseApiReply(
                                        reply->readAll(), id);
                                    if (!result.ok)
                                    {
                                        QMessageBox::warning(this,
                                                             tr("Shadertoy import"),
                                                             result.error);
                                        return;
                                    }
                                    mutate(path, [&](ChainNode& n) {
                                        auto* sp =
                                            std::get_if<ShadertoyParams>(&n.params);
                                        if (sp == nullptr) return;
                                        const int blend = sp->blend;  // Keep the user's choice
                                        *sp = result.params;
                                        sp->blend = blend;
                                        if (n.displayName.empty() ||
                                            n.displayName == "Shadertoy")
                                            n.displayName = sp->origin.name;
                                    });
                                    QString note =
                                        tr("Shader '%1' imported.")
                                            .arg(QString::fromStdString(
                                                result.params.origin.name));
                                    if (!result.report.isEmpty())
                                        note += QStringLiteral("\n\n") +
                                                result.report.join(QStringLiteral("\n"));
                                    QMessageBox::information(
                                        this, tr("Shadertoy import"), note);
                                    // Rebuild the editor: show code/metadata
                                    QMetaObject::invokeMethod(
                                        this, [this, path] { buildPropertyEditor(path); },
                                        Qt::QueuedConnection);
                                });
                    });
        }

        // GLSL code editor with ⓘ reference + ⤢ large editor (AVS comfort).
        // Export name base (S69): shader metadata name before node name.
        const QString stExportBase = !p->origin.name.empty()
                                         ? QString::fromStdString(p->origin.name)
                                     : !nodeName.empty()
                                         ? QString::fromStdString(nodeName)
                                         : QStringLiteral("shadertoy");
        addCodeEditor(
            tr("Shader code (Image)"), p->code,
            tr("void mainImage(out vec4 fragColor, in vec2 fragCoord) { ... }"),
            shadertoyReferenceHtml(),
            tr("mainImage in Shadertoy convention; fragCoord = pixel from "
               "bottom left. ⓘ shows uniforms, audio layout and "
               "buffer semantics; ⤢ opens the large editor."),
            160,
            lumi::scriptedit::shaderExportName(stExportBase,
                                               QStringLiteral("shadertoy"),
                                               QStringLiteral("image")),
            QStringLiteral("shadertoy"),
            [](ChainNode& n, std::string v) {
                std::get<ShadertoyParams>(n.params).code = std::move(v);
            });
        // Channel bindings: per iChannel Nothing / Buffer A–D / Audio (S4) as well as
        // chain input and AVS global buffers 1–8 (S72). For the encoding see
        // kShadertoyInput* (SSOT); combo index = value + 1 — the list MUST
        // therefore be in the order of the values, without gaps.
        QStringList kInputNames = {tr("None"),     tr("Buffer A"), tr("Buffer B"),
                                   tr("Buffer C"), tr("Buffer D"), tr("Audio"),
                                   tr("Chain input")};
        for (int n = 1; n <= lumi::multieffect::kShadertoyInputAvsCount; ++n)
            kInputNames << tr("AVS buffer %1").arg(n);
        const int kInputMax = lumi::multieffect::kShadertoyInputMax + 1;
        const auto inputToIndex = [kInputMax](int v) {
            return std::clamp(v + 1, 0, kInputMax);
        };
        const auto indexToInput = [kInputMax](int idx) {
            return std::clamp(idx, 0, kInputMax) - 1;
        };
        const auto addInputCombos =
            [&](const std::array<int, 4>& input,
                std::function<std::array<int, 4>&(ChainNode&)> access,
                const QString& prefix) {
                for (int c = 0; c < 4; ++c)
                {
                    auto* combo = new QComboBox(m_propContainer);
                    combo->addItems(kInputNames);
                    combo->setCurrentIndex(
                        inputToIndex(input[static_cast<std::size_t>(c)]));
                    combo->setToolTip(
                        tr("Audio = 512x2 texture (row 0 spectrum, row 1 "
                           "waveform). A buffer reference to itself or a "
                           "later buffer reads the previous frame (feedback).\n"
                           "Chain input = the image this node "
                           "receives — lets Shadertoy image filters run "
                           "directly.\nAVS buffer 1–8 = the slots of "
                           "'Buffer Save', as they are when this node runs "
                           "(never written = black)."));
                    connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                            this, [this, path, access, c, indexToInput](int idx) {
                                mutate(path, [&](ChainNode& n) {
                                    access(n)[static_cast<std::size_t>(c)] =
                                        indexToInput(idx);
                                });
                            });
                    form->addRow(prefix.arg(c), combo);
                }
            };
        addInputCombos(p->imageInput,
                       [](ChainNode& n) -> std::array<int, 4>& {
                           return std::get<ShadertoyParams>(n.params).imageInput;
                       },
                       tr("Image iChannel%1"));
        addEnum("blend", tr("Blend"), std::clamp(p->blend, 0, 2),
                {tr("Replace"), tr("Additive"), tr("50/50")},
                [](ChainNode& n, int v) {
                    std::get<ShadertoyParams>(n.params).blend = v;
                });
        // Block E (S79, decision 1a): `blend` + own uniforms by formula.
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<ShadertoyParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<ShadertoyParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<ShadertoyParams>(n.params).beatCode = std::move(v); });

        // --- Buffer A..D (S4): one code editor each + bindings + remove ----
        for (int bi = 0; bi < static_cast<int>(p->buffers.size()) && bi < 4; ++bi)
        {
            const auto& buf = p->buffers[static_cast<std::size_t>(bi)];
            auto* head = new QWidget(m_propContainer);
            auto* hh = new QHBoxLayout(head);
            hh->setContentsMargins(0, 8, 0, 0);
            hh->addWidget(new QLabel(
                tr("— Buffer %1 —").arg(QChar(static_cast<char16_t>('A' + bi))), head));
            hh->addStretch(1);
            auto* removeBtn = new QToolButton(head);
            removeBtn->setText(QStringLiteral("✕"));
            removeBtn->setToolTip(tr("Remove buffer (the following ones move up — "
                                     "adjust references if needed)"));
            connect(removeBtn, &QToolButton::clicked, this, [this, path, bi]() {
                mutate(path, [&](ChainNode& n) {
                    auto& sp = std::get<ShadertoyParams>(n.params);
                    if (bi < static_cast<int>(sp.buffers.size()))
                        sp.buffers.erase(sp.buffers.begin() + bi);
                });
                QMetaObject::invokeMethod(
                    this, [this, path] { buildPropertyEditor(path); },
                    Qt::QueuedConnection);
            });
            hh->addWidget(removeBtn);
            form->addRow(head);

            addCodeEditor(
                tr("Code Buffer %1").arg(QChar(static_cast<char16_t>('A' + bi))),
                buf.code,
                tr("void mainImage(out vec4 fragColor, in vec2 fragCoord) { ... }"),
                shadertoyReferenceHtml(),
                tr("Buffer pass: writes raw into an RGBA32F target (no "
                   "blend/clamp, alpha is kept). A binding to itself "
                   "reads the previous frame (feedback)."),
                120,
                lumi::scriptedit::shaderExportName(
                    stExportBase, QStringLiteral("shadertoy"),
                    QStringLiteral("buffer%1").arg(
                        QChar(static_cast<char16_t>('A' + bi)))),
                QStringLiteral("shadertoy"),
                [bi](ChainNode& n, std::string v) {
                    auto& sp = std::get<ShadertoyParams>(n.params);
                    if (bi < static_cast<int>(sp.buffers.size()))
                        sp.buffers[static_cast<std::size_t>(bi)].code = std::move(v);
                });
            addInputCombos(buf.input,
                           [bi](ChainNode& n) -> std::array<int, 4>& {
                               return std::get<ShadertoyParams>(n.params)
                                   .buffers[static_cast<std::size_t>(bi)]
                                   .input;
                           },
                           tr("%1 iChannel%2").arg(QChar(static_cast<char16_t>('A' + bi))).arg("%1"));
        }
        if (p->buffers.size() < 4)
        {
            auto* addBtn = new QPushButton(tr("Add buffer"), m_propContainer);
            addBtn->setToolTip(
                tr("New buffer pass (A–D): renders BEFORE the image pass into its "
                   "own RGBA32F target; a self-reference reads the previous frame."));
            connect(addBtn, &QPushButton::clicked, this, [this, path]() {
                mutate(path, [&](ChainNode& n) {
                    auto& sp = std::get<ShadertoyParams>(n.params);
                    if (sp.buffers.size() >= 4) return;
                    ShadertoyPass pass;
                    pass.code = "void mainImage(out vec4 fragColor, in vec2 "
                                "fragCoord)\n{\n    fragColor = vec4(0.0);\n}\n";
                    sp.buffers.push_back(std::move(pass));
                });
                QMetaObject::invokeMethod(
                    this, [this, path] { buildPropertyEditor(path); },
                    Qt::QueuedConnection);
            });
            form->addRow(addBtn);
        }

        auto* hint = new QLabel(
            tr("Uniforms: full Shadertoy set (iTime, iResolution, iChannel0-3, "
               "...) + bass/mid/treb/vol/beat. Audio binding = 512x2 texture "
               "(row 0 spectrum, row 1 waveform); buffers render A→D before "
               "the image pass."),
            m_propContainer);
        hint->setWordWrap(true);
        form->addRow(hint);
    }
    else if (auto* p = std::get_if<MeshWarpParams>(&params))
    {
        // Mesh Warp node (strand G1, S69): GPU vertex warp of the chain image.
        // Compile errors of the render host (shared stError field — see
        // shadertoyError()): updates when the editor is rebuilt.
        uint64_t mwNodeId = 0;
        {
            QMutexLocker lock(m_mutex);
            if (ChainNode* n = nodeAtPath(path)) mwNodeId = n->nodeId;
        }
        const std::string mwErr =
            m_host != nullptr ? m_host->shadertoyError(mwNodeId) : std::string();
        if (!mwErr.empty())
        {
            auto* err = new QLabel(
                tr("⚠ Compile error:\n%1")
                    .arg(QString::fromStdString(mwErr).left(600)),
                m_propContainer);
            err->setWordWrap(true);
            err->setStyleSheet(QStringLiteral("color:#d08080"));
            form->addRow(err);
        }

        const QString mwExportBase = !nodeName.empty()
                                         ? QString::fromStdString(nodeName)
                                         : QStringLiteral("meshwarp");
        addCodeEditor(
            tr("Warp function (GLSL)"), p->code,
            tr("vec2 warp(vec2 uv) { return uv; }"), meshWarpReferenceHtml(),
            tr("Runs per grid vertex in the vertex shader; return value = source UV "
               "to sample. ⓘ shows the contract and the uniforms; ⤢ opens "
               "the large editor."),
            160,
            lumi::scriptedit::shaderExportName(mwExportBase,
                                               QStringLiteral("meshwarp")),
            QStringLiteral("meshwarp"),
            [](ChainNode& n, std::string v) {
                std::get<MeshWarpParams>(n.params).code = std::move(v);
            });
        addInt("gridX", tr("Grid X"), p->gridX, lumi::meshwarp::kMinGrid,
               lumi::meshwarp::kMaxGridX, [](ChainNode& n, int v) {
                   std::get<MeshWarpParams>(n.params).gridX = v;
               });
        addInt("gridY", tr("Grid Y"), p->gridY, lumi::meshwarp::kMinGrid,
               lumi::meshwarp::kMaxGridY, [](ChainNode& n, int v) {
                   std::get<MeshWarpParams>(n.params).gridY = v;
               });
        addDouble("mixAmount", tr("Mix"), p->mixAmount, 0.0, 1.0, 0.01,
                  [](ChainNode& n, double v) {
                      std::get<MeshWarpParams>(n.params).mixAmount = v;
                  });
        addBool("wrapUv", tr("Repeat UV (wrap)"), p->wrapUv,
                [](ChainNode& n, bool v) {
                    std::get<MeshWarpParams>(n.params).wrapUv = v;
                });
        addScript("initCode", tr("Init"), p->initCode,
                  [](ChainNode& n, std::string v) {
                      std::get<MeshWarpParams>(n.params).initCode = std::move(v);
                  });
        addScript("frameCode", tr("Frame"), p->frameCode,
                  [](ChainNode& n, std::string v) {
                      std::get<MeshWarpParams>(n.params).frameCode = std::move(v);
                  });
        addScript("beatCode", tr("Beat"), p->beatCode,
                  [](ChainNode& n, std::string v) {
                      std::get<MeshWarpParams>(n.params).beatCode = std::move(v);
                  });
    }
    else if (auto* p = std::get_if<PixelFilterParams>(&params))
    {
        // Pixel Filter node (style filter strand, S70): user GLSL per pixel.
        // Compile errors via the shared stError field (shadertoyError +
        // Apply poll — Mesh Warp pattern).
        uint64_t pfNodeId = 0;
        {
            QMutexLocker lock(m_mutex);
            if (ChainNode* n = nodeAtPath(path)) pfNodeId = n->nodeId;
        }
        const std::string pfErr =
            m_host != nullptr ? m_host->shadertoyError(pfNodeId) : std::string();
        if (!pfErr.empty())
        {
            auto* err = new QLabel(
                tr("⚠ Compile error:\n%1")
                    .arg(QString::fromStdString(pfErr).left(600)),
                m_propContainer);
            err->setWordWrap(true);
            err->setStyleSheet(QStringLiteral("color:#d08080"));
            form->addRow(err);
        }

        const QString pfExportBase = !nodeName.empty()
                                         ? QString::fromStdString(nodeName)
                                         : QStringLiteral("pixelfilter");
        addCodeEditor(
            tr("Filter function (GLSL)"), p->code,
            tr("vec4 farbe(vec2 uv, vec4 src) { return src; }"),
            pixelFilterReferenceHtml(),
            tr("Runs per pixel in the fragment shader; src = source pixel, neighbours "
               "via texture(uTex, …). ⓘ shows the contract and the uniforms; "
               "⤢ opens the large editor."),
            160,
            lumi::scriptedit::shaderExportName(pfExportBase,
                                               QStringLiteral("pixelfilter")),
            QStringLiteral("pixelfilter"),
            [](ChainNode& n, std::string v) {
                std::get<PixelFilterParams>(n.params).code = std::move(v);
            });
        addDouble("mixAmount", tr("Mix"), p->mixAmount, 0.0, 1.0, 0.01,
                  [](ChainNode& n, double v) {
                      std::get<PixelFilterParams>(n.params).mixAmount = v;
                  });
        addScript("initCode", tr("Init"), p->initCode,
                  [](ChainNode& n, std::string v) {
                      std::get<PixelFilterParams>(n.params).initCode =
                          std::move(v);
                  });
        addScript("frameCode", tr("Frame"), p->frameCode,
                  [](ChainNode& n, std::string v) {
                      std::get<PixelFilterParams>(n.params).frameCode =
                          std::move(v);
                  });
        addScript("beatCode", tr("Beat"), p->beatCode,
                  [](ChainNode& n, std::string v) {
                      std::get<PixelFilterParams>(n.params).beatCode =
                          std::move(v);
                  });
    }
    else if (auto* p = std::get_if<IsfFilterParams>(&params))
    {
        namespace ic = lumi::multieffect::isffilter;
        uint64_t isfNodeIdAhead = 0;
        {
            QMutexLocker lock(m_mutex);
            if (ChainNode* n = nodeAtPath(path)) isfNodeIdAhead = n->nodeId;
        }

        // --- Import: a button of ITS OWN, not in the large editor (Patrik's decision,
        //     S72). It loads the `.fs` together with the `.vs` of the same name and writes
        //     code, sources, controls and origin into the node in ONE go.
        {
            auto* importBtn = new QPushButton(tr("Import ISF file…"),
                                              m_propContainer);
            importBtn->setToolTip(
                tr("Loads a shader in Interactive Shader Format (.fs). "
                   "A .vs file of the same name is picked up automatically."));
            connect(importBtn, &QPushButton::clicked, this, [this, path]() {
                QSettings s;
                const QString dirKey =
                    QStringLiteral("editor/shaderFileDir/isffilter");
                const QString filePath = QFileDialog::getOpenFileName(
                    this, tr("Import ISF filter"),
                    s.value(dirKey, QString()).toString(),
                    tr("ISF shaders (*.fs);;All files (*)"));
                if (filePath.isEmpty()) return;
                QFile f(filePath);
                if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
                {
                    QMessageBox::warning(this, tr("ISF import"),
                                         tr("File not readable: %1").arg(filePath));
                    return;
                }
                const QString content = QString::fromUtf8(f.readAll());
                const QFileInfo fi(filePath);
                // The `.vs` companion lies NEXT TO the `.fs` — the dialog
                // returns only one file, its sibling is searched for here.
                QString vertex;
                QFile vf(fi.absolutePath() + QLatin1Char('/') +
                         fi.completeBaseName() + QStringLiteral(".vs"));
                if (vf.open(QIODevice::ReadOnly | QIODevice::Text))
                    vertex = QString::fromUtf8(vf.readAll());

                const auto r = lumi::isf::importIsf(
                    content, fi.completeBaseName(), vertex);
                if (!r.ok)
                {
                    QMessageBox::warning(this, tr("ISF import"), r.error);
                    return;
                }
                s.setValue(dirKey, fi.absolutePath());
                mutate(path, [&r](ChainNode& n) {
                    auto& ip = std::get<IsfFilterParams>(n.params);
                    ip.fragCode = r.fragCode.toStdString();
                    ip.vertexCode = r.vertexCode.toStdString();
                    ip.sources = lumi::isf::asImageSources(
                        r.imageInputs, r.audioWaveInputs, r.audioFftInputs);
                    ip.parameter = lumi::isf::asParamGroup(r.parameter);
                    ip.passes = r.passes;
                    // Rename as long as the name has NOT been set by hand.
                    // The old condition was only "empty or ISF Filter" — after
                    // the first import the node then permanently carried the
                    // name of the FIRST file, while origin and content had long
                    // belonged to the second (visual test by Patrik, S72: node
                    // "3d Rotate" showed "Auto Levels").
                    const bool nameFromImport =
                        n.displayName.empty() || n.displayName == "ISF Filter" ||
                        n.displayName == ip.origin.name;
                    ip.origin = r.origin;
                    if (nameFromImport) n.displayName = r.origin.name;
                });
                // Hints are shown IN THE PANEL, not in a dialog (Patrik's
                // decision, S72) — one dialog per effect would be a click orgy.
                {
                    QMutexLocker lock(m_mutex);
                    if (ChainNode* n = nodeAtPath(path))
                    {
                        if (r.report.isEmpty())
                            m_isfHints.remove(n->nodeId);
                        else
                            m_isfHints[n->nodeId] =
                                r.report.join(QLatin1Char('\n'));
                    }
                }
                QMetaObject::invokeMethod(
                        this, [this, path]() { buildPropertyEditor(path); },
                        Qt::QueuedConnection);
            });
            form->addRow(importBtn);
        }

        // Origin/license as a FIELD, not as a dialog (Patrik's decision, S72).
        addOrigin(p->origin);

        // Import hints likewise as a row instead of a dialog.
        {
            const QString hints = m_isfHints.value(isfNodeIdAhead);
            if (!hints.isEmpty())
            {
                auto* lbl = new QLabel(hints, m_propContainer);
                lbl->setWordWrap(true);
                lbl->setStyleSheet(QStringLiteral("color:#a0a0a0"));
                form->addRow(lbl);
            }
        }

        // Kind info (Patrik's request): it follows the NUMBER of image sources,
        // not their binding — a source set to "black" is a filter that
        // filters black; NO source is a generator.
        {
            int images = 0;
            for (const auto& q : p->sources)
            {
                if (q.binding != ic::kSourceAudioWave &&
                    q.binding != ic::kSourceAudioFft)
                    ++images;
            }
            auto* info = new QLabel(
                tr("Kind: %1").arg(lumi::isf::kindName(images)),
                m_propContainer);
            info->setToolTip(tr("Follows from the number of image inputs — "
                                "adding or removing inputs changes it."));
            form->addRow(info);
        }

        // Compile errors via the shared stError field (Mesh Warp pattern).
        uint64_t isfNodeId = 0;
        {
            QMutexLocker lock(m_mutex);
            if (ChainNode* n = nodeAtPath(path)) isfNodeId = n->nodeId;
        }
        const std::string isfErr =
            m_host != nullptr ? m_host->shadertoyError(isfNodeId) : std::string();
        if (!isfErr.empty())
        {
            auto* err = new QLabel(tr("⚠ Compile error:\n%1")
                                       .arg(QString::fromStdString(isfErr).left(600)),
                                   m_propContainer);
            err->setWordWrap(true);
            err->setStyleSheet(QStringLiteral("color:#d08080"));
            form->addRow(err);
        }

        // --- Source list: NAME (the sampler in the shader) + BINDING, with
        //     "+" and "✕". This is how a self-written node gets its
        //     inputs by hand; on import the parser fills them in.
        {
            QStringList bindings = {tr("Chain image"), tr("black"),
                                     tr("Audio (waveform)"), tr("Audio (spectrum)")};
            for (int n = 1; n <= ic::kSourceBufferCount; ++n)
                bindings << tr("AVS buffer %1").arg(n);
            // Encoding -> combo index (the values are not without gaps).
            const auto toIndex = [](int b) {
                if (b == ic::kSourceChain) return 0;
                if (b == ic::kSourceBlack) return 1;
                if (b == ic::kSourceAudioWave) return 2;
                if (b == ic::kSourceAudioFft) return 3;
                return 4 + std::clamp(b - ic::kSourceBufferBase, 0,
                                      ic::kSourceBufferCount - 1);
            };
            const auto toBinding = [](int i) {
                if (i == 0) return ic::kSourceChain;
                if (i == 1) return ic::kSourceBlack;
                if (i == 2) return ic::kSourceAudioWave;
                if (i == 3) return ic::kSourceAudioFft;
                return ic::kSourceBufferBase + (i - 4);
            };
            for (std::size_t qi = 0; qi < p->sources.size(); ++qi)
            {
                const auto& q = p->sources[qi];
                auto* row = new QWidget(m_propContainer);
                auto* hl = new QHBoxLayout(row);
                hl->setContentsMargins(0, 0, 0, 0);
                auto* nameEdit = new QLineEdit(QString::fromStdString(q.name), row);
                nameEdit->setToolTip(
                    tr("Identifier under which the shader samples this input "
                       "(e.g. inputImage)."));
                auto* combo = new QComboBox(row);
                combo->addItems(bindings);
                combo->setCurrentIndex(toIndex(q.binding));
                auto* del = new QToolButton(row);
                del->setText(QStringLiteral("✕"));
                del->setToolTip(tr("Remove this input"));
                hl->addWidget(nameEdit, 1);
                hl->addWidget(combo, 1);
                hl->addWidget(del);
                form->addRow(tr("Input %1").arg(qi + 1), row);

                connect(nameEdit, &QLineEdit::editingFinished, this,
                        [this, path, qi, nameEdit]() {
                            const std::string t =
                                nameEdit->text().trimmed().toStdString();
                            mutate(path, [qi, &t](ChainNode& n) {
                                auto& ip = std::get<IsfFilterParams>(n.params);
                                if (qi < ip.sources.size()) ip.sources[qi].name = t;
                            });
                        });
                connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                        this, [this, path, qi, toBinding](int idx) {
                            mutate(path, [qi, idx, toBinding](ChainNode& n) {
                                auto& ip = std::get<IsfFilterParams>(n.params);
                                if (qi < ip.sources.size())
                                    ip.sources[qi].binding = toBinding(idx);
                            });
                        });
                connect(del, &QToolButton::clicked, this, [this, path, qi]() {
                    mutate(path, [qi](ChainNode& n) {
                        auto& ip = std::get<IsfFilterParams>(n.params);
                        if (qi < ip.sources.size())
                            ip.sources.erase(ip.sources.begin() +
                                             static_cast<long>(qi));
                    });
                    QMetaObject::invokeMethod(
                        this, [this, path]() { buildPropertyEditor(path); },
                        Qt::QueuedConnection);
                });
            }
            auto* addBtn = new QPushButton(tr("+ Input"), m_propContainer);
            addBtn->setToolTip(tr("Add another image input. The name "
                                  "must match the sampler in the shader."));
            connect(addBtn, &QPushButton::clicked, this, [this, path]() {
                mutate(path, [](ChainNode& n) {
                    auto& ip = std::get<IsfFilterParams>(n.params);
                    ip.sources.push_back(
                        {"inputImage" + std::to_string(ip.sources.size() + 1),
                         ic::kSourceChain});
                });
                QMetaObject::invokeMethod(
                        this, [this, path]() { buildPropertyEditor(path); },
                        Qt::QueuedConnection);
            });
            form->addRow(addBtn);
        }

        // --- Parameter tree: the INPUTS of the shader. They are real
        //     uniforms — a change costs NO recompilation.
        if (!p->parameter.empty())
        {
            auto* tree = lumi::paramtree::buildParameterTree(
                m_propContainer, p->parameter,
                [this, path](const lumi::multieffect::ParamGroup& fresh) {
                    mutate(path, [&fresh](ChainNode& n) {
                        std::get<IsfFilterParams>(n.params).parameter = fresh;
                    });
                });
            tree->setMinimumHeight(120);
            tree->setMaximumHeight(280);
            form->addRow(tree);
        }

        // --- The two shader stages ---------------------------------------
        const QString isfBase = !nodeName.empty()
                                    ? QString::fromStdString(nodeName)
                                    : QStringLiteral("isf");
        addCodeEditor(
            tr("Fragment (.fs)"), p->fragCode,
            tr("void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage); }"),
            isfReferenceHtml(),
            tr("ISF code, executed unchanged: IMG_* macros, RENDERSIZE, "
               "TIME, PASSINDEX and getosc()/getspec() are available."),
            160,
            lumi::scriptedit::shaderExportName(isfBase, QStringLiteral("isffilter"),
                                               QStringLiteral("fs")),
            QStringLiteral("isffilter"),
            [](ChainNode& n, std::string v) {
                std::get<IsfFilterParams>(n.params).fragCode = std::move(v);
            });
        addCodeEditor(
            tr("Vertex (.vs) — optional"), p->vertexCode,
            tr("void main() { isf_vertShaderInit(); }"), isfReferenceHtml(),
            tr("Empty = default. This is where ISF filters precompute their "
               "neighbour coordinates; isf_vertShaderInit() sets position and "
               "coordinate."),
            110,
            lumi::scriptedit::shaderExportName(isfBase, QStringLiteral("isffilter"),
                                               QStringLiteral("vs")),
            QStringLiteral("isffilter/vs"),
            [](ChainNode& n, std::string v) {
                std::get<IsfFilterParams>(n.params).vertexCode = std::move(v);
            });

        addEnum("geometrie", tr("Geometry"), std::clamp(p->geometrie, 0, 2),
                {tr("Quad (faithful to ISF)"), tr("Single triangle"), tr("Grid")},
                [](ChainNode& n, int v) {
                    std::get<IsfFilterParams>(n.params).geometrie = v;
                });
        addInt("gridX", tr("Grid X"), p->gridX, ic::kGridMin, ic::kGridMax,
               [](ChainNode& n, int v) {
                   std::get<IsfFilterParams>(n.params).gridX = v;
               });
        addInt("gridY", tr("Grid Y"), p->gridY, ic::kGridMin, ic::kGridMax,
               [](ChainNode& n, int v) {
                   std::get<IsfFilterParams>(n.params).gridY = v;
               });
        addDouble("mixAmount", tr("Mix"), p->mixAmount, 0.0, 1.0, 0.01,
                  [](ChainNode& n, double v) {
                      std::get<IsfFilterParams>(n.params).mixAmount = v;
                  });
        addEnum("blend", tr("Blend"), std::clamp(p->blend, 0, 2),
                {tr("Replace"), tr("Additive"), tr("50/50")},
                [](ChainNode& n, int v) {
                    std::get<IsfFilterParams>(n.params).blend = v;
                });
        // Block E (S79): controls by formula — names = key of the controls above.
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<IsfFilterParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<IsfFilterParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<IsfFilterParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<GpuParticlesParams>(&params))
    {
        // GPU Particles node (strand G2, S69): render module, draws onto the
        // chain image. Compile errors as in Mesh Warp via the shared
        // stError field (shadertoyError + Apply poll).
        uint64_t gpNodeId = 0;
        {
            QMutexLocker lock(m_mutex);
            if (ChainNode* n = nodeAtPath(path)) gpNodeId = n->nodeId;
        }
        const std::string gpErr =
            m_host != nullptr ? m_host->shadertoyError(gpNodeId) : std::string();
        if (!gpErr.empty())
        {
            auto* err = new QLabel(
                tr("⚠ Compile error:\n%1")
                    .arg(QString::fromStdString(gpErr).left(600)),
                m_propContainer);
            err->setWordWrap(true);
            err->setStyleSheet(QStringLiteral("color:#d08080"));
            form->addRow(err);
        }

        addInt("count", tr("Count"), p->count, lumi::gpuparticles::kMinCount,
               lumi::gpuparticles::kMaxCount, [](ChainNode& n, int v) {
                   std::get<GpuParticlesParams>(n.params).count = v;
               });
        addDouble("spawnX", tr("Spawn X"), p->spawnX, 0.0, 1.0, 0.01,
                  [](ChainNode& n, double v) {
                      std::get<GpuParticlesParams>(n.params).spawnX = v;
                  });
        addDouble("spawnY", tr("Spawn Y"), p->spawnY, 0.0, 1.0, 0.01,
                  [](ChainNode& n, double v) {
                      std::get<GpuParticlesParams>(n.params).spawnY = v;
                  });
        addDouble("spawnSpread", tr("Spawn spread"), p->spawnSpread, 0.0, 1.0,
                  0.005, [](ChainNode& n, double v) {
                      std::get<GpuParticlesParams>(n.params).spawnSpread = v;
                  });
        addDouble("speed", tr("Speed (UV/s)"), p->speed, 0.0, 5.0, 0.01,
                  [](ChainNode& n, double v) {
                      std::get<GpuParticlesParams>(n.params).speed = v;
                  });
        addDouble("direction", tr("Direction (°)"), p->direction, -360.0, 360.0,
                  1.0, [](ChainNode& n, double v) {
                      std::get<GpuParticlesParams>(n.params).direction = v;
                  });
        addDouble("fan", tr("Fan (°)"), p->fan, 0.0, 360.0, 1.0,
                  [](ChainNode& n, double v) {
                      std::get<GpuParticlesParams>(n.params).fan = v;
                  });
        addDouble("gravityX", tr("Gravity X"), p->gravityX, -5.0, 5.0, 0.01,
                  [](ChainNode& n, double v) {
                      std::get<GpuParticlesParams>(n.params).gravityX = v;
                  });
        addDouble("gravityY", tr("Gravity Y"), p->gravityY, -5.0, 5.0, 0.01,
                  [](ChainNode& n, double v) {
                      std::get<GpuParticlesParams>(n.params).gravityY = v;
                  });
        addDouble("drag", tr("Drag (1/s)"), p->drag, 0.0, 10.0, 0.05,
                  [](ChainNode& n, double v) {
                      std::get<GpuParticlesParams>(n.params).drag = v;
                  });
        addDouble("lifeSeconds", tr("Lifetime (s)"), p->lifeSeconds, 0.1, 30.0,
                  0.1, [](ChainNode& n, double v) {
                      std::get<GpuParticlesParams>(n.params).lifeSeconds = v;
                  });
        addDouble("lifeJitter", tr("Lifetime spread"), p->lifeJitter, 0.0,
                  1.0, 0.05, [](ChainNode& n, double v) {
                      std::get<GpuParticlesParams>(n.params).lifeJitter = v;
                  });
        addDouble("sizePx", tr("Size (px)"), p->sizePx, 0.5, 128.0, 0.5,
                  [](ChainNode& n, double v) {
                      std::get<GpuParticlesParams>(n.params).sizePx = v;
                  });
        addDouble("sizeEndFactor", tr("End size factor"), p->sizeEndFactor, 0.0,
                  4.0, 0.05, [](ChainNode& n, double v) {
                      std::get<GpuParticlesParams>(n.params).sizeEndFactor = v;
                  });
        addColor("colorStart", tr("Colour at spawn"), p->colorStart,
                 [](ChainNode& n, uint32_t v) {
                     std::get<GpuParticlesParams>(n.params).colorStart = v;
                 });
        addColor("colorEnd", tr("Colour at end"), p->colorEnd,
                 [](ChainNode& n, uint32_t v) {
                     std::get<GpuParticlesParams>(n.params).colorEnd = v;
                 });
        addBool("additive", tr("Additive (glow)"), p->additive,
                [](ChainNode& n, bool v) {
                    std::get<GpuParticlesParams>(n.params).additive = v;
                });
        const QString gpExportBase = !nodeName.empty()
                                         ? QString::fromStdString(nodeName)
                                         : QStringLiteral("particles");
        addCodeEditor(
            tr("Force field (GLSL, optional)"), p->forceCode,
            tr("vec2 kraft(vec2 pos, vec2 vel, float alter) { return vec2(0.0); }"),
            gpuParticlesReferenceHtml(),
            tr("Additional acceleration per particle in UV/s² (on top of gravity "
               "and drag). ⓘ shows the contract and the uniforms; ⤢ opens "
               "the large editor. Empty = no additional force."),
            120,
            lumi::scriptedit::shaderExportName(gpExportBase,
                                               QStringLiteral("gpuparticles")),
            QStringLiteral("gpuparticles"),
            [](ChainNode& n, std::string v) {
                std::get<GpuParticlesParams>(n.params).forceCode = std::move(v);
            });
        addScript("initCode", tr("Init"), p->initCode,
                  [](ChainNode& n, std::string v) {
                      std::get<GpuParticlesParams>(n.params).initCode = std::move(v);
                  });
        addScript("frameCode", tr("Frame"), p->frameCode,
                  [](ChainNode& n, std::string v) {
                      std::get<GpuParticlesParams>(n.params).frameCode = std::move(v);
                  });
        addScript("beatCode", tr("Beat"), p->beatCode,
                  [](ChainNode& n, std::string v) {
                      std::get<GpuParticlesParams>(n.params).beatCode = std::move(v);
                  });
    }
    else if (auto* p = std::get_if<DebugBarsParams>(&params))
    {
        addColor("color", tr("Color"), p->color, [](ChainNode& n, uint32_t v) { std::get<DebugBarsParams>(n.params).color = v; });
        addDouble("orbitSpeed", tr("Orbit speed"), p->orbitSpeed, -10.0, 10.0, 0.1, [](ChainNode& n, double v) { std::get<DebugBarsParams>(n.params).orbitSpeed = static_cast<float>(v); });
    }
    else if (auto* p = std::get_if<HostGroupParams>(&params))
    {
        // HG1 (HostGruppen_Crossfade_Entwurf.md): level 1 host — persistent buffer
        // of its own (feedback), buffer pool + ScriptContext of its own.
        auto* info = new QLabel(
            tr("Host group: encapsulates a complete visual (its own "
               "feedback buffer, its own Buffer Save slots and script globals). "
               "Several active groups stack via Blend Out; the "
               "crossfade (HG2) blends on switching."),
            m_propContainer);
        info->setWordWrap(true);
        form->addRow(info);

        addEnum("blendOut", tr("Blend Out"), static_cast<int>(p->blendOut), trTable(kBlendNames),
                [](ChainNode& n, int v) {
                    std::get<HostGroupParams>(n.params).blendOut =
                        static_cast<BlendMode>(v);
                });
        addInt("outAdjustAlpha", tr("Out Alpha"), p->outAdjustAlpha, 0, 255,
               [](ChainNode& n, int v) {
                   std::get<HostGroupParams>(n.params).outAdjustAlpha = v;
               });
        // Block E (S79, decision 2a): only `outadjustalpha` by formula.
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<HostGroupParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<HostGroupParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<HostGroupParams>(n.params).beatCode = std::move(v); });

        auto* syncNote = new QLabel(
            tr("Note: the crossfade duration applies to ALL host groups "
               "in sync — a change here is carried over to all of them "
               "(design rule). The curves are individual per group."),
            m_propContainer);
        syncNote->setWordWrap(true);
        form->addRow(syncNote);
        addDouble("crossfadeSeconds", tr("Crossfade duration (s)"), p->crossfadeSeconds, 0.0, 60.0, 0.1,
                  [this](ChainNode& n, double v) {
                      std::get<HostGroupParams>(n.params).crossfadeSeconds = v;
                      // Sync rule (design §2.4) — runs under the
                      // renderMutex of mutate(): align all groups
                      if (m_host == nullptr) return;
                      std::function<void(ChainNode&)> sync = [&](ChainNode& c) {
                          if (auto* g = std::get_if<HostGroupParams>(&c.params))
                              g->crossfadeSeconds = v;
                          for (ChainNode& ch : c.children) sync(ch);
                      };
                      sync(rootNode());
                  });
        const QStringList curveNames = {tr("Linear"), tr("S-curve (smooth)"),
                                        tr("Ease-In"), tr("Ease-Out"),
                                        tr("Exponential")};
        addEnum("curveIn", tr("Fade-in curve"), std::clamp(p->curveIn, 0, 4), curveNames,
                [](ChainNode& n, int v) {
                    std::get<HostGroupParams>(n.params).curveIn = v;
                });
        addEnum("curveOut", tr("Fade-out curve"), std::clamp(p->curveOut, 0, 4), curveNames,
                [](ChainNode& n, int v) {
                    std::get<HostGroupParams>(n.params).curveOut = v;
                });

        // Manual change trigger (preliminary stage of the visual playlist E6): fade
        // in this group, let all other host groups fade out.
        auto* switchBtn = new QPushButton(
            tr("Switch to this group (crossfade)"), m_propContainer);
        connect(switchBtn, &QPushButton::clicked, this, [this, path]() {
            if (m_host == nullptr) return;
            mutateStructure([&] {
                ChainNode* me = nodeAtPath(path);
                if (me == nullptr || !me->isHostGroup()) return;
                std::function<void(ChainNode&)> toggle = [&](ChainNode& n) {
                    if (n.isHostGroup()) n.enabled = (&n == me);
                    for (ChainNode& c : n.children) toggle(c);
                };
                toggle(rootNode());
            });
        });
        form->addRow(switchBtn);

        const auto rebuildEditor = [this, path]() {
            QMetaObject::invokeMethod(
                this, [this, path] { buildPropertyEditor(path); }, Qt::QueuedConnection);
        };

        // --- Preset link (S82): the content comes from the file and is not
        // saved. Reading happens OUTSIDE the render lock, only the
        // insertion runs under mutateStructure.
        const auto loadLink = [this, path, rebuildEditor](const QString& file) {
            ChainNode probe;
            HostGroupParams hp;
            hp.verweis = true;
            hp.sourceFile = file.toStdString();
            probe.params = hp;
            QStringList report;
            MultiEffectVisualizer::resolvePresetReferences(probe, QString(), &report);
            if (!report.isEmpty())
            {
                QMessageBox::information(this, tr("Preset reference"), report.join('\n'));
            }
            mutateStructure([&] {
                ChainNode* targetCombo = nodeAtPath(path);
                auto* hg = targetCombo != nullptr ? std::get_if<HostGroupParams>(&targetCombo->params)
                                           : nullptr;
                if (hg == nullptr) return;
                hg->sourceFile = file.toStdString();
                hg->verweis = true;
                targetCombo->children = std::move(probe.children);
            });
            rebuildEditor();
        };

        auto* linkBox = new QCheckBox(tr("Preset reference (save the path only)"),
                                         m_propContainer);
        linkBox->setChecked(p->verweis);
        linkBox->setToolTip(
            tr("On: the chain saves only the path; the content is read fresh from "
               "the file on every load and does not appear in the tree.\n"
               "Off: the content is a copy in the chain and freely editable."));
        const std::string currentSource = p->sourceFile;
        connect(linkBox, &QCheckBox::toggled, this,
                [this, path, currentSource, loadLink, rebuildEditor](bool on) {
                    if (on)
                    {
                        if (currentSource.empty())
                        {
                            QMessageBox::information(
                                this, tr("Preset reference"),
                                tr("The group has no source file yet — load a "
                                   "preset first, then turn it into a reference."));
                            rebuildEditor();
                            return;
                        }
                        if (QMessageBox::question(
                                this, tr("Preset reference"),
                                tr("Turn into a reference? The content is re-read from "
                                   "the file; your own changes to it will be lost.")) !=
                            QMessageBox::Yes)
                        {
                            rebuildEditor();
                            return;
                        }
                        loadLink(QString::fromStdString(currentSource));
                        return;
                    }
                    // Off: the loaded content stays — now as a copy in the chain
                    mutateStructure([&] {
                        ChainNode* targetCombo = nodeAtPath(path);
                        if (auto* hg = targetCombo != nullptr
                                           ? std::get_if<HostGroupParams>(&targetCombo->params)
                                           : nullptr)
                            hg->verweis = false;
                    });
                    rebuildEditor();
                });
        form->addRow(linkBox);

        if (p->verweis)
        {
            // Type in or select a path; "Reload" reads the file again
            auto* row = new QWidget(m_propContainer);
            auto* series = new QHBoxLayout(row);
            series->setContentsMargins(0, 0, 0, 0);
            auto* pathEdit = new QLineEdit(QString::fromStdString(p->sourceFile), row);
            pathEdit->setObjectName(QStringLiteral("presetVerweisPfad"));
            auto* openButton = new QPushButton(tr("Open…"), row);
            auto* fresh = new QPushButton(tr("Reload"), row);
            series->addWidget(pathEdit, 1);
            series->addWidget(openButton);
            series->addWidget(fresh);
            form->addRow(tr("Reference to"), row);
            if (!QFileInfo::exists(pathEdit->text()))
                pathEdit->setToolTip(tr("File not found — the group stays empty."));
            connect(pathEdit, &QLineEdit::editingFinished, this, [pathEdit, loadLink,
                                                                  old = p->sourceFile]() {
                if (pathEdit->text().toStdString() == old) return;  // only a change of focus
                loadLink(pathEdit->text());
            });
            connect(openButton, &QPushButton::clicked, this, [this, loadLink]() {
                QSettings settings;
                const QString key = QStringLiteral("effectPalette/presetGroupDir");
                const QString file = QFileDialog::getOpenFileName(
                    this, tr("Preset reference"), settings.value(key).toString(),
                    tr("Presets (*.avs *.milk *.lvfx *.lvfx2)"));
                if (file.isEmpty()) return;
                settings.setValue(key, QFileInfo(file).absolutePath());
                loadLink(file);
            });
            connect(fresh, &QPushButton::clicked, this,
                    [pathEdit, loadLink]() { loadLink(pathEdit->text()); });
        }
        else if (!p->sourceFile.empty())
        {
            auto* src = new QLabel(tr("Source: %1").arg(QString::fromStdString(
                                       p->sourceFile)),
                                   m_propContainer);
            src->setWordWrap(true);
            form->addRow(src);
        }
        // Load preset / reload from the source (S82, previously only .lvfx): the
        // content is a COPY (Patrik's decision, S82, 2a) — the source is reread only
        // at the push of a button, and own changes are lost in the process.
        const auto replaceContent = [this, path](QString file) {
            bool hasContent = false;
            {
                QMutexLocker lock(m_mutex);
                const ChainNode* group = nodeAtPath(path);
                hasContent = group != nullptr && !group->children.empty();
            }
            if (hasContent &&
                QMessageBox::question(
                    this, tr("Load preset into group"),
                    tr("Replace the group's current content? Your own "
                       "changes to it will be lost.")) != QMessageBox::Yes)
                return;
            std::vector<ChainNode> content;
            if (!loadPresetGroup(file, content)) return;
            mutateStructure([&] {
                ChainNode* targetCombo = nodeAtPath(path);
                auto* hg = targetCombo != nullptr
                               ? std::get_if<HostGroupParams>(&targetCombo->params)
                               : nullptr;
                if (hg == nullptr) return;
                targetCombo->children = std::move(content);
                hg->sourceFile = file.toStdString();
            });
        };
        if (!p->verweis && !p->sourceFile.empty())
        {
            const QString source = QString::fromStdString(p->sourceFile);
            auto* reloadBtn = new QPushButton(tr("Reload from source"), m_propContainer);
            reloadBtn->setEnabled(QFileInfo::exists(source));
            reloadBtn->setToolTip(QFileInfo::exists(source)
                                      ? tr("Reads %1 again and replaces the "
                                           "group's content.").arg(source)
                                      : tr("Source file not found: %1").arg(source));
            connect(reloadBtn, &QPushButton::clicked, this,
                    [replaceContent, source]() { replaceContent(source); });
            form->addRow(reloadBtn);
        }
        if (!p->verweis)
        {
            auto* importBtn = new QPushButton(
                tr("Load preset into this group (.avs, .milk, .lvfx)..."), m_propContainer);
            connect(importBtn, &QPushButton::clicked, this,
                    [replaceContent]() { replaceContent(QString()); });
            form->addRow(importBtn);
        }
    }
    else if (auto* p = std::get_if<HostSwitcherParams>(&params))
    {
        // Host Switcher (S82): list of the switched groups (index = position),
        // triggers time / song change / script. Switches at runtime only.
        auto* info = new QLabel(
            tr("Switches between the host groups in the list — by time, on a "
               "song change or by script (`switch = n`, `nextgroup = 1`). The "
               "transition is the groups' crossfade. The chain is saved as "
               "configured; switching only applies at runtime."),
            m_propContainer);
        info->setWordWrap(true);
        form->addRow(info);

        // Groups of the active chain (top level) — source for "Add"
        // and for marking missing entries
        QStringList present;
        uint64_t switcherId = 0;
        {
            QMutexLocker lock(m_mutex);
            for (const ChainNode& c : rootNode().children)
                if (c.isHostGroup()) present << QString::fromStdString(c.displayName);
            if (const ChainNode* self = nodeAtPath(path)) switcherId = self->nodeId;
        }
        const auto rebuild = [this, path]() {
            QMetaObject::invokeMethod(
                this, [this, path] { buildPropertyEditor(path); }, Qt::QueuedConnection);
        };

        auto* list = new QListWidget(m_propContainer);
        list->setObjectName(QStringLiteral("hostSwitcherGroups"));
        for (size_t i = 0; i < p->groups.size(); ++i)
        {
            const QString name = QString::fromStdString(p->groups[i]);
            auto* item = new QListWidgetItem(
                QStringLiteral("%1   %2").arg(i + 1).arg(name) +
                    (present.contains(name) ? QString() : tr("   (missing in the chain)")),
                list);
            item->setData(Qt::UserRole, static_cast<int>(i));
        }
        list->setMaximumHeight(140);
        form->addRow(tr("Groups"), list);

        // Changing the list: one operation on `groups`, then rebuild the editor
        const auto changeList = [this, path, rebuild](
                                      std::function<void(std::vector<std::string>&)> fn) {
            mutate(path, [&](ChainNode& n) { fn(std::get<HostSwitcherParams>(n.params).groups); });
            rebuild();
        };

        auto* buttons = new QWidget(m_propContainer);
        auto* series = new QHBoxLayout(buttons);
        series->setContentsMargins(0, 0, 0, 0);
        auto* selection = new QComboBox(buttons);
        for (const QString& name : present)
        {
            if (std::find(p->groups.begin(), p->groups.end(), name.toStdString()) ==
                p->groups.end())
                selection->addItem(name);
        }
        auto* add = new QPushButton(tr("Add"), buttons);
        add->setEnabled(selection->count() > 0);
        auto* high = new QPushButton(QStringLiteral("▲"), buttons);
        auto* down = new QPushButton(QStringLiteral("▼"), buttons);
        auto* removeButton = new QPushButton(tr("Remove"), buttons);
        high->setToolTip(tr("Move the selected group up one position (index - 1)"));
        down->setToolTip(tr("Move the selected group down one position (index + 1)"));
        series->addWidget(selection, 1);
        series->addWidget(add);
        series->addWidget(high);
        series->addWidget(down);
        series->addWidget(removeButton);
        form->addRow(QString(), buttons);

        connect(add, &QPushButton::clicked, this, [selection, changeList]() {
            const std::string name = selection->currentText().toStdString();
            if (name.empty()) return;
            changeList([&](std::vector<std::string>& g) { g.push_back(name); });
        });
        const auto applyMove = [list, changeList](int delta) {
            const int i = list->currentRow();
            if (i < 0) return;
            changeList([&](std::vector<std::string>& g) {
                const int j = i + delta;
                if (j < 0 || j >= static_cast<int>(g.size())) return;
                std::swap(g[static_cast<size_t>(i)], g[static_cast<size_t>(j)]);
            });
        };
        connect(high, &QPushButton::clicked, this, [applyMove]() { applyMove(-1); });
        connect(down, &QPushButton::clicked, this, [applyMove]() { applyMove(+1); });
        connect(removeButton, &QPushButton::clicked, this, [list, changeList]() {
            const int i = list->currentRow();
            if (i < 0) return;
            changeList([&](std::vector<std::string>& g) {
                if (i < static_cast<int>(g.size())) g.erase(g.begin() + i);
            });
        });

        // Running group (runtime value, updated every half second)
        auto* runningLabel = new QLabel(m_propContainer);
        form->addRow(tr("Running"), runningLabel);
        // Copy of the names: `p` points into the local editor copy of the params, which
        // ends with this call — the timer lives longer
        const std::vector<std::string> names = p->groups;
        const auto updateRunning = [this, runningLabel, switcherId, names]() {
            int idx = 0;
            {
                QMutexLocker lock(m_mutex);
                if (m_host != nullptr) idx = m_host->debugSwitcherIndex(switcherId);
            }
            if (idx < 1 || idx > static_cast<int>(names.size()))
            {
                runningLabel->setText(tr("—"));
                return;
            }
            runningLabel->setText(QStringLiteral("%1 — %2").arg(idx).arg(
                QString::fromStdString(names[static_cast<size_t>(idx - 1)])));
        };
        auto* bar = new QTimer(runningLabel);
        connect(bar, &QTimer::timeout, runningLabel, updateRunning);
        bar->start(500);
        updateRunning();

        addInt("startIndex", tr("Start group"), p->startIndex, 1,
               std::max(1, static_cast<int>(p->groups.size())),
               [](ChainNode& n, int v) { std::get<HostSwitcherParams>(n.params).startIndex = v; });
        addDouble("intervalSeconds", tr("Switch after (s)"), p->intervalSeconds, 0.0, 3600.0, 1.0,
                  [](ChainNode& n, double v) {
                      std::get<HostSwitcherParams>(n.params).intervalSeconds = v;
                  });
        addBool("nextOnSongChange", tr("Next on song change"), p->nextOnSongChange,
                [](ChainNode& n, bool v) {
                    std::get<HostSwitcherParams>(n.params).nextOnSongChange = v;
                });
        addEnum("order", tr("Order"), std::clamp(p->order, 0, 1),
                {tr("List order"), tr("Random")},
                [](ChainNode& n, int v) { std::get<HostSwitcherParams>(n.params).order = v; });
        // S89 (Patrik's idea): buffer per group — when leaving, the state is kept,
        // when re-entering, the group continues from there
        addBool("keepState", tr("Keep group state"), p->keepState,
                [](ChainNode& n, bool v) { std::get<HostSwitcherParams>(n.params).keepState = v; });
        {
            auto* clearAction = new QPushButton(tr("Reset buffers"), m_propContainer);
            clearAction->setObjectName(QStringLiteral("hostSwitcherResetBuffers"));
            clearAction->setToolTip(
                tr("Makes the resting groups of this list start completely fresh the next "
                   "time they are entered (picture, run time, scripts, particles). The group "
                   "that is running now is not touched. Script: clearbuffers = 1."));
            connect(clearAction, &QPushButton::clicked, this, [this, switcherId] {
                if (m_host == nullptr || m_mutex == nullptr) return;
                QMutexLocker lock(m_mutex);
                m_host->clearSwitcherBuffer(switcherId);
            });
            form->addRow(QString(), clearAction);
        }
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<HostSwitcherParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<HostSwitcherParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<HostSwitcherParams>(n.params).beatCode = std::move(v); });
        // Song slot: general row at the end of the editor (ChainNode::songCode)
    }
    else if (auto* p = std::get_if<MilkdropNodeParams>(&params))
    {
        // Every mutation bumps the revision — the render host only takes over the
        // node state (scripts/shaders/textures) on a new revision
        auto milkOf = [](ChainNode& n) -> MilkdropNodeParams& {
            auto& mp = std::get<MilkdropNodeParams>(n.params);
            ++mp.revision;
            return mp;
        };
        const auto className = [](lumi::milk::ShaderClass c) -> QString {
            switch (c)
            {
            case lumi::milk::ShaderClass::None: return QStringLiteral("MD1");
            case lumi::milk::ShaderClass::Md1Default: return QStringLiteral("MD1-Default (baked)");
            case lumi::milk::ShaderClass::Md1Plus: return QStringLiteral("MD1+Blur (baked)");
            case lumi::milk::ShaderClass::Custom: return QStringLiteral("Custom (C1)");
            }
            return QStringLiteral("?");
        };

        // Section-specific ⓘ reference (per_frame/pixel · Wave · Shape · Sprite)
        if (milkSection >= 0) scriptRef = milkSectionReferenceHtml(milkSection);

        if (milkSection < 0)  // Node itself = preset overview
        {
            auto* info = new QLabel(
                tr("MilkDrop preset '%1' — PS%2 · Warp: %3 · Comp: %4 · %5 sprite(s)\n"
                   "Sections as children in the tree, in render order: Code → "
                   "Warp → Shapes → Waves → Comp → Sprites (Parameters = frame)")
                    .arg(QString::fromStdString(p->preset.name))
                    .arg(p->preset.psVersion)
                    .arg(className(p->preset.warpInfo.shaderClass))
                    .arg(className(p->preset.compInfo.shaderClass))
                    .arg(p->preset.sprites.size()),
                m_propContainer);
            info->setWordWrap(true);
            form->addRow(info);
            addInt("meshX", tr("Mesh X"), p->meshX, 8, 96,
                   [milkOf](ChainNode& n, int v) { milkOf(n).meshX = v; });
            addInt("meshY", tr("Mesh Y"), p->meshY, 6, 72,
                   [milkOf](ChainNode& n, int v) { milkOf(n).meshY = v; });
            addBool("debugGrid", tr("Calibration grid"), p->debugGrid,
                    [milkOf](ChainNode& n, bool v) { milkOf(n).debugGrid = v; });
            addBool("debugMotionVectors", tr("Motion vector overlay"),
                    p->debugMotionVectors, [milkOf](ChainNode& n, bool v) {
                        milkOf(n).debugMotionVectors = v;
                    });
            addText("presetDir", tr("Texture base folder"), p->presetDir,
                    [milkOf](ChainNode& n, std::string v) {
                        milkOf(n).presetDir = std::move(v);
                    });

            // --- Ruleset (strand R, S65) ---------------------------------------
            // Combo + four individual switches (active only with Custom; otherwise
            // they show the derived values) + PS overrides per stage. Every
            // change bumps the revision via milkOf → the render host rebuilds
            // scripts/shaders (the transpiler emission depends on the switch).
            {
                using lumi::milkdrop::PsOverride;
                using lumi::milkdrop::Ruleset;
                using PS = lumi::milkdrop::PresetState;

                auto* rwCombo = new QComboBox(m_propContainer);
                rwCombo->addItems({tr("Legacy (faithful to original)"), tr("Modern (IEEE)"),
                                   tr("Custom")});
                rwCombo->setCurrentIndex(static_cast<int>(p->preset.ruleset));
                rwCombo->setToolTip(
                    tr("Legacy = all D3D9 emulations ON (import default, "
                       "faithful to the original). Modern = pure IEEE/GL, no legacy "
                       "crutches. Custom = the individual switches count."));
                form->addRow(tr("Rule set"), rwCombo);

                const auto effective = lumi::milkdrop::effectiveSwitches(p->preset);
                const bool custom = p->preset.ruleset == Ruleset::Custom;
                const auto makeSwitch = [&](const QString& label, const QString& tip,
                                            bool PS::* member, bool shown) {
                    auto* cb = new QCheckBox(m_propContainer);
                    cb->setChecked(shown);
                    cb->setEnabled(custom);
                    cb->setToolTip(tip);
                    connect(cb, &QCheckBox::toggled, this,
                            [this, path, milkOf, member](bool v) {
                                mutate(path, [&](ChainNode& n) {
                                    milkOf(n).preset.*member = v;
                                });
                            });
                    form->addRow(label, cb);
                    return cb;
                };
                auto* cbDiv = makeSwitch(
                    tr("D3D9 division contract"),
                    tr("D3D9 computes legacy float: 0/0 = 0, x/0 stays finite — "
                       "IEEE NaN would blacken sums (S64, Rainbow Attack NEON)."),
                    &PS::divContractD3d9, effective.divContractD3d9);
                auto* cbUnorm = makeSwitch(
                    tr("UNORM8 truncation"),
                    tr("D3D9 truncates on 8-bit writes, GL rounds — without "
                       "truncation the decay stalls at v*(1-d) < 0.5/255 "
                       "(S64, R211 grey floor)."),
                    &PS::unormTruncation, effective.unormTruncation);
                auto* cbQ = makeSwitch(
                    tr("q garbage epsilon"),
                    tr("Without per_frame_init the original reads uninitialised "
                       "heap (q = 1e-6 instead of 0) — divisions stay finite "
                       "(S64, R series)."),
                    &PS::qGarbageEpsilon, effective.qGarbageEpsilon);
                auto* cbUv = makeSwitch(
                    tr("UV sanitize"),
                    tr("NaN UVs → 0 (D3D9 conversion rule) and huge UVs wrapped "
                       "into the tile in double precision (fixed point keeps bits — "
                       "S64, 2077 look)."),
                    &PS::uvSanitize, effective.uvSanitize);

                connect(rwCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                        this,
                        [this, path, milkOf, cbDiv, cbUnorm, cbQ, cbUv](int idx) {
                            const auto rw =
                                static_cast<Ruleset>(std::clamp(idx, 0, 2));
                            // WYSIWYG when changing to Custom: the values
                            // DISPLAYED become the raw fields — the start
                            // matches the behavior of the old operating mode.
                            mutate(path, [&](ChainNode& n) {
                                auto& mp = milkOf(n);
                                mp.preset.ruleset = rw;
                                if (rw == Ruleset::Custom)
                                {
                                    mp.preset.divContractD3d9 = cbDiv->isChecked();
                                    mp.preset.unormTruncation = cbUnorm->isChecked();
                                    mp.preset.qGarbageEpsilon = cbQ->isChecked();
                                    mp.preset.uvSanitize = cbUv->isChecked();
                                }
                            });
                            const bool cust = rw == Ruleset::Custom;
                            for (QCheckBox* cb : {cbDiv, cbUnorm, cbQ, cbUv})
                                cb->setEnabled(cust);
                            if (!cust)
                            {
                                const bool on = rw == Ruleset::Legacy;
                                for (QCheckBox* cb : {cbDiv, cbUnorm, cbQ, cbUv})
                                {
                                    cb->blockSignals(true);
                                    cb->setChecked(on);
                                    cb->blockSignals(false);
                                }
                            }
                        });

                const auto makePsCombo = [&](const QString& label, PsOverride value,
                                             PsOverride PS::* member) {
                    auto* combo = new QComboBox(m_propContainer);
                    combo->addItems({tr("Auto (.milk)"), tr("PS2"), tr("PS3"),
                                     tr("Force MD1")});
                    combo->setCurrentIndex(static_cast<int>(value));
                    combo->setToolTip(
                        tr("Auto follows the PSVERSION fields of the .milk. PS2/PS3 "
                           "only override the declaration (the GLSL emission is "
                           "identical for both levels). Force MD1 ignores "
                           "the custom shader text and renders the exact "
                           "MD1 path (S64 strip bisection as a feature)."));
                    connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                            this, [this, path, milkOf, member](int idx) {
                                mutate(path, [&](ChainNode& n) {
                                    milkOf(n).preset.*member =
                                        static_cast<PsOverride>(std::clamp(idx, 0, 3));
                                });
                            });
                    form->addRow(label, combo);
                };
                makePsCombo(tr("PS version Warp"), p->preset.psWarp, &PS::psWarp);
                makePsCombo(tr("PS version Comp"), p->preset.psComp, &PS::psComp);

                // Script randomness (S80): a switch of its own, NOT part of the
                // operating mode. Default Original (Patrik's decision a) — the
                // lattice probe proves it; "previous" brings back the old look.
                auto* randCombo = new QComboBox(m_propContainer);
                randCombo->addItems({tr("LumiViz (previous)"), tr("Original (ns-eel2)")});
                randCombo->setCurrentIndex(p->preset.eelRandOriginal ? 1 : 0);
                randCombo->setToolTip(
                    tr("rand() in scripts. Original (default) = like MilkDrop 2: "
                       "decimal number in [0, x], fixed seed — presets then look "
                       "as in the original. Previous = whole numbers (rand(1) is "
                       "then always 0), the look up to session 80."));
                connect(randCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                        this, [this, path, milkOf](int idx) {
                            mutate(path, [&](ChainNode& n) {
                                milkOf(n).preset.eelRandOriginal = idx == 1;
                            });
                        });
                form->addRow(tr("Script random"), randCombo);

                // Audio (S80, Patrik's decision a): ONE switch for everything that comes
                // from the audio — custom waves AND bass/mid/treb (MilkdropAudio.hpp)
                auto* audioCombo = new QComboBox(m_propContainer);
                audioCombo->addItems({tr("LumiViz (previous)"), tr("Original (MilkDrop)")});
                audioCombo->setCurrentIndex(p->preset.audioOriginal ? 1 : 0);
                audioCombo->setToolTip(
                    tr("Where bass/mid/treb (and _att) and the custom waves "
                       "(value1/value2) come from. Original = like MilkDrop 2: its own "
                       "processing of the 8-bit waveform — FFT with envelope and "
                       "equalisation, alignment of the wave to the previous one, band energies; "
                       "checked against the original core (default). Previous = the app's "
                       "spectrum with estimated factors (sessions 39/43), the sound up to "
                       "session 80."));
                connect(audioCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                        this, [this, path, milkOf](int idx) {
                            mutate(path, [&](ChainNode& n) {
                                milkOf(n).preset.audioOriginal = idx == 1;
                            });
                        });
                form->addRow(tr("Audio"), audioCombo);

                // Aspect ratio of the custom waves (S81, Patrik's decision a)
                auto* aspectCombo = new QComboBox(m_propContainer);
                aspectCombo->addItems({tr("LumiViz (previous)"), tr("Original (MilkDrop)")});
                aspectCombo->setCurrentIndex(p->preset.aspectOriginal ? 1 : 0);
                aspectCombo->setToolTip(
                    tr("How custom waves map their x/y values onto the image. Original "
                       "(default) = like MilkDrop: on a widescreen image the curve is "
                       "stretched vertically by the aspect ratio (4:3 by 4/3, 16:9 "
                       "by 16/9), y = 0.1 then lies below the image edge — this is how "
                       "the authors saw their presets. Previous = x/y are fractions "
                       "of the image (0 = left/bottom, 1 = right/top edge), the "
                       "curve stays unstretched in the image; the look of sessions 39 "
                       "to 80."));
                connect(aspectCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                        this, [this, path, milkOf](int idx) {
                            mutate(path, [&](ChainNode& n) {
                                milkOf(n).preset.aspectOriginal = idx == 1;
                            });
                        });
                form->addRow(tr("Aspect ratio (waves)"), aspectCombo);

                // Shaders like the reference (S130 WP1 a, WP2 b: y; S131 S1 a: also rad/ang
                // and wrap of sampler_main; S2 a: square matrices): one switch per pass
                const auto yCombo = [&](bool original, const QString& tip, auto apply) {
                    auto* combo = new QComboBox(m_propContainer);
                    combo->addItems({tr("LumiViz (previous)"), tr("Original (MilkDrop)")});
                    combo->setCurrentIndex(original ? 1 : 0);
                    combo->setToolTip(tip);
                    connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                            [this, path, milkOf, apply](int idx) {
                                mutate(path, [&](ChainNode& n) { apply(milkOf(n).preset, idx == 1); });
                            });
                    return combo;
                };
                form->addRow(tr("Warp shader"),
                             yCombo(p->preset.warpYOriginal,
                                    tr("How the warp shader runs. Original (default) = like MilkDrop: uv "
                                       "and uv_orig count y downwards and every texture read follows them; "
                                       "rad and ang are those of the reference mesh (rad 0 in the middle, "
                                       "larger towards the corners, ang counting with y upwards); "
                                       "sampler_main repeats the image past its edges; matrices built in the "
                                       "shader (float2x2 ...) are filled row by row, so rotations turn the "
                                       "way the author wrote them. Previous = y upwards (values from uv.y and "
                                       "every vertical offset came out mirrored), half as large rad, "
                                       "sampler_main followed the preset's texture wrap, and built matrices "
                                       "came out transposed (rotations turned the other way); the look up to "
                                       "session 129. "
                                       "With a warp AND a comp shader, set both rows the same way: before, "
                                       "the two mirrorings cancelled each other out."),
                                    [](lumi::milkdrop::PresetState& s, bool on) { s.warpYOriginal = on; }));
                form->addRow(tr("Comp shader"),
                             yCombo(p->preset.compYOriginal,
                                    tr("How the comp shader runs. Original (default) = like MilkDrop: the "
                                       "image, the blur levels and loaded pictures stand upright; rad is 0 "
                                       "in the middle and 1 in the corners, ang runs from 0 to 6.28; "
                                       "sampler_main repeats the image past its edges; matrices built in the "
                                       "shader (float2x2 ...) are filled row by row, so rotations turn the "
                                       "way the author wrote them. Previous = uv was right (since session "
                                       "75), but every texture was read upside down, rad reached only about "
                                       "0.6 in the corners, sampler_main followed the preset's texture wrap, "
                                       "and built matrices came out transposed; the look up to session 129. "
                                       "With a warp AND a comp shader, set both rows the same way: before, "
                                       "the two mirrorings cancelled each other out."),
                                    [](lumi::milkdrop::PresetState& s, bool on) { s.compYOriginal = on; }));
            }

            // --- Buffer change (S66) --------------------------------------------
            // What happens to the INHERITED feedback image on a .milk→.milk
            // change. DELIBERATELY without milkOf: no revision bump — the switch
            // only takes effect on the next preset swap and must not restart
            // the running preset.
            {
                auto* pwCombo = new QComboBox(m_propContainer);
                pwCombo->addItems({tr("App setting"),
                                   tr("Keep (original)"), tr("Clear"),
                                   tr("Fading (one-off mix)"),
                                   tr("Fade out (over time)")});
                pwCombo->setCurrentIndex(
                    static_cast<int>(p->pufferWechsel));
                pwCombo->setToolTip(
                    tr("What happens to the inherited image when the NEXT preset "
                       "is loaded. Keep = original MilkDrop (every "
                       "preset inherits the previous preset's image — chaotic "
                       "feedback presets tip into different branches depending "
                       "on their predecessor). Clear = fresh start as at app start "
                       "(deterministic noise seed, NOT black — otherwise "
                       "amplifier presets would stay dead). Fading = ONE-OFF "
                       "mix of inheritance and seed at the moment of the switch (share "
                       "below). Fade out = the inherited image dies away over the "
                       "set time, whatever the new preset draws "
                       "stays. App setting follows the default from the "
                       "Settings panel."));
                form->addRow(tr("Buffer on preset change"), pwCombo);

                auto* fadeSlider = new QSlider(Qt::Horizontal, m_propContainer);
                fadeSlider->setRange(0, 100);
                fadeSlider->setValue(
                    static_cast<int>(p->pufferFading * 100.0 + 0.5));
                fadeSlider->setEnabled(p->pufferWechsel ==
                                       BufferSwap::Fading);
                fadeSlider->setToolTip(
                    tr("Share of the inherited image when fading: 0 % = like Clear, "
                       "100 % = like Keep."));
                form->addRow(tr("Fading inheritance (%)"), fadeSlider);

                auto* fadeOutSpin = new QDoubleSpinBox(m_propContainer);
                fadeOutSpin->setRange(0.1, 60.0);
                fadeOutSpin->setSingleStep(0.5);
                fadeOutSpin->setSuffix(tr(" s"));
                fadeOutSpin->setValue(p->pufferAusblendSek);
                fadeOutSpin->setEnabled(p->pufferWechsel ==
                                         BufferSwap::FadeOut);
                fadeOutSpin->setToolTip(
                    tr("Fade out: time until the inherited image has fully "
                       "disappeared (the echo is additionally damped every "
                       "frame; fresh drawings of the new preset "
                       "stay)."));
                form->addRow(tr("Fade-out duration"), fadeOutSpin);

                connect(pwCombo,
                        QOverload<int>::of(&QComboBox::currentIndexChanged),
                        this,
                        [this, path, fadeSlider, fadeOutSpin](int idx) {
                            const auto pw = static_cast<BufferSwap>(
                                std::clamp(idx, 0, 4));
                            mutate(path, [&](ChainNode& n) {
                                std::get<MilkdropNodeParams>(n.params)
                                    .pufferWechsel = pw;
                            });
                            fadeSlider->setEnabled(pw == BufferSwap::Fading);
                            fadeOutSpin->setEnabled(pw ==
                                                     BufferSwap::FadeOut);
                        });
                connect(fadeSlider, &QSlider::valueChanged, this,
                        [this, path](int v) {
                            mutate(path, [&](ChainNode& n) {
                                std::get<MilkdropNodeParams>(n.params)
                                    .pufferFading = v / 100.0;
                            });
                        });
                connect(fadeOutSpin,
                        QOverload<double>::of(&QDoubleSpinBox::valueChanged),
                        this, [this, path](double v) {
                            mutate(path, [&](ChainNode& n) {
                                std::get<MilkdropNodeParams>(n.params)
                                    .pufferAusblendSek = v;
                            });
                        });
            }
        }
        else if (milkSection == 0)  // Code slots (EEL, Milkdrop dialect)
        {
            addScript("perFrameInit", tr("Init (per_frame_init)"), p->preset.perFrameInit,
                      [milkOf](ChainNode& n, std::string v) {
                          milkOf(n).preset.perFrameInit = std::move(v);
                      });
            addScript("perFrame", tr("Frame (per_frame)"), p->preset.perFrame,
                      [milkOf](ChainNode& n, std::string v) {
                          milkOf(n).preset.perFrame = std::move(v);
                      });
            addScript("perPixel", tr("Point (per_pixel)"), p->preset.perPixel,
                      [milkOf](ChainNode& n, std::string v) {
                          milkOf(n).preset.perPixel = std::move(v);
                      });
        }
        else if (milkSection == 1 && milkElem == kMilkBasisWaveElement)
        {
            // Base waveform (S43): the always rendered standard wave of the
            // preset — previously hidden under Parameters (base values) only.
            using PS = lumi::milkdrop::PresetState;
            const auto setD = [milkOf](double PS::* m) {
                return [milkOf, m](ChainNode& n, double v) {
                    milkOf(n).preset.*m = v;
                };
            };
            const auto setB = [milkOf](bool PS::* m) {
                return [milkOf, m](ChainNode& n, bool v) {
                    milkOf(n).preset.*m = v;
                };
            };
            const auto setI = [milkOf](int PS::* m) {
                return [milkOf, m](ChainNode& n, int v) {
                    milkOf(n).preset.*m = v;
                };
            };
            auto* hint = new QLabel(
                tr("The preset's built-in standard wave (always on in "
                   "MilkDrop). Start values — per_frame code can override wave_* "
                   "every frame."),
                m_propContainer);
            hint->setWordWrap(true);
            form->addRow(hint);
            addBool("basicWaveEnabled", tr("Base waveform active"),
                    p->preset.basicWaveEnabled, setB(&PS::basicWaveEnabled),
                    tr("LumiViz switch: off = the wave is not rendered. "
                       "MilkDrop presets only know alpha 0."),
                    [this, path] { syncMilkEyes(path); });
            addInt("waveMode", tr("Wave mode (0-7)"), p->preset.waveMode, 0, 7, setI(&PS::waveMode));
            addBool("additiveWaves", tr("Additive"), p->preset.additiveWaves, setB(&PS::additiveWaves));
            addBool("waveDots", tr("Dots instead of lines"), p->preset.waveDots, setB(&PS::waveDots));
            addBool("waveThick", tr("Thick"), p->preset.waveThick, setB(&PS::waveThick));
            addBool("modWaveAlphaByVolume", tr("Alpha by volume"), p->preset.modWaveAlphaByVolume, setB(&PS::modWaveAlphaByVolume));
            addBool("maximizeWaveColor", tr("Maximise colour"), p->preset.maximizeWaveColor, setB(&PS::maximizeWaveColor));
            addDouble("waveAlpha", tr("Alpha"), p->preset.waveAlpha, 0.0, 10.0, 0.01, setD(&PS::waveAlpha));
            addDouble("waveScale", tr("Scale"), p->preset.waveScale, 0.0, 100.0, 0.01, setD(&PS::waveScale));
            addDouble("waveSmoothing", tr("Smoothing"), p->preset.waveSmoothing, 0.0, 0.95, 0.01, setD(&PS::waveSmoothing));
            addDouble("waveMystery", tr("Mystery (wave_mystery)"), p->preset.waveMystery, -2.0, 2.0, 0.01, setD(&PS::waveMystery));
            addDouble("modWaveAlphaStart", tr("Mod alpha start"), p->preset.modWaveAlphaStart, 0.0, 2.0, 0.01, setD(&PS::modWaveAlphaStart));
            addDouble("modWaveAlphaEnd", tr("Mod alpha end"), p->preset.modWaveAlphaEnd, 0.0, 2.0, 0.01, setD(&PS::modWaveAlphaEnd));
            addDouble("waveR", tr("Red"), p->preset.waveR, 0.0, 1.0, 0.01, setD(&PS::waveR));
            addDouble("waveG", tr("Green"), p->preset.waveG, 0.0, 1.0, 0.01, setD(&PS::waveG));
            addDouble("waveB", tr("Blue"), p->preset.waveB, 0.0, 1.0, 0.01, setD(&PS::waveB));
            addDouble("waveX", tr("Position X"), p->preset.waveX, 0.0, 1.0, 0.01, setD(&PS::waveX));
            addDouble("waveY", tr("Position Y"), p->preset.waveY, 0.0, 1.0, 0.01, setD(&PS::waveY));
        }
        else if (milkSection == 1)  // Custom Waves (section or single element)
        {
            if (p->preset.waves.empty())
                form->addRow(new QLabel(tr("No custom waves in the preset"),
                                        m_propContainer));
            if (milkElem < 0)
                form->addRow(new QLabel(
                    tr("Create new: right-click here, or 'Custom Wave' in the dropdown + '+'. "
                       "Remove/clone: select the wave in the tree."),
                    m_propContainer));
            const std::size_t nWaves = p->preset.waves.size();
            const std::size_t wBegin =
                milkElem >= 0 ? std::min<std::size_t>(milkElem, nWaves) : 0;
            const std::size_t wEnd =
                milkElem >= 0 ? std::min<std::size_t>(milkElem + 1, nWaves)
                              : nWaves;
            for (std::size_t i = wBegin; i < wEnd; ++i)
            {
                const auto& w = p->preset.waves[i];
                addBool("enabled", tr("Wave %1 active").arg(w.index), w.enabled,
                        [milkOf, i](ChainNode& n, bool v) {
                            auto& mp = milkOf(n);
                            if (i < mp.preset.waves.size())
                                mp.preset.waves[i].enabled = v;
                        },
                        QString(), [this, path] { syncMilkEyes(path); });
                const auto setWave = [milkOf, i](std::string lumi::milkdrop::WaveState::* member) {
                    return [milkOf, i, member](ChainNode& n, std::string v) {
                        auto& mp = milkOf(n);
                        if (i < mp.preset.waves.size())
                            mp.preset.waves[i].*member = std::move(v);
                    };
                };
                // N3.2: numeric init parameters — only in the single view
                // (the section list stays compact: enabled + codes)
                if (milkElem >= 0)
                {
                    using WS = lumi::milkdrop::WaveState;
                    const auto wD = [milkOf, i](double WS::* m) {
                        return [milkOf, i, m](ChainNode& n, double v) {
                            auto& mp = milkOf(n);
                            if (i < mp.preset.waves.size()) mp.preset.waves[i].*m = v;
                        };
                    };
                    const auto wI = [milkOf, i](int WS::* m) {
                        return [milkOf, i, m](ChainNode& n, int v) {
                            auto& mp = milkOf(n);
                            if (i < mp.preset.waves.size()) mp.preset.waves[i].*m = v;
                        };
                    };
                    const auto wB = [milkOf, i](bool WS::* m) {
                        return [milkOf, i, m](ChainNode& n, bool v) {
                            auto& mp = milkOf(n);
                            if (i < mp.preset.waves.size()) mp.preset.waves[i].*m = v;
                        };
                    };
                    addInt("samples", tr("Samples"), w.samples, 2, 512, wI(&WS::samples));
                    addInt("sep", tr("L/R offset (sep)"), w.sep, 0, 256, wI(&WS::sep));
                    addBool("spectrum", tr("Spectrum instead of waveform"), w.spectrum, wB(&WS::spectrum));
                    addBool("useDots", tr("Dots"), w.useDots, wB(&WS::useDots));
                    addBool("drawThick", tr("Thick"), w.drawThick, wB(&WS::drawThick));
                    addBool("additive", tr("Additive"), w.additive, wB(&WS::additive));
                    addDouble("scaling", tr("Scale"), w.scaling, 0.0, 100.0, 0.01, wD(&WS::scaling));
                    addDouble("smoothing", tr("Smoothing"), w.smoothing, 0.0, 1.0, 0.01, wD(&WS::smoothing));
                    addDouble("r", tr("Red"), w.r, 0.0, 1.0, 0.01, wD(&WS::r));
                    addDouble("g", tr("Green"), w.g, 0.0, 1.0, 0.01, wD(&WS::g));
                    addDouble("b", tr("Blue"), w.b, 0.0, 1.0, 0.01, wD(&WS::b));
                    addDouble("a", tr("Alpha"), w.a, 0.0, 1.0, 0.01, wD(&WS::a));
                }
                addScript("milkdrop", tr("Wave %1 · Init").arg(w.index), w.initCode,
                          setWave(&lumi::milkdrop::WaveState::initCode), QString(), QStringLiteral("waveInit"));
                addScript("milkdrop", tr("Wave %1 · Frame").arg(w.index), w.frameCode,
                          setWave(&lumi::milkdrop::WaveState::frameCode), QString(), QStringLiteral("waveFrame"));
                addScript("milkdrop", tr("Wave %1 · Point").arg(w.index), w.pointCode,
                          setWave(&lumi::milkdrop::WaveState::pointCode), QString(), QStringLiteral("wavePoint"));
            }
        }
        else if (milkSection == 2)  // Custom Shapes (section or single element)
        {
            if (p->preset.shapes.empty())
                form->addRow(new QLabel(tr("No custom shapes in the preset"),
                                        m_propContainer));
            if (milkElem < 0)
                form->addRow(new QLabel(
                    tr("Create new: right-click here, or 'Custom Shape' in the dropdown + '+'. "
                       "Remove/clone: select the shape in the tree."),
                    m_propContainer));
            const std::size_t nShapes = p->preset.shapes.size();
            const std::size_t sBegin =
                milkElem >= 0 ? std::min<std::size_t>(milkElem, nShapes) : 0;
            const std::size_t sEnd =
                milkElem >= 0 ? std::min<std::size_t>(milkElem + 1, nShapes)
                              : nShapes;
            for (std::size_t i = sBegin; i < sEnd; ++i)
            {
                const auto& s = p->preset.shapes[i];
                addBool("enabled", tr("Shape %1 active").arg(s.index), s.enabled,
                        [milkOf, i](ChainNode& n, bool v) {
                            auto& mp = milkOf(n);
                            if (i < mp.preset.shapes.size())
                                mp.preset.shapes[i].enabled = v;
                        },
                        QString(), [this, path] { syncMilkEyes(path); });
                const auto setShape = [milkOf, i](std::string lumi::milkdrop::ShapeState::* member) {
                    return [milkOf, i, member](ChainNode& n, std::string v) {
                        auto& mp = milkOf(n);
                        if (i < mp.preset.shapes.size())
                            mp.preset.shapes[i].*member = std::move(v);
                    };
                };
                // N3.2: numeric init parameters — only in the single view
                if (milkElem >= 0)
                {
                    using SS = lumi::milkdrop::ShapeState;
                    const auto sD = [milkOf, i](double SS::* m) {
                        return [milkOf, i, m](ChainNode& n, double v) {
                            auto& mp = milkOf(n);
                            if (i < mp.preset.shapes.size()) mp.preset.shapes[i].*m = v;
                        };
                    };
                    const auto sI = [milkOf, i](int SS::* m) {
                        return [milkOf, i, m](ChainNode& n, int v) {
                            auto& mp = milkOf(n);
                            if (i < mp.preset.shapes.size()) mp.preset.shapes[i].*m = v;
                        };
                    };
                    const auto sB = [milkOf, i](bool SS::* m) {
                        return [milkOf, i, m](ChainNode& n, bool v) {
                            auto& mp = milkOf(n);
                            if (i < mp.preset.shapes.size()) mp.preset.shapes[i].*m = v;
                        };
                    };
                    addInt("sides", tr("Sides"), s.sides, 3, 100, sI(&SS::sides));
                    addInt("instances", tr("Instances (num_inst)"), s.instances, 1, 1024, sI(&SS::instances));
                    addBool("additive", tr("Additive"), s.additive, sB(&SS::additive));
                    addBool("thickOutline", tr("Thick outline"), s.thickOutline, sB(&SS::thickOutline));
                    addBool("textured", tr("Textured (previous frame)"), s.textured, sB(&SS::textured));
                    addDouble("texZoom", tr("Texture zoom"), s.texZoom, 0.01, 10.0, 0.01, sD(&SS::texZoom));
                    addDouble("texAng", tr("Texture angle"), s.texAng, -6.3, 6.3, 0.01, sD(&SS::texAng));
                    addDouble("x", tr("Position X"), s.x, 0.0, 1.0, 0.001, sD(&SS::x));
                    addDouble("y", tr("Position Y"), s.y, 0.0, 1.0, 0.001, sD(&SS::y));
                    addDouble("rad", tr("Radius"), s.rad, 0.0, 2.0, 0.001, sD(&SS::rad));
                    addDouble("ang", tr("Angle"), s.ang, -6.3, 6.3, 0.01, sD(&SS::ang));
                    addDouble("r", tr("Centre R"), s.r, 0.0, 1.0, 0.01, sD(&SS::r));
                    addDouble("g", tr("Centre G"), s.g, 0.0, 1.0, 0.01, sD(&SS::g));
                    addDouble("b", tr("Centre B"), s.b, 0.0, 1.0, 0.01, sD(&SS::b));
                    addDouble("a", tr("Centre A"), s.a, 0.0, 1.0, 0.01, sD(&SS::a));
                    addDouble("r2", tr("Edge R (r2)"), s.r2, 0.0, 1.0, 0.01, sD(&SS::r2));
                    addDouble("g2", tr("Edge G (g2)"), s.g2, 0.0, 1.0, 0.01, sD(&SS::g2));
                    addDouble("b2", tr("Edge B (b2)"), s.b2, 0.0, 1.0, 0.01, sD(&SS::b2));
                    addDouble("a2", tr("Edge A (a2)"), s.a2, 0.0, 1.0, 0.01, sD(&SS::a2));
                    addDouble("borderR", tr("Border R"), s.borderR, 0.0, 1.0, 0.01, sD(&SS::borderR));
                    addDouble("borderG", tr("Border G"), s.borderG, 0.0, 1.0, 0.01, sD(&SS::borderG));
                    addDouble("borderB", tr("Border B"), s.borderB, 0.0, 1.0, 0.01, sD(&SS::borderB));
                    addDouble("borderA", tr("Border A"), s.borderA, 0.0, 1.0, 0.01, sD(&SS::borderA));
                }
                addScript("milkdrop", tr("Shape %1 · Init").arg(s.index), s.initCode,
                          setShape(&lumi::milkdrop::ShapeState::initCode), QString(), QStringLiteral("shapeInit"));
                // S93 (Patrik's decision 1a): the frame code of a shape runs per
                // instance — the field now says so, there is no separate field.
                addScript("milkdrop", tr("Shape %1 · Frame (per instance)").arg(s.index),
                          s.frameCode, setShape(&lumi::milkdrop::ShapeState::frameCode),
                          tr("Runs once per instance, every frame. `instance` counts from 0 to "
                             "`num_inst` - 1."), QStringLiteral("shapeFrame"));
            }
        }
        // Warp and comp shaders have been SEPARATE sections since S66 (3 = Warp,
        // 6 = Comp) — in the tree they are at their pipeline position (warp
        // early, comp at the composite). The editor logic stays shared (HLSL,
        // SSOT — the classification is derived again on every change).
        else if (milkSection == 3 || milkSection == 6)
        {
            auto addHlsl = [&](const QString& label, const std::string& value,
                               bool isWarp) {
                auto* edit = new QPlainTextEdit(m_propContainer);
                edit->setPlainText(QString::fromStdString(value));
                edit->setPlaceholderText(tr("HLSL shader_body (empty = MD1 path)"));
                edit->setLineWrapMode(QPlainTextEdit::NoWrap);
                edit->setMinimumHeight(80);
                edit->setMaximumHeight(260);
                QFont mono(QStringLiteral("Consolas"));
                mono.setStyleHint(QFont::Monospace);
                edit->setFont(mono);
                connect(edit, &QPlainTextEdit::textChanged, this,
                        [this, path, isWarp, edit]() {
                            const std::string text = edit->toPlainText().toStdString();
                            mutate(path, [&](ChainNode& n) {
                                auto& mp = std::get<MilkdropNodeParams>(n.params);
                                ++mp.revision;
                                if (isWarp)
                                {
                                    mp.preset.warpShaderText = text;
                                    mp.preset.warpInfo =
                                        lumi::milk::analyzeWarpShader(text);
                                }
                                else
                                {
                                    mp.preset.compShaderText = text;
                                    mp.preset.compInfo =
                                        lumi::milk::analyzeCompShader(text);
                                }
                            });
                        });
                // ⓘ reference (finding S42: the HLSL editors had none) —
                // inputs/constants/samplers/functions of the preamble.
                // ⤢ large editor added later (S65, like AVS scripts; without the
                // EEL highlighter — HLSL identifiers would be colored wrongly).
                auto* header = new QWidget(m_propContainer);
                auto* hl = new QHBoxLayout(header);
                hl->setContentsMargins(0, 0, 0, 0);
                hl->addWidget(new QLabel(label, header));
                hl->addStretch(1);
                auto* refBtn = new QToolButton(header);
                refBtn->setText(QString::fromUtf8("ⓘ"));
                refBtn->setToolTip(
                    tr("Shader reference (inputs, constants, samplers, functions)"));
                auto* expandBtn = new QToolButton(header);
                expandBtn->setText(QString::fromUtf8("⤢"));
                expandBtn->setToolTip(
                    tr("Open in large, resizable editor"));
                hl->addWidget(refBtn);
                hl->addWidget(expandBtn);
                connect(refBtn, &QToolButton::clicked, this, [this]() {
                    showScriptReference(this, milkShaderReferenceHtml());
                });
                // Large editor with Apply/Beautify (S69): HLSL syntax probe
                // synchronously via the HlslTranspiler (empty = MD1 path, no
                // probe); re-indent as for GLSL (brace-based). Export suggestion
                // from node name + warp/comp. EXTENSION .hlsl (Patrik's decision,
                // S71): the content IS HLSL — external editors then color it
                // correctly, and the separation of contracts stays honest.
                const QString hlslExportBase =
                    nodeName.empty() ? QStringLiteral("milkdrop")
                                     : QString::fromStdString(nodeName);
                connect(expandBtn, &QToolButton::clicked, this,
                        [this, edit, label, isWarp, hlslExportBase]() {
                            lumi::scriptedit::ScriptEditorHooks hooks;
                            hooks.exportFileName =
                                lumi::scriptedit::shaderExportName(
                                    hlslExportBase, QStringLiteral("milkdrop"),
                                    isWarp ? QStringLiteral("warp")
                                           : QStringLiteral("comp"));
                            hooks.contractKey = QStringLiteral("milkdrop");
                            hooks.templateKey = isWarp ? QStringLiteral("milkdrop/warp")
                                                       : QStringLiteral("milkdrop/comp");
                            hooks.apply = [edit, isWarp](const QString& t) -> QString {
                                edit->setPlainText(t);  // textChanged -> mutate
                                if (t.trimmed().isEmpty()) return {};
                                const auto probe = lumi::hlsl::transpile(
                                    t.toStdString(),
                                    isWarp ? lumi::hlsl::ShaderKind::Warp
                                           : lumi::hlsl::ShaderKind::Comp);
                                return probe.ok
                                           ? QString()
                                           : QString::fromStdString(probe.error);
                            };
                            hooks.beautify = [](const QString& t) {
                                return QString::fromStdString(
                                    lumi::scripting::beautifyGlsl(
                                        t.toStdString(),
                                        lumi::scriptedit::formatOptionsFromSettings()));
                            };
                            QString out;
                            if (openScriptEditor(this, label, edit->toPlainText(),
                                                 milkShaderReferenceHtml(), out, {},
                                                 /*eelHighlight=*/false, hooks))
                            {
                                edit->setPlainText(out);  // textChanged -> mutate
                            }
                        });
                form->addRow(header);
                form->addRow(edit);
            };
            if (milkSection == 3)
                addHlsl(tr("Warp shader (HLSL)"), p->preset.warpShaderText, true);
            else
                addHlsl(tr("Comp shader (HLSL)"), p->preset.compShaderText, false);
        }
        else if (milkSection == 4)  // Sprites (N3.3 — section or single element)
        {
            if (p->preset.sprites.empty())
                form->addRow(new QLabel(tr("No sprites in the preset"),
                                        m_propContainer));
            if (milkElem < 0)
                form->addRow(new QLabel(
                    tr("Create new: right-click here, or 'Sprite' in the dropdown + '+'. "
                       "Remove/clone: select the sprite in the tree."),
                    m_propContainer));
            const std::size_t nSprites = p->preset.sprites.size();
            const std::size_t bBegin =
                milkElem >= 0 ? std::min<std::size_t>(milkElem, nSprites) : 0;
            const std::size_t bEnd =
                milkElem >= 0 ? std::min<std::size_t>(milkElem + 1, nSprites)
                              : nSprites;
            for (std::size_t i = bBegin; i < bEnd; ++i)
            {
                const auto& sp = p->preset.sprites[i];
                using lumi::milkdrop::SpriteState;
                // Bounds-checked mutation of a sprite field (+revision)
                auto spriteSet = [milkOf, i](auto setter) {
                    return [milkOf, i, setter](ChainNode& n, auto v) {
                        auto& mp = milkOf(n);
                        if (i < mp.preset.sprites.size())
                            setter(mp.preset.sprites[i], v);
                    };
                };
                const QString t = tr("Sprite %1").arg(sp.index);
                addBool("enabled", t + tr(" active"), sp.enabled,
                        spriteSet([](SpriteState& s, bool v) { s.enabled = v; }),
                        QString(), [this, path] { syncMilkEyes(path); });
                // N3.2 completed later (S76): numeric start values only in the
                // single view — the section list stays compact
                // (active + code), as with waves/shapes. Labels short, details
                // in the tooltip (the panel width follows the label column).
                if (milkElem >= 0)
                {
                    {
                        // S93: field + "…" — the file dialog enters the full
                        // path; by hand, a name relative to the preset folder
                        // still works.
                        const std::function<void(ChainNode&, std::string)> setImage =
                            spriteSet([](SpriteState& s, std::string v) {
                                s.imageName = std::move(v);
                            });
                        auto* row = new QWidget(m_propContainer);
                        auto* zl = new QHBoxLayout(row);
                        zl->setContentsMargins(0, 0, 0, 0);
                        auto* edit = new QLineEdit(QString::fromStdString(sp.imageName), row);
                        edit->setObjectName(QStringLiteral("milkSpriteImage"));
                        auto* select = new QToolButton(row);
                        select->setObjectName(QStringLiteral("milkSpriteImageBrowse"));
                        select->setText(QStringLiteral("…"));
                        select->setToolTip(tr("Choose the image file"));
                        zl->addWidget(edit, 1);
                        zl->addWidget(select);
                        const auto apply = [this, path, setImage, edit]() {
                            const std::string t =
                                QDir::fromNativeSeparators(edit->text()).toStdString();
                            mutate(path, [&](ChainNode& n) { setImage(n, t); });
                        };
                        connect(edit, &QLineEdit::editingFinished, this, apply);
                        connect(select, &QToolButton::clicked, this, [this, edit, apply]() {
                            const QString image = selectSpriteImage(this);
                            if (image.isEmpty()) return;
                            edit->setText(QDir::fromNativeSeparators(image));
                            apply();
                        });
                        addRow("imageName", tr("Image"), row,
                               tr("Image file: a full path (button …), or a file name relative "
                                  "to the preset's texture folder"));
                    }
                    addColor("colorKey", tr("Colorkey"), sp.colorKey,
                             spriteSet([](SpriteState& s, uint32_t v) {
                                 s.colorKey = v;
                             }));
                    addInt("layer", tr("Layer"), sp.layer, -100, 100,
                           spriteSet([](SpriteState& s, int v) { s.layer = v; }),
                           tr("Drawing order — lowest first"));
                    addInt("blendMode", tr("Blend mode"), sp.blendMode, 0, 4,
                           spriteSet([](SpriteState& s, int v) {
                               s.blendMode = v;
                           }),
                           tr("0=Alpha · 1=Decal · 2=Add · 3=SrcColor · "
                              "4=Colorkey"));
                    addDouble("alpha", tr("Alpha"), sp.alpha, 0.0, 1.0, 0.01,
                              spriteSet([](SpriteState& s, double v) { s.alpha = v; }));
                    addDouble("burn", tr("Burn"), sp.burn, 0.0, 1.0, 0.01,
                              spriteSet([](SpriteState& s, double v) { s.burn = v; }));
                    addDouble("x", tr("Position X"), sp.x, -5.0, 5.0, 0.01,
                              spriteSet([](SpriteState& s, double v) { s.x = v; }));
                    addDouble("y", tr("Position Y"), sp.y, -5.0, 5.0, 0.01,
                              spriteSet([](SpriteState& s, double v) { s.y = v; }));
                    addDouble("sx", tr("Scale X"), sp.sx, -10.0, 10.0, 0.01,
                              spriteSet([](SpriteState& s, double v) { s.sx = v; }),
                              tr("Negative = mirrored"));
                    addDouble("sy", tr("Scale Y"), sp.sy, -10.0, 10.0, 0.01,
                              spriteSet([](SpriteState& s, double v) { s.sy = v; }),
                              tr("Negative = mirrored"));
                    addDouble("rot", tr("Rotation (rad)"), sp.rot, -10.0, 10.0, 0.01,
                              spriteSet([](SpriteState& s, double v) { s.rot = v; }));
                    addDouble("speed", tr("Speed"), sp.speed, 0.0, 10.0, 0.1,
                              spriteSet([](SpriteState& s, double v) {
                                  s.speed = v;
                              }),
                              tr("Scales the sprite-local `time`"));
                    addDouble("repeatX", tr("Repeat X"), sp.repeatX, 0.01, 100.0, 0.1,
                              spriteSet([](SpriteState& s, double v) {
                                  s.repeatX = v;
                              }));
                    addDouble("repeatY", tr("Repeat Y"), sp.repeatY, 0.01, 100.0, 0.1,
                              spriteSet([](SpriteState& s, double v) {
                                  s.repeatY = v;
                              }));
                }
                addScript("code", t + tr(" · Code (per Frame)"), sp.code,
                          spriteSet([](SpriteState& s, std::string v) {
                              s.code = std::move(v);
                          }));
            }
        }
        else if (milkSection == 5)  // Parameters (N3.2 — numeric base values)
        {
            using PS = lumi::milkdrop::PresetState;
            // Setter via member pointer: every change goes through milkOf
            // (revision bump), the render thread takes over the PresetState
            const auto setD = [milkOf](double PS::* m) {
                return [milkOf, m](ChainNode& n, double v) {
                    milkOf(n).preset.*m = v;
                };
            };
            const auto setB = [milkOf](bool PS::* m) {
                return [milkOf, m](ChainNode& n, bool v) {
                    milkOf(n).preset.*m = v;
                };
            };
            const auto setI = [milkOf](int PS::* m) {
                return [milkOf, m](ChainNode& n, int v) {
                    milkOf(n).preset.*m = v;
                };
            };
            const auto group = [&](const QString& t2) {
                auto* l = new QLabel(t2, m_propContainer);
                QFont f2 = l->font();
                f2.setBold(true);
                l->setFont(f2);
                form->addRow(l);
            };

            auto* hint = new QLabel(
                tr("Start values of the preset — per_frame code can override many "
                   "of them every frame (zoom/rot/wave_*/…)."),
                m_propContainer);
            hint->setWordWrap(true);
            form->addRow(hint);
            const bool bakedComp =
                p->preset.compInfo.shaderClass == lumi::milk::ShaderClass::Md1Default ||
                p->preset.compInfo.shaderClass == lumi::milk::ShaderClass::Md1Plus;
            if (bakedComp || p->preset.compInfo.shaderClass == lumi::milk::ShaderClass::Custom)
            {
                auto* baked = new QLabel(
                    tr("Note: this preset has a comp shader — gamma/"
                       "echo/filter/fShader are BAKED IN there and have no effect "
                       "here (baked contract; empty the shader to activate "
                       "them)."),
                    m_propContainer);
                baked->setWordWrap(true);
                form->addRow(baked);
            }

            group(tr("General / Composite"));
            addBool("kaltstartSaat", tr("Cold-start noise seed"),
                    p->preset.coldStartSeed, setB(&PS::coldStartSeed),
                    tr("On = the feedback buffer starts with deterministic "
                       "noise (MilkDrop behaviour; amplifier presets "
                       "need it). Off = defined black start."));
            addDouble("decay", tr("Decay"), p->preset.decay, 0.0, 1.0, 0.001, setD(&PS::decay));
            addDouble("gammaAdj", tr("Gamma"), p->preset.gammaAdj, 0.0, 8.0, 0.01, setD(&PS::gammaAdj));
            addDouble("videoEchoZoom", tr("Echo zoom"), p->preset.videoEchoZoom, 0.001, 1000.0, 0.01, setD(&PS::videoEchoZoom));
            addDouble("videoEchoAlpha", tr("Echo alpha"), p->preset.videoEchoAlpha, 0.0, 1.0, 0.01, setD(&PS::videoEchoAlpha));
            addEnum("videoEchoOrientation", tr("Echo orientation"), p->preset.videoEchoOrientation,
                    {tr("None"), tr("H mirror"), tr("V mirror"), tr("Both")},
                    setI(&PS::videoEchoOrientation));
            addDouble("shader", tr("fShader colour wash"), p->preset.shader, 0.0, 1.0, 0.01, setD(&PS::shader));
            addBool("texWrap", tr("Texture wrap"), p->preset.texWrap, setB(&PS::texWrap));
            addBool("darkenCenter", tr("Darken Center"), p->preset.darkenCenter, setB(&PS::darkenCenter));
            addBool("brighten", tr("Brighten"), p->preset.brighten, setB(&PS::brighten));
            addBool("darken", tr("Darken"), p->preset.darken, setB(&PS::darken));
            addBool("solarize", tr("Solarize"), p->preset.solarize, setB(&PS::solarize));
            addBool("invert", tr("Invert"), p->preset.invert, setB(&PS::invert));

            // --- Styling (S80) — NOT original behavior --------------------
            // Linear drift, radial drift, blur (MilkdropLayout.hpp), one switch of its
            // own per tool (Patrik's request). Angles in the panel in DEGREES; the
            // per_frame script sees the same values in radians
            // (drift_lin/drift_dir, drift_rad/drift_ang/drift_cx/drift_cy, soft).
            // Two buttons set known positions: "Original" = everything off,
            // "Soft pull ↖" = the look until S80 (half-texel offset under GL).
            group(tr("Styling (not original behaviour)"));
            {
                const auto makeCheck = [&](const char* field, const QString& label,
                                           bool value, bool PS::* member,
                                           const QString& tip) {
                    auto* cb = new QCheckBox(m_propContainer);
                    cb->setChecked(value);
                    connect(cb, &QCheckBox::toggled, this, [this, path, milkOf, member](bool v) {
                        mutate(path, [&](ChainNode& n) { milkOf(n).preset.*member = v; });
                    });
                    addRow(field, label, cb, tip);
                    return cb;
                };
                const auto makeSpin = [&](const char* field, const QString& label,
                                          double value, double lo, double hi, double step,
                                          int decimals, double PS::* member,
                                          const QString& tip) {
                    auto* spin = new QDoubleSpinBox(m_propContainer);
                    spin->setRange(lo, hi);
                    spin->setSingleStep(step);
                    spin->setDecimals(decimals);
                    spin->setValue(value);
                    connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
                            [this, path, milkOf, member](double v) {
                                mutate(path, [&](ChainNode& n) {
                                    milkOf(n).preset.*member = v;
                                });
                            });
                    addRow(field, label, spin, tip);
                    return spin;
                };
                const QString scriptHint =
                    tr(" Readable and writable in per_frame code as %1 (radians).");

                auto* cbLin = makeCheck(
                    "gestaltLinAn", tr("Linear drift"), p->preset.layoutLinOn,
                    &PS::layoutLinOn,
                    tr("The whole image moves SHARPLY in one direction every frame "
                       "(fractions are saved up: 0.5 px = one whole pixel every "
                       "second frame). The original does not have this."));
                auto* spLinS = makeSpin(
                    "gestaltLinStaerke", tr("  Strength (px/frame)"),
                    p->preset.layoutLinStrength, 0.0, 4.0, 0.05, 4, &PS::layoutLinStrength,
                    tr("1 px/frame = 60 px/s at 60 fps.") +
                        scriptHint.arg(QStringLiteral("drift_lin")));
                auto* spLinR = makeSpin(
                    "gestaltLinRichtung", tr("  Direction (°)"),
                    p->preset.layoutLinDirection, 0.0, 360.0, 5.0, 1,
                    &PS::layoutLinDirection,
                    tr("0 = right, 90 = up, 180 = left, 270 = down.") +
                        scriptHint.arg(QStringLiteral("drift_dir")));

                auto* cbRad = makeCheck(
                    "gestaltRadAn", tr("Radial drift"), p->preset.layoutRadOn,
                    &PS::layoutRadOn,
                    tr("Every point moves equally fast, the direction depends on "
                       "its position relative to the centre: outwards, swirl or pull. "
                       "Unlike zoom/rot, equally fast everywhere. Always draws "
                       "somewhat soft. The original does not have this."));
                makeSpin(
                    "gestaltRadStaerke", tr("  Strength (px/frame)"),
                    p->preset.layoutRadStrength, 0.0, 4.0, 0.05, 4, &PS::layoutRadStrength,
                    tr("1 px/frame = 60 px/s at 60 fps.") +
                        scriptHint.arg(QStringLiteral("drift_rad")));
                makeSpin(
                    "gestaltRadWinkel", tr("  Angle (°)"),
                    p->preset.layoutRadAngle, 0.0, 360.0, 5.0, 1, &PS::layoutRadAngle,
                    tr("0 = outwards, 90 = counter-clockwise swirl, "
                       "180 = pull inwards, 270 = clockwise swirl; "
                       "spirals in between.") +
                        scriptHint.arg(QStringLiteral("drift_ang")));
                makeSpin("gestaltRadCx", tr("  Centre X (0–1)"), p->preset.layoutRadCx,
                         0.0, 1.0, 0.05, 3, &PS::layoutRadCx,
                         tr("0 = left edge, 1 = right edge.") +
                             scriptHint.arg(QStringLiteral("drift_cx")));
                makeSpin("gestaltRadCy", tr("  Centre Y (0–1)"), p->preset.layoutRadCy,
                         0.0, 1.0, 0.05, 3, &PS::layoutRadCy,
                         tr("0 = bottom edge, 1 = top edge.") +
                             scriptHint.arg(QStringLiteral("drift_cy")));

                auto* cbSmooth = makeCheck(
                    "gestaltWeichAn", tr("Soften"), p->preset.layoutSmoothOn,
                    &PS::layoutSmoothOn,
                    tr("Blends the image with the neighbouring pixel every frame (oscillates by "
                       "±½ pixel, so nothing is shifted). With decay=1 this acts "
                       "like a slow fade-out. The original does not have this."));
                auto* spW = makeSpin(
                    "gestaltWeich", tr("  Strength (0–1)"), p->preset.layoutSmooth, 0.0, 1.0,
                    0.05, 2, &PS::layoutSmooth,
                    tr("0 = sharp, 1 = full half-pixel oscillation.") +
                        scriptHint.arg(QStringLiteral("weich")));

                auto* buttons = new QWidget(m_propContainer);
                auto* kl = new QHBoxLayout(buttons);
                kl->setContentsMargins(0, 0, 0, 0);
                auto* bOriginal = new QPushButton(tr("Original"), buttons);
                bOriginal->setToolTip(tr("All three tools off — like the original: "
                                         "the image stands still and sharp."));
                auto* bSog = new QPushButton(tr("Soft pull ↖"), buttons);
                bSog->setToolTip(tr("Linear drift 0.7071 px at 135° and Soften 1: "
                                    "the image drifts softly away to the upper left — the look "
                                    "LumiViz had up to session 80."));
                kl->addWidget(bOriginal);
                kl->addWidget(bSog);
                kl->addStretch();
                form->addRow(tr("Setting"), buttons);
                // The buttons only set the controls — whose signals write
                // into the chain as with manual operation.
                connect(bOriginal, &QPushButton::clicked, this, [cbLin, cbRad, cbSmooth] {
                    cbLin->setChecked(false);
                    cbRad->setChecked(false);
                    cbSmooth->setChecked(false);
                });
                connect(bSog, &QPushButton::clicked, this,
                        [cbLin, cbRad, cbSmooth, spLinS, spLinR, spW] {
                            spLinS->setValue(0.7071);
                            spLinR->setValue(135.0);
                            spW->setValue(1.0);
                            cbLin->setChecked(true);
                            cbRad->setChecked(false);
                            cbSmooth->setChecked(true);
                        });
            }

            group(tr("Base waveform"));
            {
                // S43: a view of its own in the tree (Waves -> base waveform) —
                // here only the signpost, no duplicate control area.
                auto* basisRef = new QLabel(
                    tr("Own view: section 'Waves' → "
                       "'Base waveform' in the tree."),
                    m_propContainer);
                basisRef->setWordWrap(true);
                form->addRow(basisRef);
            }

            group(tr("Motion (warp mesh)"));
            addDouble("zoom", tr("Zoom"), p->preset.zoom, 0.01, 10.0, 0.001, setD(&PS::zoom));
            addDouble("zoomExponent", tr("Zoom exponent"), p->preset.zoomExponent, 0.01, 10.0, 0.01, setD(&PS::zoomExponent));
            addDouble("rot", tr("Rotation"), p->preset.rot, -2.0, 2.0, 0.001, setD(&PS::rot));
            addDouble("warp", tr("Warp"), p->preset.warp, 0.0, 10.0, 0.01, setD(&PS::warp));
            addDouble("warpAnimSpeed", tr("Warp anim speed"), p->preset.warpAnimSpeed, 0.01, 10.0, 0.01, setD(&PS::warpAnimSpeed));
            addDouble("warpScale", tr("Warp scale"), p->preset.warpScale, 0.01, 10.0, 0.01, setD(&PS::warpScale));
            addDouble("cx", tr("Centre X (cx)"), p->preset.cx, 0.0, 1.0, 0.001, setD(&PS::cx));
            addDouble("cy", tr("Centre Y (cy)"), p->preset.cy, 0.0, 1.0, 0.001, setD(&PS::cy));
            addDouble("dx", tr("Drift X (dx)"), p->preset.dx, -1.0, 1.0, 0.001, setD(&PS::dx));
            addDouble("dy", tr("Drift Y (dy)"), p->preset.dy, -1.0, 1.0, 0.001, setD(&PS::dy));
            addDouble("sx", tr("Stretch X (sx)"), p->preset.sx, 0.01, 10.0, 0.001, setD(&PS::sx));
            addDouble("sy", tr("Stretch Y (sy)"), p->preset.sy, 0.01, 10.0, 0.001, setD(&PS::sy));

            group(tr("Borders"));
            addDouble("obSize", tr("Outer size"), p->preset.obSize, 0.0, 0.5, 0.001, setD(&PS::obSize));
            addDouble("obR", tr("Outer R"), p->preset.obR, 0.0, 1.0, 0.01, setD(&PS::obR));
            addDouble("obG", tr("Outer G"), p->preset.obG, 0.0, 1.0, 0.01, setD(&PS::obG));
            addDouble("obB", tr("Outer B"), p->preset.obB, 0.0, 1.0, 0.01, setD(&PS::obB));
            addDouble("obA", tr("Outer A"), p->preset.obA, 0.0, 1.0, 0.01, setD(&PS::obA));
            addDouble("ibSize", tr("Inner size"), p->preset.ibSize, 0.0, 0.5, 0.001, setD(&PS::ibSize));
            addDouble("ibR", tr("Inner R"), p->preset.ibR, 0.0, 1.0, 0.01, setD(&PS::ibR));
            addDouble("ibG", tr("Inner G"), p->preset.ibG, 0.0, 1.0, 0.01, setD(&PS::ibG));
            addDouble("ibB", tr("Inner B"), p->preset.ibB, 0.0, 1.0, 0.01, setD(&PS::ibB));
            addDouble("ibA", tr("Inner A"), p->preset.ibA, 0.0, 1.0, 0.01, setD(&PS::ibA));

            group(tr("Motion Vectors"));
            addDouble("mvX", tr("Grid X (mv_x)"), p->preset.mvX, 0.0, 64.0, 0.1, setD(&PS::mvX));
            addDouble("mvY", tr("Grid Y (mv_y)"), p->preset.mvY, 0.0, 48.0, 0.1, setD(&PS::mvY));
            addDouble("mvDX", tr("Offset X (mv_dx)"), p->preset.mvDX, -1.0, 1.0, 0.001, setD(&PS::mvDX));
            addDouble("mvDY", tr("Offset Y (mv_dy)"), p->preset.mvDY, -1.0, 1.0, 0.001, setD(&PS::mvDY));
            addDouble("mvL", tr("Length (mv_l)"), p->preset.mvL, 0.0, 10.0, 0.01, setD(&PS::mvL));
            addDouble("mvR", tr("Red (mv_r)"), p->preset.mvR, 0.0, 1.0, 0.01, setD(&PS::mvR));
            addDouble("mvG", tr("Green (mv_g)"), p->preset.mvG, 0.0, 1.0, 0.01, setD(&PS::mvG));
            addDouble("mvB", tr("Blue (mv_b)"), p->preset.mvB, 0.0, 1.0, 0.01, setD(&PS::mvB));
            addDouble("mvA", tr("Alpha (mv_a)"), p->preset.mvA, 0.0, 1.0, 0.01, setD(&PS::mvA));

            group(tr("Blur Pyramid"));
            addDouble("blur1Min", tr("Blur1 Min"), p->preset.blur1Min, 0.0, 1.0, 0.01, setD(&PS::blur1Min));
            addDouble("blur1Max", tr("Blur1 Max"), p->preset.blur1Max, 0.0, 1.0, 0.01, setD(&PS::blur1Max));
            addDouble("blur2Min", tr("Blur2 Min"), p->preset.blur2Min, 0.0, 1.0, 0.01, setD(&PS::blur2Min));
            addDouble("blur2Max", tr("Blur2 Max"), p->preset.blur2Max, 0.0, 1.0, 0.01, setD(&PS::blur2Max));
            addDouble("blur3Min", tr("Blur3 Min"), p->preset.blur3Min, 0.0, 1.0, 0.01, setD(&PS::blur3Min));
            addDouble("blur3Max", tr("Blur3 Max"), p->preset.blur3Max, 0.0, 1.0, 0.01, setD(&PS::blur3Max));
            addDouble("blur1EdgeDarken", tr("Blur1 Edge-Darken"), p->preset.blur1EdgeDarken, 0.0, 1.0, 0.01, setD(&PS::blur1EdgeDarken));
        }
    }
    else if (auto* p = std::get_if<TextParams>(&params))
    {
        auto* edit = new QPlainTextEdit(m_propContainer);
        edit->setPlainText(QString::fromStdString(p->text));
        edit->setPlaceholderText(tr("Words separated by ;"));
        edit->setLineWrapMode(QPlainTextEdit::WidgetWidth);
        edit->setMinimumHeight(60);
        edit->setMaximumHeight(120);
        connect(edit, &QPlainTextEdit::textChanged, this, [this, path, edit]() {
            const std::string text = edit->toPlainText().toStdString();
            mutate(path, [&](ChainNode& n) {
                std::get<TextParams>(n.params).text = text;
            });
        });
        form->addRow(tr("Text (';' separates)"), edit);
        edit->setToolTip(
            tr("Words separated by ';'. Tags of the playing track: {title} {artist} {album} "
               "{year} {genre} {track} {file}. Square brackets make a part optional — it "
               "disappears when a tag inside is empty, e.g. [{artist} – ]{title}[ ({year})]."));
        {
            // Tags of the running title (S86): the menu inserts the placeholder at
            // the text cursor — the text stays a template, the values are filled in
            // when drawing (TextTags.hpp).
            auto* tagButton = new QToolButton(m_propContainer);
            tagButton->setObjectName(QStringLiteral("textInsertTag"));
            tagButton->setText(tr("Insert tag"));
            tagButton->setPopupMode(QToolButton::InstantPopup);
            tagButton->setToolTip(tr("Inserts a tag of the playing track at the cursor."));
            auto* menu = new QMenu(tagButton);
            const auto entry = [menu, edit](const QString& title, const QString& text) {
                QAction* a = menu->addAction(title);
                a->setData(text);
                QObject::connect(a, &QAction::triggered, edit,
                                 [edit, text]() { edit->insertPlainText(text); });
            };
            for (const std::string_view name : lumi::multieffect::texttags::kNames)
            {
                const QString n = QString::fromUtf8(name.data(), static_cast<int>(name.size()));
                entry(QStringLiteral("{%1}").arg(n), QStringLiteral("{%1}").arg(n));
            }
            menu->addSeparator();
            entry(tr("Artist – Title"), QStringLiteral("[{artist} – ]{title}"));
            entry(tr("Artist – Title (Year)"),
                    QStringLiteral("[{artist} – ]{title}[ ({year})]"));
            entry(tr("Title; Artist; Album (one after another)"),
                    QStringLiteral("{title};{artist};{album}"));
            tagButton->setMenu(menu);
            form->addRow(QString(), tagButton);
        }
        addFontFace("fontFace", tr("Font"), p->fontFace,
                    [](ChainNode& n, std::string v) { std::get<TextParams>(n.params).fontFace = std::move(v); });
        addInt("fontHeight", tr("Height (px)"), std::abs(p->fontHeight), 4, 400,
               [](ChainNode& n, int v) { std::get<TextParams>(n.params).fontHeight = -v; });
        addInt("fontWeight", tr("Weight"), p->fontWeight, 100, 900,
               [](ChainNode& n, int v) { std::get<TextParams>(n.params).fontWeight = v; });
        {
            // Check box Bold (S86): the renderer only knows normal and bold
            // (from weight 600) — the check box sets 700 or 400 and stays
            // in step with the number field.
            auto* bold = new QCheckBox(m_propContainer);
            bold->setObjectName(QStringLiteral("fontBold"));
            bold->setChecked(p->fontWeight >= 600);
            auto* weight = m_propContainer->findChild<QSpinBox*>(QStringLiteral("fontWeight"));
            connect(bold, &QCheckBox::toggled, this, [this, path, weight](bool on) {
                const int w = on ? 700 : 400;
                mutate(path, [w](ChainNode& n) { std::get<TextParams>(n.params).fontWeight = w; });
                if (weight != nullptr)
                {
                    const QSignalBlocker rest(weight);
                    weight->setValue(w);
                }
            });
            if (weight != nullptr)
                connect(weight, QOverload<int>::of(&QSpinBox::valueChanged), bold,
                        [bold](int v) {
                            const QSignalBlocker rest(bold);
                            bold->setChecked(v >= 600);
                        });
            form->addRow(tr("Bold"), bold);
            bold->setToolTip(tr("Bold: sets Weight to 700 (off: 400). The renderer draws "
                                "bold from Weight 600 upwards."));
        }
        addBool("italic", tr("Italic"), p->italic,
                [](ChainNode& n, bool v) { std::get<TextParams>(n.params).italic = v; });
        addBool("underline", tr("Underline"), p->underline,
                [](ChainNode& n, bool v) { std::get<TextParams>(n.params).underline = v; });
        addColor("color", tr("Color"), p->color,
                 [](ChainNode& n, uint32_t v) { std::get<TextParams>(n.params).color = v; });
        addEnum("blend", tr("Blend"), std::clamp(p->blend, 0, 2),
                {tr("Replace"), tr("Additive"), tr("50/50")},
                [](ChainNode& n, int v) { std::get<TextParams>(n.params).blend = v; });
        addBool("onBeat", tr("On beat"), p->onBeat,
                [](ChainNode& n, bool v) { std::get<TextParams>(n.params).onBeat = v; });
        addInt("onBeatSpeed", tr("Beat hold (frames)"), p->onBeatSpeed, 1, 600,
               [](ChainNode& n, int v) { std::get<TextParams>(n.params).onBeatSpeed = v; });
        addInt("normSpeed", tr("Word time (frames)"), p->normSpeed, 1, 600,
               [](ChainNode& n, int v) { std::get<TextParams>(n.params).normSpeed = v; });
        addBool("insertBlank", tr("Insert blank"), p->insertBlank,
                [](ChainNode& n, bool v) { std::get<TextParams>(n.params).insertBlank = v; });
        addBool("randomPos", tr("Random position"), p->randomPos,
                [](ChainNode& n, bool v) { std::get<TextParams>(n.params).randomPos = v; });
        addBool("randomWord", tr("Random word"), p->randomWord,
                [](ChainNode& n, bool v) { std::get<TextParams>(n.params).randomWord = v; });
        addEnum("hAlign", tr("H-Align"), std::clamp(p->hAlign, 0, 2),
                {tr("Left"), tr("Center"), tr("Right")},
                [](ChainNode& n, int v) { std::get<TextParams>(n.params).hAlign = v; });
        addEnum("vAlign", tr("V-Align"), std::clamp(p->vAlign, 0, 2),
                {tr("Top"), tr("Center"), tr("Bottom")},
                [](ChainNode& n, int v) { std::get<TextParams>(n.params).vAlign = v; });
        addInt("xShift", tr("X-Shift (%)"), p->xShift, -100, 100,
               [](ChainNode& n, int v) { std::get<TextParams>(n.params).xShift = v; });
        addInt("yShift", tr("Y-Shift (%)"), p->yShift, -100, 100,
               [](ChainNode& n, int v) { std::get<TextParams>(n.params).yShift = v; });
        addBool("outline", tr("Outline"), p->outline,
                [](ChainNode& n, bool v) { std::get<TextParams>(n.params).outline = v; });
        addColor("outlineColor", tr("Outline color"), p->outlineColor,
                 [](ChainNode& n, uint32_t v) { std::get<TextParams>(n.params).outlineColor = v; });
        addInt("outlineSize", tr("Outline size"), p->outlineSize, 1, 32,
               [](ChainNode& n, int v) { std::get<TextParams>(n.params).outlineSize = v; });
        addBool("shadow", tr("Shadow"), p->shadow,
                [](ChainNode& n, bool v) { std::get<TextParams>(n.params).shadow = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<TextParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<TextParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<TextParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<LyricsParams>(&params))
    {
        // Lyrics (S86): the text comes from the running title — this shows what was found. The row keeps up
        // with it (title change, an online find arrives later): until the finding by Patrik in S86 it stayed at
        // the state of when the page was opened and reported "not found" next to running text.
        // S87 (Patrik's request, S86): the details as a table instead of one long row, and the status of a
        // running online fetch ("…downloading…").
        {
            namespace ly = lumi::multieffect::lyrics;
            auto* table = new QWidget(m_propContainer);
            table->setObjectName(QStringLiteral("lyricsTable"));
            auto* gl = new QGridLayout(table);
            gl->setContentsMargins(0, 0, 0, 0);
            gl->setHorizontalSpacing(8);
            gl->setVerticalSpacing(2);
            gl->setColumnStretch(1, 1);
            int series = 0;
            const auto value = [table, gl, &series](const QString& title, const char* name) {
                auto* headerRow = new QLabel(title, table);
                headerRow->setEnabled(false);  // muted like a column header
                auto* w = new QLabel(table);
                w->setObjectName(QLatin1String(name));
                w->setWordWrap(true);
                w->setTextInteractionFlags(Qt::TextSelectableByMouse);
                gl->addWidget(headerRow, series, 0, Qt::AlignTop);
                gl->addWidget(w, series, 1);
                ++series;
                return w;
            };
            auto* status = value(tr("Status"), "lyricsStatus");
            auto* source = value(tr("Source"), "lyricsSource");
            auto* bar = value(tr("Timing"), "lyricsTiming");
            auto* rows = value(tr("Lines"), "lyricsLines");
            auto* origin = value(tr("Origin"), "lyricsOrigin");
            auto* file = value(tr("File"), "lyricsFile");
            source->setToolTip(
                tr("Search order: embedded synced lyrics, <song>.lrc next to the song, "
                   "<artist> - <title>.lrc in the user folder, embedded unsynced lyrics, "
                   "<song>.txt next to the song, .txt in the user folder."));
            origin->setToolTip(
                tr("Where fetched lyrics came from — written into the file as [source:…]."));
            // Open the folder of the file read (Patrik's request, S86) — only for
            // a separate file, not for embedded text
            // S88 (Patrik's request): the buttons are in two rows below the
            // table — at the top what replaces the text (Alternatives…, Wrong lyrics),
            // at the bottom what concerns the file (Lyrics file…, Open folder)
            auto* buttonRow = new QWidget(table);
            auto* kl = new QGridLayout(buttonRow);
            kl->setContentsMargins(0, 2, 0, 0);
            kl->setHorizontalSpacing(6);
            kl->setVerticalSpacing(2);
            kl->setColumnStretch(2, 1);
            auto* folder = new QToolButton(buttonRow);
            folder->setObjectName(QStringLiteral("lyricsOpenFolder"));
            folder->setText(tr("Open folder"));
            folder->setToolTip(tr("Opens the folder of the lyrics file that is being shown."));
            connect(folder, &QToolButton::clicked, table, []() {
                const QString filePath =
                    QString::fromStdString(MultiEffectVisualizer::lyricsFile());
                if (!filePath.isEmpty())
                    QDesktopServices::openUrl(
                        QUrl::fromLocalFile(QFileInfo(filePath).absolutePath()));
            });
            // S87 (Patrik's request): search for another version, or discard the
            // text shown as wrong (delete + block)
            auto* other = new QToolButton(buttonRow);
            other->setObjectName(QStringLiteral("lyricsAlternatives"));
            other->setText(tr("Alternatives…"));
            other->setToolTip(
                tr("Search lrclib.net for other versions of the lyrics — with your own search "
                   "terms if the tags do not fit. The version shown now is replaced, not "
                   "blocked."));
            auto* wrongButton = new QToolButton(buttonRow);
            wrongButton->setObjectName(QStringLiteral("lyricsWrong"));
            wrongButton->setText(tr("Wrong lyrics"));
            wrongButton->setToolTip(
                tr("Discards the lyrics shown: deletes the fetched file and blocks this entry, "
                   "so it is not fetched again. Only for lyrics fetched online. The block list "
                   "is in Settings → Audio."));
            // S88 (Patrik's decision: copy): assign an existing file
            auto* assignButton = new QToolButton(buttonRow);
            assignButton->setObjectName(QStringLiteral("lyricsAssignFile"));
            assignButton->setText(tr("Lyrics file…"));
            assignButton->setToolTip(
                tr("Assign a .lrc or .txt file to the playing track. The file is copied to the "
                   "user folder under the name of the track and replaces a file of that name "
                   "there; the original stays where it is."));
            connect(assignButton, &QToolButton::clicked, table, [this]() {
                const TrackInfo title = lumi::audio::runningTitle();
                if (title.filePath.isEmpty()) return;
                const QString filePath = QFileDialog::getOpenFileName(
                    this, tr("Lyrics file for %1").arg(title.title),
                    QFileInfo(title.filePath).absolutePath(),
                    tr("Lyrics (*.lrc *.txt);;All files (*)"));
                if (filePath.isEmpty()) return;
                const auto z = lumi::audio::assignLyrics(title, filePath);
                if (!z.ok)
                {
                    QMessageBox::warning(
                        this, tr("Lyrics file"),
                        tr("No lyrics could be taken from %1 (empty or unreadable, the track has "
                           "no title, or the user folder is not writable).")
                            .arg(QDir::toNativeSeparators(filePath)));
                    return;
                }
                // the same title is still running: show what the search returns now
                if (lumi::audio::runningTitle().filePath == title.filePath)
                {
                    MultiEffectVisualizer::setLyrics(z.valid);
                    MultiEffectVisualizer::setLyricsFetch(lumi::audio::LyricsFetch::Idle);
                }
                if (z.covered)
                    QMessageBox::information(
                        this, tr("Lyrics file"),
                        tr("The file was copied to %1, but another source has priority and is "
                           "shown: %2.")
                            .arg(QDir::toNativeSeparators(z.target),
                                 lumi::audio::shownLyricsSource(z.valid.source)));
            });
            // buttons of equal width per column: the two rows are flush
            for (QToolButton* k : {other, wrongButton, assignButton, folder})
                k->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            kl->addWidget(other, 0, 0);
            kl->addWidget(wrongButton, 0, 1);
            kl->addWidget(assignButton, 1, 0);
            kl->addWidget(folder, 1, 1);
            gl->addWidget(buttonRow, series, 0, 1, 2);
            ++series;
            // S88 (Patrik's decision a): offset only for the running title —
            // stored in offsets.json in the user folder, not on the node. A form row
            // of its own below the table (Patrik's request: label at the far left
            // like the others, not wrapped in the table column).
            auto* titleOffset = new QSpinBox(m_propContainer);
            titleOffset->setObjectName(QStringLiteral("lyricsTrackOffset"));
            titleOffset->setRange(-60000, 60000);
            titleOffset->setSingleStep(50);
            titleOffset->setSuffix(tr(" ms"));
            titleOffset->setToolTip(
                tr("Timing offset for the playing track only: positive = the lyrics appear "
                   "earlier, negative = later. It is remembered per track and adds to "
                   "\"Timing offset (ms)\" below and to an [offset:] line in the lyrics file."));
            connect(titleOffset, QOverload<int>::of(&QSpinBox::valueChanged), titleOffset,
                    [](int ms) {
                        const TrackInfo title = lumi::audio::runningTitle();
                        if (title.filePath.isEmpty()) return;
                        MultiEffectVisualizer::setLyricsTitleOffset(ms);
                        lumi::audio::setLyricsTitleOffset(title, ms);
                    });
            const auto openAlternatives = [this]() {
                const TrackInfo title = lumi::audio::runningTitle();
                if (title.filePath.isEmpty()) return;
                const auto a = MultiEffectVisualizer::lyricsSpec();
                // not modal: the player stays operable, the bar in the
                // dialog runs along with the title
                auto* dlg = new LyricsAlternativesDialog(
                    title, lumi::audio::lrclibId(a.origin), this);
                dlg->setAttribute(Qt::WA_DeleteOnClose);
                dlg->show();
            };
            connect(other, &QToolButton::clicked, table, openAlternatives);
            connect(wrongButton, &QToolButton::clicked, table, [this, openAlternatives]() {
                const TrackInfo title = lumi::audio::runningTitle();
                const auto a = MultiEffectVisualizer::lyricsSpec();
                if (title.filePath.isEmpty() || a.origin.empty()) return;
                if (QMessageBox::question(
                        this, tr("Wrong lyrics"),
                        tr("Discard these lyrics and block this entry?\n\nThe fetched file is "
                           "deleted. You can lift the block in Settings → Audio.")) !=
                    QMessageBox::Yes)
                    return;
                if (!lumi::audio::discardLyrics(title, a.origin, a.file)) return;
                MultiEffectVisualizer::setLyrics({});
                MultiEffectVisualizer::setLyricsFetch(lumi::audio::LyricsFetch::Idle);
                openAlternatives();
            });
            const auto showState = [status, source, bar, rows, origin, file, folder, other,
                                wrongButton, titleOffset, assignButton]() {
                const auto a = MultiEffectVisualizer::lyricsSpec();
                other->setEnabled(!lumi::audio::runningTitle().filePath.isEmpty());
                assignButton->setEnabled(!lumi::audio::runningTitle().filePath.isEmpty());
                // the value belongs to the title: update it on a song change (and when
                // Lyrics Sync adjusts it) — not while someone is typing
                titleOffset->setEnabled(!lumi::audio::runningTitle().filePath.isEmpty());
                const int offset = static_cast<int>(MultiEffectVisualizer::lyricsTitleOffsetMs());
                if (!titleOffset->hasFocus() && titleOffset->value() != offset)
                {
                    const QSignalBlocker rest(titleOffset);
                    titleOffset->setValue(offset);
                }
                wrongButton->setEnabled(a.present && lumi::audio::lrclibId(a.origin) > 0);
                const QString tick = QStringLiteral("—");
                const auto apply = [](QLabel* l, const QString& t) {
                    if (l->text() != t) l->setText(t);
                };
                QString st;
                if (a.present)
                    st = tr("Lyrics loaded");
                else if (a.fetch == ly::Fetch::Loading)
                    st = tr("…downloading…");
                else if (a.fetch == ly::Fetch::Waiting)
                    st = tr("…downloading… (service busy, trying again)");
                else if (a.fetch == ly::Fetch::NotFound)
                    st = tr("No lyrics found — not online either.");
                else if (a.fetch == ly::Fetch::Failed)
                    st = tr("No lyrics found — the online search failed.");
                else
                    st = tr("No lyrics found for the playing track.");
                apply(status, st);
                apply(source, a.present ? lumi::audio::shownLyricsSource(a.source) : tick);
                apply(bar, !a.present ? tick : a.synced ? tr("synced") : tr("not synced"));
                apply(rows, a.present ? QString::number(a.rows) : tick);
                apply(origin, a.origin.empty() ? tick : QString::fromStdString(a.origin));
                const QString filePath = QString::fromStdString(a.file);
                apply(file, filePath.isEmpty() ? tick : QFileInfo(filePath).fileName());
                if (file->toolTip() != filePath) file->setToolTip(filePath);
                folder->setEnabled(!filePath.isEmpty());
            };
            showState();
            auto* clock = new QTimer(table);
            clock->setInterval(500);
            connect(clock, &QTimer::timeout, table, showState);
            clock->start();
            form->addRow(tr("Lyrics"), table);
            form->addRow(tr("Offset for this track"), titleOffset);
        }
        addFontFace("fontFace", tr("Font"), p->fontFace,
                    [](ChainNode& n, std::string v) { std::get<LyricsParams>(n.params).fontFace = std::move(v); });
        addInt("fontHeight", tr("Height (px)"), std::abs(p->fontHeight), 4, 400,
               [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).fontHeight = -v; });
        addInt("fontWeight", tr("Weight"), p->fontWeight, 100, 900,
               [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).fontWeight = v; });
        addBool("italic", tr("Italic"), p->italic,
                [](ChainNode& n, bool v) { std::get<LyricsParams>(n.params).italic = v; });
        addColor("color", tr("Color (voice 1)"), p->color,
                 [](ChainNode& n, uint32_t v) { std::get<LyricsParams>(n.params).color = v; });
        addColor("color2", tr("Color voice 2"), p->color2,
                 [](ChainNode& n, uint32_t v) { std::get<LyricsParams>(n.params).color2 = v; });
        addColor("colorBoth", tr("Color both voices"), p->colorBoth,
                 [](ChainNode& n, uint32_t v) { std::get<LyricsParams>(n.params).colorBoth = v; });
        addColor("colorNext", tr("Color upcoming"), p->colorNext,
                 [](ChainNode& n, uint32_t v) { std::get<LyricsParams>(n.params).colorNext = v; });
        addInt("previewLines", tr("Preview lines"), p->previewLines, 0, 4,
               [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).previewLines = v; });
        // S90 (LB1b, decision L4): style the preview lines separately —
        // everything relative to the running line
        addInt("previewScale", tr("Preview size (%)"), p->previewScale, 10, 400,
               [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).previewScale = v; });
        addInt("previewWeight", tr("Preview weight (0 = as line)"), p->previewWeight, 0, 900,
               [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).previewWeight = v; });
        addInt("previewXShift", tr("Preview X shift (%)"), p->previewXShift, -100, 100,
               [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).previewXShift = v; });
        addInt("previewYShift", tr("Preview Y shift (%)"), p->previewYShift, -100, 100,
               [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).previewYShift = v; });
        addInt("lineSpacing", tr("Line spacing (%)"), p->lineSpacing, 50, 400,
               [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).lineSpacing = v; });
        // S90 (LB2): highlight the running word — only for text with word times
        addInt("wordScale", tr("Word scale (%)"), p->wordScale, 50, 400,
               [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).wordScale = v; });
        addBool("useWordColor", tr("Own word color"), p->useWordColor,
                [](ChainNode& n, bool v) { std::get<LyricsParams>(n.params).useWordColor = v; });
        addColor("colorWord", tr("Word color"), p->colorWord,
                 [](ChainNode& n, uint32_t v) { std::get<LyricsParams>(n.params).colorWord = v; });
        addEnum("wordLayout", tr("Word layout"), std::clamp(p->wordLayout, 0, 1),
                {tr("Reflow"), tr("Overlay")},
                [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).wordLayout = v; });
        addInt("wordFlowMs", tr("Word flow (ms)"), p->wordFlowMs, 0, 2000,
               [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).wordFlowMs = v; });
        addInt("wordSpacing", tr("Word spacing (%)"), p->wordSpacing, 50, 400,
               [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).wordSpacing = v; });
        addEnum("hAlign", tr("Horizontal"), std::clamp(p->hAlign, 0, 2),
                {tr("Left"), tr("Center"), tr("Right")},
                [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).hAlign = v; });
        addEnum("vAlign", tr("Vertical"), std::clamp(p->vAlign, 0, 2),
                {tr("Top"), tr("Center"), tr("Bottom")},
                [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).vAlign = v; });
        addInt("xShift", tr("X shift (%)"), p->xShift, -100, 100,
               [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).xShift = v; });
        addInt("yShift", tr("Y shift (%)"), p->yShift, -100, 100,
               [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).yShift = v; });
        addBool("outline", tr("Outline"), p->outline,
                [](ChainNode& n, bool v) { std::get<LyricsParams>(n.params).outline = v; });
        addColor("outlineColor", tr("Outline color"), p->outlineColor,
                 [](ChainNode& n, uint32_t v) { std::get<LyricsParams>(n.params).outlineColor = v; });
        addInt("outlineSize", tr("Outline size"), p->outlineSize, 1, 32,
               [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).outlineSize = v; });
        // S88 (K6): the same blend modes as the karaoke layer; from Subtract on
        // only the fill is blended, the outline stays normal
        addEnum("blend", tr("Blend"), std::clamp(p->blend, 0, 8),
                {tr("Replace"), tr("Additive"), tr("50/50"), tr("Subtract"), tr("Invert"),
                 tr("XOR"), tr("Multiply"), tr("Maximum"), tr("Minimum")},
                [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).blend = v; });
        addInt("blendStrength", tr("Blend strength (%)"), p->blendStrength, 0, 100,
               [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).blendStrength = v; });
        addInt("offsetMs", tr("Timing offset (ms)"), p->offsetMs, -10000, 10000,
               [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).offsetMs = v; });
        addInt("beatsPerLine", tr("Unsynced: beats per line"), p->beatsPerLine, 0, 64,
               [](ChainNode& n, int v) { std::get<LyricsParams>(n.params).beatsPerLine = v; });
        addBool("showSyncMark", tr("Mark unsynced lyrics"), p->showSyncMark,
                [](ChainNode& n, bool v) { std::get<LyricsParams>(n.params).showSyncMark = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<LyricsParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<LyricsParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<LyricsParams>(n.params).beatCode = std::move(v); });
        // S89 (task from Patrik): once per line change — the place for position,
        // size and colors that do not follow from Frame for the script
        addScript("lineCode", tr("Line"), p->lineCode, [](ChainNode& n, std::string v) { std::get<LyricsParams>(n.params).lineCode = std::move(v); });
        // S90 (LB3): once per word change — only for text with word times
        addScript("wordCode", tr("Word"), p->wordCode, [](ChainNode& n, std::string v) { std::get<LyricsParams>(n.params).wordCode = std::move(v); });
    }
    else if (auto* p = std::get_if<LyricsTrailParams>(&params))
    {
        // Lyrics Trail (S87): draws the line that has just ended once more —
        // what comes after it in the chain makes it disappear.
        {
            auto* hint = new QLabel(
                tr("Draws the lyrics line that just ended once more, at this place in the "
                   "chain. Put a Fadeout, Blur or Movement after it (in a list that keeps its "
                   "picture) to let the line fade or drift away. Font and position come from "
                   "the Lyrics node. Synced lyrics only."),
                m_propContainer);
            hint->setWordWrap(true);
            form->addRow(hint);
        }
        addText("source", tr("Lyrics node"), p->source,
                [](ChainNode& n, std::string v) { std::get<LyricsTrailParams>(n.params).source = std::move(v); });
        addInt("holdMs", tr("Hold (ms)"), p->holdMs, 0, 5000,
               [](ChainNode& n, int v) { std::get<LyricsTrailParams>(n.params).holdMs = v; });
        addInt("xShift", tr("X shift (%)"), p->xShift, -100, 100,
               [](ChainNode& n, int v) { std::get<LyricsTrailParams>(n.params).xShift = v; });
        addInt("yShift", tr("Y shift (%)"), p->yShift, -100, 100,
               [](ChainNode& n, int v) { std::get<LyricsTrailParams>(n.params).yShift = v; });
        addBool("useOwnColor", tr("Own color"), p->useOwnColor,
                [](ChainNode& n, bool v) { std::get<LyricsTrailParams>(n.params).useOwnColor = v; });
        addColor("color", tr("Color"), p->color,
                 [](ChainNode& n, uint32_t v) { std::get<LyricsTrailParams>(n.params).color = v; });
        addEnum("blend", tr("Blend"), std::clamp(p->blend, 0, 8),
                {tr("Replace"), tr("Additive"), tr("50/50"), tr("Subtract"), tr("Invert"),
                 tr("XOR"), tr("Multiply"), tr("Maximum"), tr("Minimum")},
                [](ChainNode& n, int v) { std::get<LyricsTrailParams>(n.params).blend = v; });
        addInt("blendStrength", tr("Blend strength (%)"), p->blendStrength, 0, 100,
               [](ChainNode& n, int v) { std::get<LyricsTrailParams>(n.params).blendStrength = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<LyricsTrailParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<LyricsTrailParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<LyricsTrailParams>(n.params).beatCode = std::move(v); });
        // S91 (decision T2 a): once per departed line — `line` is the line the trail draws
        addScript("lineCode", tr("Line"), p->lineCode, [](ChainNode& n, std::string v) { std::get<LyricsTrailParams>(n.params).lineCode = std::move(v); });
    }
    else if (auto* p = std::get_if<ShapeParams>(&params))
    {
        // Shape (S121, Shape_Konzept §10): draws the contours of a
        // `.lvcontour` from their Fourier series. The drawing is only read here
        // to show the list of contours.
        lumi::shape::Drawing drawing;
        const QString soundRef = QString::fromStdString(p->shape);
        const bool found = lumi::shape::getDrawing(soundRef, drawing);
        {
            auto* row = new QWidget(m_propContainer);
            auto* hl = new QHBoxLayout(row);
            hl->setContentsMargins(0, 0, 0, 0);
            hl->setSpacing(4);
            auto* combo = new QComboBox(row);
            combo->setObjectName(QStringLiteral("shapeChoice"));
            for (const lumi::shape::Drawing& z : lumi::shape::drawings())
                combo->addItem(trTable(z.title), z.name);
            for (const lumi::shape::Drawing& z : lumi::shape::ownDrawings())
                combo->addItem(tr("%1 (own)").arg(z.title), z.name);
            int slot = combo->findData(soundRef);
            if (slot < 0)
            {
                // a file in an arbitrary place — or one that no longer exists
                combo->addItem(found ? QFileInfo(soundRef).fileName()
                                        : tr("%1 (not found)").arg(soundRef),
                               soundRef);
                slot = combo->count() - 1;
            }
            combo->setCurrentIndex(slot);
            const auto apply = [this, path](const QString& fresh) {
                const std::string v = fresh.toStdString();
                // a different drawing has different contours: the selection falls back to "all"
                mutate(path, [&](ChainNode& n) {
                    std::get<ShapeParams>(n.params).shape = v;
                    std::get<ShapeParams>(n.params).contour = 0;
                });
                QMetaObject::invokeMethod(
                    this, [this, path] { buildPropertyEditor(path); }, Qt::QueuedConnection);
            };
            connect(combo, QOverload<int>::of(&QComboBox::activated), this,
                    [combo, apply](int index) { apply(combo->itemData(index).toString()); });
            hl->addWidget(combo, 1);
            auto* browse = new QPushButton(tr("Browse..."), row);
            browse->setObjectName(QStringLiteral("shapeBrowse"));
            browse->setToolTip(tr("Open a shape file (.lvcontour) from anywhere. The node keeps "
                                  "the path, the file stays where it is."));
            connect(browse, &QPushButton::clicked, this, [this, apply]() {
                QSettings settings;
                const QString key = QStringLiteral("effectPalette/shapeDir");
                const QString file = QFileDialog::getOpenFileName(
                    this, tr("Open shape"), settings.value(key).toString(),
                    tr("LumiViz shapes (*.lvcontour)"));
                if (file.isEmpty()) return;
                settings.setValue(key, QFileInfo(file).absolutePath());
                apply(file);
            });
            hl->addWidget(browse);
            addRow("shape", tr("Shape"), row);
        }
        if (!found)
        {
            auto* hint = new QLabel(tr("The shape was not found. Nothing is drawn."), m_propContainer);
            hint->setObjectName(QStringLiteral("shapeMissing"));
            hint->setWordWrap(true);
            form->addRow(hint);
        }
        {
            auto* combo = new QComboBox(m_propContainer);
            combo->addItem(tr("All ticked"), 0);
            for (const lumi::shape::Contour& k : drawing.contours)
                combo->addItem(k.name.isEmpty() ? tr("Contour %1").arg(k.id) : k.name, k.id);
            int slot = combo->findData(p->contour);
            if (slot < 0)
            {
                combo->addItem(tr("Contour %1 (missing)").arg(p->contour), p->contour);
                slot = combo->count() - 1;
            }
            combo->setCurrentIndex(slot);
            connect(combo, QOverload<int>::of(&QComboBox::activated), this, [this, path, combo](int index) {
                const int id = combo->itemData(index).toInt();
                mutate(path, [&](ChainNode& n) { std::get<ShapeParams>(n.params).contour = id; });
            });
            addRow("contour", tr("Contour"), combo);
        }
        addDouble("harmonics", tr("Harmonics"), p->harmonics, 1.0, 512.0, 1.0,
                  [](ChainNode& n, double v) { std::get<ShapeParams>(n.params).harmonics = static_cast<float>(v); });
        addInt("points", tr("Points"), p->points, 16, 4096,
               [](ChainNode& n, int v) { std::get<ShapeParams>(n.params).points = v; });
        addDouble("lineWidth", tr("Line width"), p->lineWidth, 1.0, 20.0, 0.5,
                  [](ChainNode& n, double v) { std::get<ShapeParams>(n.params).lineWidth = static_cast<float>(v); });
        addDouble("xShift", tr("X shift (%)"), p->xShift, -100.0, 100.0, 1.0,
                  [](ChainNode& n, double v) { std::get<ShapeParams>(n.params).xShift = static_cast<float>(v); });
        addDouble("yShift", tr("Y shift (%)"), p->yShift, -100.0, 100.0, 1.0,
                  [](ChainNode& n, double v) { std::get<ShapeParams>(n.params).yShift = static_cast<float>(v); });
        addDouble("size", tr("Size (%)"), p->size, 1.0, 400.0, 1.0,
                  [](ChainNode& n, double v) { std::get<ShapeParams>(n.params).size = static_cast<float>(v); });
        addDouble("rotation", tr("Rotation (°)"), p->rotation, 0.0, 360.0, 1.0,
                  [](ChainNode& n, double v) { std::get<ShapeParams>(n.params).rotation = static_cast<float>(v); });
        addBool("useOwnColor", tr("Use own color"), p->useOwnColor,
                [](ChainNode& n, bool v) { std::get<ShapeParams>(n.params).useOwnColor = v; });
        addColor("color", tr("Color"), p->color,
                 [](ChainNode& n, uint32_t v) { std::get<ShapeParams>(n.params).color = v; });
        addEnum("lineBlend", tr("Line blend"), std::clamp(p->lineBlend, 0, 9),
                trTable(QStringList{"Replace", "Additive", "Maximum", "50/50", "Sub (fb-c)",
                 "Sub (c-fb)", "Multiply", "Adjustable", "XOR (~Add)", "Minimum"}),
                [](ChainNode& n, int v) { std::get<ShapeParams>(n.params).lineBlend = v; });
        addBool("showCircles", tr("Show circles"), p->showCircles,
                [](ChainNode& n, bool v) { std::get<ShapeParams>(n.params).showCircles = v; });
        addDouble("speed", tr("Speed (rounds/s)"), p->speed, 0.0, 4.0, 0.05,
                  [](ChainNode& n, double v) { std::get<ShapeParams>(n.params).speed = static_cast<float>(v); });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<ShapeParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<ShapeParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<ShapeParams>(n.params).beatCode = std::move(v); });
        addScript("pointCode", tr("Point"), p->pointCode, [](ChainNode& n, std::string v) { std::get<ShapeParams>(n.params).pointCode = std::move(v); });
    }
    else if (auto* p = std::get_if<XyScopeParams>(&params))
    {
        // XY Scope (S121, Shape_Konzept §10): left against right, one point per sample
        addDouble("gain", tr("Gain"), p->gain, 0.1, 16.0, 0.1,
                  [](ChainNode& n, double v) { std::get<XyScopeParams>(n.params).gain = static_cast<float>(v); });
        addEnum("drawMode", tr("Draw"), std::clamp(p->drawMode, 0, 1), trTable(QStringList{"Lines", "Dots"}),
                [](ChainNode& n, int v) { std::get<XyScopeParams>(n.params).drawMode = v; });
        addDouble("lineWidth", tr("Line width"), p->lineWidth, 1.0, 20.0, 0.5,
                  [](ChainNode& n, double v) { std::get<XyScopeParams>(n.params).lineWidth = static_cast<float>(v); });
        addBool("rotate45", tr("Rotate 45°"), p->rotate45,
                [](ChainNode& n, bool v) { std::get<XyScopeParams>(n.params).rotate45 = v; });
        addDouble("xShift", tr("X shift (%)"), p->xShift, -100.0, 100.0, 1.0,
                  [](ChainNode& n, double v) { std::get<XyScopeParams>(n.params).xShift = static_cast<float>(v); });
        addDouble("yShift", tr("Y shift (%)"), p->yShift, -100.0, 100.0, 1.0,
                  [](ChainNode& n, double v) { std::get<XyScopeParams>(n.params).yShift = static_cast<float>(v); });
        addDouble("size", tr("Size (%)"), p->size, 1.0, 400.0, 1.0,
                  [](ChainNode& n, double v) { std::get<XyScopeParams>(n.params).size = static_cast<float>(v); });
        addEnum("colorSource", tr("Color from"), std::clamp(p->colorSource, 0, 1), trTable(QStringList{"Table", "Gradient"}),
                [](ChainNode& n, int v) { std::get<XyScopeParams>(n.params).colorSource = v; });
        addColorTable("colors", tr("Colors"), p->colors,
                      [](ChainNode& n) -> std::vector<uint32_t>& { return std::get<XyScopeParams>(n.params).colors; },
                      tr("Color table — the scope moves through these from frame to frame (Color from: Table)."));
        addGradient("gradientPreset", tr("Gradient"), p->gradientPreset,
                    [](ChainNode& n, std::string v) { std::get<XyScopeParams>(n.params).gradientPreset = std::move(v); });
        addEnum("lineBlend", tr("Line blend"), std::clamp(p->lineBlend, 0, 9),
                trTable(QStringList{"Replace", "Additive", "Maximum", "50/50", "Sub (fb-c)",
                 "Sub (c-fb)", "Multiply", "Adjustable", "XOR (~Add)", "Minimum"}),
                [](ChainNode& n, int v) { std::get<XyScopeParams>(n.params).lineBlend = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<XyScopeParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<XyScopeParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<XyScopeParams>(n.params).beatCode = std::move(v); });
        addScript("pointCode", tr("Point"), p->pointCode, [](ChainNode& n, std::string v) { std::get<XyScopeParams>(n.params).pointCode = std::move(v); });
    }
    else if (auto* p = std::get_if<AviParams>(&params))
    {
        addText("filename", tr("File"), p->filename,
                [](ChainNode& n, std::string v) { std::get<AviParams>(n.params).filename = std::move(v); });
        addText("resolvedPath", tr("Resolved path"), p->resolvedPath,
                [](ChainNode& n, std::string v) { std::get<AviParams>(n.params).resolvedPath = std::move(v); });
        addEnum("blend", tr("Blend"), std::clamp(p->blend, 0, 2),
                {tr("Replace"), tr("Additive"), tr("50/50")},
                [](ChainNode& n, int v) { std::get<AviParams>(n.params).blend = v; });
        addBool("adapt", tr("Beat adaptive"), p->adapt,
                [](ChainNode& n, bool v) { std::get<AviParams>(n.params).adapt = v; });
        addInt("persist", tr("Persist (frames)"), p->persist, 0, 32,
               [](ChainNode& n, int v) { std::get<AviParams>(n.params).persist = v; });
        addInt("speedMs", tr("Frame time (ms)"), p->speedMs, 0, 1000,
               [](ChainNode& n, int v) { std::get<AviParams>(n.params).speedMs = v; });
        addScript("initCode", tr("Init"), p->initCode, [](ChainNode& n, std::string v) { std::get<AviParams>(n.params).initCode = std::move(v); });
        addScript("frameCode", tr("Frame"), p->frameCode, [](ChainNode& n, std::string v) { std::get<AviParams>(n.params).frameCode = std::move(v); });
        addScript("beatCode", tr("Beat"), p->beatCode, [](ChainNode& n, std::string v) { std::get<AviParams>(n.params).beatCode = std::move(v); });
    }
    else if (auto* p = std::get_if<VideoSourceParams>(&params))
    {
        namespace vs = lumi::multieffect::videosource;
        // videoSource (S70): LumiViz source node — file/camera/test recording.
        // The AVS `avi` node next to it stays untouched (calibration).
        addEnum("source", tr("Source"), std::clamp(p->source, 0, vs::kSourceMax),
                {tr("File"), tr("Camera (live)"), tr("Camera Clip")},
                [](ChainNode& n, int v) {
                    std::get<VideoSourceParams>(n.params).source = v;
                });
        addText("filePath", tr("Video file"), p->filePath,
                [](ChainNode& n, std::string v) {
                    std::get<VideoSourceParams>(n.params).filePath = std::move(v);
                });
        {
            auto* browseBtn =
                new QPushButton(tr("Choose video file…"), m_propContainer);
            browseBtn->setToolTip(
                tr("Sets the Video file field. The path stays in the preset "
                   "— videos are not embedded."));
            connect(browseBtn, &QPushButton::clicked, this, [this, path]() {
                const QString file = QFileDialog::getOpenFileName(
                    this, tr("Choose video file"), QString(),
                    tr("Videos (*.mp4 *.mkv *.webm *.mov *.wmv *.avi);;"
                       "All files (*)"));
                if (file.isEmpty()) return;
                mutate(path, [&](ChainNode& n) {
                    std::get<VideoSourceParams>(n.params).filePath =
                        file.toStdString();
                });
                QMetaObject::invokeMethod(
                    this, [this, path] { buildPropertyEditor(path); },
                    Qt::QueuedConnection);
            });
            form->addRow(browseBtn);
        }
        {
            // Camera selection: showing the list does NOT open any camera; the
            // device only starts after approval (button below) and only
            // if the source "Camera" is selected — contract Offene_Punkte §7.
            auto* combo = new QComboBox(m_propContainer);
            combo->addItem(tr("— none —"), QString());
            int selected = 0;
            const QString currentId = QString::fromStdString(p->cameraId);
            const auto devices = QMediaDevices::videoInputs();
            for (const QCameraDevice& d : devices)
            {
                combo->addItem(d.description(), QString::fromUtf8(d.id()));
                if (QString::fromUtf8(d.id()) == currentId)
                    selected = combo->count() - 1;
            }
            if (selected == 0 && !currentId.isEmpty())
            {
                // Keep a saved camera that is currently absent visible —
                // otherwise a visit to the panel would silently delete the selection.
                combo->addItem(tr("(not connected) %1").arg(currentId),
                               currentId);
                selected = combo->count() - 1;
            }
            combo->setCurrentIndex(selected);
            combo->setToolTip(
                tr("Camera device for the source 'Camera'. It only starts "
                   "after the permission below — never when a preset is loaded."));
            connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                    this, [this, path, combo](int idx) {
                        const std::string id =
                            combo->itemData(idx).toString().toStdString();
                        mutate(path, [&](ChainNode& n) {
                            std::get<VideoSourceParams>(n.params).cameraId = id;
                        });
                    });
            form->addRow(tr("Camera"), combo);

            auto* camBtn = new QPushButton(
                tr("Allow camera (this app run)"), m_propContainer);
            camBtn->setToolTip(
                tr("Explicit permission: only then does the selected "
                   "camera start (Windows may ask for permission). Valid until "
                   "the app is closed."));
            camBtn->setEnabled(
                !lumi::services::LiveVideoFeed::instance().cameraAllowed());
            connect(camBtn, &QPushButton::clicked, this, [camBtn]() {
                lumi::services::LiveVideoFeed::instance().allowCamera();
                camBtn->setEnabled(false);
            });
            form->addRow(camBtn);
        }
        {
            // Test recordings: clips from the user-local folder
            // (settings tab "Camera") — a deterministic stand-in for the camera.
            auto* combo = new QComboBox(m_propContainer);
            combo->addItem(tr("— none —"), QString());
            int selected = 0;
            const QString current = QString::fromStdString(p->recordingName);
            const QDir folder(
                lumi::services::LiveVideoFeed::testRecordingsFolder());
            const auto entries = folder.entryList(QDir::Files, QDir::Name);
            for (const QString& name : entries)
            {
                combo->addItem(name, name);
                if (name == current) selected = combo->count() - 1;
            }
            if (selected == 0 && !current.isEmpty())
            {
                combo->addItem(tr("(missing) %1").arg(current), current);
                selected = combo->count() - 1;
            }
            combo->setCurrentIndex(selected);
            combo->setToolTip(
                tr("Camera clip as a deterministic source — runs "
                   "like a file (frame stepping, usable for probes)."));
            connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                    this, [this, path, combo](int idx) {
                        const std::string name =
                            combo->itemData(idx).toString().toStdString();
                        mutate(path, [&](ChainNode& n) {
                            std::get<VideoSourceParams>(n.params).recordingName =
                                name;
                        });
                    });
            form->addRow(tr("Camera Clip"), combo);
        }
        addBool("streaming", tr("Real-time streaming"), p->streaming,
                [](ChainNode& n, bool v) {
                    std::get<VideoSourceParams>(n.params).streaming = v;
                });
        addDouble("speed", tr("Speed"), p->speed, vs::kMinSpeed, vs::kMaxSpeed,
                  0.05, [](ChainNode& n, double v) {
                      std::get<VideoSourceParams>(n.params).speed = v;
                  });
        addBool("loop", tr("Loop"), p->loop, [](ChainNode& n, bool v) {
            std::get<VideoSourceParams>(n.params).loop = v;
        });
        addEnum("fit", tr("Fit"), std::clamp(p->fit, 0, vs::kFitMax),
                {tr("Stretch"), tr("Fit (letterbox)"),
                 tr("Fill (crop)")},
                [](ChainNode& n, int v) {
                    std::get<VideoSourceParams>(n.params).fit = v;
                });
        addEnum("blend", tr("Blend"), std::clamp(p->blend, 0, vs::kBlendMax),
                {tr("Replace"), tr("Additive"), tr("50/50")},
                [](ChainNode& n, int v) {
                    std::get<VideoSourceParams>(n.params).blend = v;
                });
        addDouble("opacity", tr("Opacity"), p->opacity, 0.0, 1.0, 0.01,
                  [](ChainNode& n, double v) {
                      std::get<VideoSourceParams>(n.params).opacity = v;
                  });
        addScript("initCode", tr("Init"), p->initCode,
                  [](ChainNode& n, std::string v) {
                      std::get<VideoSourceParams>(n.params).initCode =
                          std::move(v);
                  });
        addScript("frameCode", tr("Frame"), p->frameCode,
                  [](ChainNode& n, std::string v) {
                      std::get<VideoSourceParams>(n.params).frameCode =
                          std::move(v);
                  });
        addScript("beatCode", tr("Beat"), p->beatCode,
                  [](ChainNode& n, std::string v) {
                      std::get<VideoSourceParams>(n.params).beatCode =
                          std::move(v);
                  });
    }
    else if (auto* p = std::get_if<CommentParams>(&params))
    {
        // A multi-line field of its own (Patrik's decision, S44) — deliberately NOT the
        // description, so that the table view stays compact.
        auto* edit = new QPlainTextEdit(m_propContainer);
        edit->setPlainText(QString::fromStdString(p->text));
        edit->setPlaceholderText(tr("Comment"));
        edit->setLineWrapMode(QPlainTextEdit::WidgetWidth);
        edit->setMinimumHeight(80);
        connect(edit, &QPlainTextEdit::textChanged, this, [this, path, edit]() {
            const std::string text = edit->toPlainText().toStdString();
            mutate(path, [&](ChainNode& n) {
                std::get<CommentParams>(n.params).text = text;
            });
        });
        form->addRow(tr("Comment"), edit);
    }
    else if (auto* p = std::get_if<ImportNotesParams>(&params))
    {
        // Log of the import (Patrik's decision, S51): read-only, because it
        // records an event and is not an input. Whoever does not need it
        // deletes the node.
        auto* edit = new QPlainTextEdit(m_propContainer);
        edit->setPlainText(QString::fromStdString(p->text));
        edit->setReadOnly(true);
        edit->setLineWrapMode(QPlainTextEdit::WidgetWidth);
        edit->setMinimumHeight(160);
        form->addRow(tr("Import notes"), edit);
    }
    else if (auto* p = std::get_if<PassthroughParams>(&params))
    {
        form->addRow(new QLabel(
            tr("Conserved effect (id %1): %2")
                .arg(p->sourceId)
                .arg(QString::fromStdString(p->note)),
            m_propContainer));
    }

    // Song slot (S82) — for EVERY node with a frame slot, at the end of the editor:
    // runs once per song change before the frame slot, in the same engine
    // (sees and sets the same variables). One field on the node, not per type.
    if (milkSection < 0 && milkElem < 0 && hasSongSlot(params))
    {
        addScript("songCode", tr("Song"), nodeSong,
                  [](ChainNode& n, std::string v) { n.songCode = std::move(v); });
    }

    limitFieldWidths(form);
    m_propLayout->addWidget(m_propPage);
    updateMinimumWidth();
}

void MultiEffectPanel::limitFieldWidths(QFormLayout* form)
{
    // Texts (descriptions, hints, errors): wrap, and never widen the page. Minimum width 1 instead of the
    // Qt default (= longest word): a URL, a path or a long log line has no space and would otherwise push
    // the page open arbitrarily — now such a word is cut off at the edge and the rest wraps. The labels of
    // the label column stay single-line: one scrolls to them when the dock is narrow.
    QSet<QWidget*> labels;
    for (int r = 0; r < form->rowCount(); ++r)
        if (QLayoutItem* it = form->itemAt(r, QFormLayout::LabelRole))
            if (QWidget* w = it->widget()) labels.insert(w);
    for (QLabel* label : m_propPage->findChildren<QLabel*>())
    {
        if (labels.contains(label)) continue;
        label->setWordWrap(true);
        label->setMinimumWidth(1);
    }

    // Combos: do not size them by the longest entry.
    for (QComboBox* combo : m_propPage->findChildren<QComboBox*>()) limitCombo(combo);

    // Code and text fields: bound to the panel width, they scroll internally
    // (Patrik's requirement, S78) — their Qt minimum width is small anyway, this is only
    // the common floor. The same for embedded lists/trees (ISF).
    for (QAbstractScrollArea* area : m_propPage->findChildren<QAbstractScrollArea*>())
        if (qobject_cast<QPlainTextEdit*>(area) != nullptr ||
            qobject_cast<QAbstractItemView*>(area) != nullptr)
            area->setMinimumWidth(kFieldMinWidth);

    // Fields: common minimum width. Simple controls get it as a fixed width (this also caps wide Qt
    // defaults, such as spin boxes with a large value range). Compound rows (with a layout of their own)
    // only if their content would be narrower — a fixed width BELOW the content would push their buttons
    // on top of each other.
    for (int r = 0; r < form->rowCount(); ++r)
    {
        for (const auto role : {QFormLayout::FieldRole, QFormLayout::SpanningRole})
        {
            QLayoutItem* it = form->itemAt(r, role);
            QWidget* w = it != nullptr ? it->widget() : nullptr;
            if (w == nullptr || qobject_cast<QLabel*>(w) != nullptr) continue;
            if (w->layout() == nullptr)
                w->setMinimumWidth(kFieldMinWidth);
            else if (w->minimumSizeHint().width() < kFieldMinWidth)
                w->setMinimumWidth(kFieldMinWidth);
        }
    }
}

int MultiEffectPanel::editorFrame() const
{
    // Everything in the editor between the field and the outer edge of the scroll area.
    // Always include the vertical bar: otherwise the panel would become too narrow
    // by the width of the bar when it appears.
    const QMargins inner = m_propLayout->contentsMargins();
    return inner.left() + inner.right() + 2 * m_propScroll->frameWidth() +
           m_propScroll->verticalScrollBar()->sizeHint().width();
}

void MultiEffectPanel::updateMinimumWidth()
{
    // Queued: children just inserted only count in the layout once Qt has
    // shown them (which itself happens queued after addWidget).
    QTimer::singleShot(0, this, [this]() {
        if (m_propScroll == nullptr) return;
        // Guard: every row that cannot shrink to kFieldMinWidth holds the whole
        // field column open (visual test S78: the preset row with "Save as…").
        // Goes to the log, so that a new module does not step out of line unnoticed.
        if (m_propPage != nullptr)
            if (auto* form = qobject_cast<QFormLayout*>(m_propPage->layout()))
                for (int r = 0; r < form->rowCount(); ++r)
                {
                    QLayoutItem* it = form->itemAt(r, QFormLayout::FieldRole);
                    QWidget* w = it != nullptr ? it->widget() : nullptr;
                    if (w == nullptr) continue;
                    const int width = std::max(w->minimumWidth(),
                                                w->minimumSizeHint().width());
                    if (width <= kFieldMinWidth) continue;
                    QString name;
                    if (QLayoutItem* l = form->itemAt(r, QFormLayout::LabelRole))
                        if (auto* lbl = qobject_cast<QLabel*>(l->widget()))
                            name = lbl->text();
                    BasicLogger::logInfo(
                        "Effect Chain: field row '" + name.toStdString() +
                        "' needs " + std::to_string(width) + " px (> " +
                        std::to_string(kFieldMinWidth) + ")");
                }
        const int side = m_propPage != nullptr
                              ? std::max(kFieldMinWidth, m_propPage->minimumSizeHint().width())
                              : kFieldMinWidth;
        m_propScroll->setMinimumWidth(side + editorFrame());
    });
}
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
