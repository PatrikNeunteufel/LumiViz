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
struct SampleFolder
{
    QTemporaryDir tmp;
    QString folder;

    SampleFolder()
    {
        REQUIRE(tmp.isValid());
        folder = QDir(tmp.path()).filePath(QStringLiteral("samples"));
        setOwnSampleFolderForTests(folder);
        forgetSampleData();
    }
    ~SampleFolder()
    {
        setOwnSampleFolderForTests(QString());
        forgetSampleData();
    }
    /// Eine Datei mit diesem Inhalt; ihr Pfad.
    [[nodiscard]] QString file(const QString& rel, const QByteArray& content) const
    {
        const QString filePath = QDir(tmp.path()).filePath(rel);
        REQUIRE(QDir().mkpath(QFileInfo(filePath).absolutePath()));
        QFile f(filePath);
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write(content);
        return filePath;
    }
};

/// Ein Sinus als Aufnahme: `hz`, `sekunden` lang, in `rate`; rechts halb so laut.
std::vector<float> sinus(double hz, double seconds, int rate)
{
    const auto frames = static_cast<std::size_t>(seconds * rate);
    std::vector<float> data(2 * frames);
    for (std::size_t t = 0; t < frames; ++t)
    {
        const auto value = static_cast<float>(std::sin(2.0 * kPi * hz * static_cast<double>(t) / rate));
        data[2 * t] = value;
        data[2 * t + 1] = 0.5f * value;
    }
    return data;
}

/// Ein Instrument mit einer Sample-Schicht: voll gehalten, kurzer Ausklang.
Instrument sampleInstrument(const QString& sample, int rootNote = 69)
{
    Instrument instrument;
    instrument.title = QStringLiteral("Probe");
    Layer& s = instrument.layers[0];
    s.oscillation = Oscillation::Sample;
    s.sample = sample;
    s.rootNote = rootNote;
    s.attackMs = 0.0;
    s.hold = 1.0;
    s.releaseMs = 20.0;
    return instrument;
}

float peak(const Sound& sound, std::int64_t from, std::int64_t to, std::size_t side = 0)
{
    float largest = 0.0f;
    for (std::int64_t t = from; t < to && t < sound.frames(); ++t)
        largest = std::max(largest, std::abs(sound.data[static_cast<std::size_t>(2 * t) + side]));
    return largest;
}

/// Die Periode in Abtastwerten: die Verschiebung mit der groessten Uebereinstimmung.
int period(const Sound& sound, int ab, int length, int from, int to)
{
    int best = from;
    double bestValue = -1e30;
    for (int lag = from; lag <= to; ++lag)
    {
        double sum = 0.0;
        for (int i = 0; i < length; ++i)
            sum += static_cast<double>(sound.data[static_cast<std::size_t>(2 * (ab + i))]) *
                     sound.data[static_cast<std::size_t>(2 * (ab + i + lag))];
        if (sum > bestValue)
        {
            bestValue = sum;
            best = lag;
        }
    }
    return best;
}

/// Die Engine aus Pappe dekodiert: sie gibt einen Sinus heraus und merkt, wonach gefragt wurde.
class DecodeEngine : public fake::FakeMixEngine
{
public:
    QStringList asked;
    [[nodiscard]] std::vector<float> decodeStereo(const QString& filePath, int sampleRate, double) override
    {
        asked << filePath;
        return QFileInfo::exists(filePath) ? sinus(440.0, 1.0, sampleRate) : std::vector<float>{};
    }
};

}  // namespace

TEST_SUITE("Loop Sample")
{
    TEST_CASE("Loop sample: the folder samples — name; list; copy in; delete")
    {
        const SampleFolder u;

        // --- ohne Ordner: leer, kein Fehler
        CHECK(ownSamples().isEmpty());
        CHECK(sampleFile(QStringLiteral("user:table_knock")).isEmpty());
        CHECK(sampleFile(QString()).isEmpty());
        CHECK(isOwnSample(QStringLiteral("user:table_knock")));
        CHECK_FALSE(isOwnSample(QStringLiteral("C:/x/knock.wav")));

        // --- dazukopieren: der Name aus dem Dateinamen, die Endung bleibt
        const QString source = u.file(QStringLiteral("quelle/Table Knock.wav"), "AAAA");
        const std::uint64_t previous = instrumentRevision();
        CHECK(addToOwn(source) == QStringLiteral("user:table_knock"));
        CHECK(QFileInfo::exists(QDir(u.folder).filePath(QStringLiteral("table_knock.wav"))));
        CHECK(instrumentRevision() > previous);  // wer Toene gerechnet hat, rechnet neu
        CHECK(sampleFile(QStringLiteral("user:table_knock")) == QDir(u.folder).filePath(QStringLiteral("table_knock.wav")));
        CHECK(sampleTitle(QStringLiteral("user:table_knock")) == QStringLiteral("table_knock"));
        CHECK(sampleTitle(source) == QStringLiteral("Table Knock.wav"));
        CHECK(sampleFile(source) == source);  // eine Datei an freiem Ort steht beim Pfad

        // dieselbe Datei noch einmal: dieselbe Nennung, keine zweite Kopie
        CHECK(addToOwn(source) == QStringLiteral("user:table_knock"));
        CHECK(QDir(u.folder).entryList(QDir::Files).size() == 1);
        // aus dem Ordner selbst gewaehlt: sie ist es schon
        CHECK(addToOwn(QDir(u.folder).filePath(QStringLiteral("table_knock.wav"))) == QStringLiteral("user:table_knock"));
        CHECK(QDir(u.folder).entryList(QDir::Files).size() == 1);
        // derselbe Name, anderer Inhalt: eine Zahl dahinter
        const QString other = u.file(QStringLiteral("woanders/table knock.wav"), "BBBBBB");
        CHECK(addToOwn(other) == QStringLiteral("user:table_knock_2"));
        CHECK(addToOwn(other) == QStringLiteral("user:table_knock_2"));
        // eine andere Endung bleibt, der Name ist ohne sie eindeutig
        const QString mp3 = u.file(QStringLiteral("quelle/Table Knock.MP3"), "CCC");
        CHECK(addToOwn(mp3) == QStringLiteral("user:table_knock_3"));
        CHECK(QFileInfo::exists(QDir(u.folder).filePath(QStringLiteral("table_knock_3.mp3"))));
        // was kein Sample ist, was fehlt, woraus kein Name wird
        CHECK(addToOwn(u.file(QStringLiteral("quelle/notiz.txt"), "x")).isEmpty());
        CHECK(addToOwn(QDir(u.tmp.path()).filePath(QStringLiteral("fehlt.wav"))).isEmpty());
        CHECK(addToOwn(u.file(QStringLiteral("quelle/###.wav"), "x")).isEmpty());

        // --- die Liste: nach Namen; was keine Schicht nennen kann, fehlt
        (void)u.file(QStringLiteral("samples/Von Hand.wav"), "x");
        (void)u.file(QStringLiteral("samples/liesmich.txt"), "x");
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

    TEST_CASE("Loop sample: the remembered data — shared per file; forgotten when it becomes another one")
    {
        const SampleFolder u;
        const QString filePath = u.file(QStringLiteral("samples/ton.wav"), "AAAA");

        CHECK(sampleData(QStringLiteral("user:ton")) == nullptr);
        rememberSampleData(QStringLiteral("user:ton"), 48000, sinus(440.0, 0.1, 48000));
        const auto data = sampleData(QStringLiteral("user:ton"));
        REQUIRE(data != nullptr);
        CHECK(data->rate == 48000);
        CHECK(data->sound.frames() == 4800);
        CHECK(sampleData(filePath) == data);  // dieselbe Datei beim Pfad genannt: dieselben Daten

        // Leeres wird nicht gemerkt
        rememberSampleData(QStringLiteral("frei:leer"), 48000, {});
        CHECK(sampleData(QStringLiteral("frei:leer")) == nullptr);
        rememberSampleData(QStringLiteral("frei:ohne_rate"), 0, sinus(440.0, 0.1, 48000));
        CHECK(sampleData(QStringLiteral("frei:ohne_rate")) == nullptr);

        // die Datei wird eine andere: was gemerkt war, gilt nicht mehr
        (void)u.file(QStringLiteral("samples/ton.wav"), "BBBBBBBB");
        CHECK(sampleData(QStringLiteral("user:ton")) == nullptr);
        CHECK(data->sound.frames() == 4800);  // wer sie noch haelt, behaelt sie

        // ohne Datei gemerkt (ein Test, eine Aufnahme vor dem Speichern)
        rememberSampleData(QStringLiteral("frei:probe"), 44100, sinus(440.0, 0.1, 44100));
        REQUIRE(sampleData(QStringLiteral("frei:probe")) != nullptr);
        forgetSampleData(QStringLiteral("frei:probe"));
        CHECK(sampleData(QStringLiteral("frei:probe")) == nullptr);
    }

    TEST_CASE("Loop sample as a layer: the pitch from the distance to the fundamental; Sample start; Sustain loop")
    {
        const SampleFolder u;
        // die Aufnahme: A4 (440 Hz), eine Sekunde, in 48000 — gerechnet wird in 44100
        const QString soundRef = QStringLiteral("frei:a4");
        rememberSampleData(soundRef, 48000, sinus(440.0, 1.0, 48000));
        const Instrument instrument = sampleInstrument(soundRef);

        // --- am Grundton: 440 Hz, rund 100 Abtastwerte je Schwingung; die Seiten bleiben verschieden
        const Sound a4 = renderTone(instrument, 69, 500.0, kRate);
        REQUIRE(a4.frames() == 22050 + 882);  // die Note und 20 ms Ausklang
        const int p = period(a4, 4000, 4000, 80, 125);
        CHECK(p >= 99);
        CHECK(p <= 102);
        CHECK(peak(a4, 2000, 20000) == doctest::Approx(1.0f).epsilon(0.02));         // so laut wie die Aufnahme (seit Stufe 11c; davor halb)
        CHECK(peak(a4, 2000, 20000, 1) == doctest::Approx(0.5f).epsilon(0.02));      // rechts halb so laut
        CHECK(std::abs(a4.data[a4.data.size() - 2]) < 0.002f);                       // endet bei null

        // --- eine Oktave hoeher: halbe Periode, und die Aufnahme ist nach einer halben Sekunde zu Ende
        const Sound a5 = renderTone(instrument, 81, 1000.0, kRate);
        const int pHigh = period(a5, 4000, 4000, 40, 62);
        CHECK(pHigh >= 49);
        CHECK(pHigh <= 51);
        CHECK(peak(a5, 2000, 20000) > 0.4f);
        CHECK(peak(a5, 23000, 44100) == 0.0f);
        // eine Oktave tiefer: doppelte Periode
        const int pLow = period(renderTone(instrument, 57, 500.0, kRate), 4000, 6000, 160, 250);
        CHECK(pLow >= 198);
        CHECK(pLow <= 203);

        // --- Fine tune: die Aufnahme liegt ueber dem Grundton — G#4 und +100 ct ist wieder A4
        Instrument detuned = sampleInstrument(soundRef, 68);
        detuned.layers[0].fineCent = 100.0;
        const Sound same = renderTone(detuned, 69, 500.0, kRate);
        REQUIRE(same.data.size() == a4.data.size());
        double deviation = 0.0;
        for (std::size_t i = 0; i < a4.data.size(); ++i)
            deviation = std::max(deviation, static_cast<double>(std::abs(same.data[i] - a4.data[i])));
        CHECK(deviation < 1e-4);
        // Transpose der Schicht gilt wie bei jeder anderen
        Instrument shifted = instrument;
        shifted.layers[0].offsetSemitones = 12;
        CHECK(renderTone(shifted, 69, 1000.0, kRate).data == a5.data);

        // --- laenger als die Aufnahme: danach ist es still, der Klang bleibt so lang wie die Note
        const Sound longLength = renderTone(instrument, 69, 2000.0, kRate);
        CHECK(longLength.frames() == 88200 + 882);
        CHECK(peak(longLength, 40000, 44000) > 0.4f);
        CHECK(peak(longLength, 44200, longLength.frames()) == 0.0f);

        // --- Sample start: ab der Mitte bleibt eine halbe Sekunde
        Instrument later = instrument;
        later.layers[0].sampleStartMs = 500.0;
        const Sound half = renderTone(later, 69, 2000.0, kRate);
        CHECK(peak(half, 2000, 21000) > 0.4f);
        CHECK(peak(half, 22200, half.frames()) == 0.0f);

        // --- Sustain loop: solange die Note dauert, wiederholt sich das Stueck; danach laeuft es aus
        Instrument held = instrument;
        held.layers[0].loop = true;
        held.layers[0].loopFromMs = 200.0;
        held.layers[0].loopToMs = 700.0;
        const Sound loop = renderTone(held, 69, 2000.0, kRate);
        CHECK(peak(loop, 44200, 88000) > 0.4f);  // wo es ohne Schleife still war
        CHECK(peak(loop, 44200, 88000) < 1.02f);  // an der Naht wird nichts lauter
        const int pLoop = period(loop, 60000, 4000, 80, 125);
        CHECK(pLoop >= 99);
        CHECK(pLoop <= 102);
        CHECK(std::abs(loop.data[loop.data.size() - 2]) < 0.002f);
        // bis nicht groesser als von: keine Schleife
        held.layers[0].loopToMs = 100.0;
        CHECK(renderTone(held, 69, 2000.0, kRate).data == longLength.data);
        // der Haken aus: die Zahlen zaehlen nicht
        held.layers[0].loopToMs = 700.0;
        held.layers[0].loop = false;
        CHECK(renderTone(held, 69, 2000.0, kRate).data == longLength.data);

        // --- derselbe Aufruf ergibt dieselben Werte
        CHECK(renderTone(instrument, 69, 500.0, kRate).data == a4.data);

        // --- Filter und Drive gelten: ein enger Filter macht leiser, Drive formt um
        Instrument dull = instrument;
        dull.layers[0].holeFilter().partial = 0.25;  // Grenze bei einem Viertel des Tons
        CHECK(peak(renderTone(dull, 69, 500.0, kRate), 4000, 20000) < 0.2f);
        Instrument hard = instrument;
        hard.layers[0].holeDrive().value = 1.0;
        const Sound distorted = renderTone(hard, 69, 500.0, kRate);
        CHECK(distorted.data != a4.data);
        CHECK(peak(distorted, 2000, 20000) <= 1.001f);

        // --- nichts gemerkt oder nichts genannt: die Schicht schweigt, der Ton ist so lang wie sonst
        const Sound muted = renderTone(sampleInstrument(QStringLiteral("frei:fehlt")), 69, 500.0, kRate);
        CHECK(muted.frames() == a4.frames());
        CHECK(peak(muted, 0, muted.frames()) == 0.0f);
        CHECK(peak(renderTone(sampleInstrument(QString()), 69, 500.0, kRate), 0, 30000) == 0.0f);

        // --- gemischt mit einer gerechneten Schicht: die Summe
        Instrument mixed = instrument;
        Layer sineLayer;
        sineLayer.hold = 1.0;
        sineLayer.attackMs = 0.0;
        sineLayer.releaseMs = 20.0;
        mixed.layers.push_back(sineLayer);
        Instrument sineOnly = mixed;
        sineOnly.layers.erase(sineOnly.layers.begin());
        const Sound sum = renderTone(mixed, 69, 500.0, kRate);
        const Sound second = renderTone(sineOnly, 69, 500.0, kRate);
        REQUIRE(sum.data.size() == a4.data.size());
        REQUIRE(second.data.size() == a4.data.size());
        bool matches = true;
        for (std::size_t i = 0; i < sum.data.size(); ++i)
            if (sum.data[i] != a4.data[i] + second.data[i]) matches = false;
        CHECK(matches);
    }

    TEST_CASE("Loop sample in the file: version 4 — only the sample layer carries the fields and version 3 still reads")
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
        const QJsonArray layers = json.value(QStringLiteral("layers")).toArray();
        REQUIRE(layers.size() == 2);
        const QJsonObject first = layers.at(0).toObject();
        CHECK(first.value(QStringLiteral("waveform")).toString() == QStringLiteral("sample"));
        CHECK(first.value(QStringLiteral("sample")).toString() == QStringLiteral("user:cello_a3"));
        CHECK(first.value(QStringLiteral("rootNote")).toInt() == 57);
        CHECK(first.value(QStringLiteral("fineTune")).toDouble() == doctest::Approx(12.0));
        CHECK(first.value(QStringLiteral("sampleStart")).toDouble() == doctest::Approx(20.0));
        CHECK(first.value(QStringLiteral("sustainLoop")).toBool());
        CHECK(first.value(QStringLiteral("loopFrom")).toDouble() == doctest::Approx(1100.0));
        CHECK(first.value(QStringLiteral("loopTo")).toDouble() == doctest::Approx(1850.0));
        const QJsonObject second = layers.at(1).toObject();
        CHECK_FALSE(second.contains(QStringLiteral("sample")));
        CHECK_FALSE(second.contains(QStringLiteral("rootNote")));

        Instrument loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(loaded == instrument);

        // --- Werte in ihren Grenzen
        QJsonObject wild = json;
        QJsonObject layer = first;
        layer[QStringLiteral("rootNote")] = 300;
        layer[QStringLiteral("fineTune")] = -500.0;
        layer[QStringLiteral("sampleStart")] = -3.0;
        wild[QStringLiteral("layers")] = QJsonArray{layer};
        REQUIRE(fromJson(wild, loaded));
        CHECK(loaded.layers[0].rootNote == 127);
        CHECK(loaded.layers[0].fineCent == doctest::Approx(-100.0));
        CHECK(loaded.layers[0].sampleStartMs == 0.0);

        // --- eine Datei der Fassung 3 kennt die Felder nicht: Grundeinstellung
        QJsonObject old = json;
        old[QStringLiteral("version")] = 3;
        old[QStringLiteral("layers")] = QJsonArray{second};
        REQUIRE(fromJson(old, loaded));
        CHECK(loaded.layers[0] == Layer{});
        CHECK(loaded.layers[0].sample.isEmpty());
        CHECK(loaded.layers[0].rootNote == 60);

        // --- eine Fassung von morgen bleibt ungelesen
        QJsonObject tomorrow = json;
        tomorrow[QStringLiteral("version")] = kInstrumentFormatVersion + 1;
        bool tooNew = false;
        CHECK_FALSE(fromJson(tomorrow, loaded, &tooNew));
        CHECK(tooNew);
    }

    TEST_CASE("Loop sample: loadSounds decodes the recording once — if it is missing it is in the report")
    {
        const SampleFolder u;
        DecodeEngine engine;

        // ein eigenes Sample und ein Instrument an freiem Ort, das es nennt
        (void)u.file(QStringLiteral("samples/ton.wav"), "AAAA");
        const QString filePath = QDir(u.tmp.path()).filePath(QStringLiteral("probe.lvinst"));
        REQUIRE(saveInstrument(sampleInstrument(QStringLiteral("user:ton")), filePath));

        QStringList report;
        const Sounds sounds =
            loadSounds({toneSound(filePath, 69, 250), toneSound(filePath, 71, 250)}, engine, kRate, &report);
        REQUIRE(sounds.size() == 2);
        CHECK(report.isEmpty());
        CHECK(engine.asked == QStringList{QDir(u.folder).filePath(QStringLiteral("ton.wav"))});  // einmal, nicht je Ton
        REQUIRE(sounds[0] != nullptr);
        REQUIRE(sounds[1] != nullptr);
        CHECK(peak(*sounds[0], 1000, 10000) > 0.4f);
        CHECK(peak(*sounds[1], 1000, 10000) > 0.4f);
        const int p = period(*sounds[0], 2000, 4000, 80, 125);
        CHECK(p >= 99);
        CHECK(p <= 102);
        REQUIRE(sampleData(QStringLiteral("user:ton")) != nullptr);
        CHECK(sampleData(QStringLiteral("user:ton"))->rate == kSampleRate);

        // noch einmal laden: die Daten sind gemerkt
        (void)loadSounds({toneSound(filePath, 69, 250)}, engine, kRate, &report);
        CHECK(engine.asked.size() == 1);

        // --- die Aufnahme fehlt, oder die Schicht nennt keine: der Ton ist still, der Bericht sagt es einmal
        const QString missing = QDir(u.tmp.path()).filePath(QStringLiteral("fehlt.wav"));
        const QString pathMissing = QDir(u.tmp.path()).filePath(QStringLiteral("ohne.lvinst"));
        Instrument without = sampleInstrument(missing);
        without.layers.push_back(sampleInstrument(QString()).layers[0]);
        without.layers.push_back(sampleInstrument(QStringLiteral("user:gibt_es_nicht")).layers[0]);
        without.layers.push_back(sampleInstrument(QStringLiteral("user:ton")).layers[0]);
        without.layers[3].an = false;  // eine stumme Schicht wird nicht geladen
        REQUIRE(saveInstrument(without, pathMissing));
        const Sounds muted =
            loadSounds({toneSound(pathMissing, 69, 250), toneSound(pathMissing, 71, 250)}, engine, kRate, &report);
        REQUIRE(muted[0] != nullptr);
        CHECK(muted[0]->frames() > 0);
        CHECK(peak(*muted[0], 0, muted[0]->frames()) == 0.0f);
        CHECK(report == QStringList{QStringLiteral("Sample not loaded: ") + QDir::toNativeSeparators(missing),
                                     QStringLiteral("Sample not loaded: (none)"),
                                     QStringLiteral("Sample not loaded: user:gibt_es_nicht")});
    }

    // Stufe 11d (Entscheid N2 a, Patrik S116): Pitch sweep gilt auch fuer eine Sample-Schicht
    TEST_CASE("Loop sample 11d: Pitch sweep — the recording runs faster at the start and ends earlier")
    {
        const SampleFolder u;
        // die Aufnahme: A4 (440 Hz), eine Sekunde
        const QString soundRef = QStringLiteral("frei:a4_sweep");
        rememberSampleData(soundRef, 48000, sinus(440.0, 1.0, 48000));
        Instrument instrument = sampleInstrument(soundRef);
        const Sound even = renderTone(instrument, 69, 1500.0, kRate);
        CHECK(peak(even, 42000, 44000) > 0.9f);  // bis kurz vor einer Sekunde klingt sie

        // eine Oktave darueber beginnen, nach 300 ms angekommen
        instrument.layers[0].pitchStartHt = 12.0;
        instrument.layers[0].pitchTimeMs = 300.0;
        const Sound falls = renderTone(instrument, 69, 1500.0, kRate);
        REQUIRE(falls.frames() == even.frames());
        // am Anfang fast 880 Hz: rund 50 Abtastwerte je Schwingung statt 100
        const int pStart = period(falls, 0, 300, 40, 75);
        CHECK(pStart >= 49);
        CHECK(pStart <= 57);
        // nach 600 ms auf dem Ton
        const int pLater = period(falls, 26460, 4000, 80, 125);
        CHECK(pLater >= 99);
        CHECK(pLater <= 102);
        // der schnellere Anfang hat rund 100 ms der Aufnahme mehr verbraucht: sie endet bei rund 900 ms
        CHECK(peak(falls, 38000, 39000) > 0.9f);
        CHECK(peak(falls, 40500, 44100) == 0.0f);

        // darunter beginnen: sie steigt, und laeuft am Anfang langsamer
        instrument.layers[0].pitchStartHt = -12.0;
        const Sound rising = renderTone(instrument, 69, 1500.0, kRate);
        const int pLow = period(rising, 0, 600, 150, 230);
        CHECK(pLow >= 170);  // fast 440 / 2 Hz: bis zu 200 Abtastwerte je Schwingung
        CHECK(peak(rising, 44100, 45500) > 0.9f);  // nach einer Sekunde klingt sie noch

        // 0 st: die Zeit zaehlt nicht — Abtastwert fuer Abtastwert wie ohne
        instrument.layers[0].pitchStartHt = 0.0;
        CHECK(renderTone(instrument, 69, 1500.0, kRate).data == even.data);

        // --- Stufe 11e: auch die Aufnahme geht durch Hochpass und Bandpass, je Seite ein Filter
        instrument.layers[0].holeFilter().partial = 8.0;  // 3520 Hz, die Aufnahme liegt bei 440 Hz
        instrument.layers[0].holeFilter().art = FilterArt::HighPass;
        const Sound thin = renderTone(instrument, 69, 1500.0, kRate);
        CHECK(peak(thin, 8820, 30000) < 0.03f);
        CHECK(peak(thin, 8820, 30000, 1) < 0.015f);  // rechts halb so laut, wie die Aufnahme
        CHECK(peak(thin, 8820, 30000, 1) > 0.0f);
        instrument.layers[0].holeFilter().art = FilterArt::Bandpass;
        instrument.layers[0].holeFilter().partial = 1.0;
        CHECK(peak(renderTone(instrument, 69, 1500.0, kRate), 8820, 30000) == doctest::Approx(1.0f).epsilon(0.03));
    }

    // S123, Entscheide Patrik 1 a und 2 a: mitgelieferte Samples unter asset/loop/samples, im Loop `lib:<name>`.
    // Liest das Repo vom Arbeitsordner aus (die Test-Exe aus dem Projekt-Root starten).
    TEST_CASE("Loop sample S123: the bundled samples — lib:; the list; the mention in CREDITS.md; in the loop by name")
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
        const QStringList all = librarySounds();
        // wer ein Sample dazulegt, traegt es in asset/loop/samples/make_samples.py ein und stellt die Zahl nach
        // 38 aus OLPC (S123), 37 aus DrumGizmo (S124, make_drumgizmo.py), S128 (C1 a) zwei Cowbells aus OLPC
        // und die Clave aus Wikimedia Commons (CC0)
        CHECK(all.size() == 78);
        CHECK(std::is_sorted(all.begin(), all.end()));
        QFile credits(QDir(libraryFolder()).filePath(QStringLiteral("CREDITS.md")));
        REQUIRE(credits.open(QIODevice::ReadOnly));
        const QString soundRefs = QString::fromUtf8(credits.readAll());
        CHECK(soundRefs.contains(QStringLiteral("Creative Commons Attribution 3.0")));
        CHECK(soundRefs.contains(QStringLiteral("Creative Commons Attribution 4.0 International")));  // DrumGizmo
        CHECK(soundRefs.contains(QStringLiteral("CC0 1.0")));  // die Clave
        for (const QString& sound : all)
        {
            CAPTURE(sound.toStdString());
            CHECK(sound.startsWith(QStringLiteral("lib:")));
            CHECK(QFileInfo::exists(soundFile(sound)));
            CHECK(sampleFile(sound) == soundFile(sound));
            CHECK(soundRefs.contains(QStringLiteral("`") + sound.mid(4) + QStringLiteral(".wav`")));
        }
        CHECK(all.contains(QStringLiteral("lib:voice_female_aah")));
        CHECK(all.contains(QStringLiteral("lib:clap_707")));
        CHECK(all.contains(QStringLiteral("lib:cowbell")));
        CHECK(all.contains(QStringLiteral("lib:cowbell_tip")));
        CHECK(all.contains(QStringLiteral("lib:clave")));

        // --- im Loop: eine Drum-Spur nennt das Sample beim Namen, nie als Pfad
        QJsonArray row;
        for (int i = 0; i < 64; ++i) row.append(i % 4 == 0 ? 1.0 : 0.0);
        QJsonObject lane{{QStringLiteral("name"), QStringLiteral("Snap")}, {QStringLiteral("sound"), QStringLiteral("lib:snap")},
                         {QStringLiteral("volume"), 1.0}, {QStringLiteral("pan"), 0.0}, {QStringLiteral("mute"), false}};
        QJsonObject pattern{{QStringLiteral("name"), QStringLiteral("Beat")}, {QStringLiteral("kind"), QStringLiteral("drumkit")},
                           {QStringLiteral("bars"), 4}, {QStringLiteral("tracks"), QJsonArray{lane}},
                           {QStringLiteral("rows"), QJsonArray{row}}};
        QJsonObject file{{QStringLiteral("format"), QStringLiteral("lumiviz-loop")}, {QStringLiteral("version"), 5},
                          {QStringLiteral("bpm"), 120.0}, {QStringLiteral("beatsPerBar"), 4}, {QStringLiteral("stepsPerBeat"), 4},
                          {QStringLiteral("patterns"), QJsonArray{pattern}}, {QStringLiteral("channels"), QJsonArray{}}};
        const QString basis = QDir(libraryFolder()).filePath(QStringLiteral(".."));  // auch unter dem Ordner des Loops kein Pfad
        Loop loop;
        QStringList report;
        REQUIRE(fromJson(file, loop, basis, &report));
        CHECK(report.isEmpty());
        REQUIRE(loop.pattern.size() == 1);
        CHECK(loop.pattern[0].lanes[0].sound == QStringLiteral("lib:snap"));
        CHECK(alsJson(loop, basis).value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("tracks"))
                  .toArray().at(0).toObject().value(QStringLiteral("sound")).toString() == QStringLiteral("lib:snap"));
        // ein mitgeliefertes Sample, das es nicht gibt, steht im Bericht
        lane[QStringLiteral("sound")] = QStringLiteral("lib:gibt_es_nicht");
        pattern[QStringLiteral("tracks")] = QJsonArray{lane};
        file[QStringLiteral("patterns")] = QJsonArray{pattern};
        REQUIRE(fromJson(file, loop, basis, &report));
        CHECK(report == QStringList{QStringLiteral("Sample not found: lib:gibt_es_nicht")});
    }
}
