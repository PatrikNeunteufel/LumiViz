/**
 * @file SaitenBild.hpp
 * @brief Loop: das Saitenbild der Gruppe String im Instrument-Creator
 *        (docs/audio/Saiten_Konzept.md §4, Stufe 23e; Skizze gebilligt,
 *        Patrik S132: S-U1 a, Nachtrag S-U3 a)
 *
 * Sattel links, Steg rechts, die Saite dazwischen — massstaeblich: die Breite
 * ist die Mensur. Darauf eine Marke **pluck** (die Anschlagstelle) und, bei
 * Waveguide, je Tonabnehmer eine Marke **neck** und **bridge** (ein Humbucker
 * als zwei Striche, `kHumbuckerAbstandMm` auseinander; ein Piezo steht fest
 * am Steg und laesst sich nicht ziehen). Die Marken lassen sich mit der Maus
 * ziehen und stellen dieselben Werte wie ihre Regler.
 *
 * Kein Modell: das Bild zeigt, was es gesagt bekommt, und meldet, wohin
 * gezogen wird.
 */
#pragma once

#include "loop/Instrument.hpp"

#include <QWidget>

#include <array>

namespace lumi::loop
{

class StringImage : public QWidget
{
    Q_OBJECT

public:
    explicit StringImage(QWidget* parent = nullptr);

    /// Was das Bild zeigt. `anschlagOrt`: Anteil der Saite vom Steg;
    /// `mensurMm`: die Laenge vom Sattel zum Steg; `abnehmer`: Neck und
    /// Bridge (eine Art *None* hat keine Marke); `mitAbnehmern`: false = keine
    /// Tonabnehmer-Marken (Extended KS).
    void set(double pluckPosition, double scaleLengthMm, const std::array<Pickup, 2>& pickup, bool withPickups);

    /// Die Marken, die sich greifen lassen.
    enum Handle : int
    {
        NoHandle = -1,
        HandleStroke = 0,
        HandleNeck = 1,
        HandleBridge = 2,
    };
    /// Die Marke unter einem Punkt; `KeinGriff` = keine in Reichweite.
    [[nodiscard]] Handle gripAt(QPoint place) const;
    /// Wo eine Marke steht (fuer Tests); eine, die es nicht gibt: (-1, -1).
    [[nodiscard]] QPoint placeOf(Handle handle) const;
    /// So weit neben einer Marke greift die Maus sie noch.
    static constexpr int kHandleReach = 8;

    /// x eines Anteils der Saite vom Steg, und umgekehrt.
    [[nodiscard]] int xOf(double shareFromBridge) const;
    [[nodiscard]] double shareAt(int x) const;

    [[nodiscard]] QSize sizeHint() const override { return {260, 92}; }
    [[nodiscard]] QSize minimumSizeHint() const override { return {160, 92}; }

Q_SIGNALS:
    /// Die Marke pluck wird gezogen: der neue Anteil vom Steg (in den Grenzen der Schicht).
    void strokeDragged(double shareFromBridge);
    /// Eine Tonabnehmer-Marke wird gezogen: `platz` 0 = Neck, 1 = Bridge; die Lage in mm vom Steg.
    void pickupDragged(int slot, double mmFromBridge);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    /// Die Saite von links (Sattel) nach rechts (Steg), in Punkten.
    [[nodiscard]] int left() const;
    [[nodiscard]] int right() const;
    [[nodiscard]] int stringY() const;
    [[nodiscard]] bool draggable(int slot) const;
    void showCursor(Handle handle);

    double m_stroke = 0.13;
    double m_scaleLength = 648.0;
    std::array<Pickup, 2> m_pickups{};
    bool m_withPickups = false;
    Handle m_dragged = NoHandle;
};

}  // namespace lumi::loop
