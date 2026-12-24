/**
 ****************************************************************************************
 * @file   LyricsAlternativesDialog.hpp
 * @brief  Andere Fassungen eines Songtexts suchen, vergleichen und uebernehmen (S87)
 *
 * @details
 * Wunsch Patrik S87: der automatische Abruf erwischt mitunter die falsche
 * Fassung (zwei Versionen eines Songs, Titel mit Zusaetzen). Der Dialog fragt
 * `/api/search` von lrclib.net mit **frei waehlbarem** Titel und Interpreten
 * und zeigt die Eintraege mit Album, Dauer (und Abweichung zur Datei),
 * Zeilenzahl und Vermerk. Die gerade gezeigte Fassung steht fett.
 *
 * **Vergleichen:** bis zu drei markierte Eintraege stehen nebeneinander, als
 * LRC-Text MIT Zeitmarken (hervorgehoben). Laeuft der Titel, zeigt ein Balken
 * in jeder Spalte, wo der Song gerade ist — so sieht man, welche Fassung zum
 * Gesang passt. Tabelle und Texte teilen sich die Hoehe ueber einen Griff.
 *
 * **Uebernehmen** ersetzt die gespeicherte Fassung, sperrt die bisherige aber
 * nicht, und laesst den Dialog offen (weiter vergleichen). Wer einen
 * gesperrten Eintrag uebernimmt, hebt die Sperre auf.
 *
 * **Kopfzeile:** Titel, Laenge der Datei und laufende Spielzeit — die Laenge
 * ist der Massstab fuer die Spalte Duration. **Songwechsel:** laeuft ein
 * anderer Titel als der, fuer den der Dialog offen ist, sagt er das und bietet
 * an, auf den laufenden zu wechseln (wie Lyrics Sync: nie stillschweigend).
 *
 * Die Suche ist eine ausdrueckliche Handlung: sie sendet die beiden
 * Suchbegriffe an den Dienst, auch wenn die selbsttaetige Online-Suche in den
 * Einstellungen aus ist. Der Dialog sagt das. Er ist nicht modal — der Player
 * bleibt bedienbar.
 ****************************************************************************************
 */

#pragma once

#include "audio/LyricsOnline.hpp"

#include <QDialog>
#include <QTimer>

#include <array>
#include <vector>

class QCheckBox;
class QLabel;
class QLineEdit;
class QNetworkAccessManager;
class QNetworkReply;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;

class LyricsAlternativesDialog : public QDialog
{
    Q_OBJECT

public:
    static constexpr int kColumnCount = 3;  ///< so viele Fassungen stehen nebeneinander

    /// `aktuelleId` = Kennung des gerade gezeigten Texts (0 = keine/unbekannt;
    /// dann wird die gezeigte Fassung am Wortlaut erkannt).
    LyricsAlternativesDialog(const TrackInfo& track, qint64 currentId,
                             QWidget* parent = nullptr);

    /// Kandidaten anzeigen — von der Netzantwort gerufen; oeffentlich fuer
    /// Tests ohne Netz. Sortiert nach der Naehe der Dauer zur Datei.
    void showCandidates(std::vector<lumi::audio::LyricsCandidate> candidates);

    /// Die Fassung in Vergleichsspalte `spalte` uebernehmen (ihr Knopf „Use").
    void applySelected(int column = 0);

    /// Balken auf die Zeile bei `posMs` setzen (vom Zeitgeber gerufen;
    /// oeffentlich fuer Tests).
    void showPosition(std::int64_t posMs);

    /// Kopfzeile (Titel, Laenge, Spielzeit), Balken und Titelwechsel nachfuehren
    /// — vom Zeitgeber gerufen; oeffentlich fuer Tests.
    void refresh();

    /// Auf den Titel wechseln, der jetzt laeuft (Knopf im Hinweis nach einem
    /// Songwechsel): Suchbegriffe, Liste und Suche beginnen neu.
    void takeRunningTitle();

    /// Benutzerordner ersetzen (Tests — der echte bleibt unberuehrt).
    void setUserFolder(const QString& folder) { m_folder = folder; }

    /// Keine Suche beim Oeffnen (Tests).
    static void setSearchOnOpen(bool an);

private:
    struct Column
    {
        QWidget* frame = nullptr;
        QLabel* header = nullptr;
        QPushButton* useButton = nullptr;
        QPlainTextEdit* text = nullptr;
        int candidate = -1;   ///< Index in m_kandidaten, -1 = leer
        int row = -1;      ///< zuletzt markierte Zeile
    };

    void search();
    void send();
    void showReply(QNetworkReply* reply);
    void selectionChanged();
    void addRemarks();
    [[nodiscard]] bool isCurrent(const lumi::audio::LyricsCandidate& k) const;
    [[nodiscard]] QString folder() const;

    TrackInfo m_track;
    qint64 m_currentId = 0;
    QString m_folder;
    std::vector<lumi::audio::LyricsCandidate> m_candidates;

    QLabel* m_headPitch = nullptr;         ///< Titel, Laenge und Spielzeit
    QWidget* m_change = nullptr;     ///< Hinweis „ein anderer Titel laeuft" + Knopf
    QLabel* m_changeText = nullptr;
    QLineEdit* m_title = nullptr;
    QLineEdit* m_interpret = nullptr;
    QPushButton* m_browse = nullptr;
    QLabel* m_status = nullptr;
    QTableWidget* m_table = nullptr;
    QCheckBox* m_follow = nullptr;
    std::array<Column, kColumnCount> m_columns;

    QNetworkAccessManager* m_net = nullptr;
    QNetworkReply* m_running = nullptr;
    QTimer m_timer;   ///< Wiederholung der Suche nach 429/503
    QTimer m_marker;   ///< Abspielposition in den Texten
    int m_attempt = 0;
};

/// Sperrliste zeigen und Eintraege wieder freigeben (Settings → Audio).
void showLyricsBlockList(QWidget* parent, const QString& userFolder = QString());
