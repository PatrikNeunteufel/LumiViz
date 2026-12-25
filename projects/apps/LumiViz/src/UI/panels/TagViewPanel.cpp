/**
 ****************************************************************************************
 * @file   TagViewPanel.cpp
 * @brief  Tags and cover of the running title (display only)
 ****************************************************************************************
 */

#include "UI/panels/TagViewPanel.hpp"

#include "audio/LyricsSource.hpp"
#include "audio/AlbumCover.hpp"
#include "audio/IAudioPlayer.hpp"
#include "composer/AppConnection.hpp"  // Composer seam N15: the running song when the panel is shown
#include "services/IEventBus.hpp"
#include "services/ServiceContainer.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"  // Lyrics of the running title (S88)

#include <QDir>
#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QStringList>
#include <QTimer>
#include <QVBoxLayout>

TagViewPanel::TagViewPanel(ServiceContainer& services, QWidget* parent)
    : PanelBase(services, QStringLiteral("tag_view"), tr("Tag View"), parent)
{
    setupUI();
    showState(TrackInfo{});
}

int TagViewPanel::preferredArea() const
{
    return Qt::RightDockWidgetArea;
}

QLabel* TagViewPanel::row(const char* name, const QString& label)
{
    auto* value = new QLabel(this);
    value->setObjectName(QLatin1String(name));
    value->setWordWrap(true);
    // selectable and copyable: whoever wants to check a tag also wants to grab it
    value->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    m_form->addRow(label, value);
    return value;
}

void TagViewPanel::setupUI()
{
    auto* layout = new QVBoxLayout(this);

    m_cover = new QLabel(this);
    m_cover->setObjectName(QStringLiteral("tagCover"));
    m_cover->setAlignment(Qt::AlignCenter);
    m_cover->setMinimumHeight(64);
    layout->addWidget(m_cover);

    m_form = new QFormLayout();
    layout->addLayout(m_form);
    m_title = row("tagTitle", tr("Title"));
    m_artist = row("tagArtist", tr("Artist"));
    m_album = row("tagAlbum", tr("Album"));
    m_year = row("tagYear", tr("Year"));
    m_genre = row("tagGenre", tr("Genre"));
    m_track = row("tagTrack", tr("Track"));
    m_file = row("tagFile", tr("File"));
    m_format = row("tagFormat", tr("Format"));

    // S88: the lyrics of the running title as the lyrics node carries them
    m_lyricsSource = row("tagLyricsSource", tr("Lyrics"));
    m_lyrics = new QPlainTextEdit(this);
    m_lyrics->setObjectName(QStringLiteral("tagLyrics"));
    m_lyrics->setReadOnly(true);
    m_lyrics->setPlaceholderText(tr("No lyrics for this track"));
    layout->addWidget(m_lyrics, 1);

    m_clock = new QTimer(this);
    m_clock->setInterval(500);
    connect(m_clock, &QTimer::timeout, this, &TagViewPanel::showLyrics);
}

void TagViewPanel::showLyrics()
{
    const auto s = MultiEffectVisualizer::lyrics();
    QString source = QStringLiteral("—");
    QString text;
    if (!s.empty())
    {
        source = QStringLiteral("%1 · %2 · %3")
                     .arg(lumi::audio::shownLyricsSource(s.source),
                          s.synced ? tr("synced") : tr("not synced"),
                          tr("%n line(s)", nullptr, static_cast<int>(s.rows.size())));
        QStringList rows;
        rows.reserve(static_cast<qsizetype>(s.rows.size()));
        for (const auto& z : s.rows) rows << QString::fromStdString(z.text);
        text = rows.join(QLatin1Char('\n'));
    }
    // set only on change — otherwise the scroll position jumps twice per second
    if (m_lyricsSource->text() != source) m_lyricsSource->setText(source);
    if (m_lyrics->toPlainText() != text) m_lyrics->setPlainText(text);
}

void TagViewPanel::showState(const TrackInfo& track)
{
    // "—" instead of empty: a missing tag should be visible as missing
    const auto orDash = [](const QString& s) { return s.isEmpty() ? QStringLiteral("—") : s; };
    const bool loaded = !track.filePath.isEmpty();

    m_title->setText(orDash(track.title));
    m_artist->setText(orDash(track.artist));
    m_album->setText(orDash(track.album));
    m_year->setText(orDash(track.year));
    m_genre->setText(orDash(track.genre));
    m_track->setText(orDash(track.trackNumber));
    m_file->setText(loaded ? QDir::toNativeSeparators(track.filePath) : orDash(QString()));
    m_file->setToolTip(loaded ? QDir::toNativeSeparators(track.filePath) : QString());

    QStringList format;
    if (track.durationMs > 0)
    {
        const int s = track.durationMs / 1000;
        format << QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
    }
    if (track.sampleRate > 0) format << tr("%1 Hz").arg(track.sampleRate);
    if (track.channels > 0) format << tr("%n channel(s)", nullptr, track.channels);
    if (track.bitrate > 0) format << tr("%1 kbps").arg(track.bitrate);
    m_format->setText(orDash(format.join(QStringLiteral(" · "))));

    // Cover: embedded, otherwise the folder image (as in the Audio Browser)
    const QImage image = loaded ? lumi::audio::coverPreview(track.filePath, kCoverEdge)
                                : QImage();
    if (image.isNull())
    {
        m_cover->setPixmap(QPixmap());
        m_cover->setText(loaded ? tr("No cover") : tr("No track loaded"));
    }
    else
    {
        m_cover->setText(QString());
        m_cover->setPixmap(QPixmap::fromImage(image));
    }
}

void TagViewPanel::onActivate()
{
    if (IEventBus* bus = eventBus())
    {
        m_eventSubscriptions.push_back(bus->subscribeScoped<TrackChangedEvent>(
            [this](const TrackChangedEvent& e) { showState(e.track); }));
    }
    // catch up on the running title when shown
    if (auto* player = services().tryResolve<IAudioPlayer>())
        showState(player->hasTrack() ? player->currentTrack() : TrackInfo{});
    // Composer seam N15 (docs/ui/Composer_Konzept.md §12.2): if the
    // Composer leads the audio, the running title is the running song of the
    // composition — not that of the (paused) player.
    if (const lumi::composer::AudioState status = lumi::composer::audioState(); status.isLeading && status.hasSong)
        showState(status.song);
    showLyrics();
    m_clock->start();
}

void TagViewPanel::onDeactivate()
{
    m_clock->stop();
    m_eventSubscriptions.clear();
}
