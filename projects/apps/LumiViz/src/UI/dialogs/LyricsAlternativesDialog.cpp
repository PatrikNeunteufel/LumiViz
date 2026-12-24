/**
 ****************************************************************************************
 * @file   LyricsAlternativesDialog.cpp
 * @brief  Andere Fassungen eines Songtexts suchen, vergleichen und uebernehmen (S87)
 ****************************************************************************************
 */

#include "UI/dialogs/LyricsAlternativesDialog.hpp"

#include "visualizers/MultiEffectVisualizer.hpp"

#include <BasicLogger.h>

#include <QCheckBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSplitter>
#include <QSyntaxHighlighter>
#include <QTableWidget>
#include <QTextBlock>
#include <QVBoxLayout>

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace
{
using lumi::audio::LyricsCandidate;
namespace ly = lumi::multieffect::lyrics;

enum ColumnIndex { kTitle, kInterpret, kAlbum, kDuration, kSync, kLines, kRemark, kCount };

bool& searchOnOpen()
{
    static bool an = true;
    return an;
}

QString durationText(int seconds)
{
    return QStringLiteral("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QLatin1Char('0'));
}

/// Zeitmarke wie in der Datei: `[mm:ss.xx]`.
QString markerText(std::int64_t ms)
{
    return QStringLiteral("[%1:%2.%3]")
        .arg(ms / 60000, 2, 10, QLatin1Char('0'))
        .arg((ms / 1000) % 60, 2, 10, QLatin1Char('0'))
        .arg((ms % 1000) / 10, 2, 10, QLatin1Char('0'));
}

/// Der Text, wie er in der Datei stuende — eine Zeile je Textzeile, synchron
/// mit Zeitmarke davor (Block-Nummer = Zeilen-Index).
QString lrcText(const ly::Songtext& s)
{
    QString out;
    for (const ly::Zeile& z : s.zeilen)
    {
        if (z.zeitMs >= 0) out += markerText(z.zeitMs) + QLatin1Char(' ');
        out += QString::fromStdString(z.text) + QLatin1Char('\n');
    }
    return out;
}

/// Zeitmarken gedaempft, damit der Text lesbar bleibt und die Zeiten doch
/// zu sehen sind.
class LrcHighlighter : public QSyntaxHighlighter
{
public:
    using QSyntaxHighlighter::QSyntaxHighlighter;

protected:
    void highlightBlock(const QString& text) override
    {
        static const QRegularExpression time(QStringLiteral("^\\[\\d+:\\d+(?:[.:]\\d+)?\\]"));
        static const QRegularExpression word(QStringLiteral("<\\d+:\\d+(?:[.:]\\d+)?>"));
        static const QRegularExpression voice(
            QStringLiteral("(?<=\\] |^)(?:v1\\+v2|v1|v2|M|F|D):"),
            QRegularExpression::CaseInsensitiveOption);
        QTextCharFormat fTime;
        fTime.setForeground(QColor(0x5A, 0x8F, 0xD6));
        QTextCharFormat fVoice;
        fVoice.setForeground(QColor(0xD6, 0x8A, 0x3C));
        fVoice.setFontWeight(QFont::Bold);
        const auto colorize = [&](const QRegularExpression& re, const QTextCharFormat& f) {
            auto it = re.globalMatch(text);
            while (it.hasNext())
            {
                const auto m = it.next();
                setFormat(static_cast<int>(m.capturedStart()),
                          static_cast<int>(m.capturedLength()), f);
            }
        };
        colorize(time, fTime);
        colorize(word, fTime);
        colorize(voice, fVoice);
    }
};
}  // namespace

void LyricsAlternativesDialog::setSearchOnOpen(bool an)
{
    searchOnOpen() = an;
}

LyricsAlternativesDialog::LyricsAlternativesDialog(const TrackInfo& track, qint64 currentId,
                                                   QWidget* parent)
    : QDialog(parent), m_track(track), m_currentId(currentId)
{
    setWindowTitle(tr("Lyrics Alternatives — %1").arg(track.title));
    resize(980, 680);
    auto* vl = new QVBoxLayout(this);

    // --- Kopf: fuer welchen Titel, wie lang er ist, wo er gerade spielt
    m_headPitch = new QLabel(this);
    m_headPitch->setObjectName(QStringLiteral("lyricsAltHeader"));
    m_headPitch->setWordWrap(true);
    QFont headerFont = m_headPitch->font();
    headerFont.setBold(true);
    m_headPitch->setFont(headerFont);
    vl->addWidget(m_headPitch);

    // --- Songwechsel: nie stillschweigend umschalten, sondern anbieten
    m_change = new QWidget(this);
    m_change->setObjectName(QStringLiteral("lyricsAltSwitch"));
    auto* wl = new QHBoxLayout(m_change);
    wl->setContentsMargins(0, 0, 0, 0);
    m_changeText = new QLabel(m_change);
    m_changeText->setWordWrap(true);
    auto* switchButton = new QPushButton(tr("Switch to the playing track"), m_change);
    switchButton->setObjectName(QStringLiteral("lyricsAltSwitchButton"));
    switchButton->setToolTip(tr("Searches the lyrics of the track that is playing now. Until then "
                            "this window keeps working for the track it was opened for."));
    wl->addWidget(m_changeText, 1);
    wl->addWidget(switchButton);
    m_change->setVisible(false);
    vl->addWidget(m_change);
    connect(switchButton, &QPushButton::clicked, this, &LyricsAlternativesDialog::takeRunningTitle);

    // --- Suchbegriffe: aus den Tags vorbelegt, frei aenderbar
    auto* form = new QFormLayout();
    m_title = new QLineEdit(track.title, this);
    m_title->setObjectName(QStringLiteral("lyricsAltTitle"));
    m_interpret = new QLineEdit(track.artist, this);
    m_interpret->setObjectName(QStringLiteral("lyricsAltArtist"));
    m_title->setToolTip(tr("Search term for the title — change it when the tag carries "
                           "additions such as \"(Feat. …)\" or \"(album version)\"."));
    form->addRow(tr("Title"), m_title);
    form->addRow(tr("Artist"), m_interpret);
    vl->addLayout(form);

    auto* searchRow = new QHBoxLayout();
    m_browse = new QPushButton(tr("Search"), this);
    m_browse->setObjectName(QStringLiteral("lyricsAltSearch"));
    m_browse->setToolTip(tr("Sends the two search terms to lrclib.net."));
    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("lyricsAltStatus"));
    m_status->setWordWrap(true);
    m_follow = new QCheckBox(tr("Follow playback"), this);
    m_follow->setObjectName(QStringLiteral("lyricsAltFollow"));
    m_follow->setChecked(true);
    m_follow->setToolTip(tr("Keeps the line at the playback position in view. The bar marks "
                            "it in every version shown."));
    searchRow->addWidget(m_browse);
    searchRow->addWidget(m_status, 1);
    searchRow->addWidget(m_follow);
    vl->addLayout(searchRow);

    // --- Kandidaten oben, Texte unten; der Griff dazwischen teilt die Hoehe
    auto* splitter = new QSplitter(Qt::Vertical, this);
    splitter->setObjectName(QStringLiteral("lyricsAltSplitter"));
    splitter->setChildrenCollapsible(false);
    m_table = new QTableWidget(0, kCount, splitter);
    m_table->setObjectName(QStringLiteral("lyricsAltTable"));
    m_table->setHorizontalHeaderLabels({tr("Title"), tr("Artist"), tr("Album"), tr("Duration"),
                                          tr("Timing"), tr("Lines"), tr("Note")});
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setToolTip(tr("Select up to three entries (Ctrl or Shift) to compare them side "
                             "by side. The version shown now is bold."));

    auto* texts = new QSplitter(Qt::Horizontal, splitter);
    texts->setChildrenCollapsible(false);
    for (int i = 0; i < kColumnCount; ++i)
    {
        Column& sp = m_columns[static_cast<std::size_t>(i)];
        sp.frame = new QWidget(texts);
        auto* sl = new QVBoxLayout(sp.frame);
        sl->setContentsMargins(0, 0, 0, 0);
        auto* headerRow = new QHBoxLayout();
        sp.header = new QLabel(sp.frame);
        sp.header->setObjectName(QStringLiteral("lyricsAltHead%1").arg(i));
        sp.header->setWordWrap(true);
        sp.useButton = new QPushButton(tr("Use these lyrics"), sp.frame);
        // die erste Spalte behaelt die Namen aus der einspaltigen Fassung
        sp.useButton->setObjectName(i == 0 ? QStringLiteral("lyricsAltUse")
                                        : QStringLiteral("lyricsAltUse%1").arg(i));
        sp.useButton->setToolTip(tr("Replaces the saved lyrics of this track. The previous "
                                 "version is not blocked."));
        sp.useButton->setEnabled(false);
        headerRow->addWidget(sp.header, 1);
        headerRow->addWidget(sp.useButton);
        sl->addLayout(headerRow);
        sp.text = new QPlainTextEdit(sp.frame);
        sp.text->setObjectName(i == 0 ? QStringLiteral("lyricsAltPreview")
                                      : QStringLiteral("lyricsAltPreview%1").arg(i));
        sp.text->setReadOnly(true);
        sp.text->setLineWrapMode(QPlainTextEdit::NoWrap);
        new LrcHighlighter(sp.text->document());
        sl->addWidget(sp.text, 1);
        connect(sp.useButton, &QPushButton::clicked, this, [this, i]() { applySelected(i); });
        sp.frame->setVisible(i == 0);
    }
    m_columns[0].text->setPlaceholderText(tr("Select an entry to read its lyrics."));
    splitter->setStretchFactor(0, 2);
    splitter->setStretchFactor(1, 3);
    vl->addWidget(splitter, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    vl->addWidget(buttons);

    connect(m_browse, &QPushButton::clicked, this, &LyricsAlternativesDialog::search);
    connect(m_title, &QLineEdit::returnPressed, this, &LyricsAlternativesDialog::search);
    connect(m_interpret, &QLineEdit::returnPressed, this, &LyricsAlternativesDialog::search);
    connect(m_table, &QTableWidget::itemSelectionChanged, this,
            &LyricsAlternativesDialog::selectionChanged);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &LyricsAlternativesDialog::send);
    // Kopfzeile, Balken und Titelwechsel laufen mit dem Player
    m_marker.setInterval(200);
    connect(&m_marker, &QTimer::timeout, this, &LyricsAlternativesDialog::refresh);
    m_marker.start();
    refresh();

    if (searchOnOpen() && !track.title.trimmed().isEmpty()) search();
}

void LyricsAlternativesDialog::refresh()
{
    const TrackInfo running = lumi::audio::runningTitle();
    const bool thisOne = running.filePath == m_track.filePath;
    const auto name = [](const TrackInfo& t) {
        return t.artist.isEmpty() ? t.title : QStringLiteral("%1 — %2").arg(t.artist, t.title);
    };

    // Kopf: Titel · Laenge · Spielzeit (nur solange dieser Titel laeuft)
    QString header = name(m_track);
    const int target = (m_track.durationMs + 500) / 1000;
    if (target > 0) header += QStringLiteral("  ·  ") + tr("length %1").arg(durationText(target));
    if (thisOne)
    {
        const int pos = static_cast<int>(
            std::max<std::int64_t>(0, MultiEffectVisualizer::playPositionMs()) / 1000);
        header += QStringLiteral("  ·  ") + tr("playing at %1").arg(durationText(pos));
    }
    if (m_headPitch->text() != header) m_headPitch->setText(header);

    // ein anderer Titel laeuft: sagen und den Wechsel anbieten
    const bool foreign = !thisOne && !running.filePath.isEmpty();
    if (foreign)
    {
        const QString text = tr("Now playing: %1 — this window still shows the lyrics "
                                "search for the track above.")
                                 .arg(name(running));
        if (m_changeText->text() != text) m_changeText->setText(text);
    }
    if (m_change->isVisibleTo(this) != foreign) m_change->setVisible(foreign);

    showPosition(thisOne ? MultiEffectVisualizer::playPositionMs() : -1);
}

void LyricsAlternativesDialog::takeRunningTitle()
{
    const TrackInfo running = lumi::audio::runningTitle();
    if (running.filePath.isEmpty() || running.filePath == m_track.filePath) return;
    m_track = running;
    m_currentId =
        lumi::audio::lrclibId(MultiEffectVisualizer::songtextAngaben().herkunft);
    setWindowTitle(tr("Lyrics Alternatives — %1").arg(m_track.title));
    m_title->setText(m_track.title);
    m_interpret->setText(m_track.artist);
    showCandidates({});  // die Liste gehoerte zum vorigen Titel
    m_status->clear();
    refresh();
    if (searchOnOpen() && !m_track.title.trimmed().isEmpty()) search();
}

QString LyricsAlternativesDialog::folder() const
{
    return m_folder.isEmpty() ? lumi::audio::lyricsFolder() : m_folder;
}

void LyricsAlternativesDialog::search()
{
    m_timer.stop();
    if (QNetworkReply* old = std::exchange(m_running, nullptr)) old->abort();
    m_attempt = 0;
    if (lumi::audio::lrclibSearchUrl(m_title->text(), m_interpret->text()).isEmpty())
    {
        m_status->setText(tr("Enter a title to search for."));
        return;
    }
    send();
}

void LyricsAlternativesDialog::send()
{
    const QUrl url = lumi::audio::lrclibSearchUrl(m_title->text(), m_interpret->text());
    if (url.isEmpty()) return;
    if (m_net == nullptr) m_net = new QNetworkAccessManager(this);
    QNetworkRequest req(url);
    // verlangt: Programmname, Version und Projektseite (lrclib.net/docs)
    req.setRawHeader("User-Agent",
                     QStringLiteral("LumiViz v%1 (https://github.com/PatrikNeunteufel/LumiViz)")
                         .arg(QCoreApplication::applicationVersion())
                         .toUtf8());
    req.setTransferTimeout(15000);
    QNetworkReply* reply = m_net->get(req);
    m_running = reply;
    m_status->setText(m_attempt == 0 ? tr("…searching…")
                                     : tr("…searching… (service busy, trying again)"));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() { showReply(reply); });
}

void LyricsAlternativesDialog::showReply(QNetworkReply* reply)
{
    reply->deleteLater();
    if (reply != m_running) return;  // ueberholt von einer neueren Suche
    m_running = nullptr;
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 429 || status == 503)  // wie der selbsttaetige Abruf: von selbst wieder
    {
        const int retry =
            reply->hasRawHeader("Retry-After") ? reply->rawHeader("Retry-After").toInt() : -1;
        const int waitMs = lumi::audio::lyricsWaitTimeMs(++m_attempt, retry);
        if (waitMs >= 0)
        {
            m_status->setText(tr("…searching… (service busy, trying again)"));
            m_timer.start(waitMs);
            return;
        }
        m_status->setText(tr("The service stays busy — please try again later."));
        return;
    }
    if (status != 200)
    {
        m_status->setText(tr("The search failed (HTTP %1).").arg(status));
        return;
    }
    auto candidates = lumi::audio::candidatesFromLrclib(reply->readAll());
    // Nichts zum vollen Titel (S87, Befund Patrik: „Try (Video Version)"):
    // einmal von selbst ohne die Zusaetze in Klammern und ohne Gaeste suchen.
    // Die Felder zeigen, womit gesucht wurde, und bleiben aenderbar.
    if (candidates.empty())
    {
        const QString title = lumi::audio::lyricsTitleWithoutExtra(m_title->text());
        const QString interpret = lumi::audio::lyricsArtistWithoutExtra(m_interpret->text());
        if (title != m_title->text().simplified() || interpret != m_interpret->text().simplified())
        {
            m_title->setText(title);
            m_interpret->setText(interpret);
            search();
            m_status->setText(tr("Nothing for the full title — searching without additions…"));
            return;
        }
    }
    showCandidates(std::move(candidates));
}

bool LyricsAlternativesDialog::isCurrent(const LyricsCandidate& k) const
{
    if (m_currentId > 0) return k.id == m_currentId;
    // ohne Kennung (aeltere Datei ohne Vermerk): am Wortlaut erkennen
    const ly::Songtext now = MultiEffectVisualizer::songtext();
    return !now.leer() && now.zeilen == k.text.zeilen;
}

void LyricsAlternativesDialog::showCandidates(std::vector<LyricsCandidate> candidates)
{
    // die Fassung, deren Dauer der Datei am naechsten kommt, zuerst — bei zwei
    // Versionen eines Songs ist das meist die richtige
    const int target = (m_track.durationMs + 500) / 1000;
    std::stable_sort(candidates.begin(), candidates.end(),
                     [target](const LyricsCandidate& a, const LyricsCandidate& b) {
                         return std::abs(a.durationSec - target) < std::abs(b.durationSec - target);
                     });
    m_candidates = std::move(candidates);

    m_table->setRowCount(0);
    for (const LyricsCandidate& k : m_candidates)
    {
        const int series = m_table->rowCount();
        m_table->insertRow(series);
        const int diff = k.durationSec - target;
        QString duration = durationText(k.durationSec);
        if (target > 0 && diff != 0)
            duration += QStringLiteral(" (%1%2 s)").arg(diff > 0 ? QStringLiteral("+") : QString()).arg(diff);
        const QString bar = k.text.leer() ? (k.instrumental ? tr("instrumental") : tr("no text"))
                             : k.text.synchron ? tr("synced")
                                               : tr("not synced");
        const QStringList cells = {k.title,
                                    k.interpret,
                                    k.album,
                                    duration,
                                    bar,
                                    k.text.leer() ? QString()
                                                  : QString::number(k.text.zeilen.size()),
                                    QString()};
        for (int s = 0; s < cells.size(); ++s)
        {
            auto* cell = new QTableWidgetItem(cells[s]);
            if (s == kLines) cell->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_table->setItem(series, s, cell);
        }
    }
    addRemarks();
    m_table->resizeColumnsToContents();
    m_status->setText(m_candidates.empty()
                          ? tr("Nothing found — try other search terms.")
                          : tr("Entries found: %1").arg(m_candidates.size()));
    if (!m_candidates.empty()) m_table->selectRow(0);
    selectionChanged();
}

void LyricsAlternativesDialog::addRemarks()
{
    const QString filePath = folder();
    for (int series = 0; series < m_table->rowCount(); ++series)
    {
        const LyricsCandidate& k = m_candidates[static_cast<std::size_t>(series)];
        const bool current = isCurrent(k);
        QStringList remark;
        if (current) remark << tr("shown now");
        if (lumi::audio::lyricsBlocked(k.id, filePath)) remark << tr("blocked");
        for (int s = 0; s < kCount; ++s)
        {
            QTableWidgetItem* cell = m_table->item(series, s);
            if (cell == nullptr) continue;
            if (s == kRemark) cell->setText(remark.join(QStringLiteral(", ")));
            QFont f = cell->font();
            f.setBold(current);  // die gezeigte Fassung faellt als ganze Zeile auf
            cell->setFont(f);
        }
    }
}

void LyricsAlternativesDialog::selectionChanged()
{
    // markierte Reihen, in Tabellen-Reihenfolge; die ersten drei werden gezeigt
    std::vector<int> rows;
    for (const QModelIndex& i : m_table->selectionModel()->selectedRows())
        if (i.row() >= 0 && i.row() < static_cast<int>(m_candidates.size()))
            rows.push_back(i.row());
    std::sort(rows.begin(), rows.end());
    if (static_cast<int>(rows.size()) > kColumnCount)
    {
        m_status->setText(tr("Up to three versions are shown side by side."));
        rows.resize(kColumnCount);
    }

    for (int i = 0; i < kColumnCount; ++i)
    {
        Column& sp = m_columns[static_cast<std::size_t>(i)];
        sp.candidate = i < static_cast<int>(rows.size()) ? rows[static_cast<std::size_t>(i)] : -1;
        sp.row = -1;
        sp.text->setExtraSelections({});
        sp.frame->setVisible(i == 0 || sp.candidate >= 0);
        if (sp.candidate < 0)
        {
            sp.header->clear();
            sp.text->clear();
            sp.useButton->setEnabled(false);
            continue;
        }
        const LyricsCandidate& k = m_candidates[static_cast<std::size_t>(sp.candidate)];
        sp.header->setText(QStringLiteral("%1 · %2 · %3")
                             .arg(k.album.isEmpty() ? k.title : k.album, durationText(k.durationSec),
                                  tr("%1 lines").arg(k.text.zeilen.size())));
        sp.text->setPlainText(lrcText(k.text));
        sp.useButton->setEnabled(!k.text.leer());
    }
}

void LyricsAlternativesDialog::showPosition(std::int64_t posMs)
{
    for (Column& sp : m_columns)
    {
        int row = -1;
        if (posMs >= 0 && sp.candidate >= 0)
            row = ly::zeileBei(m_candidates[static_cast<std::size_t>(sp.candidate)].text, posMs);
        if (row == sp.row) continue;
        sp.row = row;
        QList<QTextEdit::ExtraSelection> markers;
        const QTextBlock block = sp.text->document()->findBlockByNumber(row);
        if (row >= 0 && block.isValid())
        {
            QTextEdit::ExtraSelection marker;
            QColor color = sp.text->palette().color(QPalette::Highlight);
            color.setAlpha(110);
            marker.format.setBackground(color);
            marker.format.setProperty(QTextFormat::FullWidthSelection, true);
            marker.cursor = QTextCursor(block);
            markers.append(marker);
            if (m_follow->isChecked())
            {
                sp.text->setTextCursor(marker.cursor);
                sp.text->centerCursor();
            }
        }
        sp.text->setExtraSelections(markers);
    }
}

void LyricsAlternativesDialog::applySelected(int column)
{
    if (column < 0 || column >= kColumnCount) return;
    const int index = m_columns[static_cast<std::size_t>(column)].candidate;
    if (index < 0 || index >= static_cast<int>(m_candidates.size())) return;
    const LyricsCandidate& k = m_candidates[static_cast<std::size_t>(index)];
    if (k.text.leer()) return;

    const QString filePath = folder();
    // wer einen gesperrten Eintrag ausdruecklich waehlt, will ihn wieder haben
    lumi::audio::unblockLyrics(k.id, filePath);
    const auto text = lumi::audio::applyLyrics(m_track, k.text, filePath);
    BasicLogger::logInfo("Lyrics: alternative chosen (LRCLIB id " + std::to_string(k.id) +
                         ") — " + m_track.title.toStdString());
    // nur anzeigen, wenn der Titel noch laeuft; gespeichert ist der Text so oder so
    if (lumi::audio::runningTitle().filePath == m_track.filePath)
    {
        MultiEffectVisualizer::setSongtext(text);
        MultiEffectVisualizer::setSongtextAbruf(lumi::audio::LyricsFetch::Gefunden);
    }
    // offen bleiben: weiter vergleichen, waehrend der Titel laeuft
    m_currentId = k.id;
    addRemarks();
    m_status->setText(tr("Saved: %1").arg(QFileInfo(QString::fromStdString(text.datei)).fileName()));
}

void showLyricsBlockList(QWidget* parent, const QString& userFolder)
{
    const QString folder =
        userFolder.isEmpty() ? lumi::audio::lyricsFolder() : userFolder;
    QDialog dlg(parent);
    dlg.setWindowTitle(QObject::tr("Blocked Lyrics"));
    dlg.resize(460, 360);
    auto* vl = new QVBoxLayout(&dlg);
    auto* hint = new QLabel(
        QObject::tr("Entries marked as wrong. They are not fetched again; remove one to "
                    "allow it again."),
        &dlg);
    hint->setWordWrap(true);
    vl->addWidget(hint);
    auto* list = new QListWidget(&dlg);
    list->setObjectName(QStringLiteral("lyricsBlockedList"));
    vl->addWidget(list, 1);
    const auto fill = [list, folder]() {
        list->clear();
        for (const lumi::audio::LyricsBlock& s : lumi::audio::lyricsBlockList(folder))
        {
            auto* item = new QListWidgetItem(
                QStringLiteral("%1  (LRCLIB id %2)").arg(s.title).arg(s.id), list);
            item->setData(Qt::UserRole, s.id);
        }
    };
    fill();
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    auto* free = buttons->addButton(QObject::tr("Unblock"), QDialogButtonBox::ActionRole);
    free->setObjectName(QStringLiteral("lyricsBlockedUnblock"));
    vl->addWidget(buttons);
    QObject::connect(free, &QPushButton::clicked, &dlg, [list, folder, fill]() {
        if (const QListWidgetItem* item = list->currentItem())
        {
            lumi::audio::unblockLyrics(item->data(Qt::UserRole).toLongLong(), folder);
            fill();
        }
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    dlg.exec();
}
