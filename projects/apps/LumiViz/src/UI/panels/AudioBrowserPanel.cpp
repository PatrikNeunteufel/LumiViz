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
                if (job != m_coverJob) return;  // alter Ordner
                if (QListWidgetItem* item = m_entryByPath.value(filePath))
                    item->setIcon(QIcon(QPixmap::fromImage(image)));
            });

    // S93 (Wunsch Patrik, wie im Effect Browser): der laufende Titel wird
    // gemerkt und markiert, der Browser wechselt aber nie von selbst den
    // Ordner — dafuer gibt es den Knopf ◎.
    if (auto* player = services.tryResolve<IAudioPlayer>())
        if (player->hasTrack()) m_current = player->currentTrack().filePath;

    setupUI();
    refresh();

    if (auto* bus = eventBus())
        m_titleSubscription = bus->subscribeScoped<TrackChangedEvent>(
            [this](const TrackChangedEvent& e) { rememberCurrentTitle(e.track.filePath); });
}

// Hier, nicht im Header: CoverLader ist dort nur vorwaerts deklariert.
AudioBrowserPanel::~AudioBrowserPanel() = default;

int AudioBrowserPanel::preferredArea() const
{
    return Qt::RightDockWidgetArea;
}

void AudioBrowserPanel::onActivate()
{
    // Neu listen: die Engine kennt ihre Plugin-Endungen erst nach dem Start.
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
    // Sofort merken — nicht erst in saveState(), das nicht jeder Weg erreicht.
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

    // S109 (Wunsch Patrik): die Loops des Ordners, hinter den Songs — der
    // Doppelklick laedt sie ins Loop-Panel.
    // S120 (Entscheid Patrik A1): das Datei-Icon der Loops, die Marke mit
    // Schritt-Raster; fehlt die Datei, bleibt der Kreispfeil des Systems.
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

    // Cover im Hintergrund nachladen, von oben nach unten; ein neuer Auftrag
    // bricht den alten ab. Doppelte Kante: scharf auf HiDPI-Schirmen.
    m_coverJob = m_coverLoader->load(coverPaths, kIconEdge * 2);

    onSearchChanged(m_pSearchEdit->text());
    // Den laufenden Titel markieren, sooft die Liste neu entsteht (S93).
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
        m_pSearchEdit->clear();  // ein Suchtext verdeckt ihn
        markCurrentTitle();
    }
    return isStopped();
}

void AudioBrowserPanel::updateJumpButton()
{
    if (m_pJumpButton == nullptr) return;
    const bool da = !m_current.isEmpty();
    m_pJumpButton->setEnabled(da);
    m_pJumpButton->setToolTip(
        da ? tr("Jump to the current song: show its folder and mark it\n%1")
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
            // Entscheid 2a: an die Playlist haengen und abspielen (steht sie
            // schon drin: dorthin springen).
            if (lumi::ui::playFiles(services(), {path}))
                setStatus(tr("▶ %1").arg(QFileInfo(path).fileName()));
            else
                setStatus(tr("✗ %1 — could not be played").arg(QFileInfo(path).fileName()));
            return;
        case Type_Loop:
            // S109: ins Loop-Panel — es fragt selbst nach Ungespeichertem und kommt nach vorn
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

    // S93: wie im Effect Browser — in den Ordner des laufenden Titels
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

    // Ziehen: in die Playlist, auf Player oder Visualisierung (S84).
    auto* list = new lumi::ui::FileList(this);
    list->pathToDrag = [](const QListWidgetItem* item) {
        // auch ein Loop reist als Datei-URL: wer ihn nicht kennt, nimmt ihn nicht an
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
