/**
 ****************************************************************************************
 * @file   PackageDialogs.cpp
 * @brief  Publish, stage P-A: the dialogs Publish and Import package
 *         (docs/core-services/Publish_Konzept.md §4b–§4d)
 ****************************************************************************************
 */

#include "UI/dialogs/PackageDialogs.hpp"

#include "AppInfo.hpp"
#include "UI/dialogs/BackupDialogs.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "UI/widgets/PresetTypeIcons.hpp"
#include "audio/IAudioEngine.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Freeze.hpp"
#include "loop/FreezeJob.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/SignalPath.hpp"
#include "loop/Sample.hpp"
#include "services/IEventBus.hpp"
#include "services/events/UIEvents.hpp"
#include "shape/Contour.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace lumi::ui
{

namespace pk = lumi::package;
namespace ds = lumi::core::databackup;
namespace lp = lumi::loop;

namespace
{

const char* const kLastPublishFolder = "data/lastPublishDir";  // a path: never goes into an export
const char* const kLastImportFolder = "data/lastPackageDir";
const char* const kLastSourceFolder = "data/lastPublishSourceDir";
const char* const kIncludeFrozen = "data/publishFrozen";  // the checkbox Include frozen clips (FP2 a)

QString startFolder(QSettings& settings, const char* key)
{
    const QString remembered = settings.value(QLatin1String(key)).toString();
    if (!remembered.isEmpty() && QFileInfo(remembered).isDir()) return remembered;
    const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    return documents.isEmpty() ? QDir::homePath() : documents;
}

QString capitalized(const QString& word)
{
    return word.isEmpty() ? word : word.left(1).toUpper() + word.mid(1);
}

/// "1 file", "2 files" — `tr()` with `%n` does not insert a plural without a translation.
QString countWord(int number, const QString& one, const QString& more)
{
    return QStringLiteral("%1 %2").arg(number).arg(number == 1 ? one : more);
}

QString groupTitle(pk::Kind kind)
{
    switch (kind)
    {
        case pk::Kind::Instrument: return QObject::tr("Instruments");
        case pk::Kind::Kit: return QObject::tr("Kits");
        case pk::Kind::Contour: return QObject::tr("Shapes");
        case pk::Kind::Sample: return QObject::tr("Samples");
        case pk::Kind::Chord: return QObject::tr("Chords");
        case pk::Kind::Pattern: return QObject::tr("Patterns");
        case pk::Kind::Clip: return QObject::tr("Clips");
        case pk::Kind::Lane: return QObject::tr("Tracks");
        case pk::Kind::Loop: return QObject::tr("Loops");
    }
    return {};
}

QString extensionOf(pk::Kind kind, const QString& file)
{
    return kind == pk::Kind::Sample ? QFileInfo(file).suffix().toLower() : pk::kindText(kind);
}

QColor hintColor(const QWidget* w)
{
    return lp::SignalPath::deviationColor(w->palette());  // the amber of the hints, as in the drum editor (K11 a)
}

QColor gray(const QWidget* w)
{
    return w->palette().color(QPalette::Disabled, QPalette::Text);
}

/// A small image of a drawing: its contours, fitted to `edge` pixels.
QPixmap shapeImage(const lumi::shape::Drawing& drawing, int edge, const QColor& color)
{
    QPixmap image(edge, edge);
    image.fill(Qt::transparent);
    QPainterPath all;
    for (const lumi::shape::Contour& k : drawing.contours) all.addPath(k.path);
    const QRectF frame = all.boundingRect();
    if (frame.isEmpty()) return image;
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    const double mass = (edge - 4) / std::max(frame.width(), frame.height());
    p.translate(edge / 2.0, edge / 2.0);
    p.scale(mass, mass);
    p.translate(-frame.center());
    p.setPen(QPen(color, 1.5 / mass));
    p.drawPath(all);
    return image;
}

/// How many things at the receiver refer to an own file — for "used by".
int userCount(pk::Kind kind, const QString& name)
{
    const QString soundRef = QStringLiteral("user:") + name;
    switch (kind)
    {
        case pk::Kind::Sample: return static_cast<int>(lp::ownInstrumentsWithSample(soundRef).size());
        case pk::Kind::Contour: return static_cast<int>(lp::ownInstrumentsWithShape(soundRef).size());
        case pk::Kind::Kit: return static_cast<int>(lp::loopsWithKit(soundRef, lp::recentlyOpenedLoops()).size());
        case pk::Kind::Instrument:
        {
            int number = 0;
            for (const QString& file : lp::recentlyOpenedLoops())
            {
                lp::Loop loop;
                if (!lp::loadLoop(file, loop)) continue;
                const bool names = std::any_of(loop.pattern.begin(), loop.pattern.end(), [&soundRef](const lp::Pattern& m) {
                    return m.instrument == soundRef ||
                           std::any_of(m.lanes.begin(), m.lanes.end(),
                                       [&soundRef](const lp::Track& s) { return s.instrument == soundRef; });
                });
                number += names ? 1 : 0;
            }
            return number;
        }
        case pk::Kind::Chord:  // a chord only inserts notes — nobody refers to it (S-T1 a)
        case pk::Kind::Pattern:  // patterns, clips and lanes are inserted, not referred to (stage 33)
        case pk::Kind::Clip:
        case pk::Kind::Lane:
        case pk::Kind::Loop: break;
    }
    return 0;
}

}  // namespace

QString packageKindWord(pk::Kind kind)
{
    switch (kind)
    {
        case pk::Kind::Instrument: return QObject::tr("instrument");
        case pk::Kind::Kit: return QObject::tr("kit");
        case pk::Kind::Loop: return QObject::tr("loop");
        case pk::Kind::Contour: return QObject::tr("shape");
        case pk::Kind::Sample: return QObject::tr("sample");
        case pk::Kind::Chord: return QObject::tr("chord");
        case pk::Kind::Pattern: return QObject::tr("pattern");
        case pk::Kind::Clip: return QObject::tr("clip");
        case pk::Kind::Lane: return QObject::tr("track");
    }
    return {};
}

FreezeAudio freezeAudioOf(IAudioEngine* engine)
{
    FreezeAudio tone;
    tone.rate = engine != nullptr && engine->getSampleRate() > 0 ? engine->getSampleRate() : 44100;
    // decoding goes via the engine (TV3 a); without an engine samples stay silent
    tone.decoder = [engine](const QString& file, int rate, double maxSeconds) {
        return engine != nullptr ? engine->decodeStereo(file, rate, maxSeconds) : std::vector<float>{};
    };
    return tone;
}

// =============================================================================
// Publish <art>
// =============================================================================

PublishDialog::PublishDialog(pk::FoundItem foundItem, QWidget* parent, QSettings* settings, FreezeAudio tone)
    : QDialog(parent), m_foundItem(std::move(foundItem)), m_settings(settings), m_audio(std::move(tone))
{
    setObjectName(QStringLiteral("publishDialog"));
    setWindowTitle(tr("Publish %1").arg(packageKindWord(m_foundItem.kind)));
    auto* outer = new QVBoxLayout(this);

    // frozen clips of a loop (stage 30i, FP1 a): the saved state, the current fingerprint
    if (m_foundItem.kind == pk::Kind::Loop && m_audio.rate > 0)
    {
        lp::Loop loop;
        if (lp::loadLoop(m_foundItem.mainFile, loop))
        {
            loop.sanitize();
            const lp::InstrumentLookup strings = lp::instrumentInfo();
            m_parts = pk::frozenParts(loop, m_audio.rate, strings);
            for (const pk::FrozenPart& part : m_parts)
            {
                const std::optional<double> ms =
                    part.file.isEmpty() ? lp::clipComputeTimeMs(loop, part.place, m_audio.rate, strings) : std::nullopt;
                m_computeTime.push_back(ms ? QStringLiteral("%1 s").arg(*ms / 1000.0, 0, 'f', 1) : QString());
            }
            if (!m_parts.empty()) m_loop = std::move(loop);
        }
    }

    auto* nameRow = new QHBoxLayout;
    nameRow->addWidget(new QLabel(tr("Package"), this));
    m_name = new QLineEdit(pk::packageName(m_foundItem), this);
    m_name->setObjectName(QStringLiteral("publishName"));
    nameRow->addWidget(m_name, 1);
    outer->addLayout(nameRow);

    m_tree = new QTreeWidget(this);
    m_tree->setObjectName(QStringLiteral("publishContents"));
    m_tree->setColumnCount(2);
    m_tree->setHeaderHidden(true);
    m_tree->setRootIsDecorated(true);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_tree->header()->setStretchLastSection(true);
    m_tree->setTextElideMode(Qt::ElideMiddle);  // a long path: start and file name stay
    outer->addWidget(m_tree, 1);
    buildTree();

    auto* mediaRow = new QHBoxLayout;
    m_media = new QCheckBox(tr("Include media files"), this);
    m_media->setObjectName(QStringLiteral("publishMedia"));
    m_media->setEnabled(false);  // songs and videos come with composition and Effect chain (stage P-B)
    mediaRow->addWidget(m_media);
    auto* none = new QLabel(tr("— none in this %1").arg(packageKindWord(m_foundItem.kind)), this);
    none->setEnabled(false);
    mediaRow->addWidget(none);
    mediaRow->addStretch(1);
    outer->addLayout(mediaRow);

    QSettings appSettings;
    QSettings& e = m_settings != nullptr ? *m_settings : appSettings;
    if (!m_parts.empty())
    {
        auto* frozenRow = new QHBoxLayout;
        m_frozenCheckBox = new QCheckBox(tr("Include frozen clips"), this);
        m_frozenCheckBox->setObjectName(QStringLiteral("publishFrozen"));
        m_frozenCheckBox->setChecked(e.value(QLatin1String(kIncludeFrozen), true).toBool());
        m_frozenCheckBox->setToolTip(tr("The waveforms of the frozen clips go along: the receiver plays them at once "
                                     "instead of computing them. They make the package larger."));
        frozenRow->addWidget(m_frozenCheckBox);
        auto* purpose = new QLabel(tr("— the receiver plays them at once"), this);
        purpose->setEnabled(false);
        frozenRow->addWidget(purpose);
        frozenRow->addStretch(1);
        outer->addLayout(frozenRow);
        connect(m_frozenCheckBox, &QCheckBox::toggled, this, [this](bool on) {
            QSettings appSettings;
            QSettings& e = m_settings != nullptr ? *m_settings : appSettings;
            e.setValue(QLatin1String(kIncludeFrozen), on);
            updateSum();
        });
    }
    auto* targetRow = new QHBoxLayout;
    targetRow->addWidget(new QLabel(tr("Save to"), this));
    m_target = new QLineEdit(QDir::toNativeSeparators(startFolder(e, kLastPublishFolder)), this);
    m_target->setObjectName(QStringLiteral("publishTarget"));
    targetRow->addWidget(m_target, 1);
    auto* browseButton = new QPushButton(tr("Browse..."), this);
    browseButton->setObjectName(QStringLiteral("publishBrowse"));
    connect(browseButton, &QPushButton::clicked, this, [this] {
        const QString folder = QFileDialog::getExistingDirectory(this, tr("Save to"), targetFolder());
        if (!folder.isEmpty()) setTargetFolder(folder);
    });
    targetRow->addWidget(browseButton);
    outer->addLayout(targetRow);

    auto* foot = new QHBoxLayout;
    m_sum = new QLabel(this);
    m_sum->setObjectName(QStringLiteral("publishSum"));
    foot->addWidget(m_sum, 1);
    m_publish = new QPushButton(tr("Publish"), this);
    m_publish->setObjectName(QStringLiteral("publishGo"));
    m_publish->setDefault(true);
    connect(m_publish, &QPushButton::clicked, this, &PublishDialog::publish);
    auto* cancel = new QPushButton(tr("Cancel"), this);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    foot->addWidget(m_publish);
    foot->addWidget(cancel);
    outer->addLayout(foot);
    updateSum();
    resize(600, 580);

    // missing waveforms are computed from opening on (FP2 a); Cancel aborts (the job
    // waits in the destructor), what is computed stays in the folder `frozen`
    if (m_loop)
    {
        for (const pk::FrozenPart& part : m_parts)
            if (part.file.isEmpty()) m_freezePlaces.push_back(part.place);
        if (!m_freezePlaces.empty())
        {
            m_freeze = std::make_unique<lp::FreezeJob>(*m_loop, m_freezePlaces, m_audio.rate, m_audio.decoder);
            m_clock = new QTimer(this);
            m_clock->setInterval(100);
            connect(m_clock, &QTimer::timeout, this, &PublishDialog::checkFreeze);
            m_clock->start();
        }
        fillFrozenRows();
    }
}

PublishDialog::~PublishDialog() = default;

bool PublishDialog::includeFrozen() const
{
    return m_frozenCheckBox != nullptr && m_frozenCheckBox->isChecked();
}

void PublishDialog::fillFrozenRows()
{
    if (m_frozenGroup == nullptr) return;
    const lp::FreezeStatus status = m_freeze != nullptr ? m_freeze->status() : lp::FreezeStatus{};
    for (std::size_t i = 0; i < m_parts.size() && static_cast<int>(i) < m_frozenGroup->childCount(); ++i)
    {
        const pk::FrozenPart& part = m_parts[i];
        QTreeWidgetItem* row = m_frozenGroup->child(static_cast<int>(i));
        QString text;
        if (!part.file.isEmpty())
            text = tr("ready · %1").arg(sizeAsText(part.size));
        else if (m_freeze != nullptr)
        {
            const auto slot = std::find(m_freezePlaces.begin(), m_freezePlaces.end(), part.place);
            const int nr = static_cast<int>(slot - m_freezePlaces.begin());
            if (nr == status.clip)
                text = tr("computing… %1 %").arg(static_cast<int>(status.share * 100.0));
            else
                text = m_computeTime[i].isEmpty() ? tr("to compute") : tr("to compute · %1").arg(m_computeTime[i]);
        }
        else
            text = tr("could not compute — the receiver computes it");
        row->setText(1, text);
        row->setForeground(1, part.file.isEmpty() && m_freeze == nullptr ? hintColor(this) : gray(this));
    }
}

void PublishDialog::updateSum()
{
    if (m_isWaiting && m_freeze != nullptr)
    {
        // Publish is waiting: in the footer the status instead of the total (FP2 a)
        const lp::FreezeStatus status = m_freeze->status();
        m_sum->setText(tr("Freezing clip %1 of %2 … %3 %")
                             .arg(std::min(status.clip + 1, std::max(status.clips, 1)))
                             .arg(std::max(status.clips, 1))
                             .arg(static_cast<int>(status.share * 100.0)));
        return;
    }
    int number = 1 + static_cast<int>(m_foundItem.dependencies.size());
    qint64 size = QFileInfo(m_foundItem.mainFile).size();
    for (const pk::Dependency& z : m_foundItem.dependencies) size += QFileInfo(z.file).size();
    if (includeFrozen())
        for (const pk::FrozenPart& part : m_parts)
        {
            ++number;
            size += part.size;
        }
    m_sum->setText(QStringLiteral("%1, %2").arg(countWord(number, tr("file"), tr("files")), sizeAsText(size)));
}

void PublishDialog::checkFreeze()
{
    if (m_freeze == nullptr) return;
    if (!m_freeze->finished())
    {
        fillFrozenRows();
        updateSum();
        return;
    }
    m_freeze.reset();
    if (m_clock != nullptr) m_clock->stop();
    // now the files exist: look again (what failed is computed by the receiver)
    m_parts = pk::frozenParts(*m_loop, m_audio.rate, lp::instrumentInfo());
    fillFrozenRows();
    updateSum();
    if (m_isWaiting)
    {
        m_isWaiting = false;
        m_publish->setEnabled(true);
        publish();
    }
}

void PublishDialog::waitForFreeze()
{
    if (m_freeze == nullptr) return;
    m_freeze->wait();
    checkFreeze();
}

void PublishDialog::buildTree()
{
    const QString kindWord = packageKindWord(m_foundItem.kind);
    auto* mainEntry = new QTreeWidgetItem(m_tree, {m_foundItem.title, tr("%1 · main file").arg(capitalized(kindWord))});
    mainEntry->setIcon(0, fileIconForExtension(extensionOf(m_foundItem.kind, m_foundItem.mainFile)));
    const QString mainFolder = QFileInfo(m_foundItem.mainFile).absolutePath();

    for (const pk::Kind kind : {pk::Kind::Instrument, pk::Kind::Kit, pk::Kind::Contour, pk::Kind::Sample})
    {
        std::vector<const pk::Dependency*> thisOne;
        for (const pk::Dependency& z : m_foundItem.dependencies)
            if (z.kind == kind) thisOne.push_back(&z);
        if (thisOne.empty()) continue;
        auto* group = new QTreeWidgetItem(mainEntry, {QStringLiteral("%1 (%2)").arg(groupTitle(kind)).arg(thisOne.size())});
        for (const pk::Dependency* z : thisOne)
        {
            QString origin;
            const QString fresh = QStringLiteral("user:") + z->name;
            if (z->origin == pk::Origin::Own)
                origin = tr("yours · %1").arg(fresh);
            else if (QFileInfo(z->file).absolutePath() == mainFolder)
                origin = tr("next to the %1 → %2").arg(kindWord, fresh);
            else
                origin = QStringLiteral("%1 → %2").arg(QDir::toNativeSeparators(z->file), fresh);
            auto* row = new QTreeWidgetItem(group, {z->name, origin});
            row->setIcon(0, fileIconForExtension(extensionOf(kind, z->file)));
            row->setForeground(1, gray(this));
            row->setToolTip(1, QDir::toNativeSeparators(z->file));
            row->setToolTip(0, tr("Named by: %1").arg(z->namedBy.join(QStringLiteral(", "))));
        }
        group->setExpanded(true);
    }
    // frozen clips (FP2 a): one row per clip, `fillFrozenRows` fills in the status
    if (!m_parts.empty())
    {
        m_frozenGroup = new QTreeWidgetItem(mainEntry, {tr("Frozen clips (%1)").arg(m_parts.size())});
        m_frozenGroup->setToolTip(0, tr("Waveforms of the frozen clips — the receiver plays them at once"));
        for (const pk::FrozenPart& part : m_parts)
        {
            auto* row = new QTreeWidgetItem(m_frozenGroup, {part.label});
            row->setIcon(0, fileIconForExtension(QStringLiteral("wav")));
        }
        m_frozenGroup->setExpanded(true);
    }
    mainEntry->setExpanded(true);

    if (!m_foundItem.bundled.empty())
    {
        auto* with = new QTreeWidgetItem(
            m_tree, {tr("Bundled, not included (%1)").arg(m_foundItem.bundled.size()),
                     tr("every LumiViz has them")});
        for (int column = 0; column < 2; ++column) with->setForeground(column, gray(this));
        for (const pk::Ref& n : m_foundItem.bundled)
        {
            auto* row = new QTreeWidgetItem(with, {n.text, packageKindWord(n.kind)});
            for (int column = 0; column < 2; ++column) row->setForeground(column, gray(this));
        }
        with->setExpanded(false);
    }
    if (!m_foundItem.missing.empty())
    {
        auto* missing = new QTreeWidgetItem(m_tree, {tr("Not found (%1)").arg(m_foundItem.missing.size()),
                                                   tr("the package names them; they can't come along")});
        missing->setForeground(0, hintColor(this));
        missing->setIcon(0, style()->standardIcon(QStyle::SP_MessageBoxWarning));
        for (const pk::MissingItem& f : m_foundItem.missing)
        {
            auto* row = new QTreeWidgetItem(missing, {f.ref, tr("named by %1").arg(f.namedBy)});
            row->setForeground(0, hintColor(this));
        }
        missing->setExpanded(true);
    }
}

void PublishDialog::setPackageName(const QString& fileName)
{
    m_name->setText(fileName);
}

void PublishDialog::setTargetFolder(const QString& folder)
{
    m_target->setText(QDir::toNativeSeparators(folder));
}

QString PublishDialog::targetFolder() const
{
    return QDir::fromNativeSeparators(m_target->text().trimmed());
}

QString PublishDialog::packageFile() const
{
    QString name = m_name->text().trimmed();
    if (name.isEmpty()) name = pk::packageName(m_foundItem);
    if (!name.endsWith(QLatin1String(ds::kExtension), Qt::CaseInsensitive)) name += QLatin1String(ds::kExtension);
    return QDir(targetFolder()).filePath(name);
}

QString PublishDialog::sum() const
{
    return m_sum->text();
}

pk::PackResult PublishDialog::execute()
{
    std::vector<QByteArray> fingerprints;
    if (includeFrozen())
        for (const pk::FrozenPart& part : m_parts)
            if (!part.file.isEmpty()) fingerprints.push_back(part.fingerprint);
    const pk::PackResult result = pk::pack(m_foundItem, packageFile(), lumi::appVersion(), fingerprints);
    if (result.ok)
    {
        QSettings appSettings;
        QSettings& e = m_settings != nullptr ? *m_settings : appSettings;
        e.setValue(QLatin1String(kLastPublishFolder), targetFolder());
    }
    return result;
}

void PublishDialog::publish()
{
    // if a waveform that is to go along is still being computed, Publish waits for it (FP2 a)
    if (includeFrozen() && m_freeze != nullptr)
    {
        m_isWaiting = true;
        m_publish->setEnabled(false);
        updateSum();
        return;
    }
    // the messages via `executeDialog`: a test can answer them
    const QString file = packageFile();
    if (QFileInfo::exists(file))
    {
        QMessageBox prompt(QMessageBox::Question, windowTitle(),
                          tr("%1 exists. Replace it?").arg(QDir::toNativeSeparators(file)),
                          QMessageBox::Yes | QMessageBox::No, this);
        prompt.setObjectName(QStringLiteral("publishReplaceQuestion"));
        if (executeDialog(prompt) != QMessageBox::Yes) return;
    }
    const pk::PackResult result = execute();
    if (!result.ok)
    {
        QMessageBox warning(QMessageBox::Warning, windowTitle(), tr("Could not publish.\n%1").arg(result.errorText),
                            QMessageBox::Ok, this);
        warning.setObjectName(QStringLiteral("publishFailed"));
        (void)executeDialog(warning);
        return;
    }
    QMessageBox done(QMessageBox::Information, windowTitle(),
                       tr("Published %1 — %2.").arg(QDir::toNativeSeparators(file),
                                                    countWord(result.files, tr("file"), tr("files"))),
                       QMessageBox::Ok, this);
    done.setObjectName(QStringLiteral("publishDone"));
    (void)executeDialog(done);
    accept();
}

// =============================================================================
// Import package
// =============================================================================

ImportPackageDialog::ImportPackageDialog(const QString& file, QWidget* parent, QSettings* settings, int rate)
    : QDialog(parent), m_file(file), m_settings(settings), m_rate(rate), m_content(pk::openPackage(file))
{
    setObjectName(QStringLiteral("importPackageDialog"));
    setWindowTitle(tr("Import package"));
    auto* outer = new QVBoxLayout(this);
    buildHeader(outer, file);

    auto* foot = new QHBoxLayout;
    if (m_content.ok)
    {
        // --- Contents
        auto* title = new QLabel(tr("Contents"), this);
        QFont bold = title->font();
        bold.setBold(true);
        title->setFont(bold);
        outer->addWidget(title);
        m_contentList = new QTreeWidget(this);
        m_contentList->setObjectName(QStringLiteral("importPackageContents"));
        m_contentList->setColumnCount(2);
        m_contentList->setHeaderHidden(true);
        m_contentList->setRootIsDecorated(false);
        m_contentList->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
        m_contentList->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
        m_contentList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        if (m_content.needsTarget())
            new QTreeWidgetItem(m_contentList, {m_content.title, tr("%1 → Save to (below)").arg(capitalized(packageKindWord(m_content.kind)))});
        for (const pk::PackageFile& d : m_content.files)
        {
            QString destination = QStringLiteral("→ %1, ").arg(groupTitle(d.kind));
            switch (d.state)
            {
                case ds::State::New: destination += tr("new"); break;
                case ds::State::Same: destination += tr("already here"); break;
                case ds::State::NameTaken: destination += tr("same name (see below)"); break;
            }
            auto* row = new QTreeWidgetItem(m_contentList, {d.name, destination});
            row->setIcon(0, fileIconForExtension(extensionOf(d.kind, d.filePath)));
            row->setForeground(1, gray(this));
        }
        if (m_content.frozen > 0)
        {
            // the waveforms of frozen clips (FP3 a): the import checks them
            auto* row = new QTreeWidgetItem(m_contentList, {tr("Frozen clips (%1)").arg(m_content.frozen),
                                                              tr("→ frozen clips, %1").arg(sizeAsText(m_content.frozenSize))});
            row->setIcon(0, fileIconForExtension(QStringLiteral("wav")));
            row->setForeground(1, gray(this));
        }
        outer->addWidget(m_contentList);

        // --- Same names
        if (m_content.taken() > 0) buildSameNames();
        if (m_sameNames != nullptr)
        {
            auto* t = new QLabel(tr("Same names (%1)").arg(m_content.taken()), this);
            t->setFont(bold);
            outer->addWidget(t);
            outer->addWidget(m_sameNames);
            auto* below = new QHBoxLayout;
            m_sum = new QLabel(this);
            m_sum->setObjectName(QStringLiteral("importPackageSum"));
            m_sum->setWordWrap(true);
            below->addWidget(m_sum, 1);
            m_all = new QComboBox(this);
            m_all->setObjectName(QStringLiteral("importPackageAll"));
            m_all->addItem(tr("All: Keep both"), static_cast<int>(ds::Choice::Both));
            m_all->addItem(tr("All: Replace mine"), static_cast<int>(ds::Choice::Imported));
            m_all->addItem(tr("All: Use mine"), static_cast<int>(ds::Choice::Mine));
            connect(m_all, &QComboBox::activated, this,
                    [this](int slot) { setAll(static_cast<ds::Choice>(m_all->itemData(slot).toInt())); });
            below->addWidget(m_all);
            outer->addLayout(below);
            updateSum();
        }

        // --- Notes
        for (const pk::MissingItem& f : m_content.missing)
            m_hints << tr("Not in the package (the sender didn't have it): %1 — named by %2").arg(f.ref, f.namedBy);
        QStringList missingHere;
        for (const pk::Ref& n : m_content.bundledMissingHere) missingHere << n.text;
        if (!missingHere.isEmpty())
            m_hints << tr("Not in this LumiViz: %1 — the package needs a newer LumiViz for them")
                              .arg(missingHere.join(QStringLiteral(", ")));
        const int warnings = static_cast<int>(m_hints.size());
        if (m_content.frozen > 0) m_hints << tr("Frozen clips: the receiver checks them on import");
        if (!m_content.bundled.empty() && missingHere.isEmpty())
        {
            QStringList names;
            for (const pk::Ref& n : m_content.bundled) names << n.text;
            QString list = names.mid(0, 6).join(QStringLiteral(", "));
            if (names.size() > 6) list += QStringLiteral(" …");
            m_hints << tr("Bundled with LumiViz, all present: %1").arg(list);
        }
        if (!m_hints.isEmpty())
        {
            auto* t = new QLabel(tr("Notes"), this);
            t->setFont(bold);
            outer->addWidget(t);
            for (int i = 0; i < m_hints.size(); ++i)
            {
                auto* row = new QLabel(m_hints[i], this);
                row->setWordWrap(true);
                QPalette colors = row->palette();
                colors.setColor(QPalette::WindowText, i < warnings ? hintColor(this) : gray(this));
                row->setPalette(colors);
                outer->addWidget(row);
            }
        }

        // --- Save to
        QSettings appSettings;
        QSettings& e = m_settings != nullptr ? *m_settings : appSettings;
        if (m_content.needsTarget())
        {
            auto* targetRow = new QHBoxLayout;
            targetRow->addWidget(new QLabel(tr("Save to"), this));
            m_target = new QLineEdit(
                QDir::toNativeSeparators(QDir(startFolder(e, kLastImportFolder)).filePath(m_content.fileName())), this);
            m_target->setObjectName(QStringLiteral("importPackageTarget"));
            targetRow->addWidget(m_target, 1);
            auto* browseButton = new QPushButton(tr("Browse..."), this);
            connect(browseButton, &QPushButton::clicked, this, [this] {
                const QString filePath = QFileDialog::getSaveFileName(
                    this, tr("Save to"), target(), tr("LumiViz loop (*.%1)").arg(pk::kindText(m_content.kind)));
                if (!filePath.isEmpty()) setTarget(filePath);
            });
            targetRow->addWidget(browseButton);
            outer->addLayout(targetRow);
        }

        // only a loop is opened; instruments, kits, shapes and samples are in their lists afterwards
        if (m_content.needsTarget())
        {
            m_openAfterImport = new QCheckBox(tr("Open the %1 after import").arg(packageKindWord(m_content.kind)), this);
            m_openAfterImport->setObjectName(QStringLiteral("importPackageOpen"));
            m_openAfterImport->setChecked(true);
            foot->addWidget(m_openAfterImport);
        }
    }
    foot->addStretch(1);
    m_import = new QPushButton(tr("Import"), this);
    m_import->setObjectName(QStringLiteral("importPackageGo"));
    m_import->setDefault(true);
    m_import->setEnabled(m_content.ok);
    connect(m_import, &QPushButton::clicked, this, &ImportPackageDialog::importData);
    auto* cancel = new QPushButton(tr("Cancel"), this);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    foot->addWidget(m_import);
    foot->addWidget(cancel);
    outer->addLayout(foot);
    resize(660, sizeHint().height());
}

void ImportPackageDialog::buildHeader(QVBoxLayout* outer, const QString& file)
{
    auto* header = new QHBoxLayout;
    auto* icon = new QLabel(this);
    const QIcon marker = fileIconForExtension(m_content.ok ? pk::kindText(m_content.kind) : QStringLiteral("lvdata"));
    if (!marker.isNull()) icon->setPixmap(marker.pixmap(32, 32));
    header->addWidget(icon);
    auto* texts = new QVBoxLayout;
    auto* title = new QLabel(m_content.ok ? tr("Import package — %1").arg(m_content.title) : QFileInfo(file).fileName(), this);
    title->setObjectName(QStringLiteral("importPackageTitle"));
    QFont large = title->font();
    large.setBold(true);
    large.setPointSizeF(large.pointSizeF() * 1.15);
    title->setFont(large);
    texts->addWidget(title);
    auto* below = new QLabel(this);
    below->setObjectName(QStringLiteral("importPackageInfo"));
    below->setWordWrap(true);
    if (m_content.ok)
    {
        qint64 size = 0;
        for (const pk::PackageFile& d : m_content.files) size += d.size;
        int number = static_cast<int>(m_content.files.size()) + m_content.frozen;
        size += m_content.frozenSize;
        if (m_content.needsTarget())
        {
            size += pk::packageData(file, m_content.mainPath).size();
            ++number;
        }
        below->setText(tr("%1 · published %2 with LumiViz %3 · %4, %5")
                           .arg(capitalized(packageKindWord(m_content.kind)),
                                m_content.exported.date().toString(QStringLiteral("yyyy-MM-dd")),
                                m_content.appVersion.isEmpty() ? QStringLiteral("?") : m_content.appVersion,
                                countWord(number, tr("file"), tr("files")), sizeAsText(size)));
        below->setEnabled(false);
    }
    else
    {
        below->setText(tr("%1 cannot be imported.\n%2").arg(QDir::toNativeSeparators(file), m_content.errorText));
    }
    texts->addWidget(below);
    header->addLayout(texts, 1);
    outer->addLayout(header);
}

void ImportPackageDialog::buildSameNames()
{
    m_sameNames = new QTreeWidget(this);
    m_sameNames->setObjectName(QStringLiteral("importPackageSameNames"));
    m_sameNames->setColumnCount(4);
    m_sameNames->setHeaderLabels({tr("Name"), tr("Yours"), tr("In the package"), tr("Use")});
    m_sameNames->setRootIsDecorated(false);
    m_sameNames->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_sameNames->header()->setStretchLastSection(true);
    m_sameNames->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_sameNames->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);

    for (const pk::PackageFile& d : m_content.files)
    {
        if (d.state != ds::State::NameTaken) continue;
        auto* row = new QTreeWidgetItem(m_sameNames, {d.name + QLatin1Char('\n') + packageKindWord(d.kind)});
        row->setIcon(0, fileIconForExtension(extensionOf(d.kind, d.filePath)));

        const auto side = [this, &d](bool own) {
            auto* field = new QWidget(m_sameNames);
            auto* series = new QHBoxLayout(field);
            series->setContentsMargins(2, 2, 2, 2);
            if (d.kind == pk::Kind::Contour)
            {
                lumi::shape::Drawing z;
                const bool present = own ? lumi::shape::getDrawing(QStringLiteral("user:") + d.name, z)
                                       : lumi::shape::fromJson(QJsonDocument::fromJson(pk::packageData(m_file, d.filePath)).object(), z);
                auto* image = new QLabel(field);
                if (present) image->setPixmap(shapeImage(z, 36, palette().color(QPalette::Text)));
                series->addWidget(image);
            }
            else if (d.kind == pk::Kind::Sample || d.kind == pk::Kind::Instrument)
            {
                auto* performance = new QToolButton(field);
                performance->setText(QStringLiteral("▶"));
                performance->setObjectName(own ? QStringLiteral("playMine_") + d.name : QStringLiteral("playPackage_") + d.name);
                performance->setToolTip(own ? tr("Play yours") : tr("Play the one in the package"));
                connect(performance, &QToolButton::clicked, this, [this, d, own] { audition(d, own); });
                series->addWidget(performance);
            }
            QString text = own ? QStringLiteral("%1, %2").arg(d.ownChanged.date().toString(QStringLiteral("yyyy-MM-dd")),
                                                                  sizeAsText(d.ownSize))
                                  : QStringLiteral("%1").arg(sizeAsText(d.size));
            if (own)
            {
                const int users = userCount(d.kind, d.name);
                if (users > 0) text += QLatin1Char('\n') + tr("used by %1").arg(users);
            }
            else if (!d.namedBy.isEmpty())
            {
                text += QLatin1Char('\n') + tr("used by %1").arg(d.namedBy.join(QStringLiteral(", ")));
            }
            series->addWidget(new QLabel(text, field), 1);
            return field;
        };
        m_sameNames->setItemWidget(row, 1, side(true));
        m_sameNames->setItemWidget(row, 2, side(false));

        auto* choice = new QComboBox(m_sameNames);
        choice->setObjectName(QStringLiteral("use_") + d.filePath);
        choice->addItem(tr("Keep both → %1").arg(pk::keepBothName(m_content, d)), static_cast<int>(ds::Choice::Both));
        choice->addItem(tr("Replace mine"), static_cast<int>(ds::Choice::Imported));
        choice->addItem(tr("Use mine"), static_cast<int>(ds::Choice::Mine));
        choice->setToolTip(tr("Keep both: the package's file gets a new name, and everything in the package names it. "
                            "Use mine: the package uses yours."));
        connect(choice, &QComboBox::currentIndexChanged, this, [this] { updateSum(); });
        m_sameNames->setItemWidget(row, 3, choice);
        m_selection[d.filePath] = choice;
    }
}

void ImportPackageDialog::audition(const pk::PackageFile& d, bool own)
{
    if (own)
    {
        emit auditionRequested(static_cast<int>(d.kind), d.ownFile);
        return;
    }
    if (!m_preview) m_preview = std::make_unique<QTemporaryDir>();
    if (!m_preview->isValid()) return;
    const QString filePath = QDir(m_preview->path()).filePath(QFileInfo(d.filePath).fileName());
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) return;
    file.write(pk::packageData(m_file, d.filePath));
    file.close();
    emit auditionRequested(static_cast<int>(d.kind), filePath);
}

void ImportPackageDialog::updateSum()
{
    if (m_sum == nullptr) return;
    int both = 0, replace = 0, mine = 0;
    for (const auto& [filePath, box] : m_selection)
    {
        switch (static_cast<ds::Choice>(box->currentData().toInt()))
        {
            case ds::Choice::Both: ++both; break;
            case ds::Choice::Imported: ++replace; break;
            case ds::Choice::Mine: ++mine; break;
        }
    }
    QStringList parts;
    if (both > 0)
        parts << tr("Keep both renames %1; the package's %2 will name them")
                     .arg(countWord(both, tr("file"), tr("files")), packageKindWord(m_content.kind));
    if (replace > 0) parts << tr("Replace mine overwrites %1 of yours").arg(countWord(replace, tr("file"), tr("files")));
    if (mine > 0) parts << tr("Use mine keeps %1 of yours").arg(countWord(mine, tr("file"), tr("files")));
    m_sum->setText(parts.join(QStringLiteral(". ")) + QLatin1Char('.'));
}

QStringList ImportPackageDialog::hints() const
{
    return m_hints;
}

void ImportPackageDialog::setChoice(const QString& filePath, ds::Choice choice)
{
    const auto it = m_selection.find(filePath);
    if (it == m_selection.end()) return;
    it->second->setCurrentIndex(it->second->findData(static_cast<int>(choice)));
}

ds::Choice ImportPackageDialog::choice(const QString& filePath) const
{
    const auto it = m_selection.find(filePath);
    return it == m_selection.end() ? ds::Choice::Both : static_cast<ds::Choice>(it->second->currentData().toInt());
}

void ImportPackageDialog::setAll(ds::Choice choice)
{
    for (const auto& [filePath, box] : m_selection) box->setCurrentIndex(box->findData(static_cast<int>(choice)));
    if (m_all != nullptr) m_all->setCurrentIndex(m_all->findData(static_cast<int>(choice)));
    updateSum();
}

QString ImportPackageDialog::sum() const
{
    return m_sum != nullptr ? m_sum->text() : QString();
}

void ImportPackageDialog::setTarget(const QString& filePath)
{
    if (m_target != nullptr) m_target->setText(QDir::toNativeSeparators(filePath));
}

QString ImportPackageDialog::target() const
{
    return m_target != nullptr ? QDir::fromNativeSeparators(m_target->text().trimmed()) : QString();
}

void ImportPackageDialog::setOpenAfterImport(bool on)
{
    if (m_openAfterImport != nullptr) m_openAfterImport->setChecked(on);
}

bool ImportPackageDialog::openAfterImport() const
{
    return m_openAfterImport != nullptr && m_openAfterImport->isChecked();
}

pk::PackageResult ImportPackageDialog::execute()
{
    pk::PackageSelection choice;
    for (const auto& [filePath, box] : m_selection) choice.perFile[filePath] = static_cast<ds::Choice>(box->currentData().toInt());
    choice.target = target();
    choice.rate = m_rate;
    const pk::PackageResult result = pk::importPackage(m_file, choice);
    if (result.ok && m_content.needsTarget())
    {
        QSettings appSettings;
        QSettings& e = m_settings != nullptr ? *m_settings : appSettings;
        e.setValue(QLatin1String(kLastImportFolder), QFileInfo(choice.target).absolutePath());
    }
    return result;
}

QString ImportPackageDialog::frozenMessage(const pk::PackageResult& result)
{
    if (result.frozenClips <= 0) return {};
    const QString ready = tr("Frozen clips: %1 of %2 ready to play").arg(result.frozenReady).arg(result.frozenClips);
    const int toCompute = result.frozenClips - result.frozenReady;
    return toCompute > 0 ? ready + tr(" — %1 will be computed here").arg(toCompute) : ready;
}

void ImportPackageDialog::importData()
{
    if (m_content.needsTarget() && QFileInfo::exists(target()) &&
        QMessageBox::question(this, windowTitle(), tr("%1 exists. Replace it?").arg(QDir::toNativeSeparators(target()))) !=
            QMessageBox::Yes)
        return;
    const pk::PackageResult result = execute();
    if (!result.ok)
    {
        QMessageBox::warning(this, windowTitle(), tr("Could not import.\n%1").arg(result.errorText));
        return;
    }
    QStringList parts;
    if (result.fresh > 0) parts << tr("%1 new").arg(result.fresh);
    if (result.renamed > 0)
        parts << tr("%1 renamed (%2)").arg(result.renamed).arg(result.renamings.join(QStringLiteral(", ")));
    if (result.replaced > 0) parts << tr("%1 replaced").arg(result.replaced);
    if (result.ownTaken > 0) parts << tr("%1 of yours used").arg(result.ownTaken);
    if (result.same > 0) parts << tr("%1 already here").arg(result.same);
    QString message = tr("Imported %1: %2.").arg(m_content.title, parts.join(QStringLiteral(", ")));
    if (const QString frozen = frozenMessage(result); !frozen.isEmpty()) message += QLatin1Char('\n') + frozen;
    QMessageBox::information(this, windowTitle(), message);
    if (openAfterImport() && !result.mainFile.isEmpty()) emit openRequested(static_cast<int>(m_content.kind), result.mainFile);
    accept();
}

// =============================================================================

void showPublish(QWidget* parent, const QString& file, const FreezeAudio& tone)
{
    pk::FoundItem foundItem = pk::collect(file);
    if (!foundItem.ok)
    {
        QMessageBox::warning(parent, QObject::tr("Publish"),
                             QObject::tr("%1 cannot be published.\n%2").arg(QDir::toNativeSeparators(file), foundItem.errorText));
        return;
    }
    PublishDialog dialog(std::move(foundItem), parent, nullptr, tone);
    dialog.exec();
}

void showPublishFile(QWidget* parent, const FreezeAudio& tone)
{
    QSettings settings;
    QStringList samples;
    for (const QString& extension : lp::sampleExtensions()) samples << QStringLiteral("*.") + extension;
    const QString file = QFileDialog::getOpenFileName(
        parent, QObject::tr("Publish a file"), startFolder(settings, kLastSourceFolder),
        QObject::tr("Loops, instruments, kits, shapes, patterns, clips, tracks (*.lvloop *.lvinst *.lvkit *.lvcontour "
                    "*.lvpattern *.lvclip *.lvtrack);;Samples (%1);;All files (*)")
            .arg(samples.join(QLatin1Char(' '))));
    if (file.isEmpty()) return;
    settings.setValue(QLatin1String(kLastSourceFolder), QFileInfo(file).absolutePath());
    showPublish(parent, file, tone);
}

void publishFromWindow(QWidget* parent, pk::Kind kind, const QString& file, bool unsaved,
                               const std::function<QString()>& save, const FreezeAudio& tone)
{
    const QString title = QObject::tr("Publish %1").arg(packageKindWord(kind));
    QString filePath = file;
    if (unsaved || filePath.isEmpty())
    {
        if (save)
        {
            const auto response = QMessageBox::question(
                parent, title,
                filePath.isEmpty() ? QObject::tr("Publish takes the saved %1. Save it now?").arg(packageKindWord(kind))
                               : QObject::tr("Publish takes the saved %1 — your latest changes aren't in it. Save them now?")
                                     .arg(packageKindWord(kind)),
                filePath.isEmpty() ? QMessageBox::Save | QMessageBox::Cancel
                               : QMessageBox::Save | QMessageBox::Ignore | QMessageBox::Cancel);
            if (response == QMessageBox::Cancel) return;
            if (response == QMessageBox::Save)
            {
                filePath = save();
                if (filePath.isEmpty()) return;
            }
        }
        else if (filePath.isEmpty())
        {
            QMessageBox::information(parent, title,
                                     QObject::tr("This %1 has no file of its own: it is built in, or not saved yet. "
                                                 "Built-in ones come with every LumiViz. To pass on a changed one, "
                                                 "save a copy first (Save as...).")
                                         .arg(packageKindWord(kind)));
            return;
        }
        else if (QMessageBox::question(parent, title,
                                       QObject::tr("Publish takes the saved %1 — your latest changes aren't in it. "
                                                   "Publish the saved one?")
                                           .arg(packageKindWord(kind))) != QMessageBox::Yes)
        {
            return;
        }
    }
    showPublish(parent, filePath, tone);
}

void showImportPackage(QWidget* parent, const QString& selected, IEventBus* bus, int rate)
{
    QString file = selected;
    if (file.isEmpty())
    {
        QSettings settings;
        file = QFileDialog::getOpenFileName(parent, QObject::tr("Import package"),
                                             startFolder(settings, kLastImportFolder),
                                             QObject::tr("LumiViz package (*%1);;All files (*)").arg(QLatin1String(ds::kExtension)));
        if (file.isEmpty()) return;
        settings.setValue(QLatin1String(kLastImportFolder), QFileInfo(file).absolutePath());
    }
    if (!pk::isPackage(file))
    {
        // a data backup: the Import data dialog (P8 a)
        const QString folder = ds::userFolder();
        DataImportDialog dialog(file, folder, parent);
        if (!dialog.content().ok)
        {
            QMessageBox::warning(parent, QObject::tr("Import package"),
                                 QObject::tr("%1 cannot be imported.\n%2")
                                     .arg(QDir::toNativeSeparators(file), dialog.content().errorText));
            return;
        }
        if (dialog.exec() == QDialog::Accepted && bus != nullptr) bus->publish(UserDataImportedEvent{});
        return;
    }
    ImportPackageDialog dialog(file, parent, nullptr, rate);
    if (bus != nullptr)
    {
        QObject::connect(&dialog, &ImportPackageDialog::auditionRequested, &dialog, [bus](int kind, const QString& filePath) {
            bus->publish(PreviewSoundFileEvent(static_cast<pk::Kind>(kind) == pk::Kind::Instrument, filePath.toStdString()));
        });
        QObject::connect(&dialog, &ImportPackageDialog::openRequested, &dialog, [bus](int kind, const QString& filePath) {
            if (static_cast<pk::Kind>(kind) == pk::Kind::Loop) bus->publish(LoadLoopEvent(filePath.toStdString()));
        });
    }
    // afterwards open lists reload, caches are dropped (S125); a loop that
    // openRequested has already loaded read the new files anyway
    if (dialog.exec() == QDialog::Accepted && bus != nullptr) bus->publish(UserDataImportedEvent{});
}

}  // namespace lumi::ui
