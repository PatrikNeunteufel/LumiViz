// Messfall zu 2026-12-20_S296_expression_messung.md, gerechnet in test_LoopBlech.cpp am Stand vor XB1 a (b83339dd); braucht dessen Kopf
// und dazu InstrumentCore/Anschlag.hpp, InstrumentModels/zunge/ZungeKern.hpp, <functional>, <iomanip>.
// --- S296: Befund *Expression* an Kernen mit dauernder Anregung --------------------------------------------------------------

namespace
{

/// Wie die Expression auf einen Ton wirkt (Vorlage S296): `Pegel` wie heute in der App (e² hinter dem Ton), `Staerke` wie der Kern sie
/// liest (Stufe × Expression, SK4 a), `Stufe` auf der Stufe in dB (Stufe + 40 · lg Expression, der Rest unter der Dynamik als Pegel —
/// wie SB1-1 a ueber 1 und BD3 a).
enum class ExpressionsWeg
{
    Pegel,
    Staerke,
    Stufe,
};

double punkteBei(const std::vector<PegelPunkt>& p, double ms)
{
    if (p.empty()) return 1.0;
    if (ms < p.front().ms) return p.front().tausendstel / 1000.0;
    for (std::size_t i = p.size(); i-- > 0;)
        if (ms >= p[i].ms)
        {
            if (i + 1 == p.size()) return p[i].tausendstel / 1000.0;
            const double u = (ms - p[i].ms) / std::max(1, p[i + 1].ms - p[i].ms);
            return (p[i].tausendstel + u * (p[i + 1].tausendstel - p[i].tausendstel)) / 1000.0;
        }
    return 1.0;
}

/// Ein Ton mit seiner Expression (`ausdruckMuster`, `ausdruckClip`) auf einem der drei Wege. `Stufe` ist ohne Umbau am Kern
/// nachgestellt: die Staerke ueber die Spur, der Rest als Pegel hinter dem Ton.
std::vector<float> tonAufWeg(const Instrument& inst, const TonAngabe& t, ExpressionsWeg weg)
{
    if (weg == ExpressionsWeg::Staerke) return rendereTon(inst, t, kRate).daten;
    const auto e = [&](double ms) { return punkteBei(t.ausdruckMuster, ms) * punkteBei(t.ausdruckClip, ms); };
    TonAngabe ohne = t;
    ohne.ausdruckMuster.clear();
    ohne.ausdruckClip.clear();
    std::vector<double> pegel;  // je ms
    if (weg == ExpressionsWeg::Pegel)
    {
        std::vector<float> d = rendereTon(inst, ohne, kRate).daten;
        for (std::size_t i = 0; i + 1 < d.size(); i += 2)
        {
            const double w = e(1000.0 * static_cast<double>(i / 2) / kRate);
            d[i] = static_cast<float>(d[i] * w * w);
            d[i + 1] = static_cast<float>(d[i + 1] * w * w);
        }
        return d;
    }
    const Schicht& s = inst.schichten.front();
    std::function<kern::dynamik::AnStufe(int, double)> anStufe;
    if (s.kernName == QLatin1String("lipReed"))
        anStufe = [spiel = blech::spielAus(s.kernWerte)](int note, double db) { return blech::stufeBei(spiel, note, db); };
    else
        anStufe = [spiel = kern::zunge::spielAus(s.kernWerte)](int note, double db) { return kern::zunge::stufeBei(spiel, note, db); };
    const int bis = t.dauerMs + 3000;
    std::vector<double> rest(static_cast<std::size_t>(bis) + 1, 1.0);
    ohne.ausdruckMuster.clear();
    for (int ms = 0; ms <= bis; ++ms)
    {
        int note = t.hoehe, stufe = t.anschlagStufe;
        for (const TonWechsel& w : t.verlauf)
            if (ms >= w.ms)
            {
                note = w.hoehe;
                stufe = w.stufe.value_or(stufe);
            }
        const double w = std::max(e(ms), 1e-4);
        const kern::dynamik::AnStufe fest = anStufe(note, stufe), neu = anStufe(note, std::min(0.0, stufe + 40.0 * std::log10(w)));
        const int anteil = fest.staerke > 0.0 ? std::clamp(static_cast<int>(std::lround(1000.0 * neu.staerke / fest.staerke)), 0, 1000) : 1000;
        if (ohne.ausdruckMuster.empty() || (ms % 5 == 0 && ohne.ausdruckMuster.back().tausendstel != anteil))
        {
            if (!ohne.ausdruckMuster.empty() && ohne.ausdruckMuster.back().ms < ms - 5)
                ohne.ausdruckMuster.push_back({ms - 5, ohne.ausdruckMuster.back().tausendstel});
            ohne.ausdruckMuster.push_back({ms, anteil});
        }
        rest[static_cast<std::size_t>(ms)] = fest.pegel > 0.0 ? neu.pegel / fest.pegel : 1.0;
    }
    std::vector<float> d = rendereTon(inst, ohne, kRate).daten;
    for (std::size_t i = 0; i + 1 < d.size(); i += 2)
    {
        const double f = rest[std::min<std::size_t>(rest.size() - 1, i / 2 * 1000 / kRate)];
        d[i] = static_cast<float>(d[i] * f);
        d[i + 1] = static_cast<float>(d[i + 1] * f);
    }
    return d;
}

/// Die mittlere Frequenz der linken Seite in einem Fenster (Effektivwert: Wurzel aus dem Verhaeltnis der Energie der Ableitung zur
/// Energie) — das Mass fuer die Helligkeit in dieser Vorlage.
double mittlereHz(const std::vector<float>& d, std::size_t von, std::size_t bis)
{
    double a = 0.0, b = 0.0;
    for (std::size_t i = von + 1; i + 1 < bis && 2 * i + 2 < d.size(); ++i)
    {
        const double x = d[2 * i], dx = 0.5 * (d[2 * i + 2] - static_cast<double>(d[2 * i - 2]));
        a += dx * dx;
        b += x * x;
    }
    return b > 0.0 ? std::sqrt(a / b) * kRate / (2.0 * std::numbers::pi) : 0.0;
}

}  // namespace

TEST_CASE("Loop Blech S296 Messfall: Expression als Pegel, als Staerke, auf der Stufe — Blech und Zunge (LUMIVIZ_EXPRESSION_MESSUNG=<datei.md>)")
{
    const QString ziel = qEnvironmentVariable("LUMIVIZ_EXPRESSION_MESSUNG");
    if (ziel.isEmpty())
    {
        MESSAGE("LUMIVIZ_EXPRESSION_MESSUNG nicht gesetzt — nichts gemessen");
        return;
    }
    const ExpressionsWeg wege[] = {ExpressionsWeg::Pegel, ExpressionsWeg::Staerke, ExpressionsWeg::Stufe};
    std::ostringstream aus;
    aus << std::fixed << std::setprecision(1);
    const auto db = [](double x) { return 20.0 * std::log10(std::max(x, 1e-12)); };

    // --- 1. gehaltene Toene mit fester Expression
    aus << "# S296: Expression an Kernen mit dauernder Anregung (Messfall)\n\n## Gehaltene Toene, feste Expression\n\n"
        << "Pegel (LU, gegen Expression 1) und mittlere Frequenz (Hz) je Weg: heute Pegel e² | Stufe × Expression | Stufe + 40 lg e.\n\n"
        << "| Instrument | Taste | Stufe | e | Pegel LU | | | Hz | | |\n|---|---|---|---|---|---|---|---|---|---|\n";
    struct Fall
    {
        const char* instrument;
        std::vector<int> tasten;
    };
    struct Aufgabe
    {
        std::size_t inst;
        int taste, stufe, tausendstel;
        double lufs[3] = {}, hz[3] = {};
    };
    const std::vector<Fall> faelle = {{"trombone", {46, 58, 65}}, {"trumpet", {58, 67, 76}}, {"alphorn", {42, 54, 66}}, {"accordion", {57, 69, 81}},
                                      {"harmonium", {53, 65, 77}}, {"melodica", {60, 69, 77}}, {"harmonica", {60, 72, 84}}};
    std::vector<Instrument> inst;
    std::vector<Aufgabe> aufgaben;
    for (std::size_t f = 0; f < faelle.size(); ++f)
    {
        inst.emplace_back();
        REQUIRE(holeInstrument(QLatin1String(faelle[f].instrument), inst.back()));
        for (const int taste : faelle[f].tasten)
            for (const int stufe : {0, -8})
                for (const int e : {1000, 700, 500, 350, 200, 100, 50}) aufgaben.push_back({f, taste, stufe, e});
    }
    // LUMIVIZ_EXPRESSION_TEIL=2 rechnet nur die Loops
    if (qEnvironmentVariableIntValue("LUMIVIZ_EXPRESSION_TEIL") == 2) aufgaben.clear();
    kern::parallelJe(aufgaben.size(), [&](std::size_t i) {
        Aufgabe& a = aufgaben[i];
        for (int w = 0; w < 3; ++w)
        {
            TonAngabe t = ton(a.taste, 2000);
            t.instrument = inst[a.inst].name;
            t.anschlagStufe = a.stufe;
            t.saat = 296;
            if (a.tausendstel != 1000) t.ausdruckMuster = {{0, a.tausendstel}};
            std::vector<float> d = tonAufWeg(inst[a.inst], t, wege[w]);
            const std::size_t von = kRate, bis = 2 * static_cast<std::size_t>(kRate) - 2400;
            a.hz[w] = mittlereHz(d, von, bis);
            d.resize(std::min(d.size(), 2 * bis));
            d.erase(d.begin(), d.begin() + 2 * static_cast<std::ptrdiff_t>(von));
            const lumi::audio::Lautheit l = lumi::audio::messeLautheit(d, kRate);
            a.lufs[w] = l.stille ? -120.0 : l.lufs;
        }
    });
    const Aufgabe* voll = nullptr;
    for (const Aufgabe& a : aufgaben)
    {
        if (a.tausendstel == 1000) voll = &a;
        aus << "| " << faelle[a.inst].instrument << " | " << a.taste << " | " << a.stufe << " | " << std::setprecision(2) << a.tausendstel / 1000.0
            << std::setprecision(1);
        for (int w = 0; w < 3; ++w) aus << " | " << a.lufs[w] - voll->lufs[w];
        aus << std::setprecision(0);
        for (int w = 0; w < 3; ++w) aus << " | " << a.hz[w];
        aus << std::setprecision(1) << " |\n";
    }

    // --- 2. die Loops, die Expression an Blech oder Zunge tragen: nur diese Clips, dazu die Spitze des ganzen Loops
    aus << "\n## Loops\n\nLautheit der betroffenen Clips (LUFS), ihr leisester und lautester Takt (LUFS), Spitze des ganzen Loops (dBFS); "
           "*Abgleich*: groesste Abweichung des Wegs „Pegel“ gegen `plane` / `rechne` der App (dBFS).\n\n"
        << "| Loop | Weg | LUFS | leisester Takt | lautester Takt | Spitze | Abgleich |\n|---|---|---|---|---|---|---|\n";
    const InstrumentVon von = instrumentAuskunft();
    for (const QString& pfad : looptest::mitgelieferteLoops())
    {
        Loop loop;
        REQUIRE(ladeLoop(pfad, loop));
        // betroffen: ein Clip mit Expression (am Muster oder am Clip) an einem Kern mit dauernder Anregung
        std::vector<std::pair<const Kanal*, const LoopClip*>> clips;
        for (const Kanal& k : loop.kanaele)
            for (const LoopClip& c : k.clips)
            {
                const Muster* m = loop.findeMuster(c.muster);
                if (!k.an || m == nullptr || m->stumm || m->art != MusterArt::Instrument || !von(m->instrument).schalterUeberDieZeit) continue;
                if (m->zeitspuren.von(Steuerspur::Expression).empty() && c.expression.empty()) continue;
                clips.emplace_back(&k, &c);
            }
        if (clips.empty() || pfad.contains(QStringLiteral("demo2"))) continue;
        REQUIRE_MESSAGE(loop.tempo.empty(), pfad.toStdString());
        // der Loop ohne sie und sie allein, wie die App rechnet
        Loop uebrige = loop, allein = loop;
        for (std::size_t k = 0; k < loop.kanaele.size(); ++k)
        {
            const auto ist = [&](const LoopClip& c) {
                return std::any_of(clips.begin(), clips.end(), [&](const auto& p) { return p.first == &loop.kanaele[k] && p.second->startTakt == c.startTakt; });
            };
            std::erase_if(uebrige.kanaele[k].clips, ist);
            std::erase_if(allein.kanaele[k].clips, [&](const LoopClip& c) { return !ist(c); });
        }
        const auto wieApp = [&](const Loop& l, std::size_t laenge) {
            Ablauf ablauf = plane(l, kRate, von);
            ablauf.durchlaufFrames = static_cast<std::int64_t>(laenge / 2);  // ein kuerzerer Rest wiederholt sich sonst
            const Klaenge klaenge = looptest::klaengeOhneEngine(ablauf);
            std::vector<float> d(laenge, 0.0f);
            rechne(ablauf, klaenge, 0, static_cast<int>(laenge / 2), d.data());
            return d;
        };
        const std::size_t laenge = 2 * static_cast<std::size_t>(plane(loop, kRate, von).durchlaufFrames);
        uebrige.richte();
        const std::vector<float> rest = wieApp(uebrige, laenge), bezug = wieApp(allein, laenge);
        struct Schlag
        {
            TonAngabe ton;
            const Instrument* inst;
            double frame, links, rechts;
        };
        std::vector<Schlag> schlaege;
        std::map<QString, Instrument> geladen;
        for (const auto& [k, c] : clips)
        {
            const Muster& m = *loop.findeMuster(c->muster);
            const InstrumentAuskunft a = von(m.instrument);
            if (!geladen.contains(m.instrument)) REQUIRE(holeInstrument(m.instrument, geladen[m.instrument]));
            const std::vector<int> lunge = lungeImClip(loop, m, *c, a), bindungen = bindungenImMuster(loop, m, a);
            const double schrittFrames = 60.0 / loop.bpm / loop.schritteJeSchlag * kRate;
            for (int r = 0; r < c->wiederholungen; ++r)
                for (std::size_t i = 0; i < m.noten.size(); ++i)
                    for (TonAngabe t : toeneImClip(loop, m, c->wiederholungen, r, i, a, {}, c->startTakt, saatGrundVon(*k, *c), lunge, bindungen))
                    {
                        const Note& n = m.noten[i];
                        const bool versetzt = (n.schritt % loop.schritteJeSchlag) % 2 == 1;
                        const double swing = versetzt ? swingVon(loop, m) * 0.5 : 0.0;
                        setzeAusdruck(t, loop, m, *c, r, i, (swing * schrittFrames) * 1000.0 / kRate);
                        const double laut = (a.stufeImNamen ? lumi::kern::anschlagRest(n.laut, stufeDerNote(n, true)) : n.laut) * m.laut * loop.laut * k->gainFaktor();
                        schlaege.push_back({t, &geladen[m.instrument],
                                            ((c->startTakt + r * m.takte) * loop.schritteJeTakt() + n.schritt + n.versatzAnfang + swing) * schrittFrames,
                                            laut * std::min(1.0, 1.0 - m.pan), laut * std::min(1.0, 1.0 + m.pan)});
                    }
        }
        const char* namen[] = {"Pegel e² (heute)", "Stufe × Expression", "Stufe + 40 lg e"};
        for (int w = 0; w < 3; ++w)
        {
            std::vector<std::vector<float>> toene(schlaege.size());
            kern::parallelJe(schlaege.size(), [&](std::size_t i) { toene[i] = tonAufWeg(*schlaege[i].inst, schlaege[i].ton, wege[w]); });
            std::vector<float> d(laenge, 0.0f);
            for (std::size_t i = 0; i < schlaege.size(); ++i)
            {
                const auto ab = static_cast<std::size_t>(std::llround(schlaege[i].frame));
                for (std::size_t j = 0; j + 1 < toene[i].size(); j += 2)
                {
                    const std::size_t p = 2 * ab + j;
                    if (p + 1 >= laenge) break;
                    d[p] += static_cast<float>(toene[i][j] * schlaege[i].links);
                    d[p + 1] += static_cast<float>(toene[i][j + 1] * schlaege[i].rechts);
                }
            }
            double abweichung = 0.0, spitze = 0.0;
            for (std::size_t i = 0; i < laenge; ++i)
            {
                abweichung = std::max(abweichung, std::abs(static_cast<double>(d[i]) - bezug[i]));
                spitze = std::max(spitze, std::abs(static_cast<double>(d[i]) + rest[i]));
            }
            double leise = 0.0, laut = -200.0;
            const auto takt = 2 * static_cast<std::size_t>(std::llround(60.0 / loop.bpm * loop.schlaegeJeTakt * kRate));
            for (std::size_t a = 0; a + takt <= laenge; a += takt)
            {
                const lumi::audio::Lautheit l =
                    lumi::audio::messeLautheit(std::vector<float>(d.begin() + static_cast<std::ptrdiff_t>(a), d.begin() + static_cast<std::ptrdiff_t>(a + takt)), kRate);
                if (l.stille) continue;
                leise = std::min(leise, l.lufs);
                laut = std::max(laut, l.lufs);
            }
            aus << "| " << QFileInfo(pfad).completeBaseName().toStdString() << " | " << namen[w] << " | " << lumi::audio::messeLautheit(d, kRate).lufs << " | " << leise
                << " | " << laut << " | " << db(spitze) << " | " << (w == 0 ? db(abweichung) : 0.0) << " |\n";
            if (const QString ordner = qEnvironmentVariable("LUMIVIZ_EXPRESSION_WAV"); !ordner.isEmpty())
            {
                for (std::size_t i = 0; i < laenge; ++i) d[i] += rest[i];
                const float s = hoerliste::spitzeVon(d);
                if (s > 0.89f)
                    for (float& x : d) x *= 0.89f / s;
                const QString id = QFileInfo(pfad).completeBaseName() + QStringLiteral("_%1").arg(QLatin1Char("abc"[w]));
                REQUIRE(QDir().mkpath(ordner));
                (void)hoerliste::schreibeKlaenge(QDir(ordner), {{id, id + QStringLiteral(".wav"), std::move(d)}}, kRate);
            }
        }
    }
    std::ofstream datei(ziel.toStdString(), std::ios::binary);
    datei << aus.str();
    REQUIRE(datei.good());
}
