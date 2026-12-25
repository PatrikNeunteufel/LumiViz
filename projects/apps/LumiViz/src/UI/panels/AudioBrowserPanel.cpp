/**
 ****************************************************************************************
 * @file   AudioBrowserPanel.cpp
 * @brief  AudioBrowserPanel implementation (S84)
 ****************************************************************************************
 */

#include "UI/panels/AudioBrowserPanel.hpp"
#include "UI/widgets/AudioFiles.hpp"
#include "UI/widgets/FileList.hpp"
#include "UI/widgets/PresetTypeIcons.hpp"
#include "audio/AlbumCover.hpp"
#include "audio/AudioEvents.hpp"
#include "audio/IAudioPlayer.hpp"
#include "services/IEventBus.hpp"
#include "services/ServiceContainer.hpp"
#include "services/events/UIEvents.hpp"

#include <QIcon>
#include <QImage>
#include <QPixmap>

#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QStyle>
#include <QVBoxLayout>

#include <BasicLogger.h>

AudioBrowserPanel::AudioBrowserPanel(ServiceContainer& services, QWidget* parent)
    : PanelBase(services, QStringLiteral("audio_browser"), tr("Audio Browser"), parent)
{
    QSettings settings;
    settings.beginGroup(settingsPrefix());
    QString start = settings.value(QStringLiteral("lastDir")).toString();
    settings.endGroup();
    if (start.isEmpty() || !QDir(start).exists())
        start = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    if (start.isEmpty() || !QDir(start).exists()) start = QDir::homePath();
    m_dir = QDir(start);

    m_coverLoader = std::make_unique<lumi::audio::CoverLoader>();
    connect(m_coverLoader.get(), &lumi::audio::CoverLoader::loaded, this,
            [this](int job, const QString& filePath, const QImage& image) {
                if (job != m_coverJob) return;  // old folder
                if (QListWidgetItem* item = m_entryByPath.value(filePath))
                    item->setIcon(QIcon(QPixmap::fromImage(image)));
            });

    // S93 (request Patrik, as in the Effect Browser): the running track is
    // remembered and marked, but the browser never changes the folder
    // by itself — there is the ◎ button for that.
    if (auto* player = services.tryResolve<IAudioPlayer>())
        if (player->hasTrack()) m_current = player->currentTrack().filePath;

    setupUI();
    refresh();

    if (auto* bus = eventBus())
        m_titleSubscription = bus->subscribeScoped<TrackChangedEvent>(
            [this](const TrackChangedEvent& e) { rememberCurrentTitle(e.track.filePath); });
}

// Here, not in the header: CoverLoader is only forward-declared there.
AudioBrowserPanel::~AudioBrowserPanel() = default;

int AudioBrowserPanel::preferredArea() const
{
    return Qt::RightDockWidgetArea;
}

void AudioBrowserPanel::onActivate()
{
    // List anew: the engine only knows its plugin extensions after startup.
    refresh();
}

// =============================================================================
// Navigation
// =============================================================================

void AudioBrowserPanel::navigateTo(const QString& dirPath)
{
    QDir target(dirPath);
    if (!target.exists())
    {
        setStatus(tr("Folder not found: %1").arg(dirPath));
        return;
    }
    target.makeAbsolute();
    m_dir = target;
    // Remember immediately — not only in saveState(), which not every path reaches.
    QSettings settings;
    settings.beginGroup(settingsPrefix());
    settings.setValue(QStringLiteral("lastDir"), m_dir.absolutePath());
    settings.endGroup();
    refresh();
}

void AudioBrowserPanel::refresh()
{
    if (m_pListWidget == nullptr) return;
    m_entryByPath.clear();
    m_pListWidget->clear();
    m_pPathEdit->setText(m_dir.absolutePath());

    const QIcon dirIcon = style()->standardIcon(QStyle::SP_DirIcon);
    const QIcon fileIcon = style()->standardIcon(QStyle::SP_FileIcon);
    const QIcon upIcon = style()->standardIcon(QStyle::SP_FileDialogToParent);
    const auto notDraggable = [](QListWidgetItem* item) {
        item->setFlags(item->flags() & ~Qt::ItemIsDragEnabled);
    };

    if (!m_dir.isRoot())
    {
        auto* up = new QListWidgetItem(upIcon, QStringLiteral(".."), m_pListWidget);
        up->setData(Qt::UserRole, m_dir.absolutePath());
        up->setData(Qt::UserRole + 1, Type_Up);
        notDraggable(up);
    }

    const QFileInfoList dirs =
        m_dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo& fi : dirs)
    {
        auto* item = new QListWidgetItem(dirIcon, fi.fileName(), m_pListWidget);
        item->setData(Qt::UserRole, fi.absoluteFilePath());
        item->setData(Qt::UserRole + 1, Type_Dir);
        item->setToolTip(fi.absoluteFilePath());
        notDraggable(item);
    }

    QStringList filter;
    for (const QString& e : lumi::ui::audioExtensions(services()))
        filter << QStringLiteral("*.") + e;
    const QFileInfoList files =
        m_dir.entryInfoList(filter, QDir::Files, QDir::Name | QDir::IgnoreCase);
    QStringList coverPaths;
    for (const QFileInfo& fi : files)
    {
        const QIcon type = lumi::ui::audioTypeIcon(fi.suffix());
        auto* item =
            new QListWidgetItem(type.isNull() ? fileIcon : type, fi.fileName(), m_pListWidget);
        item->setData(Qt::UserRole, fi.absoluteFilePath());
        item->setData(Qt::UserRole + 1, Type_Audio);
        item->setToolTip(fi.absoluteFilePath());
        m_entryByPath.insert(fi.absoluteFilePath(), item);
        coverPaths.append(fi.absoluteFilePath());
    }

    // S109 (request Patrik): the loops of the folder, after the songs — the
    // double-click loads them into the Loop panel.
    // S120 (decision Patrik A1): the file icon of the loops, the logo with the
    // step grid; if the file is missing, the circular arrow of the system stays.
    const QIcon loopMarker = lumi::ui::fileKindIcon(QLatin1String(kLoopExtension));
    const QIcon loopIcon = loopMarker.isNull() ? style()->standardIcon(QStyle::SP_BrowserReload) : loopMarker;
    const QFileInfoList loops = m_dir.entryInfoList({QStringLiteral("*.") + QLatin1String(kLoopExtension)}, QDir::Files,
                                                    QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo& fi : loops)
    {
        auto* item = new QListWidgetItem(loopIcon, fi.fileName(), m_pListWidget);
        item->setData(Qt::UserRole, fi.absoluteFilePath());
        item->setData(Qt::UserRole + 1, Type_Loop);
        item->setToolTip(tr("%1\nDouble-click: load into the Loop panel").arg(fi.absoluteFilePath()));
    }

    // Load covers in the background, from top to bottom; a new job
    // cancels the old one. Double edge length: sharp on HiDPI screens.
    m_coverJob = m_coverLoader->load(coverPaths, kIconEdge * 2);

    onSearchChanged(m_pSearchEdit->text());
    // Mark the running track whenever the list is rebuilt (S93).
    markCurrentTitle();
    setStatus(loops.isEmpty() ? tr("%1 audio file(s) · %2 folder(s)").arg(files.size()).arg(dirs.size())
                              : tr("%1 audio file(s) · %2 loop(s) · %3 folder(s)")
                                    .arg(files.size())
                                    .arg(loops.size())
                                    .arg(dirs.size()));
}

void AudioBrowserPanel::rememberCurrentTitle(const QString& filePath)
{
    m_current = filePath;
    updateJumpButton();
    if (m_pListWidget == nullptr) return;
    if (m_current.isEmpty())
        m_pListWidget->setCurrentRow(-1);
    else
        markCurrentTitle();
}

void AudioBrowserPanel::markCurrentTitle()
{
    if (m_current.isEmpty() || m_pListWidget == nullptr) return;
    const QFileInfo wanted(m_current);
    for (int row = 0; row < m_pListWidget->count(); ++row)
    {
        QListWidgetItem* item = m_pListWidget->item(row);
        if (item->data(Qt::UserRole + 1).toInt() != Type_Audio) continue;
        if (QFileInfo(item->data(Qt::UserRole).toString()) != wanted) continue;
        m_pListWidget->setCurrentRow(row);
        m_pListWidget->scrollToItem(item);
        return;
    }
}

bool AudioBrowserPanel::jumpToCurrentTitle()
{
    if (m_current.isEmpty() || !QFileInfo::exists(m_current))
    {
        setStatus(tr("No current song to jump to"));
        return false;
    }
    const auto isStopped = [this] {
        const QListWidgetItem* item = m_pListWidget->currentItem();
        return item != nullptr && !item->isHidden() &&
               QFileInfo(item->data(Qt::UserRole).toString()) == QFileInfo(m_current);
    };
    m_pListWidget->setCurrentRow(-1);
    navigateTo(QFileInfo(m_current).absolutePath());
    if (!isStopped())
    {
        m_pSearchEdit->clear();  // a search text hides it
        markCurrentTitle();
    }
    return isStopped();
}

void AudioBrowserPanel::updateJumpButton()
{
    if (m_pJumpButton == nullptr) return;
    const bool present = !m_current.isEmpty();
    m_pJumpButton->setEnabled(present);
    m_pJumpButton->setToolTip(
        present ? tr("Jump to the current song: show its folder and mark it\n%1")
                 .arg(QDir::toNativeSeparators(m_current))
           : tr("Jump to the current song (none is loaded)"));
}

// =============================================================================
// Slots
// =============================================================================

void AudioBrowserPanel::onItemDoubleClicked(QListWidgetItem* item)
{
    if (item == nullptr) return;
    const QString path = item->data(Qt::UserRole).toString();
    switch (item->data(Qt::UserRole + 1).toInt())
    {
        case Type_Up: onUpClicked(); return;
        case Type_Dir: navigateTo(path); return;
        case Type_Audio:
            // Decision 2a: append to the playlist and play (if it is already
            // in there: jump to it).
            if (lumi::ui::playFiles(services(), {path}))
                setStatus(tr("▶ %1").arg(QFileInfo(path).fileName()));
            else
                setStatus(tr("✗ %1 — could not be played").arg(QFileInfo(path).fileName()));
            return;
        case Type_Loop:
            // S109: into the Loop panel — it asks about unsaved changes itself and comes to the front
            if (auto* bus = eventBus())
            {
                bus->publish(LoadLoopEvent{path.toStdString()});
                setStatus(tr("↺ loading loop %1").arg(QFileInfo(path).fileName()));
            }
            return;
        default: return;
    }
}

void AudioBrowserPanel::onUpClicked()
{
    QDir up = m_dir;
    if (up.cdUp()) navigateTo(up.absolutePath());
}

void AudioBrowserPanel::onBrowseClicked()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Choose music folder"),
                                                          m_dir.absolutePath());
    if (!dir.isEmpty()) navigateTo(dir);
}

void AudioBrowserPanel::onPathEntered()
{
    navigateTo(m_pPathEdit->text().trimmed());
}

void AudioBrowserPanel::onSearchChanged(const QString& text)
{
    for (int i = 0; i < m_pListWidget->count(); ++i)
    {
        auto* item = m_pListWidget->item(i);
        const bool isUp = item->data(Qt::UserRole + 1).toInt() == Type_Up;
        item->setHidden(!(isUp || text.isEmpty() ||
                          item->text().contains(text, Qt::CaseInsensitive)));
    }
}

void AudioBrowserPanel::setStatus(const QString& text)
{
    if (m_pStatusLabel != nullptr) m_pStatusLabel->setText(text);
}

// =============================================================================
// UI Setup
// =============================================================================

void AudioBrowserPanel::setupUI()
{
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(4, 4, 4, 4);
    mainLayout->setSpacing(4);

    auto* navLayout = new QHBoxLayout();
    m_pUpButton = new QPushButton(this);
    m_pUpButton->setIcon(style()->standardIcon(QStyle::SP_FileDialogToParent));
    m_pUpButton->setToolTip(tr("Up one folder"));
    m_pUpButton->setFixedWidth(32);
    navLayout->addWidget(m_pUpButton);

    m_pPathEdit = new QLineEdit(this);
    m_pPathEdit->setPlaceholderText(tr("Folder path…"));
    navLayout->addWidget(m_pPathEdit, 1);

    m_pBrowseButton = new QPushButton(this);
    m_pBrowseButton->setIcon(style()->standardIcon(QStyle::SP_DirOpenIcon));
    m_pBrowseButton->setToolTip(tr("Choose folder…"));
    m_pBrowseButton->setFixedWidth(32);
    navLayout->addWidget(m_pBrowseButton);

    // S93: as in the Effect Browser — to the folder of the running track
    m_pJumpButton = new QPushButton(QStringLiteral("◎"), this);
    m_pJumpButton->setObjectName(QStringLiteral("audioBrowserJump"));
    m_pJumpButton->setFixedWidth(32);
    navLayout->addWidget(m_pJumpButton);
    updateJumpButton();
    mainLayout->addLayout(navLayout);

    m_pSearchEdit = new QLineEdit(this);
    m_pSearchEdit->setPlaceholderText(tr("Filter…"));
    m_pSearchEdit->setClearButtonEnabled(true);
    mainLayout->addWidget(m_pSearchEdit);

    // Dragging: into the playlist, onto the player or the visualization (S84).
    auto* list = new lumi::ui::FileList(this);
    list->pathToDrag = [](const QListWidgetItem* item) {
        // a loop also travels as a file URL: whoever does not know it does not accept it
        const int type = item->data(Qt::UserRole + 1).toInt();
        return type == Type_Audio || type == Type_Loop ? item->data(Qt::UserRole).toString() : QString();
    };
    m_pListWidget = list;
    m_pListWidget->setObjectName(QStringLiteral("audioBrowserListe"));
    m_pListWidget->setAlternatingRowColors(true);
    m_pListWidget->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_pListWidget->setIconSize(QSize(kIconEdge, kIconEdge));
    m_pListWidget->setToolTip(
        tr("Double-click: add to the playlist and play. Drag: into the playlist, "
           "onto the player or the visualization. A loop (.lvloop) loads into the Loop panel."));
    mainLayout->addWidget(m_pListWidget, 1);

    m_pStatusLabel = new QLabel(this);
    m_pStatusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_pStatusLabel->setWordWrap(true);
    mainLayout->addWidget(m_pStatusLabel);

    connect(m_pListWidget, &QListWidget::itemDoubleClicked, this,
            &AudioBrowserPanel::onItemDoubleClicked);
    connect(m_pUpButton, &QPushButton::clicked, this, &AudioBrowserPanel::onUpClicked);
    connect(m_pBrowseButton, &QPushButton::clicked, this, &AudioBrowserPanel::onBrowseClicked);
    connect(m_pJumpButton, &QPushButton::clicked, this,
            [this] { (void)jumpToCurrentTitle(); });
    connect(m_pPathEdit, &QLineEdit::returnPressed, this, &AudioBrowserPanel::onPathEntered);
    connect(m_pSearchEdit, &QLineEdit::textChanged, this, &AudioBrowserPanel::onSearchChanged);
}
