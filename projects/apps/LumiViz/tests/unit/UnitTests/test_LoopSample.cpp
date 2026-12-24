/**
 * @file test_LoopSample.cpp
 * @brief Loop, Stufe 11a: Samples — der Ordner `samples` im Benutzerordner,
 *        die gemerkten Daten, das Sample als Schicht eines Instruments
 *        (docs/audio/Loop_Konzept.md §4h; Entscheide S1 a und S2 a, Patrik S115)
 *
 * Ohne Ton, ohne Fenster: die Aufnahme ist ein gerechneter Sinus, die Engine
 * aus Pappe gibt ihn beim Dekodieren heraus. Eigene Samples liegen in einem
 * Wegwerf-Ordner (`setzeEigenenSampleOrdnerFuerTests`).
 */

#include <doctest.h>

#include "FakeTone.hpp"
#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Sample.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;
constexpr double kPi = 3.14159265358979323846;

/// Eigene Samples in einem Wegwerf-Ordner; nach dem Fall ist nichts gemerkt.
struct SampleOrdner
{
    QTemporaryDir tmp;
    QString ordner;

    SampleOrdner()
    {
        REQUIRE(tmp.isValid());
        ordner = QDir(tmp.path()).filePath(QStringLiteral("samples"));
        setOwnSampleFolderForTests(ordner);
        forgetSampleData();
    }
    ~SampleOrdner()
    {
        setOwnSampleFolderForTests(QString());
        forgetSampleData();
    }
    /// Eine Datei mit diesem Inhalt; ihr Pfad.
    [[nodiscard]] QString datei(const QString& rel, const QByteArray& inhalt) const
    {
        const QString pfad = QDir(tmp.path()).filePath(rel);
        REQUIRE(QDir().mkpath(QFileInfo(pfad).absolutePath()));
        QFile f(pfad);
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write(inhalt);
        return pfad;
    }
};

/// Ein Sinus als Aufnahme: `hz`, `sekunden` lang, in `rate`; rechts halb so laut.
std::vector<float> sinus(double hz, double sekunden, int rate)
{
    const auto frames = static_cast<std::size_t>(sekunden * rate);
    std::vector<float> daten(2 * frames);
    for (std::size_t t = 0; t < frames; ++t)
    {
        const auto wert = static_cast<float>(std::sin(2.0 * kPi * hz * static_cast<double>(t) / rate));
        daten[2 * t] = wert;
        daten[2 * t + 1] = 0.5f * wert;
    }
    return daten;
}

/// Ein Instrument mit einer Sample-Schicht: voll gehalten, kurzer Ausklang.
Instrument sampleInstrument(const QString& sample, int grundton = 69)
{
    Instrument instrument;
    instrument.title = QStringLiteral("Probe");
    Layer& s = instrument.layers[0];
    s.oscillation = Oscillation::Sample;
    s.sample = sample;
    s.rootNote = grundton;
    s.attackMs = 0.0;
    s.hold = 1.0;
    s.releaseMs = 20.0;
    return instrument;
}

float spitze(const Sound& klang, std::int64_t von, std::int64_t bis, std::size_t seite = 0)
{
    float groesster = 0.0f;
    for (std::int64_t t = von; t < bis && t < klang.frames(); ++t)
        groesster = std::max(groesster, std::abs(klang.data[static_cast<std::size_t>(2 * t) + seite]));
    return groesster;
}

/// Die Periode in Abtastwerten: die Verschiebung mit der groessten Uebereinstimmung.
int periode(const Sound& klang, int ab, int laenge, int von, int bis)
{
    int beste = von;
    double bestWert = -1e30;
    for (int lag = von; lag <= bis; ++lag)
    {
        double summe = 0.0;
        for (int i = 0; i < laenge; ++i)
            summe += static_cast<double>(klang.data[static_cast<std::size_t>(2 * (ab + i))]) *
                     klang.data[static_cast<std::size_t>(2 * (ab + i + lag))];
        if (summe > bestWert)
        {
            bestWert = summe;
            beste = lag;
        }
    }
    return beste;
}

/// Die Engine aus Pappe dekodiert: sie gibt einen Sinus heraus und merkt, wonach gefragt wurde.
class DekodierEngine : public papp::PappMischEngine
{
public:
    QStringList gefragt;
    [[nodiscard]] std::vector<float> decodeStereo(const QString& filePath, int sampleRate, double) override
    {
        gefragt << filePath;
        return QFileInfo::exists(filePath) ? sinus(440.0, 1.0, sampleRate) : std::vector<float>{};
    }
};

}  // namespace

TEST_SUITE("Loop Sample")
{
    TEST_CASE("Loop Sample: der Ordner samples — nennen, auflisten, dazukopieren, loeschen")
    {
        const SampleOrdner u;

        // --- ohne Ordner: leer, kein Fehler
        CHECK(ownSamples().isEmpty());
        CHECK(sampleFile(QStringLiteral("user:table_knock")).isEmpty());
        CHECK(sampleFile(QString()).isEmpty());
        CHECK(isOwnSample(QStringLiteral("user:table_knock")));
        CHECK_FALSE(isOwnSample(QStringLiteral("C:/x/knock.wav")));

        // --- dazukopieren: der Name aus dem Dateinamen, die Endung bleibt
        const QString quelle = u.datei(QStringLiteral("quelle/Table Knock.wav"), "AAAA");
        const std::uint64_t vorher = instrumentRevision();
        CHECK(addToOwn(quelle) == QStringLiteral("user:table_knock"));
        CHECK(QFileInfo::exists(QDir(u.ordner).filePath(QStringLiteral("table_knock.wav"))));
        CHECK(instrumentRevision() > vorher);  // wer Toene gerechnet hat, rechnet neu
        CHECK(sampleFile(QStringLiteral("user:table_knock")) == QDir(u.ordner).filePath(QStringLiteral("table_knock.wav")));
        CHECK(sampleTitle(QStringLiteral("user:table_knock")) == QStringLiteral("table_knock"));
        CHECK(sampleTitle(quelle) == QStringLiteral("Table Knock.wav"));
        CHECK(sampleFile(quelle) == quelle);  // eine Datei an freiem Ort steht beim Pfad

        // dieselbe Datei noch einmal: dieselbe Nennung, keine zweite Kopie
        CHECK(addToOwn(quelle) == QStringLiteral("user:table_knock"));
        CHECK(QDir(u.ordner).entryList(QDir::Files).size() == 1);
        // aus dem Ordner selbst gewaehlt: sie ist es schon
        CHECK(addToOwn(QDir(u.ordner).filePath(QStringLiteral("table_knock.wav"))) == QStringLiteral("user:table_knock"));
        CHECK(QDir(u.ordner).entryList(QDir::Files).size() == 1);
        // derselbe Name, anderer Inhalt: eine Zahl dahinter
        const QString andere = u.datei(QStringLiteral("woanders/table knock.wav"), "BBBBBB");
        CHECK(addToOwn(andere) == QStringLiteral("user:table_knock_2"));
        CHECK(addToOwn(andere) == QStringLiteral("user:table_knock_2"));
        // eine andere Endung bleibt, der Name ist ohne sie eindeutig
        const QString mp3 = u.datei(QStringLiteral("quelle/Table Knock.MP3"), "CCC");
        CHECK(addToOwn(mp3) == QStringLiteral("user:table_knock_3"));
        CHECK(QFileInfo::exists(QDir(u.ordner).filePath(QStringLiteral("table_knock_3.mp3"))));
        // was kein Sample ist, was fehlt, woraus kein Name wird
        CHECK(addToOwn(u.datei(QStringLiteral("quelle/notiz.txt"), "x")).isEmpty());
        CHECK(addToOwn(QDir(u.tmp.path()).filePath(QStringLiteral("fehlt.wav"))).isEmpty());
        CHECK(addToOwn(u.datei(QStringLiteral("quelle/###.wav"), "x")).isEmpty());

        // --- die Liste: nach Namen; was keine Schicht nennen kann, fehlt
        (void)u.datei(QStringLiteral("samples/Von Hand.wav"), "x");
        (void)u.datei(QStringLiteral("samples/liesmich.txt"), "x");
        CHECK(ownSamples() == QStringList{QStringLiteral("user:table_knock"), QStringLiteral("user:table_knock_2"),
                                             QStringLiteral("user:table_knock_3")});
        // eine Schicht kann nichts ausserhalb des Ordners nennen
        CHECK(sampleFile(QStringLiteral("user:../quelle/Table Knock")).isEmpty());
        CHECK(sampleFile(QStringLiteral("user:")).isEmpty());

        // --- loeschen
        REQUIRE(deleteOwnSample(QStringLiteral("table_knock_2")));
        CHECK_FALSE(deleteOwnSample(QStringLiteral("table_knock_2")));
        CHECK(ownSamples().size() == 2);
    }

    TEST_CASE("Loop Sample: die gemerkten Daten — geteilt je Datei, vergessen, wenn sie eine andere wird")
    {
        const SampleOrdner u;
        const QString pfad = u.datei(QStringLiteral("samples/ton.wav"), "AAAA");

        CHECK(sampleData(QStringLiteral("user:ton")) == nullptr);
        rememberSampleData(QStringLiteral("user:ton"), 48000, sinus(440.0, 0.1, 48000));
        const auto daten = sampleData(QStringLiteral("user:ton"));
        REQUIRE(daten != nullptr);
        CHECK(daten->rate == 48000);
        CHECK(daten->sound.frames() == 4800);
        CHECK(sampleData(pfad) == daten);  // dieselbe Datei beim Pfad genannt: dieselben Daten

        // Leeres wird nicht gemerkt
        rememberSampleData(QStringLiteral("frei:leer"), 48000, {});
        CHECK(sampleData(QStringLiteral("frei:leer")) == nullptr);
        rememberSampleData(QStringLiteral("frei:ohne_rate"), 0, sinus(440.0, 0.1, 48000));
        CHECK(sampleData(QStringLiteral("frei:ohne_rate")) == nullptr);

        // die Datei wird eine andere: was gemerkt war, gilt nicht mehr
        (void)u.datei(QStringLiteral("samples/ton.wav"), "BBBBBBBB");
        CHECK(sampleData(QStringLiteral("user:ton")) == nullptr);
        CHECK(daten->sound.frames() == 4800);  // wer sie noch haelt, behaelt sie

        // ohne Datei gemerkt (ein Test, eine Aufnahme vor dem Speichern)
        rememberSampleData(QStringLiteral("frei:probe"), 44100, sinus(440.0, 0.1, 44100));
        REQUIRE(sampleData(QStringLiteral("frei:probe")) != nullptr);
        forgetSampleData(QStringLiteral("frei:probe"));
        CHECK(sampleData(QStringLiteral("frei:probe")) == nullptr);
    }

    TEST_CASE("Loop Sample als Schicht: die Tonhoehe aus dem Abstand zum Grundton, Sample start, Sustain loop")
    {
        const SampleOrdner u;
        // die Aufnahme: A4 (440 Hz), eine Sekunde, in 48000 — gerechnet wird in 44100
        const QString nennung = QStringLiteral("frei:a4");
        rememberSampleData(nennung, 48000, sinus(440.0, 1.0, 48000));
        const Instrument instrument = sampleInstrument(nennung);

        // --- am Grundton: 440 Hz, rund 100 Abtastwerte je Schwingung; die Seiten bleiben verschieden
        const Sound a4 = renderTone(instrument, 69, 500.0, kRate);
        REQUIRE(a4.frames() == 22050 + 882);  // die Note und 20 ms Ausklang
        const int p = periode(a4, 4000, 4000, 80, 125);
        CHECK(p >= 99);
        CHECK(p <= 102);
        CHECK(spitze(a4, 2000, 20000) == doctest::Approx(1.0f).epsilon(0.02));         // so laut wie die Aufnahme (seit Stufe 11c; davor halb)
        CHECK(spitze(a4, 2000, 20000, 1) == doctest::Approx(0.5f).epsilon(0.02));      // rechts halb so laut
        CHECK(std::abs(a4.data[a4.data.size() - 2]) < 0.002f);                       // endet bei null

        // --- eine Oktave hoeher: halbe Periode, und die Aufnahme ist nach einer halben Sekunde zu Ende
        const Sound a5 = renderTone(instrument, 81, 1000.0, kRate);
        const int pHoch = periode(a5, 4000, 4000, 40, 62);
        CHECK(pHoch >= 49);
        CHECK(pHoch <= 51);
        CHECK(spitze(a5, 2000, 20000) > 0.4f);
        CHECK(spitze(a5, 23000, 44100) == 0.0f);
        // eine Oktave tiefer: doppelte Periode
        const int pTief = periode(renderTone(instrument, 57, 500.0, kRate), 4000, 6000, 160, 250);
        CHECK(pTief >= 198);
        CHECK(pTief <= 203);

        // --- Fine tune: die Aufnahme liegt ueber dem Grundton — G#4 und +100 ct ist wieder A4
        Instrument verstimmt = sampleInstrument(nennung, 68);
        verstimmt.layers[0].fineCent = 100.0;
        const Sound gleich = renderTone(verstimmt, 69, 500.0, kRate);
        REQUIRE(gleich.data.size() == a4.data.size());
        double abweichung = 0.0;
        for (std::size_t i = 0; i < a4.data.size(); ++i)
            abweichung = std::max(abweichung, static_cast<double>(std::abs(gleich.data[i] - a4.data[i])));
        CHECK(abweichung < 1e-4);
        // Transpose der Schicht gilt wie bei jeder anderen
        Instrument versetzt = instrument;
        versetzt.layers[0].offsetSemitones = 12;
        CHECK(renderTone(versetzt, 69, 1000.0, kRate).data == a5.data);

        // --- laenger als die Aufnahme: danach ist es still, der Klang bleibt so lang wie die Note
        const Sound lang = renderTone(instrument, 69, 2000.0, kRate);
        CHECK(lang.frames() == 88200 + 882);
        CHECK(spitze(lang, 40000, 44000) > 0.4f);
        CHECK(spitze(lang, 44200, lang.frames()) == 0.0f);

        // --- Sample start: ab der Mitte bleibt eine halbe Sekunde
        Instrument spaeter = instrument;
        spaeter.layers[0].sampleStartMs = 500.0;
        const Sound halb = renderTone(spaeter, 69, 2000.0, kRate);
        CHECK(spitze(halb, 2000, 21000) > 0.4f);
        CHECK(spitze(halb, 22200, halb.frames()) == 0.0f);

        // --- Sustain loop: solange die Note dauert, wiederholt sich das Stueck; danach laeuft es aus
        Instrument gehalten = instrument;
        gehalten.layers[0].loop = true;
        gehalten.layers[0].loopFromMs = 200.0;
        gehalten.layers[0].loopToMs = 700.0;
        const Sound schleife = renderTone(gehalten, 69, 2000.0, kRate);
        CHECK(spitze(schleife, 44200, 88000) > 0.4f);  // wo es ohne Schleife still war
        CHECK(spitze(schleife, 44200, 88000) < 1.02f);  // an der Naht wird nichts lauter
        const int pSchleife = periode(schleife, 60000, 4000, 80, 125);
        CHECK(pSchleife >= 99);
        CHECK(pSchleife <= 102);
        CHECK(std::abs(schleife.data[schleife.data.size() - 2]) < 0.002f);
        // bis nicht groesser als von: keine Schleife
        gehalten.layers[0].loopToMs = 100.0;
        CHECK(renderTone(gehalten, 69, 2000.0, kRate).data == lang.data);
        // der Haken aus: die Zahlen zaehlen nicht
        gehalten.layers[0].loopToMs = 700.0;
        gehalten.layers[0].loop = false;
        CHECK(renderTone(gehalten, 69, 2000.0, kRate).data == lang.data);

        // --- derselbe Aufruf ergibt dieselben Werte
        CHECK(renderTone(instrument, 69, 500.0, kRate).data == a4.data);

        // --- Filter und Drive gelten: ein enger Filter macht leiser, Drive formt um
        Instrument dumpf = instrument;
        dumpf.layers[0].holeFilter().partial = 0.25;  // Grenze bei einem Viertel des Tons
        CHECK(spitze(renderTone(dumpf, 69, 500.0, kRate), 4000, 20000) < 0.2f);
        Instrument hart = instrument;
        hart.layers[0].holeDrive().value = 1.0;
        const Sound verzerrt = renderTone(hart, 69, 500.0, kRate);
        CHECK(verzerrt.data != a4.data);
        CHECK(spitze(verzerrt, 2000, 20000) <= 1.001f);

        // --- nichts gemerkt oder nichts genannt: die Schicht schweigt, der Ton ist so lang wie sonst
        const Sound stumm = renderTone(sampleInstrument(QStringLiteral("frei:fehlt")), 69, 500.0, kRate);
        CHECK(stumm.frames() == a4.frames());
        CHECK(spitze(stumm, 0, stumm.frames()) == 0.0f);
        CHECK(spitze(renderTone(sampleInstrument(QString()), 69, 500.0, kRate), 0, 30000) == 0.0f);

        // --- gemischt mit einer gerechneten Schicht: die Summe
        Instrument gemischt = instrument;
        Layer sinusSchicht;
        sinusSchicht.hold = 1.0;
        sinusSchicht.attackMs = 0.0;
        sinusSchicht.releaseMs = 20.0;
        gemischt.layers.push_back(sinusSchicht);
        Instrument nurSinus = gemischt;
        nurSinus.layers.erase(nurSinus.layers.begin());
        const Sound summe = renderTone(gemischt, 69, 500.0, kRate);
        const Sound zweite = renderTone(nurSinus, 69, 500.0, kRate);
        REQUIRE(summe.data.size() == a4.data.size());
        REQUIRE(zweite.data.size() == a4.data.size());
        bool stimmt = true;
        for (std::size_t i = 0; i < summe.data.size(); ++i)
            if (summe.data[i] != a4.data[i] + zweite.data[i]) stimmt = false;
        CHECK(stimmt);
    }

    TEST_CASE("Loop Sample in der Datei: Fassung 4 — nur die Sample-Schicht traegt die Felder, Fassung 3 liest weiter")
    {
        Instrument instrument = sampleInstrument(QStringLiteral("user:cello_a3"), 57);
        Layer& s = instrument.layers[0];
        s.name = QStringLiteral("Cello");
        s.fineCent = 12.0;
        s.sampleStartMs = 20.0;
        s.loop = true;
        s.loopFromMs = 1100.0;
        s.loopToMs = 1850.0;
        instrument.layers.push_back(Layer{});  // dazu ein Sinus

        const QJsonObject json = alsJson(instrument);
        CHECK(kInstrumentFormatVersion >= 4);  // die Felder gibt es seit Fassung 4; geschrieben wird die juengste
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);
        const QJsonArray schichten = json.value(QStringLiteral("layers")).toArray();
        REQUIRE(schichten.size() == 2);
        const QJsonObject erste = schichten.at(0).toObject();
        CHECK(erste.value(QStringLiteral("waveform")).toString() == QStringLiteral("sample"));
        CHECK(erste.value(QStringLiteral("sample")).toString() == QStringLiteral("user:cello_a3"));
        CHECK(erste.value(QStringLiteral("rootNote")).toInt() == 57);
        CHECK(erste.value(QStringLiteral("fineTune")).toDouble() == doctest::Approx(12.0));
        CHECK(erste.value(QStringLiteral("sampleStart")).toDouble() == doctest::Approx(20.0));
        CHECK(erste.value(QStringLiteral("sustainLoop")).toBool());
        CHECK(erste.value(QStringLiteral("loopFrom")).toDouble() == doctest::Approx(1100.0));
        CHECK(erste.value(QStringLiteral("loopTo")).toDouble() == doctest::Approx(1850.0));
        const QJsonObject zweite = schichten.at(1).toObject();
        CHECK_FALSE(zweite.contains(QStringLiteral("sample")));
        CHECK_FALSE(zweite.contains(QStringLiteral("rootNote")));

        Instrument gelesen;
        REQUIRE(fromJson(json, gelesen));
        CHECK(gelesen == instrument);

        // --- Werte in ihren Grenzen
        QJsonObject wild = json;
        QJsonObject schicht = erste;
        schicht[QStringLiteral("rootNote")] = 300;
        schicht[QStringLiteral("fineTune")] = -500.0;
        schicht[QStringLiteral("sampleStart")] = -3.0;
        wild[QStringLiteral("layers")] = QJsonArray{schicht};
        REQUIRE(fromJson(wild, gelesen));
        CHECK(gelesen.layers[0].rootNote == 127);
        CHECK(gelesen.layers[0].fineCent == doctest::Approx(-100.0));
        CHECK(gelesen.layers[0].sampleStartMs == 0.0);

        // --- eine Datei der Fassung 3 kennt die Felder nicht: Grundeinstellung
        QJsonObject alt = json;
        alt[QStringLiteral("version")] = 3;
        alt[QStringLiteral("layers")] = QJsonArray{zweite};
        REQUIRE(fromJson(alt, gelesen));
        CHECK(gelesen.layers[0] == Layer{});
        CHECK(gelesen.layers[0].sample.isEmpty());
        CHECK(gelesen.layers[0].rootNote == 60);

        // --- eine Fassung von morgen bleibt ungelesen
        QJsonObject morgen = json;
        morgen[QStringLiteral("version")] = kInstrumentFormatVersion + 1;
        bool zuNeu = false;
        CHECK_FALSE(fromJson(morgen, gelesen, &zuNeu));
        CHECK(zuNeu);
    }

    TEST_CASE("Loop Sample: ladeKlaenge dekodiert die Aufnahme einmal — fehlt sie, steht es im Bericht")
    {
        const SampleOrdner u;
        DekodierEngine engine;

        // ein eigenes Sample und ein Instrument an freiem Ort, das es nennt
        (void)u.datei(QStringLiteral("samples/ton.wav"), "AAAA");
        const QString pfad = QDir(u.tmp.path()).filePath(QStringLiteral("probe.lvinst"));
        REQUIRE(saveInstrument(sampleInstrument(QStringLiteral("user:ton")), pfad));

        QStringList bericht;
        const Sounds klaenge =
            loadSounds({toneSound(pfad, 69, 250), toneSound(pfad, 71, 250)}, engine, kRate, &bericht);
        REQUIRE(klaenge.size() == 2);
        CHECK(bericht.isEmpty());
        CHECK(engine.gefragt == QStringList{QDir(u.ordner).filePath(QStringLiteral("ton.wav"))});  // einmal, nicht je Ton
        REQUIRE(klaenge[0] != nullptr);
        REQUIRE(klaenge[1] != nullptr);
        CHECK(spitze(*klaenge[0], 1000, 10000) > 0.4f);
        CHECK(spitze(*klaenge[1], 1000, 10000) > 0.4f);
        const int p = periode(*klaenge[0], 2000, 4000, 80, 125);
        CHECK(p >= 99);
        CHECK(p <= 102);
        REQUIRE(sampleData(QStringLiteral("user:ton")) != nullptr);
        CHECK(sampleData(QStringLiteral("user:ton"))->rate == kSampleRate);

        // noch einmal laden: die Daten sind gemerkt
        (void)loadSounds({toneSound(pfad, 69, 250)}, engine, kRate, &bericht);
        CHECK(engine.gefragt.size() == 1);

        // --- die Aufnahme fehlt, oder die Schicht nennt keine: der Ton ist still, der Bericht sagt es einmal
        const QString fehlt = QDir(u.tmp.path()).filePath(QStringLiteral("fehlt.wav"));
        const QString pfadFehlt = QDir(u.tmp.path()).filePath(QStringLiteral("ohne.lvinst"));
        Instrument ohne = sampleInstrument(fehlt);
        ohne.layers.push_back(sampleInstrument(QString()).layers[0]);
        ohne.layers.push_back(sampleInstrument(QStringLiteral("user:gibt_es_nicht")).layers[0]);
        ohne.layers.push_back(sampleInstrument(QStringLiteral("user:ton")).layers[0]);
        ohne.layers[3].an = false;  // eine stumme Schicht wird nicht geladen
        REQUIRE(saveInstrument(ohne, pfadFehlt));
        const Sounds stumm =
            loadSounds({toneSound(pfadFehlt, 69, 250), toneSound(pfadFehlt, 71, 250)}, engine, kRate, &bericht);
        REQUIRE(stumm[0] != nullptr);
        CHECK(stumm[0]->frames() > 0);
        CHECK(spitze(*stumm[0], 0, stumm[0]->frames()) == 0.0f);
        CHECK(bericht == QStringList{QStringLiteral("Sample not loaded: ") + QDir::toNativeSeparators(fehlt),
                                     QStringLiteral("Sample not loaded: (none)"),
                                     QStringLiteral("Sample not loaded: user:gibt_es_nicht")});
    }

    // Stufe 11d (Entscheid N2 a, Patrik S116): Pitch sweep gilt auch fuer eine Sample-Schicht
    TEST_CASE("Loop Sample 11d: Pitch sweep — die Aufnahme laeuft am Anfang schneller und ist frueher zu Ende")
    {
        const SampleOrdner u;
        // die Aufnahme: A4 (440 Hz), eine Sekunde
        const QString nennung = QStringLiteral("frei:a4_sweep");
        rememberSampleData(nennung, 48000, sinus(440.0, 1.0, 48000));
        Instrument instrument = sampleInstrument(nennung);
        const Sound gerade = renderTone(instrument, 69, 1500.0, kRate);
        CHECK(spitze(gerade, 42000, 44000) > 0.9f);  // bis kurz vor einer Sekunde klingt sie

        // eine Oktave darueber beginnen, nach 300 ms angekommen
        instrument.layers[0].pitchStartHt = 12.0;
        instrument.layers[0].pitchTimeMs = 300.0;
        const Sound faellt = renderTone(instrument, 69, 1500.0, kRate);
        REQUIRE(faellt.frames() == gerade.frames());
        // am Anfang fast 880 Hz: rund 50 Abtastwerte je Schwingung statt 100
        const int pAnfang = periode(faellt, 0, 300, 40, 75);
        CHECK(pAnfang >= 49);
        CHECK(pAnfang <= 57);
        // nach 600 ms auf dem Ton
        const int pSpaeter = periode(faellt, 26460, 4000, 80, 125);
        CHECK(pSpaeter >= 99);
        CHECK(pSpaeter <= 102);
        // der schnellere Anfang hat rund 100 ms der Aufnahme mehr verbraucht: sie endet bei rund 900 ms
        CHECK(spitze(faellt, 38000, 39000) > 0.9f);
        CHECK(spitze(faellt, 40500, 44100) == 0.0f);

        // darunter beginnen: sie steigt, und laeuft am Anfang langsamer
        instrument.layers[0].pitchStartHt = -12.0;
        const Sound steigt = renderTone(instrument, 69, 1500.0, kRate);
        const int pTief = periode(steigt, 0, 600, 150, 230);
        CHECK(pTief >= 170);  // fast 440 / 2 Hz: bis zu 200 Abtastwerte je Schwingung
        CHECK(spitze(steigt, 44100, 45500) > 0.9f);  // nach einer Sekunde klingt sie noch

        // 0 st: die Zeit zaehlt nicht — Abtastwert fuer Abtastwert wie ohne
        instrument.layers[0].pitchStartHt = 0.0;
        CHECK(renderTone(instrument, 69, 1500.0, kRate).data == gerade.data);

        // --- Stufe 11e: auch die Aufnahme geht durch Hochpass und Bandpass, je Seite ein Filter
        instrument.layers[0].holeFilter().partial = 8.0;  // 3520 Hz, die Aufnahme liegt bei 440 Hz
        instrument.layers[0].holeFilter().art = FilterArt::HighPass;
        const Sound duenn = renderTone(instrument, 69, 1500.0, kRate);
        CHECK(spitze(duenn, 8820, 30000) < 0.03f);
        CHECK(spitze(duenn, 8820, 30000, 1) < 0.015f);  // rechts halb so laut, wie die Aufnahme
        CHECK(spitze(duenn, 8820, 30000, 1) > 0.0f);
        instrument.layers[0].holeFilter().art = FilterArt::Bandpass;
        instrument.layers[0].holeFilter().partial = 1.0;
        CHECK(spitze(renderTone(instrument, 69, 1500.0, kRate), 8820, 30000) == doctest::Approx(1.0f).epsilon(0.03));
    }

    // S123, Entscheide Patrik 1 a und 2 a: mitgelieferte Samples unter asset/loop/samples, im Loop `lib:<name>`.
    // Liest das Repo vom Arbeitsordner aus (die Test-Exe aus dem Projekt-Root starten).
    TEST_CASE("Loop Sample S123: die mitgelieferten Samples — lib:, die Liste, die Nennung in CREDITS.md, im Loop beim Namen")
    {
        // --- die Nennung
        CHECK(isLibrarySound(QStringLiteral("lib:harp")));
        CHECK_FALSE(isLibrarySound(QStringLiteral("kit:kick")));
        CHECK(isBundledSound(QStringLiteral("lib:harp")));
        CHECK(isBundledSound(QStringLiteral("kit:kick")));
        CHECK_FALSE(isBundledSound(QStringLiteral("user:harp")));
        CHECK(sampleTitle(QStringLiteral("lib:thumb_piano")) == QStringLiteral("thumb_piano"));
        CHECK(soundFile(QStringLiteral("lib:Harp")).isEmpty());   // nur a–z, 0–9, _
        CHECK(soundFile(QStringLiteral("lib:../kit/kick")).isEmpty());
        CHECK(soundFile(QStringLiteral("lib:")).isEmpty());

        // --- die Liste: was im Ordner liegt, jede Datei da und in CREDITS.md genannt
        REQUIRE_FALSE(libraryFolder().isEmpty());
        const QStringList alle = librarySounds();
        // wer ein Sample dazulegt, traegt es in asset/loop/samples/make_samples.py ein und stellt die Zahl nach
        // 38 aus OLPC (S123), 37 aus DrumGizmo (S124, make_drumgizmo.py), S128 (C1 a) zwei Cowbells aus OLPC
        // und die Clave aus Wikimedia Commons (CC0)
        CHECK(alle.size() == 78);
        CHECK(std::is_sorted(alle.begin(), alle.end()));
        QFile credits(QDir(libraryFolder()).filePath(QStringLiteral("CREDITS.md")));
        REQUIRE(credits.open(QIODevice::ReadOnly));
        const QString nennungen = QString::fromUtf8(credits.readAll());
        CHECK(nennungen.contains(QStringLiteral("Creative Commons Attribution 3.0")));
        CHECK(nennungen.contains(QStringLiteral("Creative Commons Attribution 4.0 International")));  // DrumGizmo
        CHECK(nennungen.contains(QStringLiteral("CC0 1.0")));  // die Clave
        for (const QString& klang : alle)
        {
            CAPTURE(klang.toStdString());
            CHECK(klang.startsWith(QStringLiteral("lib:")));
            CHECK(QFileInfo::exists(soundFile(klang)));
            CHECK(sampleFile(klang) == soundFile(klang));
            CHECK(nennungen.contains(QStringLiteral("`") + klang.mid(4) + QStringLiteral(".wav`")));
        }
        CHECK(alle.contains(QStringLiteral("lib:voice_female_aah")));
        CHECK(alle.contains(QStringLiteral("lib:clap_707")));
        CHECK(alle.contains(QStringLiteral("lib:cowbell")));
        CHECK(alle.contains(QStringLiteral("lib:cowbell_tip")));
        CHECK(alle.contains(QStringLiteral("lib:clave")));

        // --- im Loop: eine Drum-Spur nennt das Sample beim Namen, nie als Pfad
        QJsonArray zeile;
        for (int i = 0; i < 64; ++i) zeile.append(i % 4 == 0 ? 1.0 : 0.0);
        QJsonObject spur{{QStringLiteral("name"), QStringLiteral("Snap")}, {QStringLiteral("sound"), QStringLiteral("lib:snap")},
                         {QStringLiteral("volume"), 1.0}, {QStringLiteral("pan"), 0.0}, {QStringLiteral("mute"), false}};
        QJsonObject muster{{QStringLiteral("name"), QStringLiteral("Beat")}, {QStringLiteral("kind"), QStringLiteral("drumkit")},
                           {QStringLiteral("bars"), 4}, {QStringLiteral("tracks"), QJsonArray{spur}},
                           {QStringLiteral("rows"), QJsonArray{zeile}}};
        QJsonObject datei{{QStringLiteral("format"), QStringLiteral("lumiviz-loop")}, {QStringLiteral("version"), 5},
                          {QStringLiteral("bpm"), 120.0}, {QStringLiteral("beatsPerBar"), 4}, {QStringLiteral("stepsPerBeat"), 4},
                          {QStringLiteral("patterns"), QJsonArray{muster}}, {QStringLiteral("channels"), QJsonArray{}}};
        const QString basis = QDir(libraryFolder()).filePath(QStringLiteral(".."));  // auch unter dem Ordner des Loops kein Pfad
        Loop loop;
        QStringList bericht;
        REQUIRE(fromJson(datei, loop, basis, &bericht));
        CHECK(bericht.isEmpty());
        REQUIRE(loop.pattern.size() == 1);
        CHECK(loop.pattern[0].lanes[0].sound == QStringLiteral("lib:snap"));
        CHECK(alsJson(loop, basis).value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("tracks"))
                  .toArray().at(0).toObject().value(QStringLiteral("sound")).toString() == QStringLiteral("lib:snap"));
        // ein mitgeliefertes Sample, das es nicht gibt, steht im Bericht
        spur[QStringLiteral("sound")] = QStringLiteral("lib:gibt_es_nicht");
        muster[QStringLiteral("tracks")] = QJsonArray{spur};
        datei[QStringLiteral("patterns")] = QJsonArray{muster};
        REQUIRE(fromJson(datei, loop, basis, &bericht));
        CHECK(bericht == QStringList{QStringLiteral("Sample not found: lib:gibt_es_nicht")});
    }
}
