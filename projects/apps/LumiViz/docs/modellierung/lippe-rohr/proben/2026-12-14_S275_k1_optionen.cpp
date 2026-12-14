/**
 * Probe K1-1 a (S275), Teil 3: die Wege der Abhilfe gegen alle Zielgroessen. Trompete und Posaune, jede spielbare Taste,
 * pp / mf / ff (e = 0 / 0,5 / 1) an der gestimmten Lippe, 3 s, letzte Sekunde gemessen, 48 kHz:
 *   K  Stoss wie der Kern (heute)
 *   F  Flaechenregel als Huelle, am Takt abgetastet
 *   A  Flaechenregel als Huelle mit bandbegrenztem Sprung
 *   B  wie A, dazu jeder Knick des Linienzugs bandbegrenzt (BLAMP)
 *   C  wie B, der Knick aber nur an zusammengeschobenen Fronten (ein Stueck am Knick kuerzer als ein halber Takt)
 *   A* wie A, die Lippe nachgestimmt (Sekante auf 0 Cent, hoechstens vier Laeufe) — was der Stimmer danach taete
 *   L  ohne Schmettern (lineares Rohr)
 * Je Weg: Tasten ueber −40 dB neben den Teiltoenen, Tasten ausserhalb ±10 Cent, ff − pp, Schwerpunkt je Staerke, Spanne
 * der Lautheit ueber den Umfang (BS.1770, je Staerke), pp gegen heute (Pegel, Cent); dazu die Rechenzeit (ein Thread).
 * Aufruf: k1_optionen <blech_ic.txt> [threads]
 */
#include "2026-12-14_S275_k1_schleife.hpp"

#include "AudioCore/Lautheit.hpp"

#include <chrono>

using namespace k1;

namespace
{

struct Punkt
{
    Mass m;
    double lufs = -200.0, lippe = 0.0, vorlaufTakte = 0.0, laufTakte = 0.0;
    std::size_t verworfen = 0;
    double stoesseJePeriode = 0.0;
};

double lufsVon(const std::vector<double>& aus, int rate)
{
    const std::size_t n = static_cast<std::size_t>(2 * rate);
    if (aus.size() < n) return -200.0;
    std::vector<float> stereo(2 * n);
    for (std::size_t i = 0; i < n; ++i)
    {
        const float x = static_cast<float>(0.01 * aus[aus.size() - n + i]);
        stereo[2 * i] = x;
        stereo[2 * i + 1] = x;
    }
    return lumi::audio::messeLautheit(stereo, rate).lufs;
}

double median(std::vector<double> v)
{
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

}  // namespace

int main(int argc, char** argv)
{
    if (argc < 2) return 2;
    setzePoolHoechstens(argc > 2 ? static_cast<unsigned>(std::atoi(argv[2])) : 6);
    constexpr double dauer = 3.0;
    constexpr int rate = 48000;
    constexpr int kWege = 7;
    const char* wege[kWege] = {"K heute", "F Flaeche", "A Huelle+Blep", "A* nachgestimmt", "L linear", "B Blep+Blamp", "C Blamp steil"};
    const double staerken[3] = {0.0, 0.5, 1.0};
    for (const std::string name : {"trumpet", "trombone"})
    {
        const BlechSpiel s = spielAus(gestimmteWerte(argv[1], name));
        const Satz satz = satzBei(s, rate);
        std::vector<int> noten;
        for (const Taste& t : s.tasten) noten.push_back(t.note);
        const std::size_t zahl = noten.size() * 3;
        std::vector<std::array<Punkt, kWege>> p(zahl);
        parallelJe(zahl, [&](std::size_t i) {
            const int note = noten[i / 3];
            const double e = staerken[i % 3];
            const Stelle st = stelle(s, note, e);
            const double ziel = zieltonHz(s, note);
            const auto lauf = [&](Stoss art, double lippe, double betaFaktor) {
                Schalter o;
                o.betaFaktor = betaFaktor;
                const Lauf2 l = rechne2(s, satz, note, lippe, st.zusatz, st.druck, st.anfang, dauer, art, o);
                Punkt r;
                r.m = miss(l, ziel, rate);
                r.lufs = lufsVon(l.aus, rate);
                r.lippe = lippe;
                r.verworfen = l.verworfen;
                r.stoesseJePeriode = r.m.hz > 0.0 ? static_cast<double>(l.stoesse) / (dauer * r.m.hz) : 0.0;
                const double lz = s.bohrung.zylinderLaengeM + st.zusatz;
                const double a = betaWirksam(s, st.zusatz) * betaFaktor / (1.2041 * 343.2);
                r.laufTakte = lz / 343.2 * rate;
                r.vorlaufTakte = r.laufTakte - lz / (343.2 + a * l.pPlusMax) * rate;
                return r;
            };
            p[i][0] = lauf(Stoss::Kern, st.lippe, 1.0);
            p[i][1] = lauf(Stoss::Huelle, st.lippe, 1.0);
            p[i][2] = lauf(Stoss::HuelleBlep, st.lippe, 1.0);
            p[i][4] = lauf(Stoss::Kern, st.lippe, 0.0);
            p[i][5] = lauf(Stoss::HuelleBlamp, st.lippe, 1.0);
            p[i][6] = lauf(Stoss::HuelleBlampSteil, st.lippe, 1.0);
            // nachstimmen: Sekante auf 0 Cent
            Punkt beste = p[i][2];
            if (beste.m.ton && std::abs(beste.m.cent) > 0.5)
            {
                double l0 = st.lippe, c0 = beste.m.cent;
                double l1 = l0 * std::exp2(-c0 / 1200.0);
                for (int k = 0; k < 4; ++k)
                {
                    const Punkt q = lauf(Stoss::HuelleBlep, l1, 1.0);
                    if (!q.m.ton) break;
                    if (std::abs(q.m.cent) < std::abs(beste.m.cent)) beste = q;
                    if (std::abs(q.m.cent) <= 0.5 || q.m.cent == c0) break;
                    const double l2 = l1 - q.m.cent * (l1 - l0) / (q.m.cent - c0);
                    l0 = l1;
                    c0 = q.m.cent;
                    l1 = std::clamp(l2, 0.8 * st.lippe, 1.2 * st.lippe);
                }
            }
            p[i][3] = beste;
        });
        std::printf("\n# %s — je Taste und Staerke: Cent / neben dB / dB Pa / Schwerpunkt, Wege K | F | A | A* | L\n", name.c_str());
        for (std::size_t i = 0; i < zahl; ++i)
        {
            std::printf("%3d %s", noten[i / 3], i % 3 == 0 ? "pp" : (i % 3 == 1 ? "mf" : "ff"));
            for (int w = 0; w < kWege; ++w)
            {
                const Mass& m = p[i][static_cast<std::size_t>(w)].m;
                if (m.ton)
                    std::printf(" | %+6.1f %6.1f %5.1f %5.2f", m.cent, m.neben, m.dbPa, m.schwerpunkt);
                else
                    std::printf(" |   kein Ton (%5.1f)     ", m.dbPa);
            }
            std::printf("\n");
        }
        std::printf("\n## %s — Zusammenfassung (%zu Tasten)\n", name.c_str(), noten.size());
        std::printf("%-16s | ueber -40 dB pp/mf/ff | ueber -30 dB pp/mf/ff | ausser +-10 Cent pp/mf/ff | ff-pp Median / kleinstes dB | Schwerpunkt Median pp/mf/ff | "
                    "Lautheit Spanne pp/mf/ff LU | pp gegen heute dB / Cent (groesste)\n",
                    "Weg");
        for (int w = 0; w < kWege; ++w)
        {
            int ueber40[3] = {0, 0, 0}, ueber30[3] = {0, 0, 0}, cent10[3] = {0, 0, 0};
            std::vector<double> ffpp, sp[3], lufs[3];
            double ppDb = 0.0, ppCent = 0.0;
            for (std::size_t t = 0; t < noten.size(); ++t)
            {
                for (int e = 0; e < 3; ++e)
                {
                    const Punkt& q = p[t * 3 + static_cast<std::size_t>(e)][static_cast<std::size_t>(w)];
                    if (!q.m.ton || q.m.neben > -40.0) ++ueber40[e];
                    if (!q.m.ton || q.m.neben > -30.0) ++ueber30[e];
                    if (!q.m.ton || std::abs(q.m.cent) > 10.0) ++cent10[e];
                    if (q.m.ton) sp[e].push_back(q.m.schwerpunkt);
                    if (q.m.ton) lufs[e].push_back(q.lufs);
                }
                const Punkt& a = p[t * 3][static_cast<std::size_t>(w)];
                const Punkt& c = p[t * 3 + 2][static_cast<std::size_t>(w)];
                if (a.m.ton && c.m.ton) ffpp.push_back(c.m.dbPa - a.m.dbPa);
                const Punkt& h = p[t * 3][0];
                if (a.m.ton && h.m.ton)
                {
                    ppDb = std::max(ppDb, std::abs(a.m.dbPa - h.m.dbPa));
                    ppCent = std::max(ppCent, std::abs(a.m.cent - h.m.cent));
                }
            }
            const auto spanne = [](const std::vector<double>& v) {
                return v.empty() ? 0.0 : *std::max_element(v.begin(), v.end()) - *std::min_element(v.begin(), v.end());
            };
            std::printf("%-16s | %2d / %2d / %2d | %2d / %2d / %2d | %2d / %2d / %2d | %5.1f / %5.1f | %5.2f / %5.2f / %5.2f | %5.1f / %5.1f / %5.1f | %5.2f / %5.2f\n",
                        wege[w], ueber40[0], ueber40[1], ueber40[2], ueber30[0], ueber30[1], ueber30[2], cent10[0], cent10[1], cent10[2],
                        median(ffpp), ffpp.empty() ? 0.0 : *std::min_element(ffpp.begin(), ffpp.end()), median(sp[0]), median(sp[1]),
                        median(sp[2]), spanne(lufs[0]), spanne(lufs[1]), spanne(lufs[2]), ppDb, ppCent);
        }
        // der Vorgriff des bandbegrenzten Sprungs: Laufzeit minus groesster Vorlauf, in Takten
        double knapp = 1e300, lippeWeg = 0.0, stoesseMax = 0.0;
        std::size_t verworfen = 0;
        for (std::size_t i = 0; i < zahl; ++i)
        {
            verworfen += p[i][2].verworfen + p[i][5].verworfen + p[i][6].verworfen;
            stoesseMax = std::max(stoesseMax, p[i][5].stoesseJePeriode);
            knapp = std::min(knapp, p[i][2].laufTakte - p[i][2].vorlaufTakte);
            if (p[i][3].m.ton) lippeWeg = std::max(lippeWeg, std::abs(p[i][3].lippe / p[i][2].lippe - 1.0));
        }
        std::printf("kleinste Laufzeit minus Vorlauf: %.1f Takte (gebraucht 16 + 2); groesste Aenderung der Lippe beim Nachstimmen: %.2f %%\n", knapp,
                    100.0 * lippeWeg);
        // Rechenzeit, ein Thread: 10 s ff an einer mittleren Taste, das Kleinere aus drei Laeufen
        {
            const int note = noten[noten.size() / 2];
            const Stelle st = stelle(s, note, 1.0);
            const auto zeit = [&](Stoss art) {
                double best = 1e300;
                std::size_t stoesse = 0;
                for (int k = 0; k < 3; ++k)
                {
                    const auto t0 = std::chrono::steady_clock::now();
                    const Lauf2 l = rechne2(s, satz, note, st.lippe, st.zusatz, st.druck, st.anfang, 10.0, art);
                    best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
                }
                return best;
            };
            const double tk = zeit(Stoss::Kern), tf = zeit(Stoss::Huelle), ta = zeit(Stoss::HuelleBlep), tc = zeit(Stoss::HuelleBlamp), td = zeit(Stoss::HuelleBlampSteil);
            std::printf("verworfene Beitraege (Vorgriff zu kurz): %zu; Stoesse je Periode hoechstens %.2f; B %.2f %%, C %.2f %% der Echtzeit; ", verworfen,
                        stoesseMax, 10.0 * tc, 10.0 * td);
            double tb = 1e300;
            for (int k = 0; k < 3; ++k)
            {
                const auto t0 = std::chrono::steady_clock::now();
                const Lauf l = rechne(s, note, st.lippe, st.zusatz, st.druck, st.anfang, 10.0, rate);
                tb = std::min(tb, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            }
            std::printf("Rechenzeit Taste %d ff, 10 s Ton, ein Thread: Wellenschleife der Bibliothek %.2f %% der Echtzeit; nachgestellt K %.2f %%, F %.2f %%, A %.2f %%\n",
                        note, 10.0 * tb, 10.0 * tk, 10.0 * tf, 10.0 * ta);
        }
    }
    return 0;
}
