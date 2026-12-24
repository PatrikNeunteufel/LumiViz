/**
 ****************************************************************************************
 * @file   LyricsSyncPanel.cpp
 * @brief  Songtext nachsynchronisieren: Zeiten je Zeile mitklopfen und nachstellen
 ****************************************************************************************
 */

#include "UI/panels/LyricsSyncPanel.hpp"
#include "UI/widgets/OperationHelp.hpp"

#include "audio/IAudioEngine.hpp"
#include "audio/IAudioPlayer.hpp"
#include "audio/LyricsOnline.hpp"
#include "audio/LyricsSource.hpp"
#include "services/IEventBus.hpp"
#include "services/ServiceContainer.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"

#include <BasicLogger.h>

#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QFileInfo>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QToolButton>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QSettings>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QPushButton>
#include <QResizeEvent>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

namespace
{
namespace ly = lumi::multieffect::lyrics;

/// Logische Spalten. `kStimme` (S90) haengt hinten an, damit die uebrigen
/// ihre Nummern behalten — angezeigt wird sie VOR dem Text.
enum Column { kTime, kJump, kText, kVoice };

/// Kurztext der Stimme in der Spalte Voice (leer = keine Marke).
QString voiceText(ly::Stimme s)
{
    switch (s)
    {
        case ly::Stimme::Eins: return QStringLiteral("1");
        case ly::Stimme::Zwei: return QStringLiteral("2");
        case ly::Stimme::Beide: return QStringLiteral("1+2");
        case ly::Stimme::Keine: break;
    }
    return QString();
}

constexpr int kMsPerValue = 10;      ///< Aufloesung der Huellkurve
constexpr int kWindowMs = 4000;    ///< so viel zeigt die Wellenform vor und nach der Marke

QString timeText(std::int64_t ms)
{
    return ms < 0 ? QString() : QString::fromStdString(ly::detail::zeitText(ms));
}
}  // namespace

/**
 * Ausschnitt der Wellenform um die Abspielposition (S87, Wunsch Patrik): die
 * Marke steht in der Mitte, das Bild laeuft darunter durch. Senkrechte Striche
 * sind die Zeiten der Zeilen (die markierte hervorgehoben) — so sieht man, ob
 * ein Strich auf dem Einsatz sitzt. Klick = dorthin springen.
 */
class LyricsWaveform : public QWidget
{
public:
    explicit LyricsWaveform(QWidget* parent) : QWidget(parent)
    {
        setMinimumHeight(64);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setToolTip(tr("Waveform around the playback position (marker in the middle). The "
                      "lines are the times of the lyrics lines. Click to jump there."));
    }

    std::function<void(std::int64_t)> onJump;

    void setEnvelope(std::vector<float> envelope)
    {
        m_envelope = std::move(envelope);
        update();
    }
    void setPosition(std::int64_t posMs)
    {
        if (posMs == m_pos) return;
        m_pos = posMs;
        update();
    }
    void setMarkers(std::vector<std::int64_t> markers, std::int64_t selected)
    {
        m_markers = std::move(markers);
        m_selected = selected;
        update();
    }
    [[nodiscard]] bool hasEnvelope() const { return !m_envelope.empty(); }

    /// Zeit unter der x-Koordinate (Mitte = Abspielposition).
    [[nodiscard]] std::int64_t timeAt(int x) const
    {
        const double proPixel = 2.0 * kWindowMs / std::max(1, width());
        return m_pos + static_cast<std::int64_t>((x - width() / 2.0) * proPixel);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.fillRect(rect(), palette().color(QPalette::Base));
        const int w = width();
        const int h = height();
        const double centerY = h / 2.0;
        const double msProPixel = 2.0 * kWindowMs / std::max(1, w);
        // Textfarbe, zurueckgenommen: `Mid` ist im dunklen Thema kaum vom
        // Grund zu unterscheiden (am Schnappschuss gesehen)
        QColor waveform = palette().color(QPalette::Text);
        waveform.setAlpha(150);

        // Huellkurve: je Pixelspalte der groesste Wert ihres Zeitabschnitts
        if (!m_envelope.empty())
        {
            p.setPen(waveform);
            for (int x = 0; x < w; ++x)
            {
                const double t0 = m_pos + (x - w / 2.0) * msProPixel;
                const auto i0 = static_cast<std::int64_t>(t0 / kMsPerValue);
                const auto i1 = static_cast<std::int64_t>((t0 + msProPixel) / kMsPerValue);
                float peak = 0.0f;
                for (std::int64_t i = std::max<std::int64_t>(0, i0);
                     i <= i1 && i < static_cast<std::int64_t>(m_envelope.size()); ++i)
                    peak = std::max(peak, m_envelope[static_cast<std::size_t>(i)]);
                if (i0 < 0 && i1 < 0) continue;  // vor dem Anfang des Titels
                const double height = std::max(0.5, static_cast<double>(peak) * (h / 2.0 - 2.0));
                p.drawLine(QPointF(x, centerY - height), QPointF(x, centerY + height));
            }
        }
        else
        {
            p.setPen(waveform);
            p.drawText(rect(), Qt::AlignCenter, tr("No waveform"));
        }

        // Zeiten der Zeilen
        for (const std::int64_t t : m_markers)
        {
            const double x = w / 2.0 + static_cast<double>(t - m_pos) / msProPixel;
            if (x < 0.0 || x > w) continue;
            const bool selected = t == m_selected;
            p.setPen(QPen(palette().color(selected ? QPalette::Highlight : QPalette::Text),
                          selected ? 2.0 : 1.0));
            p.drawLine(QPointF(x, 0.0), QPointF(x, h));
        }
        // Abspielposition
        p.setPen(QPen(QColor(0xE0, 0x40, 0x40), 2.0));
        p.drawLine(QPointF(w / 2.0, 0.0), QPointF(w / 2.0, h));
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton && onJump)
            onJump(std::max<std::int64_t>(0, timeAt(static_cast<int>(event->position().x()))));
    }

private:
    std::vector<float> m_envelope;
    std::vector<std::int64_t> m_markers;
    std::int64_t m_pos = 0;
    std::int64_t m_selected = -1;
};

/**
 * Sprungleiste ueber den ganzen Titel (S92, Wunsch Patrik): ein Klick in die
 * Rille springt genau dorthin — die Vorgabe von QSlider waere ein
 * Seitenschritt in Richtung des Klicks. Der Griff sitzt danach unter dem
 * Zeiger, das Ziehen geht also aus demselben Klick weiter.
 */
class LyricsJumpBar : public QSlider
{
public:
    explicit LyricsJumpBar(QWidget* parent) : QSlider(Qt::Horizontal, parent) {}

protected:
    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton && maximum() > minimum())
        {
            QStyleOptionSlider opt;
            initStyleOption(&opt);
            const QRect grip = style()->subControlRect(QStyle::CC_Slider, &opt,
                                                        QStyle::SC_SliderHandle, this);
            const int span = std::max(1, width() - grip.width());
            setValue(QStyle::sliderValueFromPosition(
                minimum(), maximum(),
                static_cast<int>(event->position().x()) - grip.width() / 2, span));
        }
        QSlider::mousePressEvent(event);
    }
};

LyricsSyncPanel::LyricsSyncPanel(ServiceContainer& services, QWidget* parent)
    : PanelBase(services, QStringLiteral("lyrics_sync"), tr("Lyrics Sync"), parent)
{
    setupUI();
    load(TrackInfo{}, ly::Songtext{});
}

LyricsSyncPanel::~LyricsSyncPanel()
{
    // der Dekodier-Thread haelt nur den Abbruch-Schalter und die Engine;
    // er wird hier beendet, bevor das Panel (und danach die Dienste) gehen
    if (m_cancel) m_cancel->store(true);
    if (m_loadThread.joinable()) m_loadThread.join();
}

QString LyricsSyncPanel::playTimeText(std::int64_t posMs, int durationMs)
{
    const auto part = [](std::int64_t ms, bool tenths) {
        ms = std::max<std::int64_t>(0, ms);
        QString s = QStringLiteral("%1:%2").arg(ms / 60000).arg((ms / 1000) % 60, 2, 10,
                                                                QLatin1Char('0'));
        if (tenths) s += QStringLiteral(".%1").arg((ms % 1000) / 100);
        return s;
    };
    return durationMs > 0 ? part(posMs, true) + QStringLiteral(" / ") + part(durationMs, false)
                       : part(posMs, true);
}

void LyricsSyncPanel::loadWaveform(const QString& filePath)
{
    if (filePath == m_wavePath) return;
    m_wavePath = filePath;
    if (m_cancel) m_cancel->store(true);
    if (m_loadThread.joinable()) m_loadThread.join();
    m_waveform->setEnvelope({});
    auto* engine = services().tryResolve<IAudioEngine>();
    if (filePath.isEmpty() || engine == nullptr) return;

    // Die ganze Datei zu dekodieren dauert spuerbar — in einem eigenen Thread;
    // das Ergebnis kommt ueber die Ereignisschleife zurueck und gilt nur, wenn
    // inzwischen kein anderer Titel verlangt wurde.
    m_cancel = std::make_shared<std::atomic<bool>>(false);
    const auto cancel = m_cancel;
    const QPointer<LyricsSyncPanel> panel(this);
    m_loadThread = std::thread([engine, filePath, cancel, panel]() {
        std::vector<float> envelope = engine->probePeaks(filePath, kMsPerValue, cancel.get());
        if (cancel->load()) return;
        QMetaObject::invokeMethod(
            qApp,
            [panel, filePath, cancel, envelope = std::move(envelope)]() mutable {
                if (panel && !cancel->load() && panel->m_wavePath == filePath)
                    panel->m_waveform->setEnvelope(std::move(envelope));
            },
            Qt::QueuedConnection);
    });
}

bool LyricsSyncPanel::jumpToRow(int firstRow, int preRollMs)
{
    if (firstRow < 0 || firstRow >= static_cast<int>(m_text.zeilen.size())) return false;
    const std::int64_t time = m_text.zeilen[static_cast<std::size_t>(firstRow)].zeitMs;
    if (time < 0) return false;
    // Zeiten stehen wie in der Datei: Abspielposition = Zeit − Versatz
    const std::int64_t target = std::max<std::int64_t>(0, time - offset() - preRollMs);
    if (auto* player = services().tryResolve<IAudioPlayer>()) player->seek(static_cast<int>(target));
    return true;
}

bool LyricsSyncPanel::jumpToWord(int word, int preRollMs)
{
    const QList<int> series = markedRows();
    if (series.isEmpty() || series.first() >= static_cast<int>(m_text.zeilen.size())) return false;
    const ly::Zeile& z = m_text.zeilen[static_cast<std::size_t>(series.first())];
    if (word < 0 || word >= static_cast<int>(z.worte.size())) return false;
    const std::int64_t time = z.worte[static_cast<std::size_t>(word)].zeitMs;
    if (time < 0) return false;
    const std::int64_t target = std::max<std::int64_t>(0, time - offset() - preRollMs);
    if (auto* player = services().tryResolve<IAudioPlayer>()) player->seek(static_cast<int>(target));
    return true;
}

void LyricsSyncPanel::setPreRollMs(int ms)
{
    m_preRollMs = std::clamp(ms, 0, kPreRollMaxMs);
    QSettings().setValue(QStringLiteral("lyricsSync/prerollMs"), m_preRollMs);
    if (m_preRoll == nullptr) return;
    const QSignalBlocker rest(m_preRoll);
    m_preRoll->setValue(m_preRollMs / 1000.0);
}

namespace
{
/// Menue-Eintrag mit Objektnamen (die Tests finden ihn daran).
QAction* entry(QMenu& menu, QObject* target, const QString& text, const char* name,
                 std::function<void()> action)
{
    QAction* a = menu.addAction(text);
    a->setObjectName(QLatin1String(name));
    QObject::connect(a, &QAction::triggered, target, [action = std::move(action)]() { action(); });
    return a;
}

QString secondsText(int ms)
{
    return QString::number(ms / 1000.0, 'g', 3);
}
}  // namespace

void LyricsSyncPanel::fillLineMenu(QMenu& menu, int firstRow)
{
    const int count = static_cast<int>(m_text.zeilen.size());
    const bool foreign = !m_track.filePath.isEmpty() &&
                       lumi::audio::runningTitle().filePath != m_track.filePath;
    if (firstRow >= 0 && firstRow < count)
    {
        const ly::Zeile& z = m_text.zeilen[static_cast<std::size_t>(firstRow)];
        const QList<int> series = markedRows();
        const auto anyLayer = [this, &series](auto&& probe) {
            return std::any_of(series.begin(), series.end(), [this, &probe](int r) {
                return probe(m_text.zeilen[static_cast<std::size_t>(r)]);
            });
        };

        // springen: zur Zeile, oder — ohne Zeit — zur letzten Zeile mit Zeit davor
        if (z.zeitMs >= 0 && !foreign)
        {
            entry(menu, this, tr("Jump to line"), "lyricsSyncMenuJump",
                    [this, firstRow]() { jumpToRow(firstRow, 0); });
            if (m_preRollMs > 0)
                entry(menu, this,
                        tr("Jump %1 s before the line").arg(secondsText(m_preRollMs)),
                        "lyricsSyncMenuJumpBefore",
                        [this, firstRow]() { jumpToRow(firstRow, m_preRollMs); });
        }
        else if (!foreign)
        {
            int before = firstRow - 1;
            while (before >= 0 && m_text.zeilen[static_cast<std::size_t>(before)].zeitMs < 0) --before;
            if (before >= 0)
                entry(menu, this, tr("Jump to the last timed line before"),
                        "lyricsSyncMenuJumpPrev",
                        [this, before]() { jumpToRow(before, m_preRollMs); });
        }
        if (!z.text.empty() && m_tap->isEnabled())
        {
            QString text = tr("Tap line");
            if (wordMode())
            {
                const std::vector<ly::Wort> words = wordsOf(z);
                const int idx = std::clamp(m_word, 0, std::max(0, static_cast<int>(words.size()) - 1));
                if (!words.empty())
                    text = tr("Tap word: %1")
                               .arg(QString::fromStdString(words[static_cast<std::size_t>(idx)].text)
                                        .trimmed());
            }
            entry(menu, this, text, "lyricsSyncMenuTap",
                    [this]() { tap(MultiEffectVisualizer::playPositionMs()); });
        }

        // nachstellen: nur, wo es eine Zeit gibt
        const bool hasTime = anyLayer([](const ly::Zeile& x) { return x.zeitMs >= 0; });
        if (hasTime)
        {
            menu.addSeparator();
            const bool word = wordMode();
            entry(menu, this, word ? tr("Word −100 ms") : tr("−100 ms"), "lyricsSyncMenuMinus",
                    [this]() { shiftLines(-kStepMs, false); });
            entry(menu, this, word ? tr("Word +100 ms") : tr("+100 ms"), "lyricsSyncMenuPlus",
                    [this]() { shiftLines(kStepMs, false); });
            entry(menu, this, tr("From here −100 ms"), "lyricsSyncMenuFromMinus",
                    [this]() { shiftLines(-kStepMs, true); });
            entry(menu, this, tr("From here +100 ms"), "lyricsSyncMenuFromPlus",
                    [this]() { shiftLines(kStepMs, true); });
            entry(menu, this, tr("Clear time"), "lyricsSyncMenuClear", [this]() { deleteTime(); });
        }
        if (anyLayer([](const ly::Zeile& x) { return !x.worte.empty(); }))
            entry(menu, this, tr("Clear word times"), "lyricsSyncMenuClearWords",
                    [this]() { deleteWordTimes(); });

        // Stimme: nur Textzeilen; der Haken steht, wenn alle markierten sie tragen
        if (anyLayer([](const ly::Zeile& x) { return !x.text.empty(); }))
        {
            menu.addSeparator();
            QMenu* voices = menu.addMenu(tr("Voice"));
            voices->setObjectName(QStringLiteral("lyricsSyncMenuVoice"));
            const auto voice = [&](const QString& text, const char* name, ly::Stimme s) {
                QAction* a = entry(*voices, this, text, name, [this, s]() { setVoice(s); });
                a->setCheckable(true);
                a->setChecked(std::all_of(series.begin(), series.end(), [this, s](int r) {
                    const ly::Zeile& x = m_text.zeilen[static_cast<std::size_t>(r)];
                    return x.text.empty() || x.stimme == s;
                }));
            };
            voice(tr("Voice 1"), "lyricsSyncMenuVoice1", ly::Stimme::Eins);
            voice(tr("Voice 2"), "lyricsSyncMenuVoice2", ly::Stimme::Zwei);
            voice(tr("Both voices"), "lyricsSyncMenuVoiceBoth", ly::Stimme::Beide);
        }
        menu.addSeparator();
    }

    // immer da: Vorlauf, Schalter, Rueckgaengig
    QMenu* preRoll = menu.addMenu(tr("Pre-roll"));
    preRoll->setObjectName(QStringLiteral("lyricsSyncMenuPreroll"));
    bool hit = false;
    for (const int ms : {0, 500, 1000, 1500, 2000, 3000, 5000})
    {
        QAction* a = entry(*preRoll, this, tr("%1 s").arg(secondsText(ms)),
                             "lyricsSyncMenuPrerollValue", [this, ms]() { setPreRollMs(ms); });
        a->setCheckable(true);
        a->setChecked(ms == m_preRollMs);
        hit = hit || ms == m_preRollMs;
    }
    if (!hit)  // ein Wert aus dem Feld, der nicht in der Liste steht
    {
        QAction* a = preRoll->addAction(tr("%1 s").arg(secondsText(m_preRollMs)));
        a->setCheckable(true);
        a->setChecked(true);
    }
    QAction* words = entry(menu, this, tr("Words"), "lyricsSyncMenuWords",
                             [this]() { setWordMode(!wordMode()); });
    words->setCheckable(true);
    words->setChecked(wordMode());
    QAction* followAction = entry(menu, this, tr("Follow playback"), "lyricsSyncMenuFollow",
                              [this]() { m_follow->toggle(); });
    followAction->setCheckable(true);
    followAction->setChecked(m_follow->isChecked());
    if (!m_undoStack.empty() || !m_before.empty())
    {
        menu.addSeparator();
        if (!m_undoStack.empty())
            entry(menu, this, tr("Undo"), "lyricsSyncMenuUndo", [this]() { undo(); });
        if (!m_before.empty())
            entry(menu, this, tr("Redo"), "lyricsSyncMenuRedo", [this]() { repeat(); });
    }
}

void LyricsSyncPanel::fillWordMenu(QMenu& menu, int word)
{
    const QList<int> series = markedRows();
    if (series.isEmpty() || series.first() >= static_cast<int>(m_text.zeilen.size())) return;
    const ly::Zeile& z = m_text.zeilen[static_cast<std::size_t>(series.first())];
    const std::vector<ly::Wort> words = wordsOf(z);
    if (word < 0 || word >= static_cast<int>(words.size())) return;
    const bool hasTime = words[static_cast<std::size_t>(word)].zeitMs >= 0;
    const bool foreign = lumi::audio::runningTitle().filePath != m_track.filePath;

    if (hasTime && !foreign)
    {
        entry(menu, this, tr("Jump to word"), "lyricsSyncMenuWordJump",
                [this, word]() { jumpToWord(word, 0); });
        if (m_preRollMs > 0)
            entry(menu, this, tr("Jump %1 s before the word").arg(secondsText(m_preRollMs)),
                    "lyricsSyncMenuWordJumpBefore",
                    [this, word]() { jumpToWord(word, m_preRollMs); });
    }
    if (m_tap->isEnabled())
        entry(menu, this, tr("Tap word"), "lyricsSyncMenuWordTap", [this, word]() {
            selectWord(word);
            tap(MultiEffectVisualizer::playPositionMs());
        });
    if (hasTime)
    {
        menu.addSeparator();
        entry(menu, this, tr("Word −100 ms"), "lyricsSyncMenuWordMinus", [this, word]() {
            selectWord(word);
            shiftLines(-kStepMs, false);
        });
        entry(menu, this, tr("Word +100 ms"), "lyricsSyncMenuWordPlus", [this, word]() {
            selectWord(word);
            shiftLines(kStepMs, false);
        });
    }
    if (!z.worte.empty())
    {
        menu.addSeparator();
        entry(menu, this, tr("Clear word times of the line"), "lyricsSyncMenuWordClear",
                [this]() { deleteWordTimes(); });
    }
}

LyricsSyncPanel::Revision LyricsSyncPanel::currentStatus() const
{
    const QList<int> series = markedRows();
    return {m_text.zeilen, m_changed, series.isEmpty() ? -1 : series.first()};
}

void LyricsSyncPanel::remember(Revision previous)
{
    m_undoStack.push_back(std::move(previous));
    if (m_undoStack.size() > kHistoryMax) m_undoStack.erase(m_undoStack.begin());
    m_before.clear();  // ein neuer Schritt: was zurueckgenommen war, ist nicht wiederholbar
}

void LyricsSyncPanel::setStatus(const Revision& s)
{
    m_text.zeilen = s.rows;
    m_changed = s.changed;
    m_running = -1;
    fillList();
    if (s.firstRow >= 0 && s.firstRow < m_list->rowCount())
    {
        m_list->selectRow(s.firstRow);
        m_list->scrollToItem(m_list->item(s.firstRow, kText));
    }
    showStatus();
    // im Bild: der zurueckgenommene Stand — ohne jede Zeit wieder der Text,
    // wie er geladen wurde (vorschau() liesse sonst die letzte Zeit stehen)
    if (lumi::audio::runningTitle().filePath != m_track.filePath) return;
    const ly::Songtext now = asLyrics();
    MultiEffectVisualizer::setSongtext(now.leer() ? m_loaded : now);
}

bool LyricsSyncPanel::undo()
{
    if (m_undoStack.empty()) return false;
    m_before.push_back(currentStatus());
    const Revision s = std::move(m_undoStack.back());
    m_undoStack.pop_back();
    setStatus(s);
    return true;
}

bool LyricsSyncPanel::repeat()
{
    if (m_before.empty()) return false;
    m_undoStack.push_back(currentStatus());
    const Revision s = std::move(m_before.back());
    m_before.pop_back();
    setStatus(s);
    return true;
}

void LyricsSyncPanel::setTitleOffset(int ms)
{
    if (m_track.filePath.isEmpty()) return;
    m_titleOffsetMs = ms;
    lumi::audio::setLyricsTitleOffset(
        m_track, ms, m_folder.isEmpty() ? lumi::audio::lyricsFolder() : m_folder);
    // sofort im Bild — aber nur, wenn dieser Titel auch der laufende ist
    if (lumi::audio::runningTitle().filePath == m_track.filePath)
        MultiEffectVisualizer::setSongtextTitelVersatz(ms);
    showTitleOffset();
    showStatus();  // die Striche in der Wellenform wandern mit
}

void LyricsSyncPanel::showTitleOffset()
{
    m_offsetField->setEnabled(!m_track.filePath.isEmpty());
    if (m_offsetField->value() == m_titleOffsetMs) return;
    const QSignalBlocker rest(m_offsetField);
    m_offsetField->setValue(static_cast<int>(m_titleOffsetMs));
}

void LyricsSyncPanel::setTempo(int percent)
{
    percent = std::clamp(percent, kTempoMin, 100);
    {
        const QSignalBlocker rest(m_tempo);
        m_tempo->setValue(percent);
    }
    m_tempoText->setText(QStringLiteral("%1 %").arg(percent));
    applyTempo();
}

void LyricsSyncPanel::applyTempo()
{
    // Entscheid T1 a (S91): das Tempo gilt nur, solange das Panel sichtbar ist
    // — langsame Musik und sichtbarer Schieber fallen immer zusammen. Verborgen
    // spielt der Player mit 100 %; der Schieber behaelt seinen Wert.
    auto* player = services().tryResolve<IAudioPlayer>();
    if (player == nullptr) return;
    player->setTempo(isActive() ? static_cast<float>(m_tempo->value()) / 100.0f : 1.0f);
}

int LyricsSyncPanel::preferredArea() const
{
    return Qt::RightDockWidgetArea;
}

void LyricsSyncPanel::setupUI()
{
    auto* vl = new QVBoxLayout(this);

    m_headPitch = new QLabel(this);
    m_headPitch->setObjectName(QStringLiteral("lyricsSyncHead"));
    m_headPitch->setWordWrap(true);
    vl->addWidget(m_headPitch);

    // laufende Spielzeit und Wellenform um die Abspielposition (S87)
    m_time = new QLabel(this);
    m_time->setObjectName(QStringLiteral("lyricsSyncTime"));
    QFont timeFont = m_time->font();
    timeFont.setPointSizeF(timeFont.pointSizeF() * 1.3);
    timeFont.setBold(true);
    m_time->setFont(timeFont);
    m_time->setToolTip(tr("Playback position / length of the track."));
    m_time->setText(QStringLiteral("—"));
    vl->addWidget(m_time);
    m_waveform = new LyricsWaveform(this);
    m_waveform->setObjectName(QStringLiteral("lyricsSyncWave"));
    m_waveform->onJump = [this](std::int64_t ms) {
        if (auto* player = this->services().tryResolve<IAudioPlayer>())
            player->seek(static_cast<int>(ms));
    };
    vl->addWidget(m_waveform);
    // S92 (Wunsch Patrik): Sprungleiste ueber den GANZEN Titel — die Wellenform
    // zeigt nur einen Ausschnitt, und eine Zeile ohne Zeit bietet keinen Sprung
    m_bar = new LyricsJumpBar(this);
    m_bar->setObjectName(QStringLiteral("lyricsSyncSeek"));
    m_bar->setRange(0, 0);
    m_bar->setSingleStep(1000);
    m_bar->setPageStep(5000);
    m_bar->setEnabled(false);
    m_bar->setToolTip(tr("Position in the whole track. Click or drag to jump there; the arrow "
                            "keys step one second, Page Up / Page Down five."));
    vl->addWidget(m_bar);
    // nur was der Benutzer bewegt, springt — das Mitlaufen setzt den Wert stumm
    connect(m_bar, &QSlider::valueChanged, this, [this](int ms) {
        if (auto* player = this->services().tryResolve<IAudioPlayer>()) player->seek(ms);
    });

    m_list = new QTableWidget(0, 4, this);
    m_list->setObjectName(QStringLiteral("lyricsSyncList"));
    m_list->setHorizontalHeaderLabels({tr("Time"), tr("Go"), tr("Text"), tr("Voice")});
    // S90 (LB5, Duett): die Stimme steht vor dem Text
    m_list->horizontalHeader()->moveSection(kVoice, kText);
    m_list->horizontalHeaderItem(kVoice)->setToolTip(
        tr("Who sings the line in a duet: 1, 2 or both. Sets the colour of the line (Color "
           "voice 1 / voice 2 / both voices)."));
    // abwechselnd gefaerbte Zeilen; die Sprung-Knoepfe sind flach, damit die
    // Farbe der Zeile auch in ihrer Zelle steht
    m_list->setAlternatingRowColors(true);
    m_list->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    // Doppelklick gehoert dem Vorhoeren; die Zeit aendert man mit F2
    m_list->setEditTriggers(QAbstractItemView::EditKeyPressed);
    m_list->verticalHeader()->setVisible(false);
    m_list->horizontalHeader()->setStretchLastSection(false);
    m_list->horizontalHeader()->setSectionResizeMode(kText, QHeaderView::Stretch);
    m_list->setToolTip(
        tr("Enter or T: give the selected line the current playback position and move on. "
           "Double-click: jump to before the line (by the Pre-roll time). F2 in the Time "
           "column: type a time (mm:ss.xx). 1 / 2 / 3: voice 1, voice 2, both voices for the "
           "selected lines. Right-click: menu for the line."));
    // S92: Kontextmenue — die Zeile unter dem Zeiger bestimmt die Eintraege
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_list, &QWidget::customContextMenuRequested, this, [this](const QPoint& p) {
        const int firstRow = m_list->rowAt(p.y());
        // eine Zeile ausserhalb der Markierung: sie wird die markierte
        if (firstRow >= 0 && !markedRows().contains(firstRow)) m_list->selectRow(firstRow);
        QMenu menu(this);
        fillLineMenu(menu, firstRow);
        if (!menu.isEmpty()) lumi::ui::showMenu(menu, m_list->viewport()->mapToGlobal(p));
    });
    // S91: Kopf und drei Zeilen bleiben immer sichtbar — sonst drueckt der
    // Wort-Streifen die Liste in einem knappen Panel auf anderthalb Zeilen
    m_list->setMinimumHeight(m_list->horizontalHeader()->sizeHint().height() +
                              3 * m_list->verticalHeader()->defaultSectionSize() +
                              2 * m_list->frameWidth());
    vl->addWidget(m_list, 1);

    // S90 (LB5-2, Entscheid L6-1 a): Wort-Zeiten — ein Streifen mit den Worten
    // der markierten Zeile, sichtbar mit dem Schalter „Words"
    m_wordList = new QListWidget(this);
    m_wordList->setObjectName(QStringLiteral("lyricsSyncWords"));
    m_wordList->setFlow(QListView::LeftToRight);
    m_wordList->setWrapping(true);
    m_wordList->setResizeMode(QListView::Adjust);
    m_wordList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_wordList->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_wordList->setSpacing(2);
    m_wordList->setMaximumHeight(96);
    m_wordList->setToolTip(
        tr("Words of the selected line with their times. The selected word gets the next tap; "
           "after the last word the tap moves on to the next line. Click a word to tap it "
           "again."));
    m_wordList->setVisible(false);
    vl->addWidget(m_wordList);
    connect(m_wordList, &QListWidget::currentRowChanged, this, [this](int firstRow) {
        if (!m_filling && firstRow >= 0) m_word = firstRow;
    });
    m_wordList->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_wordList, &QWidget::customContextMenuRequested, this, [this](const QPoint& p) {
        const int word = m_wordList->row(m_wordList->itemAt(p));
        if (word < 0) return;
        selectWord(word);
        QMenu menu(this);
        fillWordMenu(menu, word);
        if (!menu.isEmpty()) lumi::ui::showMenu(menu, m_wordList->viewport()->mapToGlobal(p));
    });

    const auto button = [this](const QString& text, const char* name, const QString& tip) {
        auto* k = new QPushButton(text, this);
        k->setObjectName(QLatin1String(name));
        k->setToolTip(tip);
        return k;
    };
    auto* firstRow = new QHBoxLayout();
    m_tap = button(tr("Tap"), "lyricsSyncTap",
                  tr("Gives the selected line the current playback position and moves to the "
                     "next line (Enter or T anywhere in this panel, except in input fields)."));
    auto* minus = button(tr("−100 ms"), "lyricsSyncMinus", tr("Selected lines 100 ms earlier."));
    auto* plus = button(tr("+100 ms"), "lyricsSyncPlus", tr("Selected lines 100 ms later."));
    auto* abMinus = button(tr("From here −"), "lyricsSyncFromMinus",
                          tr("All lines from the first selected one 100 ms earlier."));
    auto* abPlus = button(tr("From here +"), "lyricsSyncFromPlus",
                         tr("All lines from the first selected one 100 ms later."));
    firstRow->addWidget(m_tap);
    firstRow->addWidget(minus);
    firstRow->addWidget(plus);
    firstRow->addWidget(abMinus);
    firstRow->addWidget(abPlus);
    firstRow->addStretch(1);
    vl->addLayout(firstRow);

    auto* secondRow = new QHBoxLayout();
    auto* clearButton = button(tr("Clear time"), "lyricsSyncClear",
                         tr("Removes the time of the selected lines."));
    auto* fresh = button(tr("Reload"), "lyricsSyncReload",
                      tr("Takes the lyrics of the playing track again — unsaved times are "
                         "discarded."));
    m_save = button(tr("Save"), "lyricsSyncSave",
                        tr("Writes a .lrc next to the lyrics file (or to the folder for fetched "
                           "lyrics). Possible once every text line has a time."));
    m_follow = new QCheckBox(tr("Follow playback"), this);
    m_follow->setObjectName(QStringLiteral("lyricsSyncFollow"));
    m_follow->setToolTip(tr("Keeps the line at the playback position in view."));
    secondRow->addWidget(clearButton);
    secondRow->addWidget(fresh);
    secondRow->addWidget(m_save);
    // S88: Rueckgaengig / Wiederholen fuer die Schritte an den Zeiten
    m_undo = button(tr("Undo"), "lyricsSyncUndo",
                   tr("Takes back the last step (tap, shift, clear, typed time). Ctrl+Z in "
                      "the list."));
    m_redo = button(tr("Redo"), "lyricsSyncRedo",
                   tr("Restores the step taken back last. Ctrl+Y in the list."));
    secondRow->addWidget(m_undo);
    secondRow->addWidget(m_redo);
    connect(m_undo, &QPushButton::clicked, this, &LyricsSyncPanel::undo);
    connect(m_redo, &QPushButton::clicked, this, &LyricsSyncPanel::repeat);
    secondRow->addStretch(1);
    vl->addLayout(secondRow);
    // S90 (LB5, Entscheid L6-3 a): Stimmen fuer Duette — je Zeile
    auto* voiceRow = new QHBoxLayout();
    voiceRow->addWidget(new QLabel(tr("Voice:"), this));
    const auto voiceButton = [&](const QString& text, const char* name, ly::Stimme s,
                                const QString& tip) {
        auto* k = button(text, name, tip);
        connect(k, &QPushButton::clicked, this, [this, s]() { setVoice(s); });
        voiceRow->addWidget(k);
    };
    voiceButton(tr("1"), "lyricsSyncVoice1", ly::Stimme::Eins,
               tr("Selected lines are sung by voice 1 (key 1 in the list)."));
    voiceButton(tr("2"), "lyricsSyncVoice2", ly::Stimme::Zwei,
               tr("Selected lines are sung by voice 2 (key 2 in the list)."));
    voiceButton(tr("Both"), "lyricsSyncVoiceBoth", ly::Stimme::Beide,
               tr("Selected lines are sung by both voices (key 3 in the list)."));
    voiceRow->addStretch(1);
    // S90 (LB5-2): Wort-Zeiten klopfen
    m_wordsOn = new QCheckBox(tr("Words"), this);
    m_wordsOn->setObjectName(QStringLiteral("lyricsSyncWordMode"));
    m_wordsOn->setToolTip(
        tr("Tap word times: shows the words of the selected line; Tap (Enter or T) gives the "
           "selected word the playback position and moves to the next word. The first word "
           "carries the time of the line. −100 ms / +100 ms then shift the selected word. A "
           "line is saved with word times only when all its words have one."));
    m_wordClear = button(tr("Clear words"), "lyricsSyncClearWords",
                         tr("Removes the word times of the selected lines; the time of the "
                            "line stays."));
    m_wordClear->setVisible(false);
    voiceRow->addWidget(m_wordClear);
    voiceRow->addWidget(m_wordsOn);
    connect(m_wordsOn, &QCheckBox::toggled, this, &LyricsSyncPanel::setWordMode);
    connect(m_wordClear, &QPushButton::clicked, this, &LyricsSyncPanel::deleteWordTimes);
    vl->addLayout(voiceRow);
    secondRow = new QHBoxLayout();  // dritte Reihe: Versatz und Mitlaufen
    // S88 (Entscheid Patrik a): Versatz nur dieses Titels — verschiebt den
    // ganzen Text, ohne die Zeiten oder die Datei anzufassen; wirkt sofort
    m_offsetField = new QSpinBox(this);
    m_offsetField->setObjectName(QStringLiteral("lyricsSyncTrackOffset"));
    m_offsetField->setRange(-60000, 60000);
    m_offsetField->setSingleStep(50);
    m_offsetField->setSuffix(tr(" ms"));
    m_offsetField->setToolTip(
        tr("Timing offset for this track only: positive = the lyrics appear earlier, negative "
           "= later. Shifts the whole text without changing the times or the file; remembered "
           "per track, applied at once (no Save needed)."));
    secondRow->addWidget(new QLabel(tr("Track offset:"), this));
    secondRow->addWidget(m_offsetField);
    connect(m_offsetField, QOverload<int>::of(&QSpinBox::valueChanged), this,
            &LyricsSyncPanel::setTitleOffset);
    // S92 (Wunsch Patrik): Vorlauf des Doppelklicks — einstellbar und gemerkt
    m_preRoll = new QDoubleSpinBox(this);
    m_preRoll->setObjectName(QStringLiteral("lyricsSyncPreroll"));
    m_preRoll->setRange(0.0, kPreRollMaxMs / 1000.0);
    m_preRoll->setDecimals(1);
    m_preRoll->setSingleStep(0.5);
    m_preRoll->setSuffix(tr(" s"));
    m_preRoll->setToolTip(
        tr("How far before a line a double-click starts playback (0–10 s; 0 = exactly on the "
           "line). Also in the right-click menu of the list. Remembered across restarts."));
    m_preRollMs = std::clamp(
        QSettings().value(QStringLiteral("lyricsSync/prerollMs"), kPreRollMs).toInt(), 0,
        kPreRollMaxMs);
    m_preRoll->setValue(m_preRollMs / 1000.0);
    secondRow->addWidget(new QLabel(tr("Pre-roll:"), this));
    secondRow->addWidget(m_preRoll);
    connect(m_preRoll, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
            [this](double s) { setPreRollMs(static_cast<int>(std::lround(s * 1000.0))); });
    secondRow->addStretch(1);
    secondRow->addWidget(m_follow);
    vl->addLayout(secondRow);

    // S91 (LB5-3, Entscheid L6-4 a): langsamer abspielen zum Klopfen
    auto* tempoRow = new QHBoxLayout();
    m_tempo = new QSlider(Qt::Horizontal, this);
    m_tempo->setObjectName(QStringLiteral("lyricsSyncSpeed"));
    m_tempo->setRange(kTempoMin, 100);
    m_tempo->setSingleStep(5);
    m_tempo->setPageStep(10);
    m_tempo->setValue(100);
    m_tempo->setToolTip(
        tr("Playback speed for tapping: 50–100 %. Slower playback also lowers the pitch. The "
           "times you tap stay times in the track — they fit at normal speed. Applies only while "
           "this panel is visible; hidden, the track plays at 100 %."));
    m_tempoText = new QLabel(QStringLiteral("100 %"), this);
    m_tempoText->setObjectName(QStringLiteral("lyricsSyncSpeedText"));
    tempoRow->addWidget(new QLabel(tr("Speed:"), this));
    tempoRow->addWidget(m_tempo, 1);
    tempoRow->addWidget(m_tempoText);
    vl->addLayout(tempoRow);
    connect(m_tempo, &QSlider::valueChanged, this, &LyricsSyncPanel::setTempo);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("lyricsSyncStatus"));
    m_status->setWordWrap(true);
    vl->addWidget(m_status);

    connect(m_tap, &QPushButton::clicked, this,
            [this]() { tap(MultiEffectVisualizer::playPositionMs()); });
    connect(minus, &QPushButton::clicked, this, [this]() { shiftLines(-kStepMs, false); });
    connect(plus, &QPushButton::clicked, this, [this]() { shiftLines(kStepMs, false); });
    connect(abMinus, &QPushButton::clicked, this, [this]() { shiftLines(-kStepMs, true); });
    connect(abPlus, &QPushButton::clicked, this, [this]() { shiftLines(kStepMs, true); });
    connect(clearButton, &QPushButton::clicked, this, &LyricsSyncPanel::deleteTime);
    connect(fresh, &QPushButton::clicked, this, [this]() { adoptRunning(true); });
    connect(m_save, &QPushButton::clicked, this, &LyricsSyncPanel::save);

    // Vorhoeren: kurz vor die Zeile springen
    connect(m_list, &QTableWidget::cellDoubleClicked, this,
            [this](int firstRow, int) { jumpToRow(firstRow, m_preRollMs); });
    // die markierte Zeile in der Wellenform hervorheben
    connect(m_list, &QTableWidget::itemSelectionChanged, this, [this]() {
        if (m_filling) return;
        // eine andere Zeile: der naechste Tap trifft ihr erstes Wort ohne Zeit
        m_word = -1;
        showWords();
        showStatus();
    });
    // Zeit von Hand (F2): mm:ss.xx; leer = ohne Zeit; Unlesbares wird verworfen
    connect(m_list, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* item) {
        if (m_filling || item == nullptr || item->column() != kTime) return;
        const int firstRow = item->row();
        if (firstRow < 0 || firstRow >= static_cast<int>(m_text.zeilen.size())) return;
        const QString input = item->text().trimmed();
        const std::int64_t time =
            input.isEmpty() ? -1 : ly::detail::zeit(input.toStdString());
        if (!input.isEmpty() && time < 0)
        {
            showRow(firstRow);  // unlesbar: alter Wert zurueck
            return;
        }
        if (m_text.zeilen[static_cast<std::size_t>(firstRow)].zeitMs == time)
        {
            showRow(firstRow);  // nichts geaendert: nur die Schreibweise richten
            return;
        }
        remember(currentStatus());
        ly::Zeile& z = m_text.zeilen[static_cast<std::size_t>(firstRow)];
        // die Wort-Zeiten gehen mit der Zeile (ohne Zeilen-Zeit sind sie wertlos)
        if (time < 0) z.worte.clear();
        else if (z.zeitMs >= 0)
            for (ly::Wort& w : z.worte)
                if (w.zeitMs >= 0) w.zeitMs = std::max<std::int64_t>(0, w.zeitMs + time - z.zeitMs);
        z.zeitMs = time;
        m_changed = true;
        showRow(firstRow);
        showStatus();
        preview();
    });

    m_clock = new QTimer(this);
    m_clock->setInterval(50);  // die Wellenform soll fliessen, nicht ruckeln
    connect(m_clock, &QTimer::timeout, this, &LyricsSyncPanel::showPosition);

    // S92 (Sichttest H1): Enter / T klopfen im ganzen Panel, nicht nur in der
    // Zeilenliste — nach einem Klick in den Wort-Streifen, auf einen Schalter
    // oder den Schieber gingen die Tasten ins Leere. Eingabefelder behalten
    // ihre Tasten (Track offset; die Zeit per F2 hat ein eigenes Feld).
    for (QWidget* w : findChildren<QWidget*>())
        if (qobject_cast<QAbstractSpinBox*>(w) == nullptr && qobject_cast<QLineEdit*>(w) == nullptr)
            w->installEventFilter(this);
}

QList<int> LyricsSyncPanel::markedRows() const
{
    QList<int> series;
    for (const QModelIndex& i : m_list->selectionModel()->selectedRows()) series.append(i.row());
    std::sort(series.begin(), series.end());
    return series;
}

void LyricsSyncPanel::load(const TrackInfo& track, const ly::Songtext& text)
{
    m_track = track;
    m_text = text;
    m_loaded = text;
    m_undoStack.clear();  // die Geschichte gehoert zur Arbeitskopie
    m_before.clear();
    // die Zeiten stehen in der Liste so, wie sie in der Datei stuenden —
    // der Versatz der Datei bleibt als `[offset:]` erhalten
    m_changed = false;
    m_running = -1;
    // S88: der Versatz, der nur fuer diesen Titel gilt (offsets.json)
    m_titleOffsetMs = lumi::audio::lyricsTitleOffsetMs(
        track, m_folder.isEmpty() ? lumi::audio::lyricsFolder() : m_folder);
    showTitleOffset();
    fillList();
    if (m_list->rowCount() > 0) m_list->selectRow(0);
    showStatus();
    loadWaveform(track.filePath);
}

void LyricsSyncPanel::fillList()
{
    m_filling = true;
    m_list->setRowCount(static_cast<int>(m_text.zeilen.size()));
    for (int r = 0; r < m_list->rowCount(); ++r)
    {
        m_list->removeCellWidget(r, kJump);  // Knoepfe der vorigen Fuellung
        m_list->setItem(r, kTime, new QTableWidgetItem());
        auto* jump = new QTableWidgetItem();
        jump->setFlags(jump->flags() & ~Qt::ItemIsEditable);
        m_list->setItem(r, kJump, jump);
        auto* text = new QTableWidgetItem();
        text->setFlags(text->flags() & ~Qt::ItemIsEditable);
        m_list->setItem(r, kText, text);
        auto* voice = new QTableWidgetItem();
        voice->setFlags(voice->flags() & ~Qt::ItemIsEditable);
        voice->setTextAlignment(Qt::AlignCenter);
        m_list->setItem(r, kVoice, voice);
        showRow(r);
    }
    m_list->resizeColumnToContents(kTime);
    if (m_list->columnWidth(kTime) < 80) m_list->setColumnWidth(kTime, 80);
    m_list->setColumnWidth(kJump, 34);
    m_list->setColumnWidth(kVoice, 48);
    m_filling = false;
}

void LyricsSyncPanel::showRow(int firstRow)
{
    if (firstRow < 0 || firstRow >= static_cast<int>(m_text.zeilen.size())) return;
    const ly::Zeile& z = m_text.zeilen[static_cast<std::size_t>(firstRow)];
    const bool wasFilling = m_filling;
    m_filling = true;
    m_list->item(firstRow, kTime)->setText(timeText(z.zeitMs));
    m_list->item(firstRow, kText)->setText(QString::fromStdString(z.text));
    m_list->item(firstRow, kVoice)->setText(z.text.empty() ? QString() : voiceText(z.stimme));
    for (const int s : {static_cast<int>(kTime), static_cast<int>(kText)})
    {
        QFont f = m_list->item(firstRow, s)->font();
        f.setBold(firstRow == m_running);  // die Zeile an der Abspielposition
        m_list->item(firstRow, s)->setFont(f);
    }
    // Sprung-Knopf: nur wo es eine Zeit gibt, zu der man springen kann
    const bool hasButton = m_list->cellWidget(firstRow, kJump) != nullptr;
    if (z.zeitMs >= 0 && !hasButton)
    {
        auto* button = new QToolButton(m_list);
        button->setObjectName(QStringLiteral("lyricsSyncJump"));
        button->setText(QString::fromUtf8("▶"));
        button->setAutoRaise(true);  // flach: die Zeilenfarbe scheint durch
        button->setFocusPolicy(Qt::NoFocus);  // S92: der Fokus bleibt in der Liste (Enter / T)
        button->setToolTip(tr("Jump to the time of this line."));
        connect(button, &QToolButton::clicked, this, [this, firstRow]() { jumpToRow(firstRow, 0); });
        m_list->setCellWidget(firstRow, kJump, button);
    }
    else if (z.zeitMs < 0 && hasButton)
    {
        m_list->removeCellWidget(firstRow, kJump);
    }
    m_filling = wasFilling;
}

void LyricsSyncPanel::adjustStatusHeight()
{
    // S91: ein umbrechendes Label meldet dem Layout als Mindesthoehe nur EINE
    // Zeile — wird das Panel knapp, schneidet das Layout die zweite ab. Die
    // Hoehe fuer die tatsaechliche Breite deshalb selbst als Minimum setzen;
    // das Dock (Scrollarea) scrollt dann, statt zu beschneiden.
    if (m_status == nullptr || layout() == nullptr) return;
    const QMargins rim = layout()->contentsMargins();
    const int totalWidth = std::max(1, width() - rim.left() - rim.right());
    const int height = m_status->text().isEmpty() ? 0 : m_status->heightForWidth(totalWidth);
    if (m_status->minimumHeight() != height) m_status->setMinimumHeight(height);
}

void LyricsSyncPanel::resizeEvent(QResizeEvent* event)
{
    PanelBase::resizeEvent(event);
    adjustStatusHeight();
}

int LyricsSyncPanel::openLines() const
{
    return static_cast<int>(std::count_if(m_text.zeilen.begin(), m_text.zeilen.end(),
                                          [](const ly::Zeile& z) {
                                              return z.zeitMs < 0 && !z.text.empty();
                                          }));
}

void LyricsSyncPanel::showStatus()
{
    const bool title = !m_track.filePath.isEmpty();
    const bool foreign = title && lumi::audio::runningTitle().filePath != m_track.filePath;
    m_headPitch->setText(!title ? tr("No track loaded.")
                    : m_track.artist.isEmpty()
                          ? m_track.title
                          : QStringLiteral("%1 — %2").arg(m_track.artist, m_track.title));

    const int open = openLines();
    QString status;
    if (m_text.leer())
        status = title ? tr("No lyrics for this track.") : QString();
    else if (foreign)
        status = tr("Another track is playing now. Save these times, or Reload to take the "
                   "new track.");
    else if (open > 0)
        status = tr("Lines without a time: %1").arg(open);
    else if (m_changed)
        status = tr("All lines have a time — not saved yet.");
    else
        status = tr("All lines have a time.");
    // S90 (LB5-2): Zeilen mit halb geklopften Worten gehen ohne Wort-Zeiten hinaus
    if (!m_text.leer() && !foreign)
        if (const int openWords = openWordLines(); openWords > 0)
            status += QLatin1Char(' ') +
                     tr("Lines with words still to tap: %1 (saved without word times).")
                         .arg(openWords);
    m_status->setText(status);
    adjustStatusHeight();
    showWords();

    // Striche in der Wellenform: Zeiten als Abspielpositionen (Zeit − Versatz)
    std::vector<std::int64_t> markers;
    for (const ly::Zeile& z : m_text.zeilen)
        if (z.zeitMs >= 0) markers.push_back(z.zeitMs - offset());
    const QList<int> selected = markedRows();
    // mit „Words" dazu die Wort-Zeiten der markierten Zeile
    if (wordMode() && !selected.isEmpty() &&
        selected.first() < static_cast<int>(m_text.zeilen.size()))
        for (const ly::Wort& w : m_text.zeilen[static_cast<std::size_t>(selected.first())].worte)
            if (w.zeitMs >= 0) markers.push_back(w.zeitMs - offset());
    std::int64_t selectedTime = -1;
    if (!selected.isEmpty() && selected.first() < static_cast<int>(m_text.zeilen.size()) &&
        m_text.zeilen[static_cast<std::size_t>(selected.first())].zeitMs >= 0)
        selectedTime =
            m_text.zeilen[static_cast<std::size_t>(selected.first())].zeitMs - offset();
    m_waveform->setMarkers(std::move(markers), selectedTime);

    m_tap->setEnabled(!m_text.leer() && !foreign);
    m_undo->setEnabled(!m_undoStack.empty());
    m_redo->setEnabled(!m_before.empty());
    m_save->setEnabled(m_changed && !m_text.leer() && open == 0 && !targetPath().isEmpty());
}

bool LyricsSyncPanel::tap(std::int64_t posMs)
{
    const QList<int> series = markedRows();
    if (series.isEmpty() || m_text.leer()) return false;
    const int firstRow = series.first();
    // wie der Knoten rechnet: wirksame Zeit = Position + Versatz (Datei + Titel)
    const std::int64_t time = std::max<std::int64_t>(0, posMs + offset());
    const auto toNextLine = [this, firstRow]() {
        // weiter zur naechsten TEXTzeile (Leerzeilen brauchen keine Zeit)
        int next = firstRow + 1;
        while (next < static_cast<int>(m_text.zeilen.size()) &&
               m_text.zeilen[static_cast<std::size_t>(next)].text.empty())
            ++next;
        if (next < static_cast<int>(m_text.zeilen.size()))
        {
            m_list->selectRow(next);
            m_list->scrollToItem(m_list->item(next, kText),
                                  QAbstractItemView::PositionAtCenter);
        }
    };
    ly::Zeile& z = m_text.zeilen[static_cast<std::size_t>(firstRow)];

    if (wordMode())
    {
        // S90 (LB5-2): der Tap gilt dem gewaehlten WORT der Zeile
        std::vector<ly::Wort> words = wordsOf(z);
        if (words.empty()) return false;  // Leerzeile
        remember(currentStatus());
        const int n = static_cast<int>(words.size());
        const int idx = std::clamp(m_word, 0, n - 1);
        words[static_cast<std::size_t>(idx)].zeitMs = time;
        z.worte = std::move(words);
        if (idx == 0) z.zeitMs = time;  // das erste Wort traegt die Zeit der Zeile
        m_changed = true;
        showRow(firstRow);
        if (idx + 1 < n)
        {
            m_word = idx + 1;
            showWords();
        }
        else
        {
            toNextLine();  // die Auswahl wechselt: ihr erstes offenes Wort ist dran
        }
        showStatus();
        preview();
        return true;
    }

    remember(currentStatus());
    // hat die Zeile Wort-Zeiten, gehen sie mit der Zeile
    if (z.zeitMs >= 0)
        for (ly::Wort& w : z.worte)
            if (w.zeitMs >= 0) w.zeitMs = std::max<std::int64_t>(0, w.zeitMs + time - z.zeitMs);
    z.zeitMs = time;
    m_changed = true;
    showRow(firstRow);
    toNextLine();
    showStatus();
    preview();
    return true;
}

std::vector<ly::Wort> LyricsSyncPanel::wordsOf(const ly::Zeile& z)
{
    if (!z.worte.empty()) return z.worte;
    std::vector<ly::Wort> out;
    for (const std::string& piece : ly::wortStuecke(z)) out.push_back({-1, piece});
    return out;
}

void LyricsSyncPanel::setWordMode(bool an)
{
    if (m_wordsOn->isChecked() != an)
    {
        m_wordsOn->setChecked(an);  // meldet sich hier wieder
        return;
    }
    m_word = -1;
    showWords();
    showStatus();
}

bool LyricsSyncPanel::wordMode() const
{
    return m_wordsOn != nullptr && m_wordsOn->isChecked();
}

void LyricsSyncPanel::selectWord(int index)
{
    m_word = index;
    showWords();
}

int LyricsSyncPanel::openWordLines() const
{
    return static_cast<int>(
        std::count_if(m_text.zeilen.begin(), m_text.zeilen.end(), [](const ly::Zeile& z) {
            return std::any_of(z.worte.begin(), z.worte.end(),
                               [](const ly::Wort& w) { return w.zeitMs < 0; });
        }));
}

void LyricsSyncPanel::deleteWordTimes()
{
    Revision previous = currentStatus();
    bool anything = false;
    for (const int r : markedRows())
    {
        ly::Zeile& z = m_text.zeilen[static_cast<std::size_t>(r)];
        if (z.worte.empty()) continue;
        z.worte.clear();
        anything = true;
    }
    if (!anything) return;
    remember(std::move(previous));
    m_changed = true;
    m_word = -1;
    showStatus();
    preview();
}

void LyricsSyncPanel::showWords()
{
    if (m_wordList == nullptr || m_wordsOn == nullptr) return;
    const bool an = wordMode();
    m_wordList->setVisible(an);
    m_wordClear->setVisible(an);
    if (!an) return;
    const bool wasFilling = m_filling;
    m_filling = true;
    m_wordList->clear();
    const QList<int> series = markedRows();
    std::vector<ly::Wort> words;
    if (!series.isEmpty() && series.first() < static_cast<int>(m_text.zeilen.size()))
        words = wordsOf(m_text.zeilen[static_cast<std::size_t>(series.first())]);
    int firstOpen = -1;
    for (std::size_t i = 0; i < words.size(); ++i)
    {
        const ly::Wort& w = words[i];
        if (w.zeitMs < 0 && firstOpen < 0) firstOpen = static_cast<int>(i);
        auto* item = new QListWidgetItem(
            QString::fromStdString(w.text).trimmed() + QLatin1Char('\n') +
            (w.zeitMs >= 0 ? timeText(w.zeitMs) : QString::fromUtf8("—")));
        item->setTextAlignment(Qt::AlignCenter);
        m_wordList->addItem(item);
    }
    // welches Wort der naechste Tap trifft: das gewaehlte, sonst das erste ohne Zeit
    if (m_word < 0 || m_word >= static_cast<int>(words.size()))
        m_word = firstOpen >= 0 ? firstOpen : 0;
    if (!words.empty()) m_wordList->setCurrentRow(m_word);
    m_filling = wasFilling;
}

void LyricsSyncPanel::shiftLines(int deltaMs, bool fromHere)
{
    QList<int> series = markedRows();
    if (series.isEmpty()) return;
    // S90 (LB5-2): mit „Words" verschieben −/+ das GEWAEHLTE WORT der Zeile
    if (wordMode() && !fromHere)
    {
        ly::Zeile& z = m_text.zeilen[static_cast<std::size_t>(series.first())];
        if (m_word < 0 || m_word >= static_cast<int>(z.worte.size())) return;
        ly::Wort& w = z.worte[static_cast<std::size_t>(m_word)];
        if (w.zeitMs < 0) return;
        remember(currentStatus());
        w.zeitMs = std::max<std::int64_t>(0, w.zeitMs + deltaMs);
        if (m_word == 0) z.zeitMs = w.zeitMs;  // das erste Wort traegt die Zeit der Zeile
        m_changed = true;
        showRow(series.first());
        showStatus();
        preview();
        return;
    }
    if (fromHere)
    {
        const int start = series.first();
        series.clear();
        for (int r = start; r < static_cast<int>(m_text.zeilen.size()); ++r) series.append(r);
    }
    Revision previous = currentStatus();
    bool anything = false;
    for (const int r : series)
    {
        ly::Zeile& z = m_text.zeilen[static_cast<std::size_t>(r)];
        if (z.zeitMs < 0) continue;
        z.zeitMs = std::max<std::int64_t>(0, z.zeitMs + deltaMs);
        for (ly::Wort& w : z.worte)  // die Wort-Zeiten gehen mit der Zeile
            if (w.zeitMs >= 0) w.zeitMs = std::max<std::int64_t>(0, w.zeitMs + deltaMs);
        showRow(r);
        anything = true;
    }
    if (!anything) return;
    remember(std::move(previous));
    m_changed = true;
    showStatus();
    preview();
}

void LyricsSyncPanel::deleteTime()
{
    Revision previous = currentStatus();
    bool anything = false;
    for (const int r : markedRows())
    {
        ly::Zeile& z = m_text.zeilen[static_cast<std::size_t>(r)];
        if (z.zeitMs < 0) continue;
        z.zeitMs = -1;
        z.worte.clear();  // Wort-Zeiten ohne Zeilen-Zeit sind wertlos
        showRow(r);
        anything = true;
    }
    if (!anything) return;
    remember(std::move(previous));
    m_changed = true;
    showStatus();
    preview();
}

void LyricsSyncPanel::setVoice(ly::Stimme voice)
{
    Revision previous = currentStatus();
    bool anything = false;
    for (const int r : markedRows())
    {
        ly::Zeile& z = m_text.zeilen[static_cast<std::size_t>(r)];
        if (z.text.empty() || z.stimme == voice) continue;  // Leerzeilen singt niemand
        z.stimme = voice;
        showRow(r);
        anything = true;
    }
    if (!anything) return;
    remember(std::move(previous));
    m_changed = true;
    showStatus();
    preview();
}

ly::Songtext LyricsSyncPanel::asLyrics() const
{
    ly::Songtext out = m_text;
    out.zeilen.clear();
    for (const ly::Zeile& z : m_text.zeilen)
        if (z.zeitMs >= 0) out.zeilen.push_back(z);
    // S90 (Entscheid L6-2 a): Wort-Zeiten nur, wenn ALLE Worte der Zeile eine
    // haben — sonst geht die Zeile als gewoehnliche Zeile hinaus (keine
    // erfundenen Zeiten)
    for (ly::Zeile& z : out.zeilen)
        if (std::any_of(z.worte.begin(), z.worte.end(),
                        [](const ly::Wort& w) { return w.zeitMs < 0; }))
            z.worte.clear();
    std::stable_sort(out.zeilen.begin(), out.zeilen.end(),
                     [](const ly::Zeile& a, const ly::Zeile& b) { return a.zeitMs < b.zeitMs; });
    out.synchron = !out.zeilen.empty();
    // S90 (Duett): in der Datei gilt eine Stimm-Marke bis zur naechsten — eine
    // Zeile OHNE Stimme nach einer mit Stimme liesse sich nicht schreiben und
    // kaeme beim Lesen als die Stimme davor zurueck. Traegt irgendeine Zeile
    // eine Stimme, zaehlen die uebrigen deshalb als Stimme 1 (dieselbe Farbe).
    const bool duet = std::any_of(out.zeilen.begin(), out.zeilen.end(), [](const ly::Zeile& z) {
        return z.stimme != ly::Stimme::Keine;
    });
    if (duet)
        for (ly::Zeile& z : out.zeilen)
            if (z.stimme == ly::Stimme::Keine) z.stimme = ly::Stimme::Eins;
    return out;
}

void LyricsSyncPanel::preview()
{
    // sofort im Bild: was man klopft, sieht man — gespeichert ist es damit nicht
    if (lumi::audio::runningTitle().filePath != m_track.filePath) return;
    const ly::Songtext s = asLyrics();
    if (s.leer()) return;  // noch keine Zeit: der unsynchrone Block bleibt stehen
    MultiEffectVisualizer::setSongtext(s);
}

QString LyricsSyncPanel::targetPath() const
{
    if (m_track.filePath.isEmpty() || m_text.leer()) return QString();
    // neben die Quelldatei, gleicher Name: die Suche nimmt `.lrc` vor `.txt`
    if (!m_text.datei.empty())
    {
        const QFileInfo source(QString::fromStdString(m_text.datei));
        return source.absolutePath() + QLatin1Char('/') + source.completeBaseName() +
               QStringLiteral(".lrc");
    }
    // eingebettet / ohne Datei: wie ein geholter Text
    return lumi::audio::lyricsTarget(m_track, true, lumi::audio::lyricsStore(),
                                     m_folder.isEmpty() ? lumi::audio::lyricsFolder()
                                                        : m_folder);
}

bool LyricsSyncPanel::save()
{
    if (openLines() > 0) return false;
    const QString target = targetPath();
    ly::Songtext s = asLyrics();
    if (target.isEmpty() || s.leer()) return false;
    if (m_track.durationMs > 0) s.laengeMs = m_track.durationMs;  // fuer welche Fassung
    if (!lumi::audio::saveLyrics(s, target))
    {
        m_status->setText(tr("Could not write %1").arg(QFileInfo(target).fileName()));
        return false;
    }
    BasicLogger::logInfo("Lyrics: synced lyrics saved — " + target.toStdString());
    s.datei = target.toStdString();
    s.quelle = "synced in LumiViz: " + QFileInfo(target).fileName().toStdString();
    m_text = s;  // die Leerzeilen ohne Zeit sind damit weg, wie in der Datei
    m_loaded = s;
    m_undoStack.clear();  // die Reihen sind jetzt andere: aeltere Staende passen nicht mehr
    m_before.clear();
    m_changed = false;
    fillList();
    if (lumi::audio::runningTitle().filePath == m_track.filePath)
        MultiEffectVisualizer::setSongtext(s);
    showStatus();
    m_status->setText(tr("Saved: %1").arg(QFileInfo(target).fileName()));
    return true;
}

void LyricsSyncPanel::showPosition()
{
    // ein neuer Titel: uebernehmen, solange hier nichts Ungespeichertes liegt
    adoptRunning(false);
    // Spielzeit und Wellenform laufen immer mit dem Player
    const std::int64_t pos = MultiEffectVisualizer::playPositionMs();
    const TrackInfo running = lumi::audio::runningTitle();
    const QString time =
        running.filePath.isEmpty() ? QStringLiteral("—") : playTimeText(pos, running.durationMs);
    if (m_time->text() != time) m_time->setText(time);
    m_waveform->setPosition(running.filePath == m_track.filePath ? pos : 0);
    // S92: die Sprungleiste laeuft mit — ausser, der Benutzer zieht gerade
    if (!m_bar->isSliderDown())
    {
        const QSignalBlocker rest(m_bar);
        m_bar->setEnabled(running.durationMs > 0);
        m_bar->setRange(0, std::max(0, running.durationMs));
        m_bar->setValue(static_cast<int>(std::clamp<std::int64_t>(pos, 0, m_bar->maximum())));
    }
    if (m_text.leer() || running.filePath != m_track.filePath) return;

    // die Zeile an der Abspielposition: die spaeteste, deren Zeit erreicht ist
    // S88: der Lyrics-Editor kann den Versatz dieses Titels verstellt haben
    const std::int64_t titleOffset = MultiEffectVisualizer::songtextTitelVersatzMs();
    if (titleOffset != m_titleOffsetMs)
    {
        m_titleOffsetMs = titleOffset;
        showTitleOffset();
        showStatus();
    }
    const std::int64_t now = MultiEffectVisualizer::playPositionMs() + offset();
    int firstRow = -1;
    std::int64_t best = -1;
    for (int r = 0; r < static_cast<int>(m_text.zeilen.size()); ++r)
    {
        const std::int64_t t = m_text.zeilen[static_cast<std::size_t>(r)].zeitMs;
        if (t >= 0 && t <= now && t >= best)
        {
            best = t;
            firstRow = r;
        }
    }
    if (firstRow == m_running) return;
    const int old = m_running;
    m_running = firstRow;
    showRow(old);
    showRow(firstRow);
    if (m_follow->isChecked() && firstRow >= 0)
        m_list->scrollToItem(m_list->item(firstRow, kText), QAbstractItemView::PositionAtCenter);
}

void LyricsSyncPanel::adoptRunning(bool forced)
{
    const TrackInfo title = lumi::audio::runningTitle();
    const ly::Songtext text = MultiEffectVisualizer::songtext();
    if (!forced)
    {
        if (m_changed)  // Arbeit nie stillschweigend verwerfen
        {
            showStatus();
            return;
        }
        // nichts Neues: derselbe Titel und derselbe Text (ein Online-Fund
        // kommt nach dem Titelwechsel — deshalb zaehlt auch der Text)
        if (title.filePath == m_track.filePath && text.zeilen == m_text.zeilen) return;
    }
    load(title, text);
}

void LyricsSyncPanel::onActivate()
{
    adoptRunning(false);
    applyTempo();  // wieder sichtbar: der Wert des Schiebers gilt wieder
    m_clock->start();
}

void LyricsSyncPanel::onDeactivate()
{
    m_clock->stop();
    applyTempo();  // verborgen: der Player spielt mit 100 %
}

bool LyricsSyncPanel::eventFilter(QObject* watched, QEvent* event)
{
    // Tasten der LISTE — waehrend F2 die Zeit bearbeitet, hat das Eingabefeld
    // den Fokus und die Tasten kommen hier gar nicht an
    // S88: Ctrl+Z / Ctrl+Y (auch Ctrl+Shift+Z) gehoeren in der Liste dem Panel.
    // ShortcutOverride annehmen, sonst nimmt das fensterweite Kuerzel
    // (Edit → Undo, CommandBus) die Taste, bevor sie als KeyPress hier ankommt.
    if (watched == m_list &&
        (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress))
    {
        auto* keyEvent = static_cast<QKeyEvent*>(event);
        const bool ctrl = (keyEvent->modifiers() & Qt::ControlModifier) != 0;
        const bool shift = (keyEvent->modifiers() & Qt::ShiftModifier) != 0;
        const bool back = ctrl && !shift && keyEvent->key() == Qt::Key_Z;
        const bool before = ctrl && (keyEvent->key() == Qt::Key_Y || (shift && keyEvent->key() == Qt::Key_Z));
        if (back || before)
        {
            if (event->type() == QEvent::ShortcutOverride)
            {
                event->accept();
                return true;
            }
            if (back)
                undo();
            else
                repeat();
            return true;
        }
    }
    // S92: Enter / T klopfen in jedem Kind des Panels, das den Filter traegt
    // (alle ausser den Eingabefeldern, s. setupUI). ShortcutOverride annehmen,
    // damit ein frei belegtes Kuerzel auf T oder Enter die Taste hier nicht nimmt.
    if (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)
    {
        auto* keyEvent = static_cast<QKeyEvent*>(event);
        const bool withoutModifier =
            (keyEvent->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) == 0;
        if (withoutModifier && (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter ||
                           keyEvent->key() == Qt::Key_T))
        {
            if (event->type() == QEvent::ShortcutOverride)
            {
                event->accept();
                return true;
            }
            if (m_tap->isEnabled()) tap(MultiEffectVisualizer::playPositionMs());
            return true;
        }
    }
    if (watched == m_list && event->type() == QEvent::KeyPress)
    {
        const auto* keyEvent = static_cast<QKeyEvent*>(event);
        // S90 (Duett): 1 / 2 / 3 setzen die Stimme der markierten Zeilen
        if (keyEvent->modifiers() == Qt::NoModifier || keyEvent->modifiers() == Qt::KeypadModifier)
        {
            if (keyEvent->key() == Qt::Key_1) { setVoice(ly::Stimme::Eins); return true; }
            if (keyEvent->key() == Qt::Key_2) { setVoice(ly::Stimme::Zwei); return true; }
            if (keyEvent->key() == Qt::Key_3) { setVoice(ly::Stimme::Beide); return true; }
        }
    }
    return PanelBase::eventFilter(watched, event);
}
