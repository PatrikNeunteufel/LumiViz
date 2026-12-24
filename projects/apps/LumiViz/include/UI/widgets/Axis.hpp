/**
 * @file Achse.hpp
 * @brief Die gemeinsame Basis der Achsen mit Lineal, Zeilen und Abspielmarke:
 *        Massstab, Zoom, Rollen, Mausrad, Schwenken, Mitlaufen (S109)
 *
 * Herausgezogen aus der `Zeitachse` des Composers (dort gebaut in S102,
 * Entscheide Patrik ZO1 bis ZO9), damit das Loop-Panel dieselbe Bedienung
 * bekommt (Entscheid Patrik S109, W1 b). Die Basis rechnet in einer
 * **neutralen ganzzahligen Einheit** — im Composer die Millisekunde — und kennt
 * weder Komposition noch Loop: was in den Zeilen liegt, zeichnet und bedient
 * die abgeleitete Achse.
 *
 * Aufbau des Fensters: oben das Lineal (bleibt beim Rollen stehen), links die
 * Spalte der Zeilennamen (bleibt beim waagrechten Rollen stehen). Unter dem
 * Lineal koennen **Kopfzeilen** liegen (im Composer die vier Master-Zeilen),
 * niedriger als eine Zeile; sie tragen negative Zeilennummern. Darunter die
 * Zeilen ab 0.
 */
#pragma once

#include <QPoint>
#include <QRect>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <cstdint>
#include <functional>

class QMenu;
class QPainter;
class QScrollBar;
class QWheelEvent;

namespace lumi::ui
{

class Axis : public QWidget
{
    Q_OBJECT

public:
    /// `kopfZeilen`: so viele Kopfzeilen liegen unter dem Lineal.
    /// `feinsteJePixel`: der feinste Massstab, in Einheiten je Pixel.
    explicit Axis(int headerRows, double finestPerPixel, QWidget* parent = nullptr);

    /// Die Abspielmarke setzen; mit Mitlaufen folgt ihr der Ausschnitt.
    void setPosition(std::int64_t position);
    /// Die Stelle, an der die Abspielmarke gerade gezeichnet ist.
    [[nodiscard]] std::int64_t position() const { return m_position; }

    // --- Geometrie (auch fuer Tests) ----------------------------------------
    [[nodiscard]] int xOf(std::int64_t position) const;
    [[nodiscard]] std::int64_t positionOf(int x) const;
    /// Mitte der Zeile (0 = die oberste Zeile unter den Kopfzeilen).
    [[nodiscard]] int yOfRow(int row) const;

    static constexpr int kHeaderWidth = 96;   ///< Spalte mit den Zeilennamen — die Vorgabe von `kopfBreite()`
    static constexpr int kBorder = 10;         ///< frei rechts neben dem Ende
    static constexpr int kRulerHeight = 24;
    static constexpr int kRowHeight = 36;

    /// Die Breite der Spalte mit den Zeilennamen. Eine Ableitung kann sie breiter
    /// machen (das Loop-Panel traegt dort den Fader, Stufe 27e-2); der Composer bleibt bei `kKopfBreite`.
    [[nodiscard]] virtual int headerWidth() const { return kHeaderWidth; }

    [[nodiscard]] int headerRows() const { return m_headerRows; }
    /// Oberkante und Hoehe einer Zeile; negativ = eine Kopfzeile unter dem
    /// Lineal (die oberste traegt `-kopfZeilen()`). Im Fenster, also um `rollY`
    /// nach oben versetzt: eine Zeile kann unter dem Lineal oder unter dem
    /// Rand liegen. Die Konstanten oben gelten fuer die nicht gerollte Achse
    /// in Normalhoehe (100 %).
    [[nodiscard]] int rowTop(int row) const
    {
        return (row < 0 ? kRulerHeight + (row + m_headerRows) * headerRowHeight()
                          : kRulerHeight + m_headerRows * headerRowHeight() + row * channelHeight()) -
               m_rollY;
    }
    [[nodiscard]] int rowHeight(int row) const { return row < 0 ? headerRowHeight() : channelHeight(); }

    // --- Hoehen-Zoom (S102, Entscheide Patrik ZO1: a, ZO2: a, ZO3: a, ZO9: a) --
    //
    // Die Hoehe der Zeilen in Prozent der Normalhoehe, 50 bis 300. Die
    // Kopfzeilen sind immer 60 % so hoch wie eine Zeile (Urteil Patrik,
    // Sichttest S100 M17). Ein Name, der nicht mehr in seine Zeile passt, wird
    // nicht gezeichnet.
    static constexpr int kHeightMin = 50;
    static constexpr int kHeightMax = 300;
    static constexpr int kHeightStep = 10;  ///< je Raste des Mausrads
    [[nodiscard]] int rowPercent() const { return m_rowPercent; }
    /// Die Hoehe setzen (auf 50…300 begrenzt). Die Stelle des Inhalts unter
    /// `yFest` bleibt im Fenster stehen (ZO5: der Mauszeiger); -1 = die
    /// Oberkante unter dem Lineal.
    void setRowPercent(int percent, int fixedY = -1);
    /// Die Hoehe einer Zeile und einer Kopfzeile in Pixeln.
    [[nodiscard]] int channelHeight() const { return kRowHeight * m_rowPercent / 100; }
    [[nodiscard]] int headerRowHeight() const { return channelHeight() * m_headerShare / 100; }
    /// Die Hoehe einer Kopfzeile in Prozent einer Zeile (Vorgabe 60, der Composer). Das
    /// Loop-Panel traegt dort die Tempo-Zeile und braucht sie hoeher (SPT-5, TP1-3 a).
    static constexpr int kDefaultHeaderShare = 60;
    void setHeaderShare(int percent);
    [[nodiscard]] int headerShare() const { return m_headerShare; }

    // --- Zuruecksetzen und Schwenken (S102, Entscheide Patrik ZO7: a, ZO8: a) --
    //
    // Mit gedrueckter mittlerer Maustaste laesst sich der Ausschnitt in beide
    // Richtungen verschieben. „Fit" setzt den Zoom zurueck.

    /// Die ganze Laenge auf der Breite, die Zeilen in Normalhoehe.
    void resetZoom();
    /// Ist der Zoom irgendwo verstellt?
    [[nodiscard]] bool zoomChanged() const { return !showsWholeTime() || m_rowPercent != 100; }
    /// Die Gesten der Achse, eine je Zeile — fuer den Tooltip von „Fit".
    [[nodiscard]] static QStringList zoomGestures();
    /// Nach Alt+Rad: verhindert, dass das Loslassen von Alt unter Windows die
    /// Menueleiste auf die Tastatur schaltet (auch fuer die Editoren des Loops, E-Z1 a).
    static void detachAltFromMenu(const QWheelEvent& event);

    // --- Mitlaufen mit der Abspielmarke (S102, Entscheid Patrik ZO6) ----------
    //
    // Hineingezoomt zeigt die Achse nur einen Ausschnitt; laeuft die
    // Wiedergabe, wandert die Abspielmarke hinaus. Mit Mitlaufen folgt der
    // Ausschnitt ihr: stetig (die Marke bleibt in der Mitte) oder seitenweise
    // (verlaesst die Marke den Ausschnitt, steht sie danach an seinem linken
    // Rand). Solange eine Maustaste in der Achse oder an einem ihrer
    // Rollbalken gedrueckt ist, steht der Ausschnitt.
    enum class FollowPlayhead
    {
        Off,
        Continuous,
        PageWise,
    };
    void setFollowPlayhead(FollowPlayhead art) { m_followPlayhead = art; }
    [[nodiscard]] FollowPlayhead followPlayhead() const { return m_followPlayhead; }
    /// Ein Rollbalken wird gezogen (oder losgelassen): so lange laeuft nichts mit.
    void holdFollowPlayhead(bool hold) { m_scrollBarHeld = hold; }
    /// Die Regel des Mitlaufens fuer jede rollende Ansicht (S127, auch die
    /// Editoren des Loops): die Marke liegt bei `imInhalt` Pixeln vom Anfang des
    /// Inhalts, sichtbar sind `breite` Pixel ab `rollJetzt`. Liefert, wohin
    /// gerollt werden soll (ungeklemmt; `rollJetzt` = bleiben).
    [[nodiscard]] static int scrollForMarker(FollowPlayhead art, int inContent, int width, int currentScroll);

    /// Die Zeile unter `y`: negativ = eine Kopfzeile, ab 0 eine Zeile — auch
    /// eine Zahl hinter der letzten (die freie Flaeche darunter).
    /// `kKeineZeile` = das Lineal; es bleibt beim Rollen stehen und deckt die
    /// Zeilen, die darunter geraten.
    static constexpr int kNoRow = -1000;
    [[nodiscard]] int rowAt(int y) const;

    // --- Rollen (S102, Entscheid Patrik ZO4: a) ------------------------------
    //
    // Die Achse fuehrt ihr Rollen selbst: das Lineal bleibt oben stehen, die
    // Zeilen rollen darunter. Den Rollbalken stellt der `AchsenRahmen`; ohne
    // ihn rollt das Mausrad trotzdem.

    /// So viele Pixel ist der Inhalt nach oben gerollt (0 = ganz oben).
    [[nodiscard]] int rollY() const { return m_rollY; }
    /// Der groesste Wert fuer `rollY`: so viel Inhalt passt nicht ins Fenster.
    [[nodiscard]] int rollYMax() const;
    /// Rollen; der Wert wird auf 0…`rollYMax` begrenzt.
    void setRollY(int y);
    /// Lineal, Kopfzeilen und alle Zeilen, nicht gerollt.
    [[nodiscard]] int contentHeight() const;

    // --- Zeit-Zoom (S102, Entscheide Patrik ZO1: a, ZO5: a, ZO9: a) -----------
    //
    // Ohne Zoom zeigt die Achse die ganze Laenge auf ihrer Breite („ganz") —
    // weiter heraus geht es nicht. Hineingezoomt steht der Massstab fest
    // (Einheiten je Pixel), auch wenn der Inhalt waechst oder das Fenster
    // breiter wird; passt dann wieder alles hinein, ist sie wieder „ganz".

    /// Ein Schritt des Mausrads: Faktor 1,25.
    static constexpr double kZoomStep = 1.25;
    /// Der Massstab, der gerade gilt.
    [[nodiscard]] double unitsPerPixel() const;
    /// Zeigt die Achse die ganze Laenge auf ihrer Breite?
    [[nodiscard]] bool showsWholeTime() const { return m_unitsPerPixel <= 0.0; }
    /// Die Zeit zoomen: `faktor` ueber 1 = hinein. Die Zeit unter `xFest`
    /// bleibt an ihrer Stelle im Fenster (ZO5: der Mauszeiger).
    void zoomTime(double factor, int fixedX);
    /// Zurueck auf die ganze Laenge.
    void showWholeTime();
    /// So viele Pixel ist die Zeit nach links gerollt (0 = der Anfang steht links).
    [[nodiscard]] int rollX() const { return m_rollX; }
    [[nodiscard]] int rollXMax() const;
    void setRollX(int x);

Q_SIGNALS:
    /// `rollX`, `rollY` oder ihre Grenzen haben sich geaendert (fuer die Rollbalken).
    void scrollingChanged();
    /// Die Hoehe der Zeilen ist anders (das Panel merkt sie sich).
    void rowPercentChanged(int percent);

protected:
    /// Zeigt die Achse etwas? Sonst zoomt das Mausrad nicht.
    [[nodiscard]] virtual bool isLoaded() const = 0;
    /// So viele Zeilen liegen unter den Kopfzeilen (fuer `inhaltHoehe`).
    [[nodiscard]] virtual int rowCount() const = 0;

    /// Die Laenge, die die Achse zeigt, in Einheiten. Die abgeleitete Achse
    /// setzt sie selbst — und laesst sie waehrend eines Zugs stehen: aenderte
    /// sich der Massstab unter der Maus, liefe der Clip ihr davon.
    [[nodiscard]] std::int64_t length() const { return m_length; }
    void setLength(std::int64_t length) { m_length = length; }
    /// Die Abspielmarke setzen, ohne dass der Ausschnitt folgt und ohne neu zu zeichnen.
    void setPositionSilently(std::int64_t position) { m_position = position; }
    /// Ein anderer Inhalt: die Marke am Anfang, nichts gerollt, die ganze
    /// Laenge auf der Breite. Die Hoehe der Zeilen bleibt.
    void beginNew();
    /// Nach einer Aenderung von Inhalt oder Groesse: das Rollen in seine
    /// Grenzen holen und `rollenGeaendert` melden.
    void adjustScrolling();

    /// Die Breite, auf der die Zeit liegt: ohne Namensspalte und Rand.
    [[nodiscard]] int timeWidth() const;
    /// Passt eine Zeile Schrift in diese Hoehe? Sonst bleibt der Name weg.
    [[nodiscard]] bool nameFits(int high) const;
    /// Das Untermenue „Zoom" an `menu` haengen.
    void fillZoomMenu(QMenu& menu);

    // --- Maus: was die abgeleitete Achse aus ihren Ereignissen meldet --------
    /// Ist irgendeine Maustaste in der Achse gedrueckt? So lange laeuft der
    /// Ausschnitt nicht mit (ZO6).
    void rememberButton(bool bottom) { m_buttonDown = bottom; }
    /// Schwenken mit der mittleren Maustaste: beginnen, der Maus folgen, enden.
    void beginPanning(QPoint place);
    [[nodiscard]] bool isPanning() const { return m_isPanning; }
    void panTo(QPoint place);
    void finishPanning();

    // --- Zeichnen -------------------------------------------------------------
    //
    // Das Lineal bleibt beim Rollen stehen, die Zeilen rollen darunter; die
    // Namensspalte bleibt beim waagrechten Rollen stehen. Gezeichnet wird
    // deshalb mit Ausschnitten: was an einer Zeit haengt, nur rechts der
    // Namensspalte (ab ihrer Trennlinie — dort steht die Abspielmarke bei null).
    struct Areas
    {
        QRect ruler;      ///< das Lineal, ganze Breite
        QRect rows;      ///< alles unter dem Lineal, ganze Breite
        QRect rulerTime;  ///< das Lineal rechts der Namensspalte
        QRect rowsTime;  ///< die Zeilen rechts der Namensspalte
    };
    [[nodiscard]] Areas areas() const;
    /// Die Striche des Lineals mit ihrer Beschriftung, im Abstand `schritt` —
    /// nur im sichtbaren Stueck Zeit. Jeder Strich reicht bis `unten`.
    void drawRulerTicks(QPainter& p, std::int64_t step, int bottom,
                              const std::function<QString(std::int64_t)>& label) const;

    void wheelEvent(QWheelEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

private:
    /// Der Massstab, bei dem die ganze Laenge auf die Breite passt.
    [[nodiscard]] double unitsPerPixelWhole() const;
    /// Den Ausschnitt der Abspielmarke nachfuehren, wenn Mitlaufen es verlangt.
    void followMarker();

    int m_headerRows = 0;
    int m_headerShare = kDefaultHeaderShare;
    double m_finestPerPixel = 1.0;
    std::int64_t m_length = 0;
    std::int64_t m_position = 0;
    int m_rollY = 0;
    int m_rollX = 0;
    int m_rowPercent = 100;
    double m_unitsPerPixel = 0.0;  ///< der feste Massstab; 0 = die ganze Laenge auf der Breite
    int m_radRest = 0;  ///< was vom Mausrad noch keine ganze Raste ergab (Hoehen-Zoom)
    FollowPlayhead m_followPlayhead = FollowPlayhead::Off;
    bool m_buttonDown = false;      ///< irgendeine Maustaste ist in der Achse gedrueckt
    bool m_scrollBarHeld = false;  ///< ein Rollbalken wird gezogen
    bool m_isPanning = false;        ///< die mittlere Maustaste ist gedrueckt
    QPoint m_panStart;          ///< die Maus beim Druck
    QPoint m_panScroll;           ///< `rollX` / `rollY` beim Druck
};

/// Eine Achse mit ihren Rollbalken (S102, Entscheid Patrik ZO4: a): der
/// senkrechte steht rechts neben der Achse und erscheint nur, wenn nicht alle
/// Zeilen ins Fenster passen; der waagrechte liegt darunter und erscheint nur,
/// wenn in die Zeit hineingezoomt ist. Balken und Achse halten einander im
/// Gleichstand.
class AxisFrame : public QWidget
{
    Q_OBJECT

public:
    explicit AxisFrame(Axis* axis, QWidget* parent = nullptr);
    [[nodiscard]] QScrollBar* verticalBar() const { return m_vertical; }
    [[nodiscard]] QScrollBar* horizontalBar() const { return m_horizontal; }

private:
    void syncScrollBars();

    Axis* m_axis = nullptr;
    QScrollBar* m_vertical = nullptr;
    QScrollBar* m_horizontal = nullptr;
};

}  // namespace lumi::ui
