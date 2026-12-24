/**
 ****************************************************************************************
 * @file   test_LoopModelled.cpp
 * @brief  Loop, S182: die Loops der Instrumente mit Kern unter `asset/loop/modelled_instruments/` (Entscheide Patrik
 *         IL1 a, IL2 a, IL3 a; Skript `asset/loop/make_modelled_loops.py`; seit S192 auch die Zungen aus 34j)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Liest vom Arbeitsordner aus — die Test-Exe aus dem Projekt-Root starten.
 *
 * - **Aufbau:** je Instrument mit Kern genau ein Loop der Nuancen `<instrument>.lvloop`, das Ensemble, die Beispiele je
 *   Klasse und `full/nocturne_demo` — alle mitgeliefert (`asset/Asset.cmake`), lesbar ohne Bericht; jede Note im Umfang
 *   aus der Tafel des Instruments.
 * - **Spielweisen (IL2 a):** die Spielweisen der Instrumente stehen als Drum-Spuren mit festem `coreTracks` (TM2 a).
 *   Fuer `bar`, `hammerString`, `struckString` und `freeReed` ist dieser Weg sonst ungeprueft — ein Name, den der Kern nicht liest,
 *   aendert nichts (Fall „34h-5 Spielweise im Klang“). Deshalb hier je Spur der Ton mit und ohne ihre Werte, und der
 *   Unterschied muss hoerbar sein: die Energie der Differenz mindestens −40 dB unter der des Tons ohne. Die Zahlen je
 *   Spur stehen in der Ausgabe.
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopOhneEngine.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Articulation.hpp"
#include "loop/TimeLane.hpp"

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <vector>

using namespace lumi::loop;

namespace
{

const QString kOrdner = QStringLiteral("asset/loop/modelled_instruments/");

/// Die Instrumente, die einen Kern rechnen — wie `ALLE` in `make_modelled_loops.py`.
const QStringList kMitKern = {
    QStringLiteral("grand_piano"),         QStringLiteral("upright_piano"),      QStringLiteral("honky_tonk_piano"),
    QStringLiteral("electric_grand_piano"), QStringLiteral("marimba"),           QStringLiteral("vibraphone"),
    QStringLiteral("xylophone"),           QStringLiteral("glockenspiel"),       QStringLiteral("tubular_bells"),
    QStringLiteral("celesta"),             QStringLiteral("kalimba"),            QStringLiteral("tine_electric_piano"),
    QStringLiteral("reed_electric_piano"), QStringLiteral("bass_drum"),          QStringLiteral("snare_drum"),
    QStringLiteral("low_tom"),             QStringLiteral("conga"),              QStringLiteral("bongo"),
    QStringLiteral("tabla"),               QStringLiteral("timpani"),            QStringLiteral("clavinet_modal"),
    QStringLiteral("accordion"),           QStringLiteral("harmonium"),          QStringLiteral("melodica"),
    QStringLiteral("harmonica"),           QStringLiteral("harpsichord"),        QStringLiteral("concert_harp"),
    QStringLiteral("classical_guitar"),    QStringLiteral("lute"),               QStringLiteral("oud"),
    QStringLiteral("trombone"),            QStringLiteral("trumpet"),  // 34m-10 (AL1 a)
    QStringLiteral("alphorn"),  // 34m-10, S274 (LR11-2 a)
};

/// 34k-10 (ZL1 a): die Zupfinstrumente mit Saitensatz — ihr Muster *Techniques* ist ein Instrument-Muster.
const QStringList kMitSaiten = {QStringLiteral("classical_guitar"), QStringLiteral("lute"), QStringLiteral("oud")};

/// Ein Loop aus einem Muster, ueber Planung (mit der Auskunft der Instrumente) und Rechenkern gerechnet — wie im Programm.
std::vector<float> rechneWieImProgramm(const Muster& m, double bpm)
{
    Loop loop;
    loop.bpm = bpm;
    loop.muster.push_back(m);
    loop.kanaele = {{m.name, true, {{m.name, 0, 1}}}};
    loop.richte();
    const Ablauf ablauf = plane(loop, 48000, instrumentAuskunft());
    const Klaenge klaenge = looptest::klaengeOhneEngine(ablauf);
    std::vector<float> aus(static_cast<std::size_t>(2 * ablauf.durchlaufFrames), 0.0f);
    rechne(ablauf, klaenge, 0, static_cast<int>(ablauf.durchlaufFrames), aus.data());
    return aus;
}

Instrument liesInstrument(const QString& name)
{
    QFile f(QStringLiteral("asset/loop/instruments/") + name + QStringLiteral(".lvinst"));
    Instrument i;
    REQUIRE_MESSAGE(f.open(QIODevice::ReadOnly), name.toStdString());
    REQUIRE(ausJson(QJsonDocument::fromJson(f.readAll()).object(), i));
    i.name = name;
    return i;
}

/// Der Umfang aus der Tafel der Datei (`coreParams` `noteMin`/`noteMax`, KL4 a).
std::pair<int, int> umfangVon(const QString& name)
{
    QFile f(QStringLiteral("asset/loop/instruments/") + name + QStringLiteral(".lvinst"));
    REQUIRE(f.open(QIODevice::ReadOnly));
    const QJsonObject wurzel = QJsonDocument::fromJson(f.readAll()).object();
    for (const QJsonValue& s : wurzel.value(QStringLiteral("layers")).toArray())
    {
        const QJsonObject werte = s.toObject().value(QStringLiteral("coreParams")).toObject();
        if (werte.isEmpty()) continue;
        auto wert = [&](const char* k) {
            const QJsonValue v = werte.value(QLatin1String(k));
            return static_cast<int>(std::lround(v.isObject() ? v.toObject().value(QStringLiteral("value")).toDouble() : v.toDouble()));
        };
        return {wert("noteMin"), wert("noteMax")};
    }
    FAIL("keine Kern-Schicht: " << name.toStdString());
    return {0, 0};
}

/// Energie der Differenz zur Energie von `bezug`, in dB (beide Kanaele, der kuerzere mit Stille verlaengert).
double abstandDb(const Klang& bezug, const Klang& anders)
{
    const std::size_t n = std::max(bezug.daten.size(), anders.daten.size());
    double e = 0.0, d = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double a = i < bezug.daten.size() ? bezug.daten[i] : 0.0;
        const double b = i < anders.daten.size() ? anders.daten[i] : 0.0;
        e += a * a;
        d += (a - b) * (a - b);
    }
    if (d <= 0.0) return -1000.0;
    return 10.0 * std::log10(d / std::max(e, 1e-30));
}

}  // namespace

TEST_CASE("Modelled loops S182 Aufbau: je Instrument mit Kern ein Loop der Nuancen, alle mitgeliefert und lesbar")
{
    const QStringList geliefert = looptest::mitgelieferteLoops();
    QStringList hier;
    for (const QString& p : geliefert)
        if (p.contains(QStringLiteral("/modelled_instruments/"))) hier << QFileInfo(p).absoluteFilePath();

    QStringList erwartet;
    for (const QString& name : kMitKern) erwartet << name;
    erwartet << QStringLiteral("modelled_ensemble") << QStringLiteral("grand_piano_demo") << QStringLiteral("bars_demo")
             << QStringLiteral("membrane_demo") << QStringLiteral("keys_demo") << QStringLiteral("free_reeds_demo")
             << QStringLiteral("half_pedal_demo")                  // S306 (HP7-3 a)
             << QStringLiteral("plucked_strings_demo")             // 34k-10
             << QStringLiteral("classical_guitar_melody_demo")     // S254 von Hand, S260 als Beispiel
             << QStringLiteral("brass_demo")                       // 34m-10 (AL1 a)
             << QStringLiteral("alphorn_demo")                     // 34m-10, S274
             << QStringLiteral("alphorn_breath_demo");             // S283 (A1 a, A2 a): mit Atmung und Lippe
    for (const QString& name : erwartet)
        CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + name + QStringLiteral(".lvloop")).absoluteFilePath()), name.toStdString());
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("full/nocturne_demo.lvloop")).absoluteFilePath()),
                  "full/nocturne_demo");
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("full/impromptu_op86_demo.lvloop")).absoluteFilePath()),
                  "full/impromptu_op86_demo");  // S259 (GS-5-9)
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("full/touchiat_remel_maia_demo.lvloop")).absoluteFilePath()),
                  "full/touchiat_remel_maia_demo");  // S260 (GS-6)
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("full/maple_leaf_rag_demo.lvloop")).absoluteFilePath()),
                  "full/maple_leaf_rag_demo");  // S261 (GS-3)
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("full/entertainer_demo.lvloop")).absoluteFilePath()),
                  "full/entertainer_demo");  // S261 (GS-3)
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("full/capricho_arabe_demo.lvloop")).absoluteFilePath()),
                  "full/capricho_arabe_demo");  // S262 (GS-4)
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("full/etude_op10_4_demo.lvloop")).absoluteFilePath()),
                  "full/etude_op10_4_demo");  // S264 (CH3 a, ET1 a)
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("full/nihavend_pesrev_demo.lvloop")).absoluteFilePath()),
                  "full/nihavend_pesrev_demo");  // S264 (GS-6, PS1-1 a, PS2-1 a)
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("full/prelude_op28_4_demo.lvloop")).absoluteFilePath()),
                  "full/prelude_op28_4_demo");  // S264 (CH5 a)
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("full/prelude_op28_15_demo.lvloop")).absoluteFilePath()),
                  "full/prelude_op28_15_demo");  // S264 (CH5 a)
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("full/nocturne_cis_moll_demo.lvloop")).absoluteFilePath()),
                  "full/nocturne_cis_moll_demo");  // S268 (BA1 a)
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("full/ballade_op23_demo.lvloop")).absoluteFilePath()),
                  "full/ballade_op23_demo");  // S268 (BA1 a)
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("full/guilmant_morceau_op88_demo.lvloop")).absoluteFilePath()),
                  "full/guilmant_morceau_op88_demo");  // S276 (34m-10b, GSB3 a)
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("full/arban_fantaisie_brillante_demo.lvloop")).absoluteFilePath()),
                  "full/arban_fantaisie_brillante_demo");  // S276 (34m-10b, GSB2 a)
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("full/kuehreihen_appenzeller_demo.lvloop")).absoluteFilePath()),
                  "full/kuehreihen_appenzeller_demo");  // S277 (34m-10b, GSB4 a, KH1 a)
    // S283 kam `full/kuehreihen_appenzeller_breath_demo` dazu; seit 6E-1 a (S284) atmet das Stueck selbst, die Datei entfaellt
    // S281 (TE2 a): die Loops von Patrik — der Kühreihen mit mehreren Stimmen und ein Versuch mit Atem und Lippe
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("full/kuehreihen_appenzeller_demo2.lvloop")).absoluteFilePath()),
                  "full/kuehreihen_appenzeller_demo2");
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("trumpet_experiment.lvloop")).absoluteFilePath()),
                  "trumpet_experiment");
    // S284: Patriks Fassung des Kühreihen mit Atmung (seit 17.12.)
    CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QStringLiteral("full/kuehreihen_appenzeller_breath_demo2.lvloop")).absoluteFilePath()),
                  "full/kuehreihen_appenzeller_breath_demo2");
    // S286: Patriks Melodie am Klavier und am Alphorn (mit dem stummen F4, Taste 65) und die Kopie mit dem F4 ueber die Linie
    // lip an Taste 66 — der Pruefstein fuer 34m-10g-3 (heute springt der Ton dort auf den tieferen Naturton)
    // S288: dazu Patriks zweite Fassung am Alphorn (seit 18.12.)
    for (const char* name : {"piano_PN_edit", "Alphorn_PN_edit", "Alphorn_PN_edit_lip_F4", "Alphorn_PN_edit2"})
        CHECK_MESSAGE(hier.contains(QFileInfo(kOrdner + QString::fromLatin1(name) + QStringLiteral(".lvloop")).absoluteFilePath()), name);
    CHECK(hier.size() == erwartet.size() + 22);

    std::map<QString, std::pair<int, int>> umfang;
    for (const QString& name : kMitKern) umfang[name] = umfangVon(name);
    for (const QString& pfad : hier)
    {
        CAPTURE(pfad.toStdString());
        Loop loop;
        QStringList bericht;
        REQUIRE(ladeLoop(pfad, loop, &bericht));
        CHECK_MESSAGE(bericht.isEmpty(), bericht.join(QStringLiteral("; ")).toStdString());
        for (const Muster& m : loop.muster)
        {
            const auto u = umfang.find(m.instrument);
            if (m.art != MusterArt::Instrument || u == umfang.end()) continue;
            for (const Note& n : m.noten)
            {
                CHECK_MESSAGE(n.hoehe >= u->second.first, m.name.toStdString() << " " << n.hoehe);
                CHECK_MESSAGE(n.hoehe <= u->second.second, m.name.toStdString() << " " << n.hoehe);
            }
        }
    }
}

TEST_CASE("Modelled loops S182 Spielweisen (IL2 a): jede Drum-Spur mit coreTracks aendert den Ton hoerbar")
{
    std::map<QString, Instrument> instrumente;
    int geprueft = 0;
    std::set<QString> mitSpielweise;
    for (const QString& name : kMitKern)
    {
        const QString pfad = kOrdner + name + QStringLiteral(".lvloop");
        Loop loop;
        REQUIRE_MESSAGE(ladeLoop(pfad, loop), pfad.toStdString());
        for (const Muster& m : loop.muster)
        {
            if (m.art != MusterArt::Drumkit) continue;
            for (const Spur& s : m.spuren)
            {
                if (s.kernSpuren.empty()) continue;
                REQUIRE(s.instrument == name);
                if (!instrumente.count(name)) instrumente.emplace(name, liesInstrument(name));
                const Instrument& inst = instrumente.at(name);
                TonAngabe ohne;
                ohne.instrument = inst.name;
                ohne.hoehe = s.hoehe;
                ohne.dauerMs = s.dauerMs;
                TonAngabe mit = ohne;
                mit.kernSpuren = s.kernSpuren;
                const double db = abstandDb(rendereTon(inst, ohne, 48000), rendereTon(inst, mit, 48000));
                MESSAGE(name.toStdString() << " / " << s.name.toStdString() << ": Differenz " << db << " dB");
                CHECK_MESSAGE(db > -40.0, name.toStdString() << " / " << s.name.toStdString());
                ++geprueft;
                mitSpielweise.insert(name);
            }
        }
    }
    MESSAGE(geprueft << " Spielweisen an " << mitSpielweise.size() << " Instrumenten");
    // S187 (nach HS-3 a): `LUMIVIZ_IL2_PROBE=<instrument>` misst den Daempfer je Taste und Laenge (nur Zahlen)
    if (const QString probe = qEnvironmentVariable("LUMIVIZ_IL2_PROBE"); !probe.isEmpty())
    {
        const Instrument inst = liesInstrument(probe);
        for (const double druck : {0.5, 0.0})
            for (const int hoehe : {60, 72, 84, 96})
                for (const int dauer : {150, 300, 600})
                {
                    TonAngabe ohne;
                    ohne.instrument = inst.name;
                    ohne.hoehe = hoehe;
                    ohne.dauerMs = dauer;
                    TonAngabe mit = ohne;
                    mit.kernSpuren = kernSpurenAusJson(QJsonObject{{QStringLiteral("damperPressure"), druck}});
                    MESSAGE(probe.toStdString() << " damperPressure " << druck << " Taste " << hoehe << " " << dauer << " ms: "
                                                << abstandDb(rendereTon(inst, ohne, 48000), rendereTon(inst, mit, 48000)) << " dB");
                }
    }
    // alle ausser dem CP-70 (er hat nur Sustain), dem Fluegel (una corda mit `softFactor` 1 ohne Wirkung) und der
    // Kalimba (gezupft) — S182; was die Werte aus IC heute abschalten, steht in make_modelled_loops.py. S192 (34j-9): die
    // vier Zungen mit Vibrato, Akkordeon und Melodica dazu mit dem halb geschlossenen Ventil
    CHECK(mitSpielweise.size() == 22);
    for (const char* ohne : {"electric_grand_piano", "grand_piano", "kalimba"}) CHECK_MESSAGE(!mitSpielweise.count(QLatin1String(ohne)), ohne);
}

TEST_CASE("Modelled loops 34k-10 Spielweisen der Saiteninstrumente (ZL1 a): jede aendert den Ton gegen Normal, ueber Planung und Rechenkern")
{
    // Muster *Techniques* von Gitarre, Laute, Oud: je Spielweise ein halber Takt (8 Schritte), der erste *Normal*. Gerechnet
    // wird je Spielweise ein Loop mit nur ihren Noten (A) gegen einen mit der Note *Normal* an derselben Stelle (B: Down, ohne
    // die Spur Vibrato) — so traegt kein Nachklang der vorigen Spielweise in den Vergleich. Grenze wie IL2 a: −40 dB.
    constexpr int kHalb = 8;
    int geprueft = 0;
    for (const QString& name : kMitSaiten)
    {
        CAPTURE(name.toStdString());
        Loop loop;
        REQUIRE(ladeLoop(kOrdner + name + QStringLiteral(".lvloop"), loop));
        const auto t = std::find_if(loop.muster.begin(), loop.muster.end(), [](const Muster& m) { return m.name == QStringLiteral("Techniques"); });
        REQUIRE(t != loop.muster.end());
        REQUIRE(t->art == MusterArt::Instrument);
        const int weisen = t->takte * 16 / kHalb;
        CHECK(weisen == 10);
        const auto imFenster = [&](int i) {
            std::vector<Note> n;
            for (const Note& x : t->noten)
                if (x.schritt >= i * kHalb && x.schritt < (i + 1) * kHalb) n.push_back(x);
            return n;
        };
        const std::vector<Note> normal = imFenster(0);
        REQUIRE(normal.size() == 1);
        const Anschlag* unten = anschlagAn(*t, 0);
        for (int i = 1; i < weisen; ++i)
        {
            Muster a = *t;
            a.noten = imFenster(i);
            if (a.noten.empty()) continue;  // eine Weise, die das Skript nicht setzt
            Muster b = *t;
            Note n = normal.front();
            n.schritt += i * kHalb;
            b.noten = {n};
            b.zeitspuren = Zeitspuren{};
            b.anschlaege.clear();
            if (unten != nullptr)
            {
                Anschlag u = *unten;
                u.schritt = n.schritt;
                b.anschlaege.push_back(u);
            }
            const std::vector<float> ta = rechneWieImProgramm(a, loop.bpm);
            const std::vector<float> tb = rechneWieImProgramm(b, loop.bpm);
            Klang ka, kb;
            ka.daten = ta;
            kb.daten = tb;
            const double db = abstandDb(kb, ka);
            MESSAGE(name.toStdString() << " Weise " << i << " (Schritt " << i * kHalb << ", " << a.noten.size() << " Noten): Differenz " << db << " dB");
            CHECK_MESSAGE(db > -40.0, name.toStdString() << " Weise " << i);
            ++geprueft;
        }
    }
    CHECK(geprueft == 27);
}

TEST_CASE("Modelled loops 34k-10 Harfe und Cembalo: Sustain in Takt 4 laesst klingen (laissez vibrer)")
{
    // ohne Saitensatz wirken Artikulationen nicht (Note::artikulationen) — *laissez vibrer* ist dort Sustain
    for (const QString& name : {QStringLiteral("concert_harp"), QStringLiteral("harpsichord")})
    {
        CAPTURE(name.toStdString());
        Loop loop;
        REQUIRE(ladeLoop(kOrdner + name + QStringLiteral(".lvloop"), loop));
        const auto t = std::find_if(loop.muster.begin(), loop.muster.end(), [](const Muster& m) { return m.name == QStringLiteral("Notes"); });
        REQUIRE(t != loop.muster.end());
        // S304: das Cembalo zeigt dort seine Registrierungen
        CHECK(std::any_of(loop.muster.begin(), loop.muster.end(), [](const Muster& m) { return m.name == QStringLiteral("Techniques"); }) ==
              (name == QStringLiteral("harpsichord")));
        Muster mit = *t;
        mit.noten.clear();
        for (const Note& n : t->noten)
            if (n.schritt >= 48 && n.schritt < 56) mit.noten.push_back(n);  // das Arpeggio in Takt 4
        REQUIRE(mit.noten.size() == 4);
        REQUIRE_FALSE(mit.zeitspuren.von(Steuerspur::Sustain).empty());
        CHECK(mit.zeitspuren.von(Steuerspur::Expression).empty());  // EX1 a
        Muster ohne = mit;
        ohne.zeitspuren = Zeitspuren{};
        Klang ka, kb;
        ka.daten = rechneWieImProgramm(mit, loop.bpm);
        kb.daten = rechneWieImProgramm(ohne, loop.bpm);
        const double db = abstandDb(kb, ka);
        MESSAGE(name.toStdString() << " Sustain gegen ohne: Differenz " << db << " dB");
        CHECK(db > -40.0);
    }
}

TEST_CASE("Modelled loops S304 Registrierungen des Cembalos (RG1 a, RG2 a): jede aendert den Ton gegen 8' back, ueber Planung und Rechenkern")
{
    // Muster *Techniques*: je Registrierung ein Dreiklang auf einem halben Takt, der erste mit der Vorgabe. Gerechnet wie das
    // Blech: nur seine Noten mit den Spuren des Musters gegen denselben Dreiklang ohne Spuren und auf dem unteren Manual.
    constexpr int kHalb = 8;
    Loop loop;
    REQUIRE(ladeLoop(kOrdner + QStringLiteral("harpsichord.lvloop"), loop));
    const auto t = std::find_if(loop.muster.begin(), loop.muster.end(), [](const Muster& m) { return m.name == QStringLiteral("Techniques"); });
    REQUIRE(t != loop.muster.end());
    REQUIRE(t->takte * 16 / kHalb == 8);
    int oben = 0;
    for (int i = 0; i < 8; ++i)
    {
        CAPTURE(i);
        Muster a = *t;
        a.noten.clear();
        for (const Note& n : t->noten)
            if (n.schritt >= i * kHalb && n.schritt < (i + 1) * kHalb) a.noten.push_back(n);
        REQUIRE(a.noten.size() == 3);
        Muster b = a;
        b.zeitspuren = Zeitspuren{};
        for (Note& n : b.noten)
        {
            oben += (n.artikulationen & kOberesManual) != 0 ? 1 : 0;
            n.artikulationen = 0;
        }
        Klang ka, kb;
        ka.daten = rechneWieImProgramm(a, loop.bpm);
        kb.daten = rechneWieImProgramm(b, loop.bpm);
        const double db = abstandDb(kb, ka);
        MESSAGE("Registrierung " << i << ": Differenz " << db << " dB");
        if (i == 0)
            CHECK(db < -100.0);  // die Vorgabe
        else
            CHECK(db > -40.0);
    }
    CHECK(oben == 3);
}

TEST_CASE("Modelled loops 34m-10 Spielweisen des Blechs (AL1 a): jede aendert den Ton gegen Normal, ueber Planung und Rechenkern")
{
    // Muster *Techniques* von Posaune und Trompete: je Spielweise ein halber Takt (8 Schritte), der erste *Normal*. Gerechnet
    // wird je Spielweise ein Loop mit nur ihren Noten und den Spuren des Musters (Vibrato, mute, wah) gegen einen mit der Note
    // *Normal* an derselben Stelle ohne Spuren — wie 34k-10. Grenze wie IL2 a: −40 dB. Dazu: jede Note auf einer spielbaren
    // Taste (NT1 a) und die Schalter `mute` 1 … 3 aus der Datei (SR2 a).
    constexpr int kHalb = 8;
    const std::map<QString, int> weisenJe = {{QStringLiteral("alphorn"), 6}, {QStringLiteral("trombone"), 10}, {QStringLiteral("trumpet"), 6}};
    int geprueft = 0;
    for (const auto& [name, weisen] : weisenJe)
    {
        CAPTURE(name.toStdString());
        Loop loop;
        REQUIRE(ladeLoop(kOrdner + name + QStringLiteral(".lvloop"), loop));
        const std::vector<lumi::core_models::PlayableKey> spielbar = kernSpielbareTasten(liesInstrument(name));
        REQUIRE_FALSE(spielbar.empty());
        for (const Muster& m : loop.muster)
            for (const Note& n : m.noten) CHECK_MESSAGE(tasteKlingt(spielbar, n.hoehe), m.name.toStdString() << " " << n.hoehe);
        const auto t = std::find_if(loop.muster.begin(), loop.muster.end(), [](const Muster& m) { return m.name == QStringLiteral("Techniques"); });
        REQUIRE(t != loop.muster.end());
        REQUIRE(t->art == MusterArt::Instrument);
        CHECK(t->takte * 16 / kHalb >= weisen);
        if (name == QStringLiteral("trombone"))
        {
            const auto mute = std::find_if(t->zeitspuren.schalter.begin(), t->zeitspuren.schalter.end(),
                                           [](const SchalterSpur& s) { return s.art == QStringLiteral("mute"); });
            REQUIRE(mute != t->zeitspuren.schalter.end());
            CHECK(mute->punkte == std::vector<SpurPunkt>{{48.0, 1.0}, {56.0, 2.0}, {64.0, 3.0}});
        }
        const auto imFenster = [&](int i) {
            std::vector<Note> n;
            for (const Note& x : t->noten)
                if (x.schritt >= i * kHalb && x.schritt < (i + 1) * kHalb) n.push_back(x);
            return n;
        };
        const std::vector<Note> normal = imFenster(0);
        REQUIRE(normal.size() == 1);
        for (int i = 1; i < weisen; ++i)
        {
            Muster a = *t;
            a.noten = imFenster(i);
            REQUIRE_FALSE(a.noten.empty());
            Muster b = *t;
            Note n = normal.front();
            n.schritt += i * kHalb;
            b.noten = {n};
            b.zeitspuren = Zeitspuren{};
            Klang ka, kb;
            ka.daten = rechneWieImProgramm(a, loop.bpm);
            kb.daten = rechneWieImProgramm(b, loop.bpm);
            const double db = abstandDb(kb, ka);
            MESSAGE(name.toStdString() << " Weise " << i << " (Schritt " << i * kHalb << ", " << a.noten.size() << " Noten): Differenz " << db << " dB");
            CHECK_MESSAGE(db > -40.0, name.toStdString() << " Weise " << i);
            ++geprueft;
        }
    }
    CHECK(geprueft == 19);  // S274: dazu das Alphorn mit fuenf gegen Normal (Fall, Doit, Growl, Legato, Vibrato)
}
