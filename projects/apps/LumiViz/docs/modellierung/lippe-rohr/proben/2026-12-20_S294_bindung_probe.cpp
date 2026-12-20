/**
 * Probe 34m-10h (S294): der Uebergang von einer Note auf die naechste im laufenden Ton am Kern `lipReed`, Rechenfassung 4.
 *
 * Der Zeitschritt des Kerns (`Blech.cpp`, `simuliere`) ist hier fuer eine Kette aus zwei Noten nachgestellt (ohne Growl,
 * Vokaltrakt, Daempfer, Zufall) und um die Groessen erweitert, die die Herleitung prueft:
 *  - `lippeMs`   die Lippenfrequenz gleitet in so vielen ms von der gestimmten Lippe der ersten auf die der zweiten Note
 *                (geometrisch, als halber Kosinus); 0 = Sprung wie im Kern heute
 *  - `lippejeton` abwaerts gleitet die Lippe so viele ms je Teilton, den sie hinabgeht (Logie 2012 Abb. 4.4: Oktave vom 8. auf
 *                den 4. Teilton in rund 80 ms = 20 ms je Teilton); aufwaerts springt sie
 *  - `druckMs`   der Blasdruck geht in so vielen ms vom Druck der ersten auf den der zweiten Note; < 0 = bleibt der der
 *                ersten Note (Kern heute)
 *  - `zugMs`     der Zug laeuft in so vielen ms auf die Laenge der zweiten Note (halber Kosinus); < 0 = wie der Kern heute
 *                (gleichmaessig mit zugMaxM / zugBewegungS). Ventile immer sofort.
 *  - `zuggesetz` der Zug laeuft so lange, wie die Hand mit dieser Beschleunigung braucht (m/s², erst beschleunigen, dann
 *                bremsen): T = 2 · √(Weg der Hand / a), Weg der Hand = halbe Aenderung der Zusatzlaenge; davon der Anteil
 *                `zugvor` (0 … 1) vor dem Wechsel der Note
 *  - `ventil`    die Zusatzlaenge der Ventile gleitet in so vielen ms (halber Kosinus, ab dem Wechsel); 0 = Sprung (Kern heute)
 *  - `stoss`     weicher Stoss: der Blasdruck sinkt um diesen Anteil (0 … 1) und kommt zurueck, Dauer `stossMs` (Kosinus-Mulde)
 *  - `vor*Ms`    um so viele ms beginnt der Vorgang vor dem Wechsel der Note (Lippe, Druck, Zug, Stoss je eigen)
 *  - `ueber`     die Lippe schiesst um so viele Cent ueber das Ziel und kehrt in `ueberMs` zurueck (nur mit `lippeMs` > 0)
 * Mit `kern` (alles wie der Kern) wird der Lauf gegen `rechneBlechTonGesteuert` geprueft (groesste Abweichung).
 *
 * Aufruf: bindung_probe <blech_ic.txt> <zielordner> <threads> <instrument|alle> <modus> [schluessel=wert …]
 *   modus  info        je spielbarer Taste Zielton, Teilton, Zusatzlaenge, Lippe, Blasdruck
 *          lauf        die Paare mal Staerken mal Fassungen rechnen; je Lauf eine Datei <name>.f32 (abgestrahlt, Kessel im
 *                      Wechsel, float32) und eine Zeile in `index.tsv`
 *   paare=58>65,65>58   e=0.2,0.5,0.9   fassung=<name>:<schluessel>=<wert>:…  (mehrfach)   ab=<s> dauer=<s>
 */
#include "2026-12-18_S286_lippe_gemein.hpp"

#include <atomic>
#include <mutex>
#include <thread>

using namespace lippe;

namespace
{
constexpr double kPi = std::numbers::pi;

struct Fassung
{
    std::string name = "kern";
    double lippeMs = 0.0, vorLippeMs = 0.0;
    double druckMs = -1.0, vorDruckMs = 0.0;
    double zugMs = -1.0, vorZugMs = 0.0;
    double stoss = 0.0, stossMs = 30.0, vorStossMs = 0.0;
    double ueber = 0.0, ueberMs = 40.0;
    /// die Lippe der zweiten Note: 0 = gestimmt; 1 = aus der ersten uebertragen (gleiches Verhaeltnis f_L / Resonanz, nur fuer
    /// den Zug auf demselben Teilton: f_L2 = f_L1 · f2 / f1)
    int lippeArt = 0;
    /// der Zug der zweiten Note: 0 = gestimmt; 1 = auf demselben Teilton wie die erste (Laenge mal f1 / f2)
    int zugArt = 0;
    double zugGesetz = 0.0, zugVor = 0.5;
    double ventilMs = 0.0;
    double lippeJeTon = 0.0;
};

double halbKosinus(double x) { return x <= 0.0 ? 0.0 : x >= 1.0 ? 1.0 : 0.5 - 0.5 * std::cos(kPi * x); }

struct Ergebnis
{
    std::vector<float> roh;  ///< abgestrahlt, Kessel im Wechsel
    double f1 = 0, f2 = 0, p1 = 0, p2 = 0, z1 = 0, z2 = 0, l1 = 0, l2 = 0, abweichung = -1.0;
    bool zugBegrenzt = false;
};

Ergebnis rechne(const BlechSpiel& s, int n1, int n2, double e, const Fassung& o, double abS, double dauerS, int rate, bool pruefe)
{
    Ergebnis r;
    BlechAnschlag a;
    a.kette = {{0.0, n1, zieltonHz(s, n1)}, {abS, n2, zieltonHz(s, n2)}};
    a.expression = e;
    a.haltenS = dauerS + 1.0;
    a.rate = rate;
    const BlechSteuerung st = steuerungAus(s, a);
    const auto frames = static_cast<std::int64_t>(dauerS * rate);
    const double fs = rate, dt = 1.0 / fs;
    const Luft luft = s.luft();
    const std::shared_ptr<const BlechVorbereitet> vb = vorbereitetBei(s, rate);
    const bool modal = s.resonator == Resonator::Modal;
    const double ganz = vb->zusatzGanzM;
    const double laengeGanz = laenge(s.bohrung.eingang) + s.bohrung.zylinderLaengeM + laenge(s.bohrung.rest);
    r.f1 = a.kette[0].hz;
    r.f2 = a.kette[1].hz;
    r.z1 = st.zusatz[0];
    r.z2 = st.zusatz[1];
    r.l1 = st.lippeJeNote[0];
    r.l2 = st.lippeJeNote[1];
    if (o.zugArt == 1 && s.zugMaxM > 0.0)
    {
        // derselbe Teilton: die wirksame Laenge mal f1 / f2 (wie der Bend des Kerns)
        const double l = laengeGanz + r.z1;
        const double z = r.z1 + l * (r.f1 / r.f2 - 1.0);
        r.zugBegrenzt = z < 0.0 || z > s.zugMaxM;
        r.z2 = std::clamp(z, 0.0, s.zugMaxM);
    }
    if (o.lippeArt == 1) r.l2 = r.l1;
    double zugMs = o.zugMs, vorZugMs = o.vorZugMs;
    if (o.zugGesetz > 0.0 && s.zugMaxM > 0.0)
    {
        zugMs = 2.0 * std::sqrt(0.5 * std::abs(r.z2 - r.z1) / o.zugGesetz) * 1e3;
        vorZugMs = o.zugVor * zugMs;
    }
    r.p1 = blasdruck(s, n1, e);
    r.p2 = blasdruck(s, n2, e);
    std::unique_ptr<Wellenschleife> schleife;
    std::unique_ptr<ModalKern> kern;
    std::unique_ptr<Rohrausgang> ausgang;
    double zusatzJetzt = r.z1;
    const auto setzeZusatz = [&](double z) {
        schleife->setzeZylinderLaenge(s.bohrung.zylinderLaengeM + z);
        if (ganz > 0.0) schleife->setzeMischung(std::clamp(z / ganz, 0.0, 1.0));
        schleife->setzeNichtlinear(betaWirksam(s, z), s.schmetternEckHz);
    };
    if (modal)
    {
        kern = std::make_unique<ModalKern>(vb->impedanz);
        ausgang = std::make_unique<Rohrausgang>(vb->ausgang);
    }
    else
    {
        schleife = std::make_unique<Wellenschleife>(vb->glied, vb->zu[0], s.bohrung.zylinderLaengeM + zusatzJetzt, rate, luft);
        if (ganz > 0.0) schleife->setzeZweitSatz(vb->ganz[0]);
        setzeZusatz(zusatzJetzt);
    }
    const double fLa = r.f1 * r.l1, fLb = r.f2 * r.l2;
    double lippeMs = o.lippeMs;
    if (o.lippeJeTon > 0.0) lippeMs = r.f2 < r.f1 ? o.lippeJeTon * std::abs(teiltonAn(s, n1) - teiltonAn(s, n2)) : 0.0;
    double y = st.lippeAnfang > 0.0 ? st.lippeAnfang * ruhespalt(s, fLa) : 0.0, v = 0.0, y2 = 0.0, v2 = 0.0;
    const bool mitQuer = s.lippeQuerStaerke > 0.0;
    const bool mitMasseGesetz = s.lippeMasseBeiHz > 0.0 && s.lippeMasseExponent != 0.0;
    r.roh.assign(static_cast<std::size_t>(frames) * 2, 0.0f);
    std::vector<double> summe(static_cast<std::size_t>(frames), 0.0);
    for (std::int64_t n = 0; n < frames; ++n)
    {
        const double t = static_cast<double>(n) * dt;
        const bool zweite = t >= abS;
        const double env = std::min(1.0, t / std::max(1e-4, s.anblasS));
        // der Blasdruck
        double druck = r.p1;
        if (o.druckMs >= 0.0)
        {
            const double x = o.druckMs > 0.0 ? (t - (abS - o.vorDruckMs * 1e-3)) / (o.druckMs * 1e-3) : (zweite ? 1.0 : 0.0);
            druck = r.p1 + (r.p2 - r.p1) * halbKosinus(x);
        }
        if (o.stoss > 0.0)
        {
            const double x = (t - (abS - o.vorStossMs * 1e-3)) / (o.stossMs * 1e-3);
            if (x > 0.0 && x < 1.0) druck *= 1.0 - o.stoss * (0.5 - 0.5 * std::cos(2.0 * kPi * x));
        }
        druck *= env;
        // die Lippe
        double fL = zweite ? fLb : fLa;
        if (lippeMs > 0.0)
        {
            const double x = (t - (abS - o.vorLippeMs * 1e-3)) / (lippeMs * 1e-3);
            fL = fLa * std::pow(fLb / fLa, halbKosinus(x));
            if (o.ueber != 0.0 && x > 0.0)
            {
                // Ueberschiessen: in der zweiten Haelfte des Gleitens bis `ueber` Cent, danach in `ueberMs` zurueck
                const double nach = (t - (abS - o.vorLippeMs * 1e-3) - lippeMs * 1e-3) / (o.ueberMs * 1e-3);
                const double anteil = nach <= 0.0 ? halbKosinus(x) : nach >= 1.0 ? 0.0 : 0.5 + 0.5 * std::cos(kPi * nach);
                fL *= std::exp2((fLb > fLa ? 1.0 : -1.0) * o.ueber * anteil / 1200.0);
            }
        }
        const double wL = 2.0 * kPi * fL;
        // der Zug
        if (!modal)
        {
            if (s.zugMaxM > 0.0)
            {
                if (zugMs < 0.0)
                {
                    const double ziel = zweite ? r.z2 : r.z1;
                    const double schritt = s.zugMaxM / std::max(1e-3, s.zugBewegungS) * dt;
                    const double vorher = zusatzJetzt;
                    zusatzJetzt = std::clamp(zusatzJetzt + std::clamp(ziel - zusatzJetzt, -schritt, schritt), 0.0, s.zugMaxM);
                    if (zusatzJetzt != vorher) setzeZusatz(zusatzJetzt);
                }
                else
                {
                    const double x = zugMs > 0.0 ? (t - (abS - vorZugMs * 1e-3)) / (zugMs * 1e-3) : (zweite ? 1.0 : 0.0);
                    const double z = r.z1 + (r.z2 - r.z1) * halbKosinus(x);
                    if (z != zusatzJetzt)
                    {
                        zusatzJetzt = z;
                        setzeZusatz(zusatzJetzt);
                    }
                }
            }
            else
            {
                const double ziel = o.ventilMs > 0.0 ? r.z1 + (r.z2 - r.z1) * halbKosinus((t - abS) / (o.ventilMs * 1e-3)) : (zweite ? r.z2 : r.z1);
                if (ziel != zusatzJetzt)
                {
                    zusatzJetzt = ziel;
                    setzeZusatz(zusatzJetzt);
                }
            }
        }
        const double vorherRohr = modal ? kern->vorher() : schleife->vorher();
        const double d = modal ? kern->durchgriff() : schleife->durchgriff();
        const double h = std::max(0.0, mitQuer ? ruhespalt(s, fL) + y + y2 : ruhespalt(s, fL) + y);
        const double kA = s.lippeBreiteM * h * std::sqrt(2.0 / luft.dichte);
        const double x = druck - vorherRohr;
        double u = 0.0;
        if (kA > 0.0)
        {
            const double a2 = kA * kA;
            if (x >= 0.0)
                u = 0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d + 4.0 * a2 * x));
            else
                u = -0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d - 4.0 * a2 * x));
        }
        const double dp = x - d * u;
        const double pLippe = vorherRohr + d * u;
        const double mu = mitMasseGesetz ? lippenMasse(s, fL) : s.lippeMasseJeFlaeche;
        v += dt * (dp / mu - wL / s.lippeGuete * v - wL * wL * y);
        y += dt * v;
        if (mitQuer)
        {
            const double w2 = wL * s.lippeQuerVerhaeltnis;
            const double a2 = s.lippeQuerBeiHz > 0.0 ? querStaerke(s, fL) : s.lippeQuerStaerke;
            v2 += dt * (-a2 * dp / mu - w2 / s.lippeQuerGuete * v2 - w2 * w2 * y2);
            y2 += dt * v2;
        }
        double abgestrahlt = 0.0;
        if (modal)
        {
            kern->nachher(u);
            abgestrahlt = ausgang->schritt(u);
        }
        else
            abgestrahlt = schleife->nachher(u);
        summe[static_cast<std::size_t>(n)] = abgestrahlt;
        r.roh[static_cast<std::size_t>(2 * n)] = static_cast<float>(abgestrahlt);
        r.roh[static_cast<std::size_t>(2 * n + 1)] = static_cast<float>(pLippe);
    }
    if (pruefe)
    {
        BlechInnen innen;
        std::vector<float> mono;
        rechneBlechTonGesteuert(s, a, st, mono, frames, &innen);
        double groesste = 0.0, betrag = 0.0;
        for (std::size_t k = 0; k < summe.size() && k < innen.summe.size(); ++k)
        {
            groesste = std::max(groesste, std::abs(summe[k] - innen.summe[k]));
            betrag = std::max(betrag, std::abs(innen.summe[k]));
        }
        r.abweichung = betrag > 0.0 ? groesste / betrag : groesste;
    }
    return r;
}

std::vector<std::string> teile(const std::string& w, char trenner)
{
    std::vector<std::string> r;
    std::istringstream z(w);
    std::string t;
    while (std::getline(z, t, trenner)) r.push_back(t);
    return r;
}

Fassung fassungAus(const std::string& w)
{
    Fassung o;
    const std::vector<std::string> t = teile(w, ':');
    o.name = t.front();
    for (std::size_t i = 1; i < t.size(); ++i)
    {
        const auto g = t[i].find('=');
        if (g == std::string::npos) continue;
        const std::string k = t[i].substr(0, g);
        const double x = std::atof(t[i].substr(g + 1).c_str());
        if (k == "lippe") o.lippeMs = x;
        if (k == "vorlippe") o.vorLippeMs = x;
        if (k == "druck") o.druckMs = x;
        if (k == "vordruck") o.vorDruckMs = x;
        if (k == "zug") o.zugMs = x;
        if (k == "vorzug") o.vorZugMs = x;
        if (k == "stoss") o.stoss = x;
        if (k == "stossms") o.stossMs = x;
        if (k == "vorstoss") o.vorStossMs = x;
        if (k == "ueber") o.ueber = x;
        if (k == "ueberms") o.ueberMs = x;
        if (k == "lippeart") o.lippeArt = static_cast<int>(x);
        if (k == "zugart") o.zugArt = static_cast<int>(x);
        if (k == "zuggesetz") o.zugGesetz = x;
        if (k == "zugvor") o.zugVor = x;
        if (k == "ventil") o.ventilMs = x;
        if (k == "lippejeton") o.lippeJeTon = x;
    }
    return o;
}
}  // namespace

int main(int argc, char** argv)
{
    if (argc < 6) return 2;
    const std::string bezug = argv[1], ziel = argv[2];
    const unsigned threads = static_cast<unsigned>(std::max(1, std::atoi(argv[3])));
    const std::string nur = argv[4], modus = argv[5];
    setzePoolHoechstens(2);
    std::vector<std::pair<int, int>> paare;
    std::vector<double> es = {0.5};
    std::vector<Fassung> fassungen;
    double abS = -1.0, dauerS = -1.0;
    for (int i = 6; i < argc; ++i)
    {
        const std::string a = argv[i];
        const auto g = a.find('=');
        if (g == std::string::npos) continue;
        const std::string k = a.substr(0, g), w = a.substr(g + 1);
        if (k == "paare")
            for (const std::string& p : teile(w, ','))
            {
                const auto m = p.find('>');
                if (m != std::string::npos) paare.emplace_back(std::atoi(p.substr(0, m).c_str()), std::atoi(p.substr(m + 1).c_str()));
            }
        if (k == "e")
        {
            es.clear();
            for (const std::string& p : teile(w, ',')) es.push_back(std::atof(p.c_str()));
        }
        if (k == "fassung") fassungen.push_back(fassungAus(w));
        if (k == "ab") abS = std::atof(w.c_str());
        if (k == "dauer") dauerS = std::atof(w.c_str());
    }
    if (fassungen.empty()) fassungen.push_back(Fassung{});
    for (const std::string name : {"trombone", "trumpet", "alphorn"})
    {
        if (nur != "alle" && nur != name) continue;
        const BlechSpiel s = spielAus(gestimmteWerte(bezug, name));
        const bool modal = s.resonator == Resonator::Modal;
        if (modus == "info")
        {
            std::printf("\n## %s (zugMax %.3f m, Ventile %zu, Luft %.2f C, rohrGrundHz %.3f)\n", name.c_str(), s.zugMaxM, s.ventilM.size(),
                        s.luftC, s.rohrGrundHz);
            std::printf("| Taste | Hz | Teilton | Naturton | Griff | Zusatz m | Lippe pp / mf / ff (Cent) | Druck pp / mf / ff (Pa) | Anteil |\n|---|---|---|---|---|---|---|---|---|\n");
            for (int n = s.noteMin; n <= s.noteMax; ++n)
            {
                if (!spielbar(s, n)) continue;
                int natur = 0, griff = -1;
                for (const Taste& t : s.tasten)
                    if (t.note == n)
                    {
                        natur = t.naturton;
                        griff = t.griff;
                    }
                const Stelle a = stelle(s, n, 0.0), b = stelle(s, n, 0.5), c = stelle(s, n, 1.0);
                std::printf("| %d | %.2f | %d | %d | %d | %.4f | %+.0f / %+.0f / %+.0f | %.0f / %.0f / %.0f | %.2f |\n", n, zieltonHz(s, n),
                            teiltonAn(s, n), natur, griff, b.zusatz, cent(a.lippe, 1.0), cent(b.lippe, 1.0), cent(c.lippe, 1.0), a.druck, b.druck,
                            c.druck, s.lippenAnteilJeNote.punkte.empty() ? 1.0 : wertAn(s.lippenAnteilJeNote, n, Skala::Linear));
            }
            continue;
        }
        struct Auftrag
        {
            int n1, n2;
            double e;
            Fassung f;
        };
        std::vector<Auftrag> liste;
        for (const auto& [n1, n2] : paare)
            if (spielbar(s, n1) && spielbar(s, n2))
                for (const double e : es)
                    for (const Fassung& f : fassungen) liste.push_back({n1, n2, e, f});
        const double ab = abS > 0.0 ? abS : (modal ? 2.5 : 1.5);
        const double dauer = dauerS > 0.0 ? dauerS : ab + (modal ? 2.5 : 1.5);
        std::atomic<std::size_t> naechster{0};
        std::mutex sperre;
        std::FILE* index = std::fopen((ziel + "/index_" + name + ".tsv").c_str(), "a");
        const auto arbeite = [&] {
            for (;;)
            {
                const std::size_t i = naechster.fetch_add(1);
                if (i >= liste.size()) return;
                const Auftrag& au = liste[i];
                const bool pruefe = au.f.name == "kern";
                const Ergebnis r = rechne(s, au.n1, au.n2, au.e, au.f, ab, dauer, 48000, pruefe);
                char datei[256];
                std::snprintf(datei, sizeof datei, "%s_%d_%d_e%.2f_%s.f32", name.c_str(), au.n1, au.n2, au.e, au.f.name.c_str());
                if (std::FILE* f = std::fopen((ziel + "/" + datei).c_str(), "wb"))
                {
                    std::fwrite(r.roh.data(), sizeof(float), r.roh.size(), f);
                    std::fclose(f);
                }
                const std::lock_guard<std::mutex> lock(sperre);
                std::fprintf(index, "%s\t%s\t%d\t%d\t%.2f\t%s\t%.4f\t%.4f\t%.4f\t%.3f\t%.3f\t%.1f\t%.1f\t%.5f\t%.5f\t%.5f\t%.5f\t%d\t%.3g\n", datei,
                             name.c_str(), au.n1, au.n2, au.e, au.f.name.c_str(), ab, dauer, 48000.0, r.f1, r.f2, r.p1, r.p2, r.z1, r.z2, r.l1, r.l2,
                             r.zugBegrenzt ? 1 : 0, r.abweichung);
                std::fflush(index);
            }
        };
        std::vector<std::thread> faeden;
        for (unsigned t = 0; t < threads; ++t) faeden.emplace_back(arbeite);
        for (std::thread& t : faeden) t.join();
        std::fclose(index);
        std::printf("%s: %zu Laeufe\n", name.c_str(), liste.size());
    }
    return 0;
}
