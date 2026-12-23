import sys
sys.path.insert(0, 'C:/Users/patri/.claude/tools')
from patchlib import patch
L = 'C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/projects/libs/InstrumentModels/'
T = 'C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/projects/apps/LumiViz/tests/reference/ReferenceTests/'

patch(L + 'include/InstrumentModels/hammer/HammerTon.hpp', [(
'''[[nodiscard]] double daempferAnteil(int stufe, bool beruehrung);
''',
'''[[nodiscard]] double daempferAnteil(int stufe, bool beruehrung);

/// Ein Stueck der Saite als Anteil ihrer Laenge, ab der Agraffe.
struct Saitenstueck
{
    double von = 0.0;
    double bis = 0.0;
};

/// Wo der Filz des Daempfers liegt (S307, FW3 a): am Steinway C gemessen an C1 (192-290 von 1573 mm; Lehtonen, Askenfelt u.
/// Vaelimaeki 2009, S. EL53) und G3 (113-184 von 878 mm; Stulov, Vaelimaeki u. Lehtonen 2012), dazwischen linear in der
/// Taste, ausserhalb festgehalten (uebertragen).
[[nodiscard]] Saitenstueck daempferLage(int taste);

/// So viel schneller als der am wenigsten gedaempfte Teilton klingt `teilton` unter dem Daempfer aus, >= 1 (S307, FW3 a).
/// Der Filz ist ein ueber sein Stueck gleichmaessiger zaeher Widerstand: der Verlust eines Teiltons geht mit dem Mittel von
/// sin^2(k*pi*x) unter ihm. Bezug ist das kleinste Mittel der ersten `kDaempferTeiltoene` Teiltoene - so bleibt `damper` die
/// Zeit, nach der auch der langsamste verklungen ist (docs/modellierung/hammer-saite/2026-12-23_S307_herleitung_daempfergewicht.md).
[[nodiscard]] double daempferGewicht(int taste, int teilton);
inline constexpr int kDaempferTeiltoene = 16;
''')])

patch(L + 'src/hammer/HammerTon.cpp', [
('''    Komplex lambda;    ///< der Eigenwert, fuer die Zwischenstellungen des Daempfers (S306)
''',
'''    Komplex lambda;    ///< der Eigenwert, fuer die Zwischenstellungen des Daempfers (S306)
    double sigmaDaempfer = 0.0;  ///< der Verlust unter dem Daempfer, mit dem Gewicht des Teiltons (S307, FW3 a)
'''),
('''std::vector<DaempferStueck> daempferStuecke(const HammerAnschlag& anschlag)
{
''',
'''Saitenstueck daempferLage(int taste)
{
    constexpr double kC1 = 24.0, kG3 = 55.0;
    constexpr Saitenstueck c1{192.0 / 1573.0, 290.0 / 1573.0};
    constexpr Saitenstueck g3{113.0 / 878.0, 184.0 / 878.0};
    const double t = std::clamp((taste - kC1) / (kG3 - kC1), 0.0, 1.0);
    return {c1.von + t * (g3.von - c1.von), c1.bis + t * (g3.bis - c1.bis)};
}

double daempferGewicht(int taste, int teilton)
{
    const Saitenstueck lage = daempferLage(taste);
    // das Mittel von sin^2(k*pi*x) ueber den Filz
    const auto mittel = [&](int k) {
        const double w = 2.0 * k * std::numbers::pi;
        return 0.5 - (std::sin(w * lage.bis) - std::sin(w * lage.von)) / (2.0 * w * (lage.bis - lage.von));
    };
    double kleinstes = 1.0;
    for (int k = 1; k <= kDaempferTeiltoene; ++k) kleinstes = std::min(kleinstes, mittel(k));
    return std::max(1.0, mittel(teilton) / kleinstes);
}

std::vector<DaempferStueck> daempferStuecke(const HammerAnschlag& anschlag)
{
'''),
('''/// Der Pol einer Mode in einem Stueck; an den Enden genau `pol` und `polDaempfer`.
Komplex polMitDaempfer(const Mode& m, double sigmaDaempfer, double anteil, double dt)
''',
'''/// Der Pol einer Mode in einem Stueck; an den Enden genau `pol` und `polDaempfer`.
Komplex polMitDaempfer(const Mode& m, double anteil, double dt)
'''),
('sigmaMitDaempfer(-m.lambda.real(), sigmaDaempfer, anteil), m.lambda.imag()) * dt);',
 'sigmaMitDaempfer(-m.lambda.real(), m.sigmaDaempfer, anteil), m.lambda.imag()) * dt);'),
('''        const double sinus = t.sinus;
''',
'''        const double sinus = t.sinus;
        const double sigmaDaempfer = w.sigmaDaempfer * daempferGewicht(anschlag.taste, k);
'''),
('''            const Komplex gedaempft(std::min(m.lambda.real(), -w.sigmaDaempfer), m.lambda.imag());
''',
'''            mode.sigmaDaempfer = sigmaDaempfer;
            const Komplex gedaempft(std::min(m.lambda.real(), -sigmaDaempfer), m.lambda.imag());
'''),
('polMitDaempfer(moden[i], w.sigmaDaempfer, stuecke[stueck].anteil, dt);', 'polMitDaempfer(moden[i], stuecke[stueck].anteil, dt);'),
('polMitDaempfer(m, w.sigmaDaempfer, stuecke[s].anteil, dt);', 'polMitDaempfer(m, stuecke[s].anteil, dt);'),
])

patch(L + 'src/hammer/Mitschwingen.cpp', [
('''            for (const EbenenMode& e : t.moden)
            {
                const std::complex<double> p = std::exp(e.lambda * dt);
                const std::complex<double> q = std::exp(std::complex<double>(std::min(e.lambda.real(), -sigmaD), e.lambda.imag()) * dt);
''',
'''            const double sigmaT = sigmaD * daempferGewicht(a.taste, t.teilton);  // S307 (FW3 a): je Teilton
            for (const EbenenMode& e : t.moden)
            {
                const std::complex<double> p = std::exp(e.lambda * dt);
                const std::complex<double> q = std::exp(std::complex<double>(std::min(e.lambda.real(), -sigmaT), e.lambda.imag()) * dt);
'''),
('''                m_lambda.push_back(e.lambda);
''',
'''                m_lambda.push_back(e.lambda);
                m_sigmaD.push_back(sigmaT);
'''),
('''        const double sigmaD = kLn1000 / m_daempferS[j];
        double still = 0.0;
''',
'''        double still = 0.0;
'''),
('''            const double sigma = -m_lambda[k].real();
''',
'''            const double sigma = -m_lambda[k].real();
            const double sigmaD = m_sigmaD[k];
'''),
])
patch(L + 'include/InstrumentModels/hammer/Mitschwingen.hpp', [(
'''    std::vector<double> m_daempferS, m_klingS;
''',
'''    std::vector<double> m_daempferS, m_klingS;
    std::vector<double> m_sigmaD;  ///< je Mode der Verlust unter dem Daempfer, 1/s (S307, FW3 a)
''')])

patch(L + 'src/hammer/HammerSaite.cpp', [
('''    s.daempferS = kurveAusPunkten({{21, 0.8}, {90, 0.2}}, Belegkraft::Offen, "provisional (31a)");
''',
'''    s.daempferS = kurveAusPunkten({{21, 0.8}, {43, 0.60}, {55, 0.38}, {90, 0.2}}, Belegkraft::Gemessen,
                                  "G2 and G3 at a Steinway C (Lehtonen, Askenfelt, Valimaki 2009, Fig. 3; G2 the mean of "
                                  "the three lowest damper heights); the ends are estimated");
'''),
])

patch(T + 'test_InstrumentModelsHammerPedal.cpp', [(
'''TEST_CASE("InstrumentModels 31f Una corda ueber die Spur: am Beginn der Note, nicht getreten wie ohne")
''',
'''TEST_CASE("InstrumentModels S307 Daempfergewicht: je Teilton nach dem Filz (FW3 a)")
{
    // C1: der Teilton 7 hat einen Knoten unter dem Filz und klingt langsamer aus als der 8. (Lehtonen u. a. 2009, S. EL53)
    CHECK(daempferGewicht(24, 7) < 0.5 * daempferGewicht(24, 8));
    CHECK(daempferLage(24).von == doctest::Approx(0.12206).epsilon(1e-4));
    CHECK(daempferLage(55).bis == doctest::Approx(0.20957).epsilon(1e-4));
    CHECK(daempferLage(21).von == daempferLage(24).von);
    CHECK(daempferLage(90).bis == daempferLage(55).bis);
    for (const int taste : {21, 40, 55, 72, 88})
    {
        CAPTURE(taste);
        double kleinstes = 1e9;
        for (int k = 1; k <= kDaempferTeiltoene; ++k) kleinstes = std::min(kleinstes, daempferGewicht(taste, k));
        CHECK(kleinstes == doctest::Approx(1.0));
        CHECK(daempferGewicht(taste, 60) >= 1.0);
    }
}

TEST_CASE("InstrumentModels S307 Una corda im Diskant: Messung (LUMIVIZ_UNA_MESSUNG)")
{
    if (qEnvironmentVariable("LUMIVIZ_UNA_MESSUNG") != QStringLiteral("1"))
    {
        MESSAGE("LUMIVIZ_UNA_MESSUNG=1 meldet je Taste und Stufe Teiltoene und Kraftspektrum mit und ohne Una corda");
        return;
    }
    const HammerSaite& s = hammerSaiteVorgabe();
    // Betrag des Spektrums bei f ueber die ersten `n` Werte, dB
    const auto betrag = [](const auto& x, std::size_t n, double hz, double rate) {
        std::complex<double> z(0.0, 0.0);
        n = std::min(n, x.size());
        for (std::size_t i = 0; i < n; ++i) z += static_cast<double>(x[i]) * std::polar(1.0, -2.0 * std::numbers::pi * hz * static_cast<double>(i) / rate);
        return 20.0 * std::log10(std::abs(z) / rate + 1e-30);
    };
    for (const int taste : {60, 72, 78, 81, 84, 87, 90, 96})
        for (const int stufe : {-20, -8, 0})
        {
            HammerAnschlag a = anschlag(taste, stufe);
            HammerMessung mo, mu;
            mo.mitKraftVerlauf = mu.mitKraftVerlauf = true;
            std::vector<float> ohne, mit;
            rechneHammerTon(s, a, ohne, kRate / 2, &mo);
            a.unaCorda = true;
            rechneHammerTon(s, a, mit, kRate / 2, &mu);
            std::string zeile;
            for (const TeiltonModen& t : hammerTeiltonModen(s, a))
            {
                if (t.teilton > 4) break;
                const double fein = static_cast<double>(kRate) * a.ueberabtastung;
                const auto z1 = [](double v) { return QString::number(v, 'f', 1).toStdString(); };
                zeile += " | k" + std::to_string(t.teilton) + " Kraft " + z1(betrag(mo.kraftN, mo.kraftN.size(), t.hz, fein)) + " -> " +
                         z1(betrag(mu.kraftN, mu.kraftN.size(), t.hz, fein)) + ", Ton " +
                         z1(betrag(mit, kRate / 5, t.hz, kRate) - betrag(ohne, kRate / 5, t.hz, kRate));
            }
            MESSAGE(taste << " Stufe " << stufe << ": Kontakt x f1 " << mo.kontaktS * a.hz << " -> " << mu.kontaktS * a.hz << zeile);
        }
}

TEST_CASE("InstrumentModels 31f Una corda ueber die Spur: am Beginn der Note, nicht getreten wie ohne")
''')])
