/**
 * @file MidiFenster.cpp
 * @brief Loop: das Fenster *Import MIDI* (Stufe 35d)
 */

#include "loop/MidiFenster.hpp"

#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentPalette.hpp"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPalette>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

namespace lumi::loop
{

using namespace midi;

namespace
{

/// So viele Takte spielt ▶ an.
constexpr int kAnspielTakte = 4;
/// So viele Zeilen sind ohne Rollen zu sehen.
constexpr int kZeilenSichtbar = 8;
/// Der Eintrag *Browse...* in der Auswahl des Instruments (statt einer Nennung).
const char* const kSuchen = "browse:";

/// „1 note“, „2 notes“ — `tr` mit `%n` setzt ohne Uebersetzungsdatei keine Mehrzahl ein.
QString zahl(int n, const QString& einzahl, const QString& mehrzahl)
{
    return QStringLiteral("%1 %2").arg(QLocale(QLocale::English).toString(n).replace(QLatin1Char(','), QLatin1Char(' ')), n == 1 ? einzahl : mehrzahl);
}

QString taktartText(const MidiDatei& datei)
{
    if (datei.taktarten.empty()) return QStringLiteral("4/4");
    return QStringLiteral("%1/%2").arg(datei.taktarten.front().zaehler).arg(datei.taktarten.front().nenner);
}

QString bpmText(double bpm)
{
    return QString::number(std::round(bpm * 10.0) / 10.0);
}

/// Eine Ueberschrift in der Liste: nicht zu waehlen.
void ueberschrift(QComboBox& liste, const QString& text)
{
    liste.addItem(text);
    if (auto* modell = qobject_cast<QStandardItemModel*>(liste.model()))
        if (QStandardItem* eintrag = modell->item(liste.count() - 1)) eintrag->setEnabled(false);
}

/// Was die Stimme ausser Noten mitbringt: „with Sustain, Expression“.
QString mitText(const MidiDatei& datei, const MidiStimme& stimme)
{
    if (stimme.kanal == kSchlagzeugKanal) return MidiFenster::tr("channel 10");
    const MidiKanal* kanal = datei.findeKanal(stimme.anschluss, stimme.kanal);
    if (kanal == nullptr) return {};
    const auto hat = [kanal](int nummer, int unter) {
        return std::any_of(kanal->regler.begin(), kanal->regler.end(),
                           [&](const MidiWert& w) { return w.nummer == nummer && w.wert > 0 && w.wert < unter; });
    };
    QStringList mit;
    if (hat(64, 128)) mit << MidiFenster::tr("Sustain");
    if (hat(66, 128)) mit << MidiFenster::tr("Sostenuto");
    if (hat(11, 127)) mit << MidiFenster::tr("Expression");  // immer 127 = keine
    if (std::any_of(kanal->biegung.begin(), kanal->biegung.end(), [](const MidiWert& w) { return w.wert != 0; }))
        mit << MidiFenster::tr("Pitch");
    return mit.isEmpty() ? QString() : MidiFenster::tr("with %1").arg(mit.join(QStringLiteral(", ")));
}

}  // namespace

std::optional<MidiDatei> liesMidiDatei(const QString& pfad, QString* meldung)
{
    const QString name = QFileInfo(pfad).fileName();
    const auto sage = [meldung](const QString& text) {
        if (meldung != nullptr) *meldung = text;
    };
    QFile datei(pfad);
    if (!datei.open(QIODevice::ReadOnly))
    {
        sage(MidiFenster::tr("Could not read %1").arg(QDir::toNativeSeparators(pfad)));
        return std::nullopt;
    }
    const QByteArray bytes = datei.readAll();
    MidiFehler fehler = MidiFehler::Keiner;
    std::optional<MidiDatei> aus =
        liesMidi(std::string_view(bytes.constData(), static_cast<std::size_t>(bytes.size())), &fehler);
    if (aus) return aus;
    switch (fehler)
    {
    case MidiFehler::Format2:
        sage(MidiFenster::tr("%1 is a MIDI file of format 2 (independent sequences) — it cannot be imported.").arg(name));
        break;
    case MidiFehler::KeineNoten: sage(MidiFenster::tr("%1 has no notes.").arg(name)); break;
    default: sage(MidiFenster::tr("%1 is not a MIDI file.").arg(name)); break;
    }
    return std::nullopt;
}

bool istMidiDatei(const QString& pfad)
{
    const QString endung = QFileInfo(pfad).suffix().toLower();
    return endung == QLatin1String("mid") || endung == QLatin1String("midi") || endung == QLatin1String("rmi");
}

QString midiFilter()
{
    return MidiFenster::tr("MIDI file (*.mid *.midi *.rmi)");
}

MidiFenster::MidiFenster(MidiDatei datei, const QString& pfad, const Loop* ziel, int takt, QWidget* parent)
    : QDialog(parent), m_datei(std::move(datei)), m_optionen(vorschlag(m_datei)), m_namen(stimmenNamen(m_datei)),
      m_dateiName(QFileInfo(pfad).fileName()), m_titel(QFileInfo(pfad).completeBaseName()), m_inLoop(ziel != nullptr)
{
    setObjectName(QStringLiteral("importMidi"));
    setWindowTitle(m_inLoop ? tr("Import MIDI tracks into this loop") : tr("Import MIDI as new loop"));
    // der Kopf beschreibt die Datei, auch wenn der offene Loop ein anderes Raster hat
    const QString kopf = kopfText();
    if (ziel != nullptr)
    {
        m_optionen.schlaegeJeTakt = ziel->schlaegeJeTakt;
        m_optionen.schritteJeSchlag = ziel->schritteJeSchlag;
        m_zielBpm = ziel->bpm;
    }
    baue(kopf);
    if (m_start != nullptr) m_start->setValue(std::max(0, takt) + 1);
    rechne();
    resize(std::max(560, sizeHint().width()), sizeHint().height());
}

QString MidiFenster::kopfText() const
{
    const Loop loop = alsLoop(m_datei, m_optionen).loop;
    const int takte = loop.durchlaufTakte();
    const auto sekunden = static_cast<int>(std::lround(loop.sekundenDerTakte(0, takte)));
    const double bpm = !m_datei.tempo.empty() && m_datei.tempo.front().tick == 0 ? m_datei.tempo.front().bpm : 120.0;
    int wechsel = 0;
    double jetzt = bpm;
    for (const MidiTempo& t : m_datei.tempo)
        if (t.tick <= m_datei.ende && t.bpm != jetzt)
        {
            ++wechsel;
            jetzt = t.bpm;
        }
    QString text = tr("%1 (%2:%3), %4, %5 BPM")
                       .arg(zahl(takte, tr("bar"), tr("bars")))
                       .arg(sekunden / 60)
                       .arg(sekunden % 60, 2, 10, QLatin1Char('0'))
                       .arg(taktartText(m_datei), bpmText(bpm));
    if (wechsel > 0) text += tr(" with %1").arg(zahl(wechsel, tr("tempo change"), tr("tempo changes")));
    return text;
}

bool MidiFenster::istSchlagzeug(int stimme) const
{
    return m_datei.stimmen[static_cast<std::size_t>(stimme)].kanal == kSchlagzeugKanal;
}

void MidiFenster::fuelleInstrumente(QComboBox& liste) const
{
    for (const InstrumentArt& art : instrumentArten())
    {
        const QString schluessel = QLatin1String(art.schluessel);
        bool kopf = false;
        for (const Instrument& i : instrumente())
        {
            if (gueltigeArt(i.art) != schluessel) continue;
            if (!std::exchange(kopf, true)) ueberschrift(liste, artTitel(schluessel));
            liste.addItem(i.titel, i.name);
        }
    }
    const std::vector<Instrument> eigene = eigeneInstrumente();
    if (!eigene.empty()) ueberschrift(liste, tr("My files"));
    for (const Instrument& i : eigene) liste.addItem(i.titel, i.name);
    liste.insertSeparator(liste.count());
    liste.addItem(tr("Browse..."), QLatin1String(kSuchen));
}

void MidiFenster::fuelleKits(QComboBox& liste) const
{
    for (const DrumKit& kit : mitgelieferteKits()) liste.addItem(tr("Kit: %1").arg(kit.titel), kit.name);
    for (const DrumKit& kit : eigeneKits()) liste.addItem(tr("Kit: %1 (mine)").arg(kit.titel), kit.name);
}

QWidget* MidiFenster::baueSpuren()
{
    auto* flaeche = new QWidget(this);
    auto* gitter = new QGridLayout(flaeche);
    gitter->setContentsMargins(0, 0, 0, 0);
    gitter->setHorizontalSpacing(8);
    // SK-MI1 a: die Auswahl des Instruments nimmt rund die halbe Breite ein und waechst mit dem Fenster
    gitter->setColumnStretch(2, 40);
    gitter->setColumnStretch(4, 60);
    int spalte = 2;
    for (const QString& text : {tr("MIDI track"), tr("Notes"), tr("Instrument")})
    {
        auto* kopf = new QLabel(text, flaeche);
        kopf->setEnabled(false);
        gitter->addWidget(kopf, 0, spalte++);
    }
    for (int i = 0; i < static_cast<int>(m_datei.stimmen.size()); ++i)
    {
        const MidiStimme& stimme = m_datei.stimmen[static_cast<std::size_t>(i)];
        const QString nr = QString::number(i);
        Zeile z;
        z.an = new QCheckBox(flaeche);
        z.an->setObjectName(QStringLiteral("midiTrackOn") + nr);
        z.an->setChecked(true);
        z.an->setToolTip(tr("Import this track"));
        z.spiel = new QToolButton(flaeche);
        z.spiel->setObjectName(QStringLiteral("midiTrackPlay") + nr);
        z.spiel->setText(QStringLiteral("▶"));
        z.spiel->setAutoRaise(true);
        auto* namen = new QWidget(flaeche);
        auto* namenLayout = new QVBoxLayout(namen);
        namenLayout->setContentsMargins(0, 2, 0, 2);
        namenLayout->setSpacing(0);
        z.name = new QLabel(m_namen[i], namen);
        z.name->setObjectName(QStringLiteral("midiTrackName") + nr);
        z.name->setTextFormat(Qt::PlainText);
        z.name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);  // ein langer Name zieht das Fenster nicht auf
        z.name->setToolTip(m_namen[i].toHtmlEscaped());
        namenLayout->addWidget(z.name);
        if (const QString mit = mitText(m_datei, stimme); !mit.isEmpty())
        {
            z.zusatz = new QLabel(mit, namen);
            z.zusatz->setObjectName(QStringLiteral("midiTrackExtra") + nr);
            z.zusatz->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            z.zusatz->setToolTip(mit);
            QFont klein = z.zusatz->font();
            klein.setPointSizeF(klein.pointSizeF() * 0.85);
            z.zusatz->setFont(klein);
            z.zusatz->setForegroundRole(QPalette::PlaceholderText);  // `mid` ist auf dunklem Grund nicht zu lesen
            namenLayout->addWidget(z.zusatz);
        }
        z.noten = new QLabel(QLocale(QLocale::English).toString(static_cast<qlonglong>(stimme.noten.size())).replace(QLatin1Char(','), QLatin1Char(' ')),
                             flaeche);
        z.noten->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        z.klang = new QComboBox(flaeche);
        z.klang->setObjectName(QStringLiteral("midiTrackSound") + nr);
        z.klang->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        z.klang->setMinimumContentsLength(20);
        z.klang->setMaxVisibleItems(24);
        z.klang->setFocusPolicy(Qt::StrongFocus);
        z.klang->installEventFilter(this);  // das Mausrad rollt die Liste, statt das Instrument zu wechseln
        if (istSchlagzeug(i))
            fuelleKits(*z.klang);
        else
            fuelleInstrumente(*z.klang);
        gitter->addWidget(z.an, i + 1, 0);
        gitter->addWidget(z.spiel, i + 1, 1);
        gitter->addWidget(namen, i + 1, 2);
        gitter->addWidget(z.noten, i + 1, 3);
        gitter->addWidget(z.klang, i + 1, 4);
        m_zeilen.push_back(z);
        const MidiWahl& wahl = m_optionen.stimmen[static_cast<std::size_t>(i)];
        z.klang->setCurrentIndex(z.klang->findData(istSchlagzeug(i) ? wahl.kit : wahl.instrument));

        connect(z.an, &QCheckBox::toggled, this, [this, i](bool an) {
            m_optionen.stimmen[static_cast<std::size_t>(i)].an = an;
            rechne();
        });
        connect(z.spiel, &QToolButton::clicked, this, [this, i] { spieleAn(i); });
        connect(z.klang, &QComboBox::activated, this, [this, i] { klangGewaehlt(i); });
    }
    gitter->setRowStretch(static_cast<int>(m_datei.stimmen.size()) + 1, 1);
    return flaeche;
}

void MidiFenster::baue(const QString& kopf)
{
    auto* aussen = new QVBoxLayout(this);
    auto* name = new QLabel(m_dateiName, this);
    name->setObjectName(QStringLiteral("midiFile"));
    name->setTextFormat(Qt::PlainText);
    QFont fett = name->font();
    fett.setBold(true);
    name->setFont(fett);
    aussen->addWidget(name);
    auto* angaben = new QLabel(kopf, this);
    angaben->setObjectName(QStringLiteral("midiInfo"));
    aussen->addWidget(angaben);

    auto* rolle = new QScrollArea(this);
    rolle->setObjectName(QStringLiteral("midiTracks"));
    rolle->setWidgetResizable(true);
    rolle->setFrameShape(QFrame::NoFrame);
    rolle->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    QWidget* spuren = baueSpuren();
    rolle->setWidget(spuren);
    const int zeilen = static_cast<int>(m_zeilen.size());
    const int hoehe = spuren->sizeHint().height();
    rolle->setMinimumHeight(zeilen <= kZeilenSichtbar ? hoehe + 2 : hoehe * kZeilenSichtbar / zeilen);
    aussen->addWidget(rolle, 1);

    auto* zeit = new QHBoxLayout;
    zeit->addWidget(new QLabel(tr("Timing"), this));
    m_genau = new QRadioButton(tr("As played"), this);
    m_genau->setObjectName(QStringLiteral("midiAsPlayed"));
    m_genau->setToolTip(tr("Every note keeps its exact time"));
    m_genau->setChecked(true);
    m_einrasten = new QRadioButton(tr("Snap to grid"), this);
    m_einrasten->setObjectName(QStringLiteral("midiSnap"));
    m_einrasten->setToolTip(tr("Every note moves to the nearest step"));
    auto* gruppe = new QButtonGroup(this);
    gruppe->addButton(m_genau);
    gruppe->addButton(m_einrasten);
    m_schritte = new QComboBox(this);
    m_schritte->setObjectName(QStringLiteral("midiSteps"));
    for (int schritte = 1; schritte <= kRasterMax; ++schritte)
        if (schritte == m_optionen.schritteJeSchlag || schritte == 3 || schritte == 4 || schritte == 6 || schritte == 8 ||
            schritte == 12 || schritte == 16)
            m_schritte->addItem(QString::number(schritte), schritte);
    m_schritte->setCurrentIndex(m_schritte->findData(m_optionen.schritteJeSchlag));
    m_schritte->setEnabled(!m_inLoop);
    m_schritte->setToolTip(m_inLoop ? tr("The grid of the open loop") : tr("The grid of the new loop"));
    zeit->addWidget(m_genau);
    zeit->addWidget(m_einrasten);
    zeit->addSpacing(12);
    zeit->addWidget(new QLabel(tr("Steps per beat"), this));
    zeit->addWidget(m_schritte);
    zeit->addStretch(1);
    aussen->addLayout(zeit);
    m_raster = new QLabel(this);
    m_raster->setObjectName(QStringLiteral("midiGrid"));
    m_raster->setWordWrap(true);
    aussen->addWidget(m_raster);

    if (m_inLoop)
    {
        auto* ort = new QHBoxLayout;
        ort->addWidget(new QLabel(tr("Start at bar"), this));
        m_start = new QSpinBox(this);
        m_start->setObjectName(QStringLiteral("midiStart"));
        m_start->setRange(1, 9999);
        ort->addWidget(m_start);
        ort->addSpacing(12);
        auto* tempo = new QLabel(tr("The tempo of the open loop stays: %1 BPM").arg(bpmText(m_zielBpm)), this);
        tempo->setObjectName(QStringLiteral("midiTempoStays"));
        ort->addWidget(tempo);
        ort->addStretch(1);
        aussen->addLayout(ort);
    }

    m_hinweise = new QLabel(this);
    m_hinweise->setObjectName(QStringLiteral("midiNotes"));
    m_hinweise->setTextFormat(Qt::PlainText);
    m_hinweise->setWordWrap(true);
    aussen->addWidget(m_hinweise);

    auto* knoepfe = new QHBoxLayout;
    m_zahl = new QLabel(this);
    m_zahl->setObjectName(QStringLiteral("midiCount"));
    auto* abbrechen = new QPushButton(tr("Cancel"), this);
    abbrechen->setObjectName(QStringLiteral("midiCancel"));
    abbrechen->setAutoDefault(false);
    m_import = new QPushButton(tr("Import"), this);
    m_import->setObjectName(QStringLiteral("midiImport"));
    m_import->setDefault(true);
    knoepfe->addWidget(m_zahl);
    knoepfe->addStretch(1);
    knoepfe->addWidget(abbrechen);
    knoepfe->addWidget(m_import);
    aussen->addLayout(knoepfe);

    connect(m_einrasten, &QRadioButton::toggled, this, [this](bool an) {
        m_optionen.einrasten = an;
        rechne();
    });
    connect(m_schritte, &QComboBox::currentIndexChanged, this, [this] {
        m_optionen.schritteJeSchlag = m_schritte->currentData().toInt();
        rechne();
    });
    connect(abbrechen, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_import, &QPushButton::clicked, this, &QDialog::accept);
    setzeAnspielen(false, QString());
}

int MidiFenster::startTakt() const
{
    return m_start != nullptr ? m_start->value() - 1 : 0;
}

bool MidiFenster::setzeKlang(int stimme, const QString& nennung)
{
    if (stimme < 0 || stimme >= static_cast<int>(m_zeilen.size())) return false;
    MidiWahl& wahl = m_optionen.stimmen[static_cast<std::size_t>(stimme)];
    QComboBox* liste = m_zeilen[static_cast<std::size_t>(stimme)].klang;
    if (istSchlagzeug(stimme))
    {
        if (liste->findData(nennung) < 0) return false;
        wahl.kit = nennung;
    }
    else
    {
        Instrument instrument;
        if (!holeInstrument(nennung, instrument)) return false;
        if (liste->findData(nennung) < 0) liste->insertItem(0, instrument.titel, nennung);  // eben erst gespeichert, oder ein Pfad
        wahl.instrument = nennung;
    }
    const QSignalBlocker still(liste);
    liste->setCurrentIndex(liste->findData(nennung));
    rechne();
    return true;
}

void MidiFenster::klangGewaehlt(int stimme)
{
    QComboBox* liste = m_zeilen[static_cast<std::size_t>(stimme)].klang;
    const QString nennung = liste->currentData().toString();
    if (nennung == QLatin1String(kSuchen))
    {
        // die Auswahl zeigt weiter, was gilt — bis *Use* etwas anderes setzt
        liste->setCurrentIndex(liste->findData(m_optionen.stimmen[static_cast<std::size_t>(stimme)].instrument));
        waehleInstrument(stimme);
        return;
    }
    (void)setzeKlang(stimme, nennung);
}

void MidiFenster::waehleInstrument(int stimme, bool zeigen)
{
    if (stimme < 0 || stimme >= static_cast<int>(m_zeilen.size()) || istSchlagzeug(stimme)) return;
    if (m_palette == nullptr)
    {
        m_palette = new InstrumentPalette(this);  // ein Kind: das modale Fenster sperrt es nicht
        connect(m_palette, &InstrumentPalette::verwenden, this,
                [this](const QString& nennung) { (void)setzeKlang(m_paletteFuer, nennung); });
        connect(m_palette, &InstrumentPalette::tonVerlangt, this, [this](const QString& nennung, int hoehe) {
            m_spielt = -1;  // der Ton loest den Ausschnitt ab
            Q_EMIT tonVerlangt(nennung, hoehe);
        });
    }
    m_paletteFuer = stimme;
    m_palette->setzeZiel(m_dateiName, m_namen[stimme]);
    if (zeigen)
        m_palette->zeigeVorn();
    else
        m_palette->liesNeu();
    (void)m_palette->waehle(m_optionen.stimmen[static_cast<std::size_t>(stimme)].instrument);
}

void MidiFenster::spieleAn(int stimme)
{
    if (m_spielt == stimme)
    {
        Q_EMIT haltVerlangt();
        return;
    }
    const MidiVorschau v = vorschau(m_datei, m_optionen, static_cast<std::size_t>(stimme), kAnspielTakte,
                                    m_inLoop ? std::optional<double>(m_zielBpm) : std::nullopt);
    if (v.loop.kanaele.empty()) return;
    m_spielt = stimme;  // vor der Bitte: das Panel meldet den Stand, waehrend es beginnt
    Q_EMIT anspielenVerlangt(v.loop, v.startSchritt, static_cast<int>(std::lround(v.dauerMs)));
}

void MidiFenster::setzeAnspielen(bool spielt, const QString& gesperrt)
{
    if (!spielt) m_spielt = -1;
    for (std::size_t i = 0; i < m_zeilen.size(); ++i)
    {
        QToolButton* knopf = m_zeilen[i].spiel;
        const bool dieser = static_cast<int>(i) == m_spielt;
        const QString text = dieser ? QStringLiteral("■") : QStringLiteral("▶");
        if (knopf->text() != text) knopf->setText(text);
        const QString hilfe = !gesperrt.isEmpty() ? gesperrt : dieser ? tr("Stop") : tr("Play the first bars of this track");
        if (knopf->toolTip() != hilfe) knopf->setToolTip(hilfe);
        knopf->setEnabled(gesperrt.isEmpty());
    }
}

void MidiFenster::rechne()
{
    m_umsetzung = alsLoop(m_datei, m_optionen, m_titel);
    m_anteil = rasterAnteil(m_datei, m_optionen.schritteJeSchlag, m_optionen.schlaegeJeTakt);

    // abgerundet: „100 %“ steht nur da, wenn es alle sind
    const bool alle = m_anteil >= 1.0;
    const bool nurSchlagzeug = std::all_of(m_datei.stimmen.begin(), m_datei.stimmen.end(),
                                           [](const MidiStimme& s) { return s.kanal == kSchlagzeugKanal; });
    m_raster->setText(alle ? tr("All notes lie on this grid.")
                           : tr("%1 % of the notes lie on this grid. %2")
                                 .arg(static_cast<int>(std::floor(100.0 * m_anteil)))
                                 .arg(m_optionen.einrasten || nurSchlagzeug ? tr("The others move to the nearest step.")
                                                                            : tr("The others keep their exact time.")));
    int an = 0;
    for (std::size_t i = 0; i < m_zeilen.size(); ++i)
    {
        const bool gewaehlt = m_optionen.stimmen[i].an;
        if (gewaehlt) ++an;
        m_zeilen[i].name->setEnabled(gewaehlt);
        m_zeilen[i].noten->setEnabled(gewaehlt);
    }
    m_zahl->setText(tr("%1 of %2").arg(an).arg(zahl(static_cast<int>(m_zeilen.size()), tr("track"), tr("tracks"))));
    m_import->setEnabled(!m_umsetzung.loop.kanaele.empty());
    m_meldungen = meldungsTexte();
    QStringList punkte;
    for (const QString& text : m_meldungen) punkte << QStringLiteral("• ") + text;
    m_hinweise->setText(punkte.join(QLatin1Char('\n')));
    m_hinweise->setVisible(!punkte.isEmpty());
}

QStringList MidiFenster::meldungsTexte() const
{
    const MidiMeldungen& m = m_umsetzung.meldungen;
    const Loop& loop = m_umsetzung.loop;
    const auto noten = [](int n) { return zahl(n, tr("note"), tr("notes")); };
    const auto schlaege = [](int n) { return zahl(n, tr("drum hit"), tr("drum hits")); };
    QStringList texte;
    if (m_datei.beschaedigt) texte << tr("The file is damaged: only what could be read is imported");
    if (m_datei.ohneEnde > 0) texte << tr("%1 without an end: held to the end of the track").arg(noten(m_datei.ohneEnde));
    if (m.taktartErsetzt) texte << tr("The time signature %1 does not fit into a loop: bars of 4/4").arg(taktartText(m_datei));
    // hat der offene Loop ohnehin andere Takte, sagt das ein Satz weiter unten
    const bool andererTakt = m_inLoop && vorschlagTakt() != loop.schlaegeJeTakt;
    if (m.taktwechsel > 0 && !andererTakt)
    {
        const QString wechsel = zahl(m.taktwechsel, tr("time signature change"), tr("time signature changes"));
        texte << (m_inLoop ? tr("%1: bar lines follow this loop").arg(wechsel)
                           : tr("%1: bar lines follow the first (%2)").arg(wechsel, taktartText(m_datei)));
    }
    if (m_inLoop)
    {
        if (andererTakt)
            texte << tr("The file is in %1, this loop has %2 per bar: bar lines follow this loop")
                         .arg(taktartText(m_datei), zahl(loop.schlaegeJeTakt, tr("beat"), tr("beats")));
        if (!loop.tempo.empty()) texte << tr("The tempo changes of the file are left out");
    }
    else if (m.tempoGeklemmt)
        texte << tr("The tempo is limited to %1 to %2 BPM, and to %3 changes").arg(kBpmMin).arg(kBpmMax).arg(kZeitspurPunkteMax / 2);
    if (m.ausserhalb > 0)
        texte << (m.ausserhalb == 1 ? tr("1 note outside A0 to C8 is left out") : tr("%1 outside A0 to C8 are left out").arg(noten(m.ausserhalb)));
    if (m.doppelt > 0) texte << tr("%1 doubled at the same place: the louder one stays").arg(noten(m.doppelt));
    if (m.gekuerzt > 0) texte << tr("%1 cut where a long piece is split into patterns").arg(noten(m.gekuerzt));
    if (m.programmwechsel > 0)
        texte << tr("%1 within a track: one instrument plays throughout")
                     .arg(zahl(m.programmwechsel, tr("instrument change"), tr("instrument changes")));
    if (m.schlaegeVerschoben > 0)
        texte << (m.schlaegeVerschoben == 1 ? tr("1 drum hit moves to the nearest step")
                                            : tr("%1 move to the nearest step").arg(schlaege(m.schlaegeVerschoben)));
    if (m.schlaegeZusammen > 0) texte << tr("%1 fall together with another one").arg(schlaege(m.schlaegeZusammen));
    if (m.schlaegeOhneKlang > 0) texte << tr("%1 without a sound in the kit: left out").arg(schlaege(m.schlaegeOhneKlang));
    if (!m.rollenErsetzt.isEmpty())
        texte << tr("Not in the kit, played by another sound: %1").arg(m.rollenErsetzt.join(QStringLiteral(", ")));
    if (m.softPedal > 0)
        texte << tr("Soft pedal, pressed %1, on an instrument without una corda: left out")
                     .arg(zahl(m.softPedal, tr("time"), tr("times")));
    if (m.modulation > 0) texte << tr("Modulation in %1: not imported").arg(zahl(m.modulation, tr("track"), tr("tracks")));
    return texte;
}

int MidiFenster::vorschlagTakt() const
{
    // so viele Schlaege haette ein Takt als neuer Loop
    MidiOptionen leer;
    return alsLoop(m_datei, leer).loop.schlaegeJeTakt;
}

bool MidiFenster::eventFilter(QObject* objekt, QEvent* ereignis)
{
    if (ereignis->type() == QEvent::Wheel && qobject_cast<QComboBox*>(objekt) != nullptr)
    {
        ereignis->ignore();  // weiter an die Rollflaeche
        return true;
    }
    return QDialog::eventFilter(objekt, ereignis);
}

}  // namespace lumi::loop
