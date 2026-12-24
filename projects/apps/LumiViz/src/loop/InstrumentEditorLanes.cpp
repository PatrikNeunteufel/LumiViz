/**
 * @file InstrumentEditorSpuren.cpp
 * @brief Loop: die Spuren ueber der Zeit im Raster des Instrument-Editors —
 *        Pedale, Expression, Vibrato, Pitch und die Schalter (Stufe 28d;
 *        docs/audio/Spielweisen_Konzept.md §1a, SK1 a, SK2 a)
 */

#include "loop/InstrumentEditor.hpp"

#include "InstrumentModels/pluck/Pedals.hpp"  // GS-5-3: spielbar, pedaleVorschlag
#include "UI/widgets/Bedienhilfe.hpp"  // zeigeMenue, fuehreDialogAus: in Tests abfragbar
#include "loop/PedalPlan.hpp"  // hatManuale, registerKlingt (S304)

#include <QButtonGroup>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QStringList>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace lumi::loop
{

namespace
{

/// Ohne Pitch-Bereich am Instrument zeigt die Spur so weit (Vorgabe der *Pitch range*).
constexpr double kPitchBereichOhne = 2.0;

}  // namespace

void NotenRaster::setzeGetrageneSpuren(const std::array<bool, kSteuerspuren>& traegt, double pitchBereichHt, double vibratoCent)
{
    if (traegt == m_traegt && pitchBereichHt == m_pitchBereich && vibratoCent == m_vibratoVorgabe) return;
    m_traegt = traegt;
    m_pitchBereich = pitchBereichHt;
    m_vibratoVorgabe = std::clamp(vibratoCent, 0.0, kVibratoCentMax);
    setRollen(m_rollX, m_rollY);  // die Noten koennen mehr oder weniger Hoehe haben
    update();
}

namespace
{

/// Ist `name` einer der sieben Schalter der Harfenpedale?
bool istPedal(const QString& name)
{
    const std::array<QString, 7>& namen = NotenRaster::pedalNamen();
    return std::find(namen.begin(), namen.end(), name) != namen.end();
}

/// Die Stellung eines Pedals als Zeichen.
QString zeichenVon(int stellung)
{
    return stellung < 0 ? QStringLiteral("♭") : stellung > 0 ? QStringLiteral("♯") : QStringLiteral("♮");
}

/// Die Reihenfolge im Diagramm (Index in C D E F G A H): links D C H, rechts E F G A.
constexpr std::array<int, 7> kDiagrammFolge = {1, 0, 6, 2, 3, 4, 5};
constexpr std::array<const char*, 7> kPedalBuchstaben = {"C", "D", "E", "F", "G", "A", "B"};

/// 34m-10e (Skizze S280): was eine Linie des Blechs bedeutet — fuer Tooltip und Hinweiszeile; leer = nichts dazu.
QString linienBedeutung(const QString& linie)
{
    if (linie == QLatin1String("breath"))
        return NotenRaster::tr(" — the breath: strength = velocity × Expression × breath; above 1 a push of 40 · lg (Expression × "
                               "breath) dB on the velocity, at most ff");
    if (linie == QLatin1String("lip")) return NotenRaster::tr(" — the lip against its tuned frequency; the slide does not follow");
    return {};
}

/// S304 (Skizze gebilligt, Patrik): die Register des Cembalos in ihrer festen Reihenfolge, mit Namen
struct RegisterName
{
    const char* spur;
    const char* name;
};
constexpr RegisterName kRegister[] = {{"eightBack", QT_TRANSLATE_NOOP("lumi::loop::NotenRaster", "8\u2032 back")},
                                      {"eightFront", QT_TRANSLATE_NOOP("lumi::loop::NotenRaster", "8\u2032 front")},
                                      {"fourFoot", QT_TRANSLATE_NOOP("lumi::loop::NotenRaster", "4\u2032")},
                                      {"coupler", QT_TRANSLATE_NOOP("lumi::loop::NotenRaster", "Coupler")},
                                      {"buffStop", QT_TRANSLATE_NOOP("lumi::loop::NotenRaster", "Buff stop")}};

}  // namespace

int NotenRaster::registerPlatz(const LeistenSpur& spur)
{
    for (std::size_t i = 0; i < std::size(kRegister); ++i)
        if (spur.schalter == QLatin1String(kRegister[i].spur)) return static_cast<int>(i);
    return -1;
}

bool NotenRaster::hatZweiManuale() const
{
    return hatManuale(m_kernSchalter);
}

bool NotenRaster::registerAn(int platz) const
{
    return platz < 0 || registerKlingt(m_muster, static_cast<std::size_t>(platz), m_kernSchalter);
}

bool NotenRaster::setzeManual(bool oben)
{
    if (!hatZweiManuale() || m_marken.empty()) return false;
    Muster neu = m_muster;
    for (Note& note : neu.noten)
        if (istMarkiert(note)) note.artikulationen = oben ? note.artikulationen | kOberesManual : note.artikulationen & ~kOberesManual;
    if (neu.noten == m_muster.noten) return false;
    uebernimm(neu, m_marken, oben ? tr("Upper manual") : tr("Lower manual"));
    return true;
}

void NotenRaster::ergaenzeManualMenue(QMenu& menue)
{
    if (!hatZweiManuale()) return;
    QMenu* manual = menue.addMenu(tr("Manual"));
    manual->setObjectName(QStringLiteral("instrumentManualMenu"));
    manual->setEnabled(!m_marken.empty());
    for (const bool oben : {false, true})
    {
        bool alle = !m_marken.empty();
        for (const Note& n : m_muster.noten)
            if (istMarkiert(n)) alle = alle && ((n.artikulationen & kOberesManual) != 0) == oben;
        QAction* wahl = manual->addAction(oben ? tr("Upper") : tr("Lower"), this, [this, oben] { (void)setzeManual(oben); });
        wahl->setCheckable(true);
        wahl->setChecked(alle);
    }
}

std::vector<NotenRaster::LeistenSpur> NotenRaster::angeboteneSpuren() const
{
    std::vector<LeistenSpur> spuren;
    for (const Steuerspur s : kAlleSteuerspuren)
        if (traegt(s) || !m_muster.zeitspuren.von(s).empty()) spuren.push_back({s, {}});
    // 34m-10e (Skizze S280): die Linien des Kerns, auch ohne Punkte, dann die des Musters, die der Kern nicht kennt
    for (const KernLinieAngabe& l : m_kernLinien) spuren.push_back({Steuerspur::Sustain, {}, false, l.name});
    for (const LinienSpur& l : m_muster.zeitspuren.linien)
    {
        const LeistenSpur s{Steuerspur::Sustain, {}, false, l.name};
        if (std::find(spuren.begin(), spuren.end(), s) == spuren.end()) spuren.push_back(s);
    }
    // GS-5-3 (GS15 a): mit Pedalmechanik die sieben Pedale als eine Spur
    if (hatHarfenPedale()) spuren.push_back({Steuerspur::Sustain, {}, true});
    for (const SchalterSpur& schalter : m_muster.zeitspuren.schalter)
        if (!hatHarfenPedale() || !istPedal(schalter.art)) spuren.push_back({Steuerspur::Sustain, schalter.art});
    // 34m-8 (Skizze S271): jeder Schalter des Kerns, auch ohne Punkte (die Pedale der Harfe haben ihre eigene Zeile)
    for (const KernSchalter& k : m_kernSchalter)
    {
        if (hatHarfenPedale() && istPedal(k.name)) continue;
        const LeistenSpur s{Steuerspur::Sustain, k.name};
        if (std::find(spuren.begin(), spuren.end(), s) == spuren.end()) spuren.push_back(s);
    }
    // S304: die Register zuletzt, in ihrer festen Reihenfolge — auch wenn eines Punkte traegt
    std::stable_sort(spuren.begin(), spuren.end(), [](const LeistenSpur& a, const LeistenSpur& b) { return registerPlatz(a) < registerPlatz(b); });
    return spuren;
}

void NotenRaster::setzeKernSchalter(std::vector<KernSchalter> schalter, bool geblasen)
{
    if (m_kernSchalter == schalter && m_geblasen == geblasen) return;
    m_kernSchalter = std::move(schalter);
    m_geblasen = geblasen;
    setRollen(m_rollX, m_rollY);
    update();
}

const KernSchalter* NotenRaster::kernSchalterVon(const QString& name) const
{
    const auto it = std::find_if(m_kernSchalter.begin(), m_kernSchalter.end(), [&](const KernSchalter& k) { return k.name == name; });
    return it == m_kernSchalter.end() ? nullptr : &*it;
}

void NotenRaster::setzeKernLinien(std::vector<KernLinieAngabe> linien)
{
    if (m_kernLinien == linien) return;
    m_kernLinien = std::move(linien);
    setRollen(m_rollX, m_rollY);
    update();
}

const KernLinieAngabe* NotenRaster::kernLinieVon(const QString& name) const
{
    const auto it = std::find_if(m_kernLinien.begin(), m_kernLinien.end(), [&](const KernLinieAngabe& k) { return k.name == name; });
    return it == m_kernLinien.end() ? nullptr : &*it;
}

QString NotenRaster::spurWertText(const LeistenSpur& spur, double wert) const
{
    // 34m-10e: eine Linie des Kerns in ihrer Einheit (Cent ganz, sonst Hundertstel)
    if (!spur.linie.isEmpty())
    {
        const KernLinieAngabe* l = kernLinieVon(spur.linie);
        if (l != nullptr && l->einheit == QLatin1String("cent"))
            return tr("%1%2 cents").arg(wert > 0.0 ? QStringLiteral("+") : QString()).arg(std::lround(wert));
        return QString::number(wert, 'f', 2);
    }
    const KernSchalter* k = spur.schalter.isEmpty() ? nullptr : kernSchalterVon(spur.schalter);
    if (k == nullptr) return wertText(spur, wert);
    const auto stufe = static_cast<qsizetype>(std::lround(wert));
    if (!k->stufen.empty() && stufe >= 0 && stufe < k->stufen.size())
    {
        QString name = k->stufen[stufe];
        if (!name.isEmpty()) name[0] = name[0].toUpper();
        return name;
    }
    if (k->ganzzahl) return QString::number(stufe);
    return QString::number(wert, 'f', 2);
}

void NotenRaster::setzeSpurSichtbar(const LeistenSpur& spur, bool sichtbar)
{
    if (spurSichtbar(spur) == sichtbar) return;
    if (spur.pedale)
        m_pedaleSichtbar = sichtbar;
    else if (!spur.linie.isEmpty())
    {
        if (sichtbar)
            m_linienSichtbar.push_back(spur.linie);
        else
            std::erase(m_linienSichtbar, spur.linie);
    }
    else if (spur.schalter.isEmpty())
        m_steuerSichtbar[static_cast<std::size_t>(spur.steuer)] = sichtbar;
    else if (sichtbar)
        m_schalterSichtbar.push_back(spur.schalter);
    else
        m_schalterSichtbar.erase(std::remove(m_schalterSichtbar.begin(), m_schalterSichtbar.end(), spur.schalter),
                                 m_schalterSichtbar.end());
    setRollen(m_rollX, m_rollY);
    update();
}

bool NotenRaster::spurSichtbar(const LeistenSpur& spur) const
{
    if (spur.pedale) return m_pedaleSichtbar;
    if (!spur.linie.isEmpty()) return std::find(m_linienSichtbar.begin(), m_linienSichtbar.end(), spur.linie) != m_linienSichtbar.end();
    if (spur.schalter.isEmpty()) return m_steuerSichtbar[static_cast<std::size_t>(spur.steuer)];
    return std::find(m_schalterSichtbar.begin(), m_schalterSichtbar.end(), spur.schalter) != m_schalterSichtbar.end();
}

void NotenRaster::zeigeSpurenMitWerten()
{
    for (const Steuerspur s : kAlleSteuerspuren)
        m_steuerSichtbar[static_cast<std::size_t>(s)] = !m_muster.zeitspuren.von(s).empty();
    m_schalterSichtbar.clear();
    for (const SchalterSpur& schalter : m_muster.zeitspuren.schalter)
        if (!schalter.punkte.empty()) m_schalterSichtbar.push_back(schalter.art);
    m_linienSichtbar.clear();
    for (const LinienSpur& linie : m_muster.zeitspuren.linien)
        if (!linie.punkte.empty()) m_linienSichtbar.push_back(linie.name);
    m_pedaleSichtbar = hatHarfenPedale() && !pedalWechsel().empty();
    setRollen(m_rollX, m_rollY);
    update();
}

std::vector<NotenRaster::LeistenSpur> NotenRaster::sichtbareSpuren() const
{
    std::vector<LeistenSpur> spuren = angeboteneSpuren();
    spuren.erase(std::remove_if(spuren.begin(), spuren.end(), [this](const LeistenSpur& s) { return !spurSichtbar(s); }),
                 spuren.end());
    return spuren;
}

bool NotenRaster::hatWerte(const LeistenSpur& spur) const
{
    if (spur.pedale) return !pedalWechsel().empty();
    const std::vector<lumi::loop::SpurPunkt>* punkte = punkteVon(m_muster, spur);
    return punkte != nullptr && !punkte->empty();
}

QString NotenRaster::spurKuerzel(const LeistenSpur& spur)
{
    if (spur.pedale) return tr("Pedals");
    if (!spur.linie.isEmpty()) return spur.linie.left(6);
    if (const int r = registerPlatz(spur); r >= 0) return tr(kRegister[r].name);  // S304
    if (!spur.schalter.isEmpty()) return spur.schalter.left(6);
    switch (spur.steuer)
    {
        case Steuerspur::Sustain: return tr("Sus");
        case Steuerspur::Sostenuto: return tr("Sost");
        case Steuerspur::Expression: return tr("Expr");
        case Steuerspur::Vibrato: return tr("Vib");
        case Steuerspur::Pitch: return tr("Pitch");
    }
    return {};
}

QString NotenRaster::spurName(const LeistenSpur& spur)
{
    if (spur.pedale) return tr("Harp pedals");
    if (!spur.linie.isEmpty()) return spur.linie;
    if (const int r = registerPlatz(spur); r >= 0) return tr(kRegister[r].name);  // S304
    if (!spur.schalter.isEmpty()) return spur.schalter;
    switch (spur.steuer)
    {
        case Steuerspur::Sustain: return tr("Sustain");
        case Steuerspur::Sostenuto: return tr("Sostenuto");
        case Steuerspur::Expression: return tr("Expression");
        case Steuerspur::Vibrato: return tr("Vibrato");
        case Steuerspur::Pitch: return tr("Pitch");
    }
    return {};
}

int NotenRaster::spurBei(int y) const
{
    if (y < spurenOben()) return -1;
    const int nr = (y - spurenOben()) / kSpurHoehe;
    return nr < static_cast<int>(sichtbareSpuren().size()) ? nr : -1;
}

std::pair<double, double> NotenRaster::spurBereich(const LeistenSpur& spur) const
{
    if (spur.pedale) return {-1.0, 1.0};
    // 34m-10e: der Bereich des Kerns; eine Linie, die der Kern nicht kennt, 0 … 1
    if (!spur.linie.isEmpty())
    {
        if (const KernLinieAngabe* l = kernLinieVon(spur.linie); l != nullptr && l->bis > l->von) return {l->von, l->bis};
        return {0.0, 1.0};
    }
    if (!spur.schalter.isEmpty())
    {
        // 34m-8: der Bereich der Tafel (mit Namen bis zur letzten Stufe); ein Schalter, den der Kern nicht kennt, an und aus
        if (const KernSchalter* k = kernSchalterVon(spur.schalter); k != nullptr && k->bis > k->von) return {k->von, k->bis};
        return {0.0, 1.0};
    }
    if (spur.steuer == Steuerspur::Pitch)
    {
        // SK3 a: der Bereich des Instruments — was dahinter liegt, wird gekappt gezeichnet
        const double bereich = m_pitchBereich > 0.0 ? m_pitchBereich : kPitchBereichOhne;
        return {-bereich, bereich};
    }
    return {spurMin(spur.steuer), spurMax(spur.steuer)};
}

int NotenRaster::yVonWert(int nr, double wert) const
{
    const std::vector<LeistenSpur> spuren = sichtbareSpuren();
    if (nr < 0 || nr >= static_cast<int>(spuren.size())) return -1;
    const auto [unten, oben] = spurBereich(spuren[static_cast<std::size_t>(nr)]);
    const double anteil = std::clamp((wert - unten) / (oben - unten), 0.0, 1.0);
    // drei Pixel Luft oben und unten
    return spurOben(nr) + kSpurHoehe - 4 - static_cast<int>(std::lround(anteil * (kSpurHoehe - 8)));
}

double NotenRaster::wertBei(int nr, int y) const
{
    const std::vector<LeistenSpur> spuren = sichtbareSpuren();
    if (nr < 0 || nr >= static_cast<int>(spuren.size())) return 0.0;
    const LeistenSpur& spur = spuren[static_cast<std::size_t>(nr)];
    const auto [unten, oben] = spurBereich(spur);
    const double anteil = std::clamp(static_cast<double>(spurOben(nr) + kSpurHoehe - 4 - y) / (kSpurHoehe - 8), 0.0, 1.0);
    if (!spur.linie.isEmpty())
    {
        // 34m-10e: in Cent ganz, sonst Hundertstel
        const KernLinieAngabe* l = kernLinieVon(spur.linie);
        const double w = unten + anteil * (oben - unten);
        const bool cent = l != nullptr && l->einheit == QLatin1String("cent");
        return std::clamp(cent ? std::round(w) : std::round(w * 100.0) / 100.0, unten, oben);
    }
    if (!spur.schalter.isEmpty())
    {
        const KernSchalter* k = kernSchalterVon(spur.schalter);
        if (k == nullptr) return anteil >= 0.5 ? 1.0 : 0.0;
        // 34m-8: ganzzahlig auf die Stufe, sonst Hundertstel
        const double w = unten + anteil * (oben - unten);
        return std::clamp(k->ganzzahl ? std::round(w) : std::round(w * 100.0) / 100.0, unten, oben);
    }
    double wert = unten + anteil * (oben - unten);
    // auf eine lesbare Stufe: Hundertstel, Vibrato ganze Cent, Pitch Hundertstel eines Halbtons
    wert = spur.steuer == Steuerspur::Vibrato ? std::round(wert) : std::round(wert * 100.0) / 100.0;
    return std::clamp(wert, unten, oben);
}

double NotenRaster::stelleBei(int x, bool frei) const
{
    const double stelle = (x - kTastenBreite + m_rollX) / m_schrittBreite;
    return frei ? std::round(stelle * 100.0) / 100.0 : std::round(stelle);
}

namespace
{

/// Die Punkte einer Spur im Muster, fuer ein veraenderliches und ein festes Muster.
template <class M, class Spur>
auto punkteIn(M& muster, const Spur& spur) -> decltype(&muster.zeitspuren.von(spur.steuer))
{
    if (spur.pedale) return nullptr;  // GS-5-3: sieben Spuren, keine eigene Punktliste
    if (!spur.linie.isEmpty())
    {
        for (auto& linie : muster.zeitspuren.linien)
            if (linie.name == spur.linie) return &linie.punkte;
        return nullptr;
    }
    if (spur.schalter.isEmpty()) return &muster.zeitspuren.von(spur.steuer);
    for (auto& schalter : muster.zeitspuren.schalter)
        if (schalter.art == spur.schalter) return &schalter.punkte;
    return nullptr;
}

/// SPT-2 (§4q): eine Steuer-Spur ist eine Linie mit Spruengen (SV2 a); ein Schalter bleibt eine Stufe (SPT1-1 a).
template <class Spur>
bool istLinie(const Spur& spur)
{
    return !spur.pedale && spur.schalter.isEmpty();
}

/// Gehoert der Punkt `i` zu einem Sprung (ein zweiter Punkt an derselben Stelle davor oder danach)?
bool imSprung(const std::vector<lumi::loop::SpurPunkt>& punkte, std::size_t i)
{
    return (i > 0 && punkte[i - 1].stelle == punkte[i].stelle) ||
           (i + 1 < punkte.size() && punkte[i + 1].stelle == punkte[i].stelle);
}

}  // namespace

double NotenRaster::vorgabeDerSpur(const LeistenSpur& spur) const
{
    // 34m-8: vor dem ersten Punkt eines Schalters des Kerns sein Wert ohne Spur (wie `schalterAmAnschlag`)
    if (!spur.schalter.isEmpty())
        if (const KernSchalter* k = kernSchalterVon(spur.schalter)) return k->vorgabe;
    // 34m-10e: die Vorgabe des Kerns (breath 1, lip 0)
    if (!spur.linie.isEmpty())
    {
        const KernLinieAngabe* l = kernLinieVon(spur.linie);
        return l != nullptr ? l->vorgabe : 0.0;
    }
    if (!istLinie(spur)) return 0.0;
    // SV1 a: Vibrato auf der Tiefe der Schicht (das Instrument gibt sie, `setzeGetrageneSpuren`)
    return spur.steuer == Steuerspur::Vibrato ? m_vibratoVorgabe : spurVorgabe(spur.steuer);
}

int NotenRaster::sprungStrichBei(int nr, QPoint ort) const
{
    const std::vector<LeistenSpur> spuren = sichtbareSpuren();
    if (nr < 0 || nr >= static_cast<int>(spuren.size()) || !istLinie(spuren[static_cast<std::size_t>(nr)])) return -1;
    const std::vector<lumi::loop::SpurPunkt>* punkte = punkteVon(m_muster, spuren[static_cast<std::size_t>(nr)]);
    if (punkte == nullptr) return -1;
    for (std::size_t i = 0; i + 1 < punkte->size(); ++i)
    {
        if ((*punkte)[i + 1].stelle != (*punkte)[i].stelle) continue;
        // der senkrechte Strich zwischen den Griffen, ohne die Griffe selbst
        const int a = yVonWert(nr, (*punkte)[i].wert);
        const int b = yVonWert(nr, (*punkte)[i + 1].wert);
        const int oben = std::min(a, b) + 4;
        const int unten = std::max(a, b) - 4;
        if (std::abs(ort.x() - xVonStelle((*punkte)[i].stelle)) <= 3 && ort.y() >= oben && ort.y() <= unten)
            return static_cast<int>(i);
    }
    return -1;
}

int NotenRaster::legeSprung(const LeistenSpur& spur, int index)
{
    std::vector<lumi::loop::SpurPunkt>* punkte = punkteVon(m_muster, spur);
    if (!istLinie(spur) || punkte == nullptr || index < 0 || index >= static_cast<int>(punkte->size())) return -1;
    if (imSprung(*punkte, static_cast<std::size_t>(index)) || static_cast<int>(punkte->size()) >= kZeitspurPunkteMax) return -1;
    // zwei Punkte an derselben Stelle (SV2 a); der zweite ist der Griff, der danach gezogen wird
    punkte->insert(punkte->begin() + index + 1, (*punkte)[static_cast<std::size_t>(index)]);
    return index + 1;
}

bool NotenRaster::setzeSprung(const LeistenSpur& spur, int index, double wert)
{
    const Muster vorher = m_muster;
    const int zweiter = legeSprung(spur, index);
    if (zweiter < 0) return false;
    (*punkteVon(m_muster, spur))[static_cast<std::size_t>(zweiter)].wert = wert;
    richteZeitspuren(m_muster.zeitspuren, schritte());
    if (m_muster == vorher) return false;
    meldeSpuren(tr("Add jump"));
    return true;
}

bool NotenRaster::setzeSpurWert(const LeistenSpur& spur, int index, double wert)
{
    std::vector<lumi::loop::SpurPunkt>* punkte = punkteVon(m_muster, spur);
    if (punkte == nullptr || index < 0 || index >= static_cast<int>(punkte->size())) return false;
    const Muster vorher = m_muster;
    (*punkte)[static_cast<std::size_t>(index)].wert = wert;
    richteZeitspuren(m_muster.zeitspuren, schritte());
    if (m_muster == vorher) return false;
    meldeSpuren(tr("Change lane point"));
    return true;
}

void NotenRaster::frageSpurWert(const LeistenSpur& spur, int index)
{
    const std::vector<lumi::loop::SpurPunkt>* punkte = punkteVon(m_muster, spur);
    if (punkte == nullptr || index < 0 || index >= static_cast<int>(punkte->size())) return;
    const auto [unten, oben] = spurBereich(spur);
    QInputDialog dialog(this);
    dialog.setObjectName(QStringLiteral("instrumentLaneValueDialog"));
    dialog.setWindowTitle(spurName(spur));
    dialog.setLabelText(tr("Value"));
    dialog.setInputMode(QInputDialog::DoubleInput);
    dialog.setDoubleRange(unten, oben);
    const KernSchalter* k = spur.schalter.isEmpty() ? nullptr : kernSchalterVon(spur.schalter);
    const KernLinieAngabe* l = spur.linie.isEmpty() ? nullptr : kernLinieVon(spur.linie);
    const bool ganz = spur.linie.isEmpty() ? spur.steuer == Steuerspur::Vibrato || (!spur.schalter.isEmpty() && (k == nullptr || k->ganzzahl))
                                           : l != nullptr && l->einheit == QLatin1String("cent");
    dialog.setDoubleDecimals(ganz ? 0 : 2);
    dialog.setDoubleValue((*punkte)[static_cast<std::size_t>(index)].wert);
    if (lumi::ui::fuehreDialogAus(dialog) != QDialog::Accepted) return;
    (void)setzeSpurWert(spur, index, dialog.doubleValue());
}

QString NotenRaster::spurGeste(QPoint ort) const
{
    if (QString atem = atemGeste(ort); !atem.isEmpty()) return atem;  // 34m-10f-6b
    const int nr = spurBei(ort.y());
    if (nr < 0 || ort.y() >= tabOben() || ort.x() < kTastenBreite) return {};
    const LeistenSpur spur = sichtbareSpuren()[static_cast<std::size_t>(nr)];
    if (spur.pedale) return tr("Click: set the harp pedals here");
    if (const int punkt = spurPunktBei(nr, ort); punkt >= 0)
    {
        if (!istLinie(spur)) return tr("Drag: move the point · Double-click: type the value · Right-click: delete");
        return imSprung(*punkteVon(m_muster, spur), static_cast<std::size_t>(punkt))
                   ? tr("Drag up or down: value of this side of the jump · Double-click: type it · Right-click: delete")
                   : tr("Drag: move the point · Shift+click: make it a jump · Double-click: type the value · Right-click: delete");
    }
    if (sprungStrichBei(nr, ort) >= 0) return tr("Drag sideways: move the jump");
    return tr("Click: add a point here (Alt: off the grid) · Right-click: Clear lane") + linienBedeutung(spur.linie);
}

std::vector<lumi::loop::SpurPunkt>* NotenRaster::punkteVon(Muster& muster, const LeistenSpur& spur)
{
    return punkteIn(muster, spur);
}

const std::vector<lumi::loop::SpurPunkt>* NotenRaster::punkteVon(const Muster& muster, const LeistenSpur& spur)
{
    return punkteIn(muster, spur);
}

int NotenRaster::spurPunktBei(int nr, QPoint ort) const
{
    const std::vector<LeistenSpur> spuren = sichtbareSpuren();
    if (nr < 0 || nr >= static_cast<int>(spuren.size())) return -1;
    const std::vector<lumi::loop::SpurPunkt>* punkte = punkteVon(m_muster, spuren[static_cast<std::size_t>(nr)]);
    if (punkte == nullptr) return -1;
    int bester = -1;
    int abstand = kPunktFang + 1;
    for (int i = 0; i < static_cast<int>(punkte->size()); ++i)
    {
        const lumi::loop::SpurPunkt& p = (*punkte)[static_cast<std::size_t>(i)];
        const int d = std::max(std::abs(ort.x() - xVonStelle(p.stelle)), std::abs(ort.y() - yVonWert(nr, p.wert)));
        if (d < abstand)
        {
            abstand = d;
            bester = i;
        }
    }
    return bester;
}

void NotenRaster::meldeSpuren(const QString& was)
{
    update();
    Q_EMIT geaendert(m_muster, was);
}

int NotenRaster::legeSpurPunkt(const LeistenSpur& spur, lumi::loop::SpurPunkt punkt)
{
    std::vector<lumi::loop::SpurPunkt>* punkte = punkteVon(m_muster, spur);
    if (punkt.stelle < 0.0 || punkt.stelle >= schritte()) return -1;
    // 34m-10e: eine Linie des Kerns — und ein Schalter des Kerns (34m-8) —, die das Muster noch nicht traegt, legt der erste
    // Punkt an
    if (punkte == nullptr && !spur.linie.isEmpty())
    {
        m_muster.zeitspuren.linien.push_back(LinienSpur{spur.linie, {}});
        punkte = &m_muster.zeitspuren.linien.back().punkte;
    }
    else if (punkte == nullptr && !spur.schalter.isEmpty() && !spur.pedale)
    {
        m_muster.zeitspuren.schalter.push_back(SchalterSpur{spur.schalter, {}});
        punkte = &m_muster.zeitspuren.schalter.back().punkte;
    }
    if (punkte == nullptr) return -1;
    // an einer Stelle mit Punkt: er ersetzt ihn — an einem Sprung den zweiten (SV2 a)
    const auto ort = std::find_if(punkte->rbegin(), punkte->rend(),
                                  [&](const lumi::loop::SpurPunkt& p) { return p.stelle == punkt.stelle; });
    if (ort != punkte->rend())
    {
        ort->wert = punkt.wert;
        return static_cast<int>(std::prev(ort.base()) - punkte->begin());
    }
    if (static_cast<int>(punkte->size()) >= kZeitspurPunkteMax) return -1;
    const auto neu = punkte->insert(std::upper_bound(punkte->begin(), punkte->end(), punkt,
                                                     [](const lumi::loop::SpurPunkt& a, const lumi::loop::SpurPunkt& b) {
                                                         return a.stelle < b.stelle;
                                                     }),
                                    punkt);
    return static_cast<int>(neu - punkte->begin());
}

bool NotenRaster::setzeSpurPunkt(const LeistenSpur& spur, lumi::loop::SpurPunkt punkt)
{
    const Muster vorher = m_muster;
    if (legeSpurPunkt(spur, punkt) < 0) return false;
    if (m_muster == vorher) return false;
    meldeSpuren(tr("Add lane point"));
    return true;
}

bool NotenRaster::loescheSpurPunkt(const LeistenSpur& spur, int index)
{
    std::vector<lumi::loop::SpurPunkt>* punkte = punkteVon(m_muster, spur);
    if (punkte == nullptr || index < 0 || index >= static_cast<int>(punkte->size())) return false;
    // an einem Sprung nur diese Seite: der andere Punkt bleibt, die Spur laeuft dort wieder als Linie
    punkte->erase(punkte->begin() + index);
    meldeSpuren(tr("Delete lane point"));
    return true;
}

bool NotenRaster::leereSpur(const LeistenSpur& spur)
{
    if (spur.pedale)
    {
        bool war = false;
        for (SchalterSpur& s : m_muster.zeitspuren.schalter)
            if (istPedal(s.art) && !s.punkte.empty())
            {
                s.punkte.clear();
                war = true;
            }
        if (war) meldeSpuren(tr("Clear lane"));
        return war;
    }
    std::vector<lumi::loop::SpurPunkt>* punkte = punkteVon(m_muster, spur);
    if (punkte == nullptr || punkte->empty()) return false;
    punkte->clear();
    meldeSpuren(tr("Clear lane"));
    return true;
}

QString NotenRaster::wertText(const LeistenSpur& spur, double wert)
{
    if (!spur.linie.isEmpty()) return QString::number(wert, 'f', 2);
    if (!spur.schalter.isEmpty()) return wert >= 0.5 ? tr("on") : tr("off");
    switch (spur.steuer)
    {
        case Steuerspur::Sustain:
        case Steuerspur::Sostenuto:
            return tr("%1 %").arg(std::lround(wert * 100.0));
        case Steuerspur::Expression:
            // SK9 a: der Pegel e², in dB 40 · lg e
            return wert <= 0.0 ? tr("%1 (silent)").arg(wert, 0, 'f', 2)
                               : tr("%1 (%2 dB)").arg(wert, 0, 'f', 2).arg(expressionDb(wert), 0, 'f', 1);
        case Steuerspur::Vibrato:
            return tr("%1 cents").arg(std::lround(wert));
        case Steuerspur::Pitch:
            return tr("%1%2 semitones").arg(wert > 0.0 ? QStringLiteral("+") : QString()).arg(wert, 0, 'f', 2);
    }
    return {};
}

void NotenRaster::zieheSpurPunkt(QPoint ort, bool frei)
{
    std::vector<lumi::loop::SpurPunkt>* punkte = punkteVon(m_muster, m_spurZug);
    if (punkte == nullptr || m_spurIndex < 0 || m_spurIndex >= static_cast<int>(punkte->size())) return;
    const std::vector<LeistenSpur> spuren = sichtbareSpuren();
    const auto nr = static_cast<int>(std::find(spuren.begin(), spuren.end(), m_spurZug) - spuren.begin());
    if (nr >= static_cast<int>(spuren.size())) return;
    const auto i = static_cast<std::size_t>(m_spurIndex);
    // SPT-2 (§4q): ein Griff eines Sprungs nur senkrecht; der Strich eines Sprungs beide Punkte waagrecht; sonst
    // ein Punkt in Stelle und Wert — zwischen den Nachbarn, die Reihenfolge bleibt
    const bool strich = m_zug == Zug::SpurSprung && i + 1 < punkte->size();
    const std::size_t letzter = strich ? i + 1 : i;
    if (m_zug != Zug::SpurGriff)
    {
        const double davor = i > 0 ? (*punkte)[i - 1].stelle : -1.0;
        const double danach = letzter + 1 < punkte->size() ? (*punkte)[letzter + 1].stelle : static_cast<double>(schritte());
        const double stelle = stelleBei(ort.x(), frei);
        if (stelle > davor && stelle < danach && stelle >= 0.0)
            for (std::size_t k = i; k <= letzter; ++k) (*punkte)[k].stelle = stelle;
    }
    if (!strich) (*punkte)[i].wert = wertBei(nr, ort.y());
    update();
}

void NotenRaster::zeichneSpuren(QPainter& p)
{
    const std::vector<LeistenSpur> spuren = sichtbareSpuren();
    if (spuren.empty()) return;
    const QPalette pal = palette();
    const QColor text = pal.color(QPalette::Text);
    const QColor an = pal.color(QPalette::Highlight);
    // die Schalter anders gefaerbt als die Steuer-Spuren (Skizze §1a)
    const QColor schalterFarbe = pal.color(QPalette::Link);
    QColor leise = text;
    leise.setAlpha(130);
    QColor blass = text;
    blass.setAlpha(60);
    QFont klein = font();
    klein.setPointSizeF(std::max(6.5, klein.pointSizeF() - 1.0));
    const int zahl = schritte();
    const int jeTakt = m_schlaege * m_jeSchlag;
    const int links = kTastenBreite;
    const int rechts = std::min(width(), xVonSchritt(zahl));

    for (int nr = 0; nr < static_cast<int>(spuren.size()); ++nr)
    {
        const LeistenSpur& spur = spuren[static_cast<std::size_t>(nr)];
        const int y0 = spurOben(nr);
        // 34m-10e: eine Linie traegt das Instrument, wenn sein Kern sie kennt
        const bool getragen = !spur.linie.isEmpty() ? kernLinieVon(spur.linie) != nullptr : !spur.schalter.isEmpty() || traegt(spur.steuer);
        p.setClipping(false);
        p.setPen(leise);
        p.drawLine(0, y0 + kSpurHoehe - 1, width(), y0 + kSpurHoehe - 1);
        p.setFont(klein);
        p.setPen(getragen ? leise : blass);
        {
            // S304: ein Name, der breiter ist als der Rand (8' front, Coupler), steht kleiner, nicht abgeschnitten
            const QString kuerzel = spurKuerzel(spur);
            const int platz = kTastenBreite - 4;
            const int breite = QFontMetrics(klein).horizontalAdvance(kuerzel);
            QFont schmal = klein;
            if (breite > platz) schmal.setPointSizeF(std::max(5.0, klein.pointSizeF() * platz / (breite + 1.0)));
            p.setFont(schmal);
            p.drawText(QRect(2, y0, platz, kSpurHoehe), Qt::AlignLeft | Qt::AlignVCenter, kuerzel);
            p.setFont(klein);
        }
        p.setClipRect(QRect(links, y0, sichtBreite(), kSpurHoehe - 1));
        // die Schlaege leise, die Takte kraeftiger
        for (int i = 0; i <= zahl; i += m_jeSchlag)
        {
            const int x = xVonSchritt(i);
            if (x < links || x > width()) continue;
            QColor linie = text;
            linie.setAlpha(i % jeTakt == 0 ? 90 : 30);
            p.setPen(linie);
            p.drawLine(x, y0, x, y0 + kSpurHoehe - 2);
        }
        if (spur.pedale)
        {
            zeichnePedale(p, y0);  // GS-5-3 (GS15 a)
            continue;
        }
        const std::vector<lumi::loop::SpurPunkt>* punkte = punkteVon(m_muster, spur);
        const bool leer = punkte == nullptr || punkte->empty();
        // Pitch: die Mittellinie ist die gespielte Hoehe
        const KernLinieAngabe* kernLinie = spur.linie.isEmpty() ? nullptr : kernLinieVon(spur.linie);
        if ((spur.steuer == Steuerspur::Pitch && istLinie(spur) && spur.linie.isEmpty()) ||
            (kernLinie != nullptr && kernLinie->von < 0.0 && kernLinie->bis > 0.0))  // 34m-10e: lip um 0 Cent
        {
            p.setPen(blass);
            const int null = yVonWert(nr, 0.0);
            p.drawLine(links, null, rechts, null);
        }
        // SV1 a, §4q: die Vorgabe grau gestrichelt auf ihrer wahren Hoehe bis zum ersten Punkt, beschriftet mit dem Wert
        // 34m-8 (Skizze S271): an einem Schalter des Kerns ebenso — vor dem ersten Punkt gilt sein Wert ohne Spur
        const KernSchalter* kernSchalter = spur.schalter.isEmpty() ? nullptr : kernSchalterVon(spur.schalter);
        if (istLinie(spur) || leer || kernSchalter != nullptr)
        {
            const double vorgabe = vorgabeDerSpur(spur);
            const int yVorgabe = yVonWert(nr, vorgabe);
            const int bisX = leer ? rechts : xVonStelle(punkte->front().stelle);
            QPen strich(leise, 1.2);
            strich.setStyle(Qt::DashLine);
            p.setPen(strich);
            p.drawLine(std::max(links, xVonSchritt(0)), yVorgabe, bisX, yVorgabe);
            if (leer || bisX - std::max(links, xVonSchritt(0)) > 70)
            {
                p.setPen(leise);
                const QRect feld(std::max(links, xVonSchritt(0)) + 4, yVorgabe <= y0 + kSpurHoehe / 2 ? yVorgabe + 1 : yVorgabe - 14,
                                 220, 13);
                p.drawText(feld, Qt::AlignLeft | Qt::AlignVCenter, tr("%1 (default)").arg(spurWertText(spur, vorgabe)));
            }
        }
        if (leer) continue;
        // 34m-10e (Skizze S280): die Linien des Kerns in ihrer eigenen Farbe
        const QColor farbe = !getragen ? blass : !spur.linie.isEmpty() ? QColor(29, 158, 117) : !spur.schalter.isEmpty() ? schalterFarbe : an;
        const bool stufen = !istLinie(spur);
        const int boden = yVonWert(nr, spurBereich(spur).first);
        if (stufen)
        {
            // als Flaeche von unten: der Wert gilt bis zum naechsten Punkt, vor dem ersten oben (aus)
            QColor flaeche = farbe;
            flaeche.setAlpha(110);
            for (std::size_t i = 0; i < punkte->size(); ++i)
            {
                const double von = (*punkte)[i].stelle;
                const double bis = i + 1 < punkte->size() ? (*punkte)[i + 1].stelle : static_cast<double>(zahl);
                const int oben = yVonWert(nr, (*punkte)[i].wert);
                // 34m-8 (Skizze S271): eine Spur mit Namen der Stufen traegt den Namen in jedem Abschnitt, der breit genug ist
                if (kernSchalter != nullptr && !kernSchalter->stufen.empty() && xVonStelle(bis) - xVonStelle(von) > 50)
                {
                    p.setPen(farbe);
                    p.drawText(QRect(xVonStelle(von) + 4, y0 + 2, xVonStelle(bis) - xVonStelle(von) - 6, 13),
                               Qt::AlignLeft | Qt::AlignVCenter, spurWertText(spur, (*punkte)[i].wert));
                }
                if (oben >= boden) continue;
                p.fillRect(QRect(QPoint(xVonStelle(von), oben), QPoint(xVonStelle(bis) - 1, boden)), flaeche);
            }
        }
        else
        {
            // als Linie (SV2 a): durch die Punkte — zwei an einer Stelle sind ein Sprung, ein senkrechter Strich
            QPainterPath pfad;
            pfad.moveTo(xVonStelle(punkte->front().stelle), yVonWert(nr, punkte->front().wert));
            for (const lumi::loop::SpurPunkt& punkt : *punkte) pfad.lineTo(xVonStelle(punkt.stelle), yVonWert(nr, punkt.wert));
            p.setPen(QPen(farbe, 1.5));
            p.setBrush(Qt::NoBrush);
            p.drawPath(pfad);
            for (std::size_t i = 0; i + 1 < punkte->size(); ++i)
                if ((*punkte)[i + 1].stelle == (*punkte)[i].stelle)
                {
                    const int x = xVonStelle((*punkte)[i].stelle);
                    p.setPen(QPen(farbe, 2.5));
                    p.drawLine(x, yVonWert(nr, (*punkte)[i].wert), x, yVonWert(nr, (*punkte)[i + 1].wert));
                }
            // nach dem letzten Punkt sein Wert bis zum Ende, gepunktet (§4q)
            QPen ende(farbe, 1.5);
            ende.setStyle(Qt::DotLine);
            p.setPen(ende);
            const int yEnde = yVonWert(nr, punkte->back().wert);
            p.drawLine(xVonStelle(punkte->back().stelle), yEnde, xVonSchritt(zahl), yEnde);
        }
        // die Punkte; einer jenseits des Bereichs (Pitch, SK3 a) hohl und rot — gekappt, nicht geaendert
        const auto [unten, oben] = spurBereich(spur);
        for (int i = 0; i < static_cast<int>(punkte->size()); ++i)
        {
            const lumi::loop::SpurPunkt& punkt = (*punkte)[static_cast<std::size_t>(i)];
            const bool gekappt = punkt.wert < unten || punkt.wert > oben;
            const bool gezogen = istSpurZug() && m_spurZug == spur &&
                                 (m_spurIndex == i || (m_zug == Zug::SpurSprung && m_spurIndex + 1 == i));
            p.setPen(gekappt ? QColor(Qt::red) : farbe);
            p.setBrush(gekappt ? QBrush(Qt::NoBrush) : QBrush(gezogen ? text : farbe));
            p.drawEllipse(QPoint(xVonStelle(punkt.stelle), yVonWert(nr, punkt.wert)), 3, 3);
        }
        p.setBrush(Qt::NoBrush);
    }
    p.setClipping(false);
}

// ---------------------------------------------------------------- GS-5-3: die Pedale der Harfe (GS15 a)

const std::array<QString, 7>& NotenRaster::pedalNamen()
{
    static const std::array<QString, 7> namen = {QStringLiteral("pedalC"), QStringLiteral("pedalD"), QStringLiteral("pedalE"),
                                                 QStringLiteral("pedalF"), QStringLiteral("pedalG"), QStringLiteral("pedalA"),
                                                 QStringLiteral("pedalB")};
    return namen;
}

void NotenRaster::setzeHarfenPedale(std::optional<std::array<int, 7>> tafel)
{
    if (tafel == m_pedaleTafel) return;
    m_pedaleTafel = tafel;
    if (!m_pedaleTafel) m_pedaleSichtbar = false;
    setRollen(m_rollX, m_rollY);
    update();
}

std::array<int, 7> NotenRaster::pedalStand(double stelle) const
{
    std::array<int, 7> stand = m_pedaleTafel.value_or(std::array<int, 7>{});
    for (std::size_t i = 0; i < stand.size(); ++i)
        for (const SchalterSpur& s : m_muster.zeitspuren.schalter)
            if (s.art == pedalNamen()[i] && !s.punkte.empty())
                stand[i] = std::clamp(static_cast<int>(std::lround(stufeBei(s.punkte, stelle, stand[i]))), -1, 1);
    return stand;
}

std::vector<double> NotenRaster::pedalWechsel() const
{
    std::vector<double> stellen;
    for (const SchalterSpur& s : m_muster.zeitspuren.schalter)
        if (istPedal(s.art))
            for (const lumi::loop::SpurPunkt& p : s.punkte) stellen.push_back(p.stelle);
    std::sort(stellen.begin(), stellen.end());
    stellen.erase(std::unique(stellen.begin(), stellen.end()), stellen.end());
    return stellen;
}

bool NotenRaster::setzePedalWechsel(double stelle, const std::array<int, 7>& diagramm)
{
    if (!hatHarfenPedale() || stelle < 0.0 || stelle >= schritte()) return false;
    const Muster vorher = m_muster;
    for (std::size_t i = 0; i < diagramm.size(); ++i)
    {
        const QString& name = pedalNamen()[i];
        auto spur = std::find_if(m_muster.zeitspuren.schalter.begin(), m_muster.zeitspuren.schalter.end(),
                                 [&](const SchalterSpur& s) { return s.art == name; });
        if (spur == m_muster.zeitspuren.schalter.end())
        {
            m_muster.zeitspuren.schalter.push_back(SchalterSpur{name, {}});
            spur = std::prev(m_muster.zeitspuren.schalter.end());
        }
        std::vector<lumi::loop::SpurPunkt>& punkte = spur->punkte;
        // der Stand davor: ohne einen Punkt an dieser Stelle
        std::vector<lumi::loop::SpurPunkt> ohne;
        for (const lumi::loop::SpurPunkt& p : punkte)
            if (p.stelle != stelle) ohne.push_back(p);
        const int davor = ohne.empty() ? (*m_pedaleTafel)[i]
                                       : static_cast<int>(std::lround(stufeBei(ohne, std::nextafter(stelle, -1.0), (*m_pedaleTafel)[i])));
        const int wert = std::clamp(diagramm[i], -1, 1);
        if (wert != davor)
            ohne.insert(std::upper_bound(ohne.begin(), ohne.end(), stelle,
                                         [](double s, const lumi::loop::SpurPunkt& p) { return s < p.stelle; }),
                        lumi::loop::SpurPunkt{stelle, static_cast<double>(wert)});
        punkte = std::move(ohne);
    }
    // ein Pedal ohne Punkte braucht keine Spur in der Datei
    std::erase_if(m_muster.zeitspuren.schalter, [](const SchalterSpur& s) { return istPedal(s.art) && s.punkte.empty(); });
    richteZeitspuren(m_muster.zeitspuren, schritte());
    if (m_muster == vorher) return false;
    meldeSpuren(tr("Pedals"));
    return true;
}

bool NotenRaster::entfernePedalWechsel(double stelle)
{
    bool war = false;
    for (SchalterSpur& s : m_muster.zeitspuren.schalter)
    {
        if (!istPedal(s.art)) continue;
        const auto weg = std::remove_if(s.punkte.begin(), s.punkte.end(), [&](const lumi::loop::SpurPunkt& p) { return p.stelle == stelle; });
        war = war || weg != s.punkte.end();
        s.punkte.erase(weg, s.punkte.end());
    }
    std::erase_if(m_muster.zeitspuren.schalter, [](const SchalterSpur& s) { return istPedal(s.art) && s.punkte.empty(); });
    if (war) meldeSpuren(tr("Remove pedal change"));
    return war;
}

std::array<int, 7> NotenRaster::pedalVorschlag(double stelle) const
{
    const std::vector<double> wechsel = pedalWechsel();
    const auto naechster = std::upper_bound(wechsel.begin(), wechsel.end(), stelle);
    const double bis = naechster != wechsel.end() ? *naechster : static_cast<double>(schritte());
    std::vector<int> noten;
    for (const Note& n : m_muster.noten)
        if (const double a = notenAnfang(n); a >= stelle && a < bis)
            noten.push_back(n.hoehe - ((n.artikulationen & kHarmonic) != 0 ? 12 : 0));
    if (noten.empty()) return pedalStand(stelle);
    return lumi::core_models::pluck::suggestedPedals(noten);
}

bool NotenRaster::pedalSpielbar(int platz) const
{
    if (!hatHarfenPedale() || platz < 0 || platz >= static_cast<int>(m_muster.noten.size())) return true;
    const Note& n = m_muster.noten[static_cast<std::size_t>(platz)];
    return lumi::core_models::pluck::playable(n.hoehe - ((n.artikulationen & kHarmonic) != 0 ? 12 : 0), pedalStand(notenAnfang(n)));
}

double NotenRaster::pedalStelleBei(int x) const
{
    for (const double s : pedalWechsel())
        if (const int x0 = xVonStelle(s); x >= x0 - kPunktFang && x <= x0 + kPedalBreite) return s;
    const double stelle = stelleBei(x, false);
    return stelle >= 0.0 && stelle < schritte() ? stelle : -1.0;
}

void NotenRaster::zeichnePedale(QPainter& p, int y0)
{
    const QPalette pal = palette();
    const QColor text = pal.color(QPalette::Text);
    const QColor blau = pal.color(QPalette::Highlight);
    QColor flaeche = pal.color(QPalette::Link);
    flaeche.setAlpha(28);
    QFont klein = font();
    klein.setPointSizeF(std::max(6.5, klein.pointSizeF() - 1.0));
    p.setFont(klein);
    std::vector<double> stellen = pedalWechsel();
    // am Anfang das Diagramm der Tafel (oder was dort gilt), wenn dort kein Wechsel steht
    if (stellen.empty() || stellen.front() > 0.0) stellen.insert(stellen.begin(), 0.0);
    std::array<int, 7> vorher = m_pedaleTafel.value_or(std::array<int, 7>{});
    for (std::size_t n = 0; n < stellen.size(); ++n)
    {
        const double stelle = stellen[n];
        const std::array<int, 7> stand = pedalStand(stelle);
        const int x0 = xVonStelle(stelle);
        const QRect kasten(x0 + 2, y0 + 3, kPedalBreite - 4, kSpurHoehe - 8);
        p.setPen(QPen(text, 0.5));
        p.setBrush(flaeche);
        p.drawRoundedRect(kasten, 3, 3);
        const int mitte = kasten.center().y();
        p.drawLine(kasten.left() + 3, mitte, kasten.right() - 3, mitte);
        // je Pedal eine Marke von 4 px im Abstand 7, zwischen D C H und E F G A der Strich
        const int teiler = kasten.left() + 5 + 3 * 7 + 1;
        p.drawLine(teiler, kasten.top() + 3, teiler, kasten.bottom() - 3);
        QStringList geaendert;
        for (std::size_t k = 0; k < kDiagrammFolge.size(); ++k)
        {
            const auto i = static_cast<std::size_t>(kDiagrammFolge[k]);
            const int x = kasten.left() + 5 + static_cast<int>(k) * 7 + (k >= 3 ? 5 : 0);
            // oben ♭, Mitte ♮, unten ♯ (wie das gedruckte Diagramm)
            const int y = mitte + stand[i] * 7;
            const bool neu = stand[i] != vorher[i];  // am Anfang gegen die Tafel
            p.fillRect(QRect(x, y - 3, 4, 6), neu ? blau : text);
            if (neu) geaendert << QLatin1String(kPedalBuchstaben[i]) + zeichenVon(stand[i]);
        }
        // der Text bis vor das naechste Diagramm, gekuerzt; ganz steht er im Tooltip
        const int bis = n + 1 < stellen.size() ? xVonStelle(stellen[n + 1]) - 2 : kasten.right() + 160;
        if (const int platz = bis - kasten.right() - 4; !geaendert.isEmpty() && platz >= 14)
        {
            p.setPen(blau);
            const QString zeile = p.fontMetrics().elidedText(geaendert.join(QLatin1Char(' ')), Qt::ElideRight, platz);
            p.drawText(QRect(kasten.right() + 4, y0, platz, kSpurHoehe), Qt::AlignLeft | Qt::AlignVCenter, zeile);
        }
        vorher = stand;
    }
    p.setBrush(Qt::NoBrush);
}

void NotenRaster::fragePedale(double stelle)
{
    if (!hatHarfenPedale() || stelle < 0.0) return;
    QDialog frage(this);
    frage.setObjectName(QStringLiteral("harpPedalsDialog"));
    const int takt = m_schlaege * m_jeSchlag > 0 ? static_cast<int>(stelle) / (m_schlaege * m_jeSchlag) + 1 : 1;
    frage.setWindowTitle(tr("Pedals from bar %1").arg(takt));
    auto* form = new QVBoxLayout(&frage);
    auto* gitter = new QGridLayout;
    const std::array<int, 7> stand = pedalStand(stelle);
    std::array<QButtonGroup*, 7> gruppen{};
    const QString stellungen[3] = {QStringLiteral("♭"), QStringLiteral("♮"), QStringLiteral("♯")};
    for (int r = 0; r < 3; ++r) gitter->addWidget(new QLabel(stellungen[r], &frage), r + 1, 0);
    for (std::size_t k = 0; k < kDiagrammFolge.size(); ++k)
    {
        const auto i = static_cast<std::size_t>(kDiagrammFolge[k]);
        const int spalte = static_cast<int>(k) + 1 + (k >= 3 ? 1 : 0);
        gitter->addWidget(new QLabel(QLatin1String(kPedalBuchstaben[i]), &frage), 0, spalte, Qt::AlignHCenter);
        gruppen[i] = new QButtonGroup(&frage);
        for (int r = 0; r < 3; ++r)
        {
            auto* knopf = new QRadioButton(&frage);
            knopf->setObjectName(QStringLiteral("harpPedal_%1_%2").arg(QLatin1String(kPedalBuchstaben[i])).arg(r - 1));
            gruppen[i]->addButton(knopf, r);  // die Kennung ist die Stellung + 1 (−1 vergaebe Qt selbst)
            gitter->addWidget(knopf, r + 1, spalte, Qt::AlignHCenter);
        }
        gruppen[i]->button(stand[i] + 1)->setChecked(true);
    }
    gitter->setColumnMinimumWidth(4, 12);  // zwischen D C B und E F G A
    form->addLayout(gitter);
    auto* zeile = new QHBoxLayout;
    auto* vorschlag = new QPushButton(tr("Suggest from notes"), &frage);
    vorschlag->setObjectName(QStringLiteral("harpPedalsSuggest"));
    connect(vorschlag, &QPushButton::clicked, &frage, [this, stelle, &gruppen] {
        const std::array<int, 7> v = pedalVorschlag(stelle);
        for (std::size_t i = 0; i < v.size(); ++i) gruppen[i]->button(v[i] + 1)->setChecked(true);
    });
    auto* entfernen = new QPushButton(tr("Remove change"), &frage);
    entfernen->setObjectName(QStringLiteral("harpPedalsRemove"));
    const std::vector<double> wechsel = pedalWechsel();
    entfernen->setEnabled(std::find(wechsel.begin(), wechsel.end(), stelle) != wechsel.end());
    bool weg = false;
    connect(entfernen, &QPushButton::clicked, &frage, [&frage, &weg] {
        weg = true;
        frage.accept();
    });
    zeile->addWidget(vorschlag);
    zeile->addWidget(entfernen);
    zeile->addStretch();
    form->addLayout(zeile);
    auto* knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &frage);
    connect(knoepfe, &QDialogButtonBox::accepted, &frage, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, &frage, &QDialog::reject);
    form->addWidget(knoepfe);
    if (lumi::ui::fuehreDialogAus(frage) != QDialog::Accepted) return;
    if (weg)
    {
        (void)entfernePedalWechsel(stelle);
        return;
    }
    std::array<int, 7> diagramm{};
    for (std::size_t i = 0; i < diagramm.size(); ++i) diagramm[i] = gruppen[i]->checkedId() - 1;
    (void)setzePedalWechsel(stelle, diagramm);
}

bool NotenRaster::spurTooltip(const QHelpEvent& hilfe)
{
    const QPoint ort = hilfe.pos();
    const int nr = spurBei(ort.y());
    if (nr < 0 || ort.y() >= tabOben()) return false;
    const LeistenSpur spur = sichtbareSpuren()[static_cast<std::size_t>(nr)];
    QString text;
    const bool getragen = spur.pedale || (!spur.linie.isEmpty() ? kernLinieVon(spur.linie) != nullptr : !spur.schalter.isEmpty() || traegt(spur.steuer));
    if (ort.x() < kTastenBreite)
        text = spurName(spur) + linienBedeutung(spur.linie);  // SK2 a: der volle Name ueber dem Kuerzel; 34m-10e: was die Linie bedeutet
    else if (spur.pedale)
    {
        // GS-5-3: das Diagramm an der Stelle unter der Maus, in Worten
        const double stelle = std::max(0.0, stelleBei(ort.x(), true));
        const std::array<int, 7> stand = pedalStand(stelle);
        QStringList teile;
        for (const int i : kDiagrammFolge) teile << QLatin1String(kPedalBuchstaben[static_cast<std::size_t>(i)]) + zeichenVon(stand[static_cast<std::size_t>(i)]);
        text = tr("%1: %2 — click to set the pedals here, right-click: Remove change, Clear lane")
                   .arg(spurName(spur), teile.join(QLatin1Char(' ')));
    }
    else if (const int punkt = spurPunktBei(nr, ort); punkt >= 0)
        text = tr("%1: %2 — %3")
                   .arg(spurName(spur), spurWertText(spur, (*punkteVon(m_muster, spur))[static_cast<std::size_t>(punkt)].wert),
                        spurGeste(ort));
    else if (!hatWerte(spur))
        text = tr("%1: %2 (default) — %3").arg(spurName(spur), spurWertText(spur, vorgabeDerSpur(spur)), spurGeste(ort));
    else
        text = tr("%1: %2").arg(spurName(spur), spurGeste(ort));
    if (!getragen) text += tr("\nThis instrument does not use it — the values stay in the pattern");
    QToolTip::showText(hilfe.globalPos(), text, this);
    return true;
}

bool NotenRaster::spurMenue(const QContextMenuEvent& event)
{
    const QPoint ort = event.pos();
    const int nr = spurBei(ort.y());
    if (nr < 0 || ort.y() >= tabOben() || ort.x() < kTastenBreite) return false;
    const LeistenSpur spur = sichtbareSpuren()[static_cast<std::size_t>(nr)];
    if (spur.pedale)
    {
        // GS-5-3: ein Wechsel nimmt alle Pedale an seiner Stelle weg
        const double stelle = pedalStelleBei(ort.x());
        const std::vector<double> wechsel = pedalWechsel();
        const bool daIst = std::find(wechsel.begin(), wechsel.end(), stelle) != wechsel.end();
        QMenu menu(this);
        menu.setObjectName(QStringLiteral("instrumentLaneMenu"));
        menu.addAction(tr("Remove change"), this, [this, stelle] { (void)entfernePedalWechsel(stelle); })->setEnabled(daIst);
        menu.addAction(tr("Clear lane"), this, [this, spur] { (void)leereSpur(spur); })->setEnabled(hatWerte(spur));
        lumi::ui::zeigeMenue(menu, event.globalPos());
        return true;
    }
    // §4q (SPT-2): ein Rechtsklick auf einen Punkt loescht ihn; an einer freien Stelle das Menue
    if (const int punkt = spurPunktBei(nr, ort); punkt >= 0)
    {
        (void)loescheSpurPunkt(spur, punkt);
        return true;
    }
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("instrumentLaneMenu"));
    menu.addAction(tr("Clear lane"), this, [this, spur] { (void)leereSpur(spur); })->setEnabled(hatWerte(spur));
    lumi::ui::zeigeMenue(menu, event.globalPos());
    return true;
}

// --- 34m-10f-6b (Skizze AZ1-S a): die Spur Breath marks ---------------------------------------------------------------

void NotenRaster::setzeAtmet(bool an)
{
    if (m_atmet == an) return;
    m_atmet = an;
    update();
}

int NotenRaster::atemZeichenBei(QPoint ort) const
{
    if (!m_atmet || ort.y() < atemOben() || ort.y() >= rasterOben() || ort.x() < kTastenBreite) return -1;
    int bester = -1;
    int abstand = kPunktFang + 1;
    const std::vector<lumi::loop::Atemzeichen>& atem = m_muster.zeitspuren.atem;
    for (int i = 0; i < static_cast<int>(atem.size()); ++i)
    {
        const int d = std::abs(ort.x() - xVonStelle(atem[static_cast<std::size_t>(i)].stelle));
        if (d < abstand)
        {
            abstand = d;
            bester = i;
        }
    }
    return bester;
}

bool NotenRaster::setzeAtemDauer(int index, double sekunden)
{
    if (index < 0 || index >= static_cast<int>(m_muster.zeitspuren.atem.size())) return false;
    return setzeAtemZeichen(index, sekunden, m_muster.zeitspuren.atem[static_cast<std::size_t>(index)].menge);
}

bool NotenRaster::setzeAtemZeichen(int index, double sekunden, double menge)
{
    std::vector<lumi::loop::Atemzeichen>& atem = m_muster.zeitspuren.atem;
    if (index < 0 || index >= static_cast<int>(atem.size())) return false;
    lumi::loop::Atemzeichen& a = atem[static_cast<std::size_t>(index)];
    const double dauer = std::clamp(sekunden, kAtemDauerMinS, kAtemDauerMaxS);
    const double anteil = std::clamp(menge, lumi::loop::kAtemMengeMin, 1.0);
    if (a.dauer == dauer && a.menge == anteil) return false;
    a.dauer = dauer;
    a.menge = anteil;
    meldeSpuren(tr("Breath mark %1 s, %2 %").arg(QString::number(dauer, 'g', 3), QString::number(std::lround(anteil * 100.0))));
    return true;
}

bool NotenRaster::loescheAtemZeichen(int index)
{
    std::vector<lumi::loop::Atemzeichen>& atem = m_muster.zeitspuren.atem;
    if (index < 0 || index >= static_cast<int>(atem.size())) return false;
    atem.erase(atem.begin() + index);
    meldeSpuren(tr("Delete breath mark"));
    return true;
}

double NotenRaster::atemEndeVon(int platz) const
{
    if (platz < 0 || platz >= static_cast<int>(m_muster.noten.size())) return 0.0;
    const Note& note = m_muster.noten[static_cast<std::size_t>(platz)];
    const double anschlag = notenAnfang(note);
    double ende = anschlag + notenDauer(note);
    const double schritteGesamt = schritte();
    if (m_muster.zeitspuren.atem.empty() || schritteGesamt <= 0.0 || m_bpm <= 0.0 || m_jeSchlag <= 0) return ende;
    // wie `atemMs` im ersten Durchlauf, ohne Tempo-Spur: ein Zeichen am Anfang des Musters gilt am Ende des Durchlaufs
    const double schritteJeS = m_bpm / 60.0 * m_jeSchlag;
    const double minSchritte = kAtemNoteMinMs / 1000.0 * schritteJeS;
    for (int r = 0; r <= 1; ++r)
        for (const lumi::loop::Atemzeichen& a : m_muster.zeitspuren.atem)
        {
            const double stelle = r * schritteGesamt + a.stelle;
            if (stelle <= anschlag) continue;
            const double vorDemAtem = stelle - a.dauer * schritteJeS;
            if (ende > vorDemAtem) ende = std::min(ende, std::max(anschlag + minSchritte, vorDemAtem));
        }
    return ende;
}

QString NotenRaster::atemGeste(QPoint ort) const
{
    if (!m_atmet || ort.y() < atemOben() || ort.y() >= rasterOben() || ort.x() < kTastenBreite) return {};
    if (atemZeichenBei(ort) >= 0)
        return tr("Drag: move the breath mark · Double-click: how long the breath takes and how much · Right-click: delete");
    return tr("Click: add a breath mark here (Alt: off the grid) — the note before it ends that much earlier");
}

void NotenRaster::frageAtemDauer(int index)
{
    if (index < 0 || index >= static_cast<int>(m_muster.zeitspuren.atem.size())) return;
    const lumi::loop::Atemzeichen& a = m_muster.zeitspuren.atem[static_cast<std::size_t>(index)];
    // 34m-10f-8 (EA1 a): Dauer und Menge in einem Dialog
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("instrumentBreathDialog"));
    dialog.setWindowTitle(tr("Breath mark"));
    auto* gitter = new QGridLayout(&dialog);
    auto* dauer = new QDoubleSpinBox(&dialog);
    dauer->setObjectName(QStringLiteral("breathDuration"));
    dauer->setRange(kAtemDauerMinS, kAtemDauerMaxS);
    dauer->setDecimals(2);
    dauer->setSingleStep(0.05);
    dauer->setSuffix(tr(" s"));
    dauer->setValue(a.dauer);
    auto* menge = new QSpinBox(&dialog);
    menge->setObjectName(QStringLiteral("breathAmount"));
    menge->setRange(static_cast<int>(std::lround(lumi::loop::kAtemMengeMin * 100.0)), 100);
    menge->setSingleStep(5);
    menge->setSuffix(tr(" %"));
    menge->setValue(static_cast<int>(std::lround(a.menge * 100.0)));
    gitter->addWidget(new QLabel(tr("Breath"), &dialog), 0, 0);
    gitter->addWidget(dauer, 0, 1);
    gitter->addWidget(new QLabel(tr("the note before ends that much earlier; the lungs fill over this time"), &dialog), 0, 2);
    gitter->addWidget(new QLabel(tr("Amount"), &dialog), 1, 0);
    gitter->addWidget(menge, 1, 1);
    gitter->addWidget(new QLabel(tr("of the lungs, breathed in (100 % fills them)"), &dialog), 1, 2);
    auto* knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(knoepfe, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    gitter->addWidget(knoepfe, 2, 0, 1, 3);
    if (lumi::ui::fuehreDialogAus(dialog) != QDialog::Accepted) return;
    (void)setzeAtemZeichen(index, dauer->value(), menge->value() / 100.0);
}

void NotenRaster::zeichneAtem(QPainter& p)
{
    if (!m_atmet) return;
    const QPalette pal = palette();
    QColor leise = pal.color(QPalette::Text);
    leise.setAlpha(130);
    const int oben = atemOben();
    p.setPen(leise);
    p.drawLine(0, oben, width(), oben);
    p.drawLine(0, oben + kAtemHoehe - 1, width(), oben + kAtemHoehe - 1);
    QFont klein = font();
    klein.setPointSizeF(std::max(6.5, klein.pointSizeF() - 1.0));
    p.setFont(klein);
    p.drawText(QRect(2, oben, kTastenBreite - 4, kAtemHoehe), Qt::AlignLeft | Qt::AlignVCenter, tr("Breath"));
    p.setClipRect(QRect(kTastenBreite, oben, sichtBreite(), kAtemHoehe));
    const QColor an = pal.color(QPalette::Highlight).lighter(130);
    p.setRenderHint(QPainter::Antialiasing, true);
    for (const lumi::loop::Atemzeichen& a : m_muster.zeitspuren.atem)
    {
        const int x = xVonStelle(a.stelle);
        if (x < kTastenBreite - 20 || x > width()) continue;
        // das Atemzeichen als Komma an der Stelle (wie in den Noten ueber dem System): ein Kopf und ein Schwanz nach links unten
        const QPointF kopf(x, oben + 6.5);
        p.setPen(Qt::NoPen);
        p.setBrush(an);
        p.drawEllipse(kopf, 3.2, 3.2);
        QPainterPath schwanz(kopf + QPointF(3.0, 0.5));
        schwanz.cubicTo(kopf + QPointF(3.2, 5.0), kopf + QPointF(0.5, 8.0), kopf + QPointF(-2.5, 9.5));
        p.setPen(QPen(an, 1.8, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawPath(schwanz);
        p.setFont(klein);
        p.setPen(leise);
        // 34m-10f-8: die Menge nur, wenn er nicht ganz atmet
        p.drawText(QRect(x + 6, oben, 90, kAtemHoehe), Qt::AlignLeft | Qt::AlignVCenter,
                   a.menge < 1.0 ? tr("%1 s · %2 %").arg(QString::number(a.dauer, 'g', 3), QString::number(std::lround(a.menge * 100.0)))
                                 : tr("%1 s").arg(QString::number(a.dauer, 'g', 3)));
    }
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setClipping(false);
    p.setFont(font());
}

// --- 34m-10f-6c (Skizze AZ1-S a): die Spur Lungs ----------------------------------------------------------------------

void NotenRaster::setzeLungenAnzeige(LungenAnzeige anzeige)
{
    m_lunge = std::move(anzeige);
    update();
}

double NotenRaster::schritteJeMs() const
{
    return m_bpm > 0.0 && m_jeSchlag > 0 ? m_bpm / 60000.0 * m_jeSchlag : 0.0;
}

bool NotenRaster::lungeLeerAn(int platz) const
{
    return m_atmet && m_lunge.an && m_lunge.staende.size() == m_muster.noten.size() && platz >= 0 &&
           platz < static_cast<int>(m_lunge.enden.size()) && m_lunge.enden[static_cast<std::size_t>(platz)] >= 0;
}

double NotenRaster::lungeEndeVon(int platz) const
{
    if (platz < 0 || platz >= static_cast<int>(m_muster.noten.size())) return 0.0;
    const Note& note = m_muster.noten[static_cast<std::size_t>(platz)];
    const double ende = notenAnfang(note) + notenDauer(note);
    if (!lungeLeerAn(platz)) return ende;
    return std::min(ende, notenAnfang(note) + m_lunge.enden[static_cast<std::size_t>(platz)] * schritteJeMs());
}

int NotenRaster::yVonLiter(double liter) const
{
    const double voll = std::max(0.1, m_lunge.voll);
    const double anteil = std::clamp(liter / voll, 0.0, 1.0);
    // oben Platz fuer den Namen der Spur in der linken Spalte
    return lungeOben() + 24 + static_cast<int>(std::lround((1.0 - anteil) * (kLungeHoehe - 30)));
}

double NotenRaster::vorratBei(double stelle) const
{
    if (!m_atmet || !m_lunge.an || m_lunge.staende.empty() || m_lunge.staende.size() != m_muster.noten.size()) return -1.0;
    const double jeMs = schritteJeMs();
    double wert = m_lunge.staende.front().vorher;
    for (std::size_t k = 0; k < m_muster.noten.size(); ++k)
    {
        const LungenStand& s = m_lunge.staende[k];
        const double a = notenAnfang(m_muster.noten[k]);
        // 34m-10f-8 (EA1 a): das Einatmen als Rampe vor dem Anschlag
        const double einVon = a + (s.einVonMs - s.anschlagMs) * jeMs;
        const double einBis = a + (s.einBisMs - s.anschlagMs) * jeMs;
        if (k > 0 && stelle >= einVon && stelle < a)
        {
            const double vorher = m_lunge.staende[k - 1].nachher;
            return stelle >= einBis || einBis <= einVon ? s.vorher : vorher + (s.vorher - vorher) * (stelle - einVon) / (einBis - einVon);
        }
        if (a > stelle) break;
        const double e = a + s.endeMs * jeMs;
        if (stelle <= e && e > a)
            wert = s.vorher + (s.nachher - s.vorher) * (stelle - a) / (e - a);
        else
            wert = s.nachher;
    }
    return wert;
}

void NotenRaster::zeichneLunge(QPainter& p)
{
    if (!m_atmet) return;
    const QPalette pal = palette();
    QColor leise = pal.color(QPalette::Text);
    leise.setAlpha(130);
    const int oben = lungeOben();
    const QRect spur(kTastenBreite, oben, sichtBreite(), kLungeHoehe);
    p.setPen(leise);
    p.drawLine(0, oben, width(), oben);
    QFont klein = font();
    klein.setPointSizeF(std::max(6.5, klein.pointSizeF() - 1.0));
    p.setFont(klein);
    p.drawText(QRect(2, oben + 1, kTastenBreite - 4, 15), Qt::AlignLeft | Qt::AlignVCenter, tr("Lungs"));
    if (!m_lunge.an)
    {
        // aus: ausgegraut, wie es klingt
        QColor grau = pal.color(QPalette::Text);
        grau.setAlpha(18);
        p.fillRect(spur, grau);
        p.drawText(spur.adjusted(8, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, tr("off – sounds as before"));
        p.setFont(font());
        return;
    }
    const int yVoll = yVonLiter(m_lunge.voll);
    const int yLeer = yVonLiter(0.0);
    // die Skala in der linken Spalte, rechtsbuendig auf der Hoehe ihrer Linie: der Vorrat oben, 0 unten
    p.setPen(leise);
    p.drawText(QRect(2, yVoll - 7, kTastenBreite - 6, 14), Qt::AlignRight | Qt::AlignVCenter,
               tr("%1 l").arg(QString::number(m_lunge.voll, 'f', 1)));
    p.drawText(QRect(2, yLeer - 7, kTastenBreite - 6, 14), Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("0"));
    p.setClipRect(spur);
    p.setPen(QPen(leise, 1.0, Qt::DashLine));
    p.drawLine(spur.left(), yVoll, spur.right(), yVoll);
    QColor nullLinie = leise;
    nullLinie.setAlpha(60);
    p.setPen(nullLinie);
    p.drawLine(spur.left(), yLeer, spur.right(), yLeer);
    if (m_lunge.staende.size() != m_muster.noten.size() || m_muster.noten.empty())
    {
        p.setClipping(false);
        p.setFont(font());
        return;  // die Staende passen noch nicht zu den Noten (der Faden rechnet noch)
    }
    const double jeMs = schritteJeMs();
    const QColor an = pal.color(QPalette::Highlight).lighter(130);
    const QColor rot(226, 75, 74);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPolygonF linie;
    const auto x = [&](double stelle) { return static_cast<double>(kTastenBreite) + stelle * m_schrittBreite - m_rollX; };
    double letzter = m_lunge.staende.front().vorher;
    linie << QPointF(spur.left(), yVonLiter(letzter));
    for (std::size_t k = 0; k < m_muster.noten.size(); ++k)
    {
        const LungenStand& s = m_lunge.staende[k];
        const double a = notenAnfang(m_muster.noten[k]);
        const double e = a + s.endeMs * jeMs;
        // 34m-10f-8 (EA1 a): das Einatmen an Atemzeichen als Rampe ueber ihre Dauer, an einer Luecke ein Sprung am Anschlag
        const double einVon = a + (s.einVonMs - s.anschlagMs) * jeMs;
        const double einBis = a + (s.einBisMs - s.anschlagMs) * jeMs;
        linie << QPointF(x(einVon), yVonLiter(letzter)) << QPointF(x(einBis), yVonLiter(s.vorher)) << QPointF(x(a), yVonLiter(s.vorher))
              << QPointF(x(e), yVonLiter(s.nachher));
        letzter = s.nachher;
    }
    linie << QPointF(spur.right(), yVonLiter(letzter));
    p.setPen(QPen(an, 1.6));
    p.setBrush(Qt::NoBrush);
    p.drawPolyline(linie);
    // rot, wo der Vorrat leer ist: von der Note, an der er leer wird, bis zu ihrem geschriebenen Ende auf der Null
    p.setPen(QPen(rot, 2.4));
    for (int k = 0; k < static_cast<int>(m_muster.noten.size()); ++k)
    {
        if (!lungeLeerAn(k)) continue;
        const Note& n = m_muster.noten[static_cast<std::size_t>(k)];
        p.drawLine(QPointF(x(lungeEndeVon(k)), yLeer), QPointF(x(notenAnfang(n) + notenDauer(n)), yLeer));
    }
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setClipping(false);
    p.setFont(font());
}

}  // namespace lumi::loop
