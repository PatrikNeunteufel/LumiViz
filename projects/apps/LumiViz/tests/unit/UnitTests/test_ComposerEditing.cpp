/**
 ****************************************************************************************
 * @file   test_ComposerBearbeiten.cpp
 * @brief  Composer, Stufe C3a: Clips verschieben, an den Kanten ziehen, loeschen
 *         (docs/ui/Composer_Konzept.md §6)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Reines Modell, kein Fenster. Je Art des Zusammenstosses (anhalten, kuerzen,
 * schieben) das Verschieben und beide Kanten; nach jedem Schritt gilt: die
 * Clips eines Kanals sind sortiert und ueberlappen nicht.
 *
 * Rueckbau (Konzept §12): diese Datei loeschen, Zeile in Source.cmake nehmen.
 ****************************************************************************************
 */

#include <doctest.h>

#include "composer/Editing.hpp"
#include "composer/Composition.hpp"

#include <QJsonArray>
#include <QJsonObject>

#include <utility>
#include <vector>

using namespace lumi::composer;

namespace
{

VisualClip clip(const char* name, std::int64_t start, std::int64_t ende)
{
    VisualClip c;
    c.file = QString::fromLatin1(name);
    c.startMs = start;
    c.endMs = ende;
    return c;
}

/// Ein Kanal: A 0–10 s, B 20–30 s, C 30–45 s (B und C stossen aneinander).
Composition probe()
{
    Channel k;
    k.name = QStringLiteral("CH1");
    k.clips = {clip("A", 0, 10000), clip("B", 20000, 30000), clip("C", 30000, 45000)};
    Composition komposition;
    komposition.channels = {k};
    return komposition;
}

const std::vector<VisualClip>& clips(const Composition& k)
{
    return k.channels[0].clips;
}

/// Name, Start, Ende je Clip — als Text, damit ein Fehlschlag lesbar ist.
QString bild(const Composition& k)
{
    QStringList teile;
    for (const VisualClip& c : clips(k))
        teile << QStringLiteral("%1[%2,%3)").arg(c.file).arg(c.startMs).arg(c.endMs);
    return teile.join(QLatin1Char(' '));
}

bool geordnet(const Composition& k)
{
    std::int64_t frei = 0;
    for (const VisualClip& c : clips(k))
    {
        if (c.startMs < frei || c.endMs <= c.startMs) return false;
        frei = c.endMs;
    }
    return true;
}

}  // namespace

TEST_SUITE("ComposerBearbeiten")
{
    TEST_CASE("C3a anhalten: der Clip landet in der naechsten Luecke, Kanten gehen nur bis an den Nachbarn")
    {
        Composition k = probe();
        CHECK(moveClip(k, 0, 0, 5000) == 0);  // freie Stelle
        CHECK(bild(k) == QStringLiteral("A[5000,15000) B[20000,30000) C[30000,45000)"));

        CHECK(moveClip(k, 0, 0, 15000) == 0);  // wuerde B treffen: buendig davor
        CHECK(bild(k) == QStringLiteral("A[10000,20000) B[20000,30000) C[30000,45000)"));

        CHECK(moveClip(k, 0, 0, 40000) == 2);  // ueber die Nachbarn hinweg: hinter C
        CHECK(bild(k) == QStringLiteral("B[20000,30000) C[30000,45000) A[45000,55000)"));

        CHECK(moveClip(k, 0, 2, -700) == 0);  // nicht vor den Anfang
        CHECK(bild(k) == QStringLiteral("A[0,10000) B[20000,30000) C[30000,45000)"));

        // zwischen B und C ist keine Luecke: C nach 22 s geht in die Luecke davor
        CHECK(moveClip(k, 0, 2, 22000) == 2);
        CHECK(bild(k) == QStringLiteral("A[0,10000) B[20000,30000) C[30000,45000)"));
        k = probe();
        k.channels[0].clips[1] = clip("B", 26000, 30000);  // Luecke 10–26 s, C ist 15 s lang
        CHECK(moveClip(k, 0, 2, 12000) == 1);
        CHECK(bild(k) == QStringLiteral("A[0,10000) C[11000,26000) B[26000,30000)"));
        CHECK(geordnet(k));

        // Kanten
        k = probe();
        CHECK(dragEdge(k, 0, 0, false, 25000) == 0);  // rechte Kante von A: bis an B
        CHECK(bild(k) == QStringLiteral("A[0,20000) B[20000,30000) C[30000,45000)"));
        CHECK(dragEdge(k, 0, 0, false, 50) == 0);  // nicht kuerzer als das Mindestmass
        CHECK(clips(k)[0].endMs == kMinClipMs);
        k = probe();
        CHECK(dragEdge(k, 0, 1, true, 5000) == 1);  // linke Kante von B: bis an A
        CHECK(bild(k) == QStringLiteral("A[0,10000) B[10000,30000) C[30000,45000)"));
        CHECK(dragEdge(k, 0, 1, true, 99999) == 1);
        CHECK(clips(k)[1].startMs == 30000 - kMinClipMs);
        CHECK(dragEdge(k, 0, 2, false, 90000) == 2);  // der letzte Clip waechst frei
        CHECK(clips(k)[2].endMs == 90000);
        CHECK(dragEdge(k, 0, 0, true, -5) == 0);
        CHECK(clips(k)[0].startMs == 0);
        CHECK(geordnet(k));
    }

    TEST_CASE("C3a kuerzen: der gezogene Clip gewinnt, der Nachbar weicht")
    {
        Composition k = probe();
        CHECK(moveClip(k, 0, 0, 15000, Collision::Shorten) == 0);  // B vorn gekuerzt
        CHECK(bild(k) == QStringLiteral("A[15000,25000) B[25000,30000) C[30000,45000)"));

        k = probe();
        CHECK(moveClip(k, 0, 0, 20000, Collision::Shorten) == 0);  // B ganz ueberdeckt
        CHECK(bild(k) == QStringLiteral("A[20000,30000) C[30000,45000)"));

        k = probe();
        CHECK(moveClip(k, 0, 0, 32000, Collision::Shorten) == 2);  // mitten in C: der vordere Teil bleibt
        CHECK(bild(k) == QStringLiteral("B[20000,30000) C[30000,32000) A[32000,42000)"));

        k = probe();
        CHECK(moveClip(k, 0, 1, 5000, Collision::Shorten) == 1);  // A hinten gekuerzt
        CHECK(bild(k) == QStringLiteral("A[0,5000) B[5000,15000) C[30000,45000)"));

        // ein Rest unter dem Mindestmass verschwindet
        k = probe();
        CHECK(moveClip(k, 0, 1, 50, Collision::Shorten) == 0);
        CHECK(bild(k) == QStringLiteral("B[50,10050) C[30000,45000)"));

        // Kanten
        k = probe();
        CHECK(dragEdge(k, 0, 0, false, 25000, Collision::Shorten) == 0);
        CHECK(bild(k) == QStringLiteral("A[0,25000) B[25000,30000) C[30000,45000)"));
        k = probe();
        CHECK(dragEdge(k, 0, 2, true, 4000, Collision::Shorten) == 1);  // C schluckt B, kuerzt A
        CHECK(bild(k) == QStringLiteral("A[0,4000) C[4000,45000)"));
        CHECK(geordnet(k));
    }

    TEST_CASE("C3a schieben: die Nachbarn ruecken mit, ihre Laenge bleibt")
    {
        Composition k = probe();
        CHECK(moveClip(k, 0, 0, 15000, Collision::Move) == 0);  // B und C ruecken nach
        CHECK(bild(k) == QStringLiteral("A[15000,25000) B[25000,35000) C[35000,50000)"));

        k = probe();
        CHECK(moveClip(k, 0, 0, 5000, Collision::Move) == 0);  // niemand im Weg
        CHECK(bild(k) == QStringLiteral("A[5000,15000) B[20000,30000) C[30000,45000)"));

        // nach links: B und A weichen, am Anfang ist Schluss — C kommt nur bis 20 s
        k = probe();
        CHECK(moveClip(k, 0, 2, 5000, Collision::Move) == 2);
        CHECK(bild(k) == QStringLiteral("A[0,10000) B[10000,20000) C[20000,35000)"));

        k = probe();
        CHECK(moveClip(k, 0, 2, 25000, Collision::Move) == 2);  // nur B weicht
        CHECK(bild(k) == QStringLiteral("A[0,10000) B[15000,25000) C[25000,40000)"));

        // Kanten
        k = probe();
        CHECK(dragEdge(k, 0, 0, false, 25000, Collision::Move) == 0);
        CHECK(bild(k) == QStringLiteral("A[0,25000) B[25000,35000) C[35000,50000)"));
        k = probe();
        CHECK(dragEdge(k, 0, 2, true, 25000, Collision::Move) == 2);
        CHECK(bild(k) == QStringLiteral("A[0,10000) B[15000,25000) C[25000,45000)"));
        k = probe();
        CHECK(dragEdge(k, 0, 2, true, 5000, Collision::Move) == 2);  // am Anfang ist Schluss
        CHECK(bild(k) == QStringLiteral("A[0,10000) B[10000,20000) C[20000,45000)"));
        CHECK(geordnet(k));
    }

    TEST_CASE("C3a Pegelkurve: beim Ziehen einer Kante bleiben Ein- und Ausblendung an ihrer Kante")
    {
        Composition k;
        Channel kanal;
        kanal.clips = {clip("A", 10000, 30000)};
        kanal.clips[0].setFades(3000, 5000);
        k.channels = {kanal};
        const auto pegel = [&k](std::int64_t imClip) { return clips(k)[0].levelAt(imClip); };
        REQUIRE(pegel(0) == doctest::Approx(0.0));
        REQUIRE(pegel(3000) == doctest::Approx(1.0));
        REQUIRE(pegel(15000) == doctest::Approx(1.0));
        REQUIRE(pegel(20000) == doctest::Approx(0.0));

        // rechte Kante hinaus: 30 s lang — die Ausblendung sitzt weiter am Ende
        REQUIRE(dragEdge(k, 0, 0, false, 40000) == 0);
        CHECK(pegel(0) == doctest::Approx(0.0));
        CHECK(pegel(3000) == doctest::Approx(1.0));
        CHECK(pegel(20000) == doctest::Approx(1.0));  // wo vorher das Ende war
        CHECK(pegel(25000) == doctest::Approx(1.0));
        CHECK(pegel(27500) == doctest::Approx(0.5));
        CHECK(pegel(30000) == doctest::Approx(0.0));

        // linke Kante hinein: 26 s lang — die Einblendung beginnt am neuen Anfang
        REQUIRE(dragEdge(k, 0, 0, true, 14000) == 0);
        CHECK(clips(k)[0].startMs == 14000);
        CHECK(pegel(0) == doctest::Approx(0.0));
        CHECK(pegel(1500) == doctest::Approx(0.5));
        CHECK(pegel(3000) == doctest::Approx(1.0));
        CHECK(pegel(21000) == doctest::Approx(1.0));
        CHECK(pegel(26000) == doctest::Approx(0.0));

        // verschieben: die Kurve wandert unveraendert mit
        REQUIRE(moveClip(k, 0, 0, 2000) == 0);
        CHECK(clips(k)[0].in.durationMs == 3000);
        CHECK(clips(k)[0].out.durationMs == 5000);
        CHECK(pegel(1500) == doctest::Approx(0.5));
        CHECK(pegel(26000) == doctest::Approx(0.0));

        // kuerzer als beide Blenden zusammen (4 s fuer 3 s + 5 s): sie teilen den
        // Clip im Verhaeltnis 3 : 5 — die eingestellten Dauern bleiben (Entscheid S96)
        REQUIRE(dragEdge(k, 0, 0, false, 6000) == 0);
        CHECK(clips(k)[0].durationMs() == 4000);
        CHECK(clips(k)[0].in.durationMs == 3000);
        CHECK(clips(k)[0].out.durationMs == 5000);
        const Distribution v = clips(k)[0].distribution();
        CHECK(v.in.toMs == 1500);
        CHECK(v.out.fromMs == 1500);
        CHECK(v.in.compressed);
        CHECK(v.out.compressed);
        CHECK(pegel(750) == doctest::Approx(0.5));
        CHECK(pegel(1500) == doctest::Approx(1.0));
        CHECK(pegel(2750) == doctest::Approx(0.5));

        // wieder laenger: die Blenden kommen in ihrer eingestellten Groesse zurueck
        REQUIRE(dragEdge(k, 0, 0, false, 30000) == 0);
        CHECK(pegel(3000) == doctest::Approx(1.0));
        CHECK(pegel(1500) == doctest::Approx(0.5));
        CHECK(pegel(28000 - 2500) == doctest::Approx(0.5));

        // den sichtbaren Stand festschreiben: nur, was gestaucht ist
        REQUIRE(dragEdge(k, 0, 0, false, 6000) == 0);
        VisualClip fest = clips(k)[0];
        bakeLength(fest);
        CHECK(fest.in.durationMs == 1500);
        CHECK(fest.out.durationMs == 2500);
        CHECK(fest.levelAt(750) == doctest::Approx(0.5));
        VisualClip frei = clip("A", 0, 20000);
        frei.setFades(3000, 5000);
        bakeLength(frei);
        CHECK(frei.in.durationMs == 3000);
        CHECK(frei.out.durationMs == 5000);
    }

    TEST_CASE("C3a Kanal wechseln: der Clip zieht in einen anderen Kanal um, mit derselben Regel am Nachbarn")
    {
        const auto mitZweitem = [] {
            Composition k = probe();
            Channel zweiter;
            zweiter.name = QStringLiteral("CH2");
            zweiter.clips = {clip("X", 5000, 25000)};
            k.channels.push_back(zweiter);
            return k;
        };
        const auto ch2 = [](const Composition& k) {
            QStringList teile;
            for (const VisualClip& c : k.channels[1].clips)
                teile << QStringLiteral("%1[%2,%3)").arg(c.file).arg(c.startMs).arg(c.endMs);
            return teile.join(QLatin1Char(' '));
        };

        // anhalten: vor X ist kein Platz fuer 10 s — also dahinter
        Composition k = mitZweitem();
        CHECK(shiftClip(k, 0, 0, 1, 0) == 1);
        CHECK(bild(k) == QStringLiteral("B[20000,30000) C[30000,45000)"));
        CHECK(ch2(k) == QStringLiteral("X[5000,25000) A[25000,35000)"));

        // freie Stelle im Zielkanal
        k = mitZweitem();
        CHECK(shiftClip(k, 0, 2, 1, 30000) == 1);  // C 30–45 s
        CHECK(bild(k) == QStringLiteral("A[0,10000) B[20000,30000)"));
        CHECK(ch2(k) == QStringLiteral("X[5000,25000) C[30000,45000)"));

        // kuerzen: X weicht
        k = mitZweitem();
        CHECK(shiftClip(k, 0, 0, 1, 0, Collision::Shorten) == 0);
        CHECK(ch2(k) == QStringLiteral("A[0,10000) X[10000,25000)"));

        // schieben: X rueckt nach rechts bzw. nach links
        k = mitZweitem();
        CHECK(shiftClip(k, 0, 0, 1, 0, Collision::Move) == 0);
        CHECK(ch2(k) == QStringLiteral("A[0,10000) X[10000,30000)"));
        k = mitZweitem();
        CHECK(shiftClip(k, 0, 1, 1, 20000, Collision::Move) == 1);  // B 20–30 s
        CHECK(ch2(k) == QStringLiteral("X[0,20000) B[20000,30000)"));
        CHECK(bild(k) == QStringLiteral("A[0,10000) C[30000,45000)"));

        // die Kurve wandert mit
        k = mitZweitem();
        k.channels[0].clips[0].setFades(2000, 2000);
        REQUIRE(shiftClip(k, 0, 0, 1, 40000) == 1);
        CHECK(k.channels[1].clips[1].in.durationMs == 2000);
        CHECK(k.channels[1].clips[1].levelAt(1000) == doctest::Approx(0.5));

        // Zielkanal, den es nicht gibt, oder ein Audio-Kanal: nichts aendert sich
        k = mitZweitem();
        const Composition vorher = k;
        CHECK(shiftClip(k, 0, 0, 2, 0) == -1);
        CHECK(shiftClip(k, 0, 0, -1, 0) == -1);
        CHECK(same(k, vorher));
        Channel ton;
        ton.art = ChannelKind::Audio;
        k.channels.push_back(ton);
        CHECK(shiftClip(k, 0, 0, 2, 0) == -1);
        CHECK(k.channels[0].clips.size() == 3);
    }

    TEST_CASE("C3a Ende (Befund Patrik S95): das Ende folgt dem letzten Clip — ausser es ist fest gesetzt")
    {
        // Eine Datei, deren Laenge genau das Ende des letzten Clips ist (wie
        // composer_demo.lvcomp), sagt damit nichts Eigenes: das Ende folgt.
        Composition k = probe();
        k.lengthMs = 45000;
        Composition gelesen;
        REQUIRE(fromJson(alsJson(k), gelesen));
        CHECK(gelesen.lengthMs == 0);
        CHECK(gelesen.length() == 45000);
        REQUIRE(dragEdge(gelesen, 0, 2, false, 38000) == 2);  // der letzte Clip wird kuerzer
        CHECK(gelesen.length() == 38000);                        // — das Ende kommt mit
        REQUIRE(deleteClip(gelesen, 0, 2));
        CHECK(gelesen.length() == 30000);

        // Eine Laenge UEBER das Ende des letzten Clips hinaus ist gewollt: sie bleibt fest.
        k.lengthMs = 60000;
        REQUIRE(fromJson(alsJson(k), gelesen));
        CHECK(gelesen.lengthMs == 60000);
        REQUIRE(dragEdge(gelesen, 0, 2, false, 38000) == 2);
        CHECK(gelesen.length() == 60000);
        // ... und waechst nur, wenn ein Clip darueber hinausragt
        REQUIRE(dragEdge(gelesen, 0, 2, false, 70000) == 2);
        CHECK(gelesen.length() == 70000);

        // Eine Laenge VOR dem Ende des letzten Clips schneidet ab — auch gewollt.
        k.lengthMs = 40000;
        REQUIRE(fromJson(alsJson(k), gelesen));
        CHECK(gelesen.lengthMs == 40000);
    }

    TEST_CASE("C3b Neues hinein: ein Clip faellt in den Kanal, Kanaele entstehen und gehen")
    {
        // anhalten: in freier Flaeche reicht der neue Clip hoechstens bis zum naechsten
        Composition k = probe();  // A 0–10, B 20–30, C 30–45
        CHECK(insertClip(k, 0, QStringLiteral("N"), 12000) == 1);
        CHECK(bild(k) == QStringLiteral("A[0,10000) N[12000,20000) B[20000,30000) C[30000,45000)"));
        k = probe();
        CHECK(insertClip(k, 0, QStringLiteral("N"), 50000) == 3);  // hinter allem: volle 20 s
        CHECK(clips(k)[3].startMs == 50000);
        CHECK(clips(k)[3].endMs == 50000 + kNewClipMs);
        CHECK(clips(k)[3].isFullLevel());
        k = probe();
        CHECK(insertClip(k, 0, QStringLiteral("N"), 25000) == 3);  // auf B: die naechste Luecke, die 20 s fasst
        CHECK(clips(k)[3].startMs == 45000);
        k = probe();
        CHECK(insertClip(k, 0, QStringLiteral("N"), 12000, 5000) == 1);  // eigene Laenge
        CHECK(clips(k)[1].endMs == 17000);

        // kuerzen und schieben wie beim Verschieben
        k = probe();
        CHECK(insertClip(k, 0, QStringLiteral("N"), 5000, 20000, Collision::Shorten) == 1);
        CHECK(bild(k) == QStringLiteral("A[0,5000) N[5000,25000) B[25000,30000) C[30000,45000)"));
        k = probe();
        CHECK(insertClip(k, 0, QStringLiteral("N"), 12000, 20000, Collision::Move) == 1);
        CHECK(bild(k) == QStringLiteral("A[0,10000) N[12000,32000) B[32000,42000) C[42000,57000)"));
        CHECK(geordnet(k));

        // den Kanal gibt es nicht, oder er ist ein Audio-Kanal
        const Composition vorher = k;
        CHECK(insertClip(k, 4, QStringLiteral("N"), 0) == -1);
        CHECK(insertClip(k, -1, QStringLiteral("N"), 0) == -1);
        CHECK(same(k, vorher));

        // eine neue Komposition: ein leerer Kanal, das Ende folgt den Clips
        Composition neu = newComposition();
        REQUIRE(neu.channels.size() == 1);
        CHECK(neu.channels[0].name == QStringLiteral("CH1"));
        CHECK(neu.channels[0].art == ChannelKind::Visual);
        CHECK(neu.channels[0].an);
        CHECK(neu.lengthMs == 0);
        CHECK(neu.length() == 0);
        CHECK(insertClip(neu, 0, QStringLiteral("N"), 3000) == 0);
        CHECK(neu.length() == 3000 + kNewClipMs);

        // Kanaele: der Name ist die kleinste freie Nummer — oder der gewuenschte
        CHECK(insertChannel(neu) == 1);
        CHECK(neu.channels[1].name == QStringLiteral("CH2"));
        CHECK(insertChannel(neu, QStringLiteral("Sterne")) == 2);
        CHECK(deleteChannel(neu, 0));  // samt seinem Clip
        CHECK(neu.length() == 0);
        CHECK(insertChannel(neu) == 2);
        CHECK(neu.channels[2].name == QStringLiteral("CH1"));
        CHECK_FALSE(deleteChannel(neu, 3));
        CHECK_FALSE(deleteChannel(neu, -1));
        Channel ton;
        ton.art = ChannelKind::Audio;
        neu.channels.push_back(ton);
        CHECK(insertClip(neu, 3, QStringLiteral("N"), 0) == -1);
    }

    TEST_CASE("C4 Blenden: Laenge und Form je Seite, Bézier mit zwei Anfassern, lesen und schreiben")
    {
        // --- die Bézier-Kurve selbst
        CHECK(bezierValue(kDefaultBezier, 0.0) == doctest::Approx(0.0).epsilon(0.001));
        CHECK(bezierValue(kDefaultBezier, 1.0) == doctest::Approx(1.0).epsilon(0.001));
        CHECK(bezierValue(kDefaultBezier, 0.5) == doctest::Approx(0.5).epsilon(0.001));  // S-Kurve: symmetrisch
        CHECK(bezierValue(kDefaultBezier, 0.2) < 0.2);
        CHECK(bezierValue(kDefaultBezier, 0.8) > 0.8);
        const BezierHandles gerade = {1.0 / 3.0, 1.0 / 3.0, 2.0 / 3.0, 2.0 / 3.0};
        for (const double t : {0.1, 0.37, 0.5, 0.9})
            CHECK(bezierValue(gerade, t) == doctest::Approx(t).epsilon(0.001));  // Anfasser auf der Geraden: linear
        double zuletzt = 0.0;
        for (int i = 0; i <= 50; ++i)  // steigt stetig
        {
            const double w = bezierValue({0.9, 0.1, 0.2, 0.7}, i / 50.0);
            CHECK(w >= zuletzt - 1e-9);
            zuletzt = w;
        }
        CHECK(bezierValue({5.0, -3.0, -2.0, 9.0}, 0.5) >= 0.0);  // Unsinn wird geklemmt
        // ohne Anfasser laeuft die Form linear; mit dem Punkt gilt die Kurve
        CHECK(curveValue(CurveShape::Bezier, 0.3) == doctest::Approx(0.3));
        ShapePoint punkt{0.0, 0.0, CurveShape::Bezier, kDefaultBezier};
        CHECK(curveValue(punkt, 0.2) == doctest::Approx(bezierValue(kDefaultBezier, 0.2)));
        punkt.form = CurveShape::SCurve;
        CHECK(curveValue(punkt, 0.2) == doctest::Approx(curveValue(CurveShape::SCurve, 0.2)));

        // --- Blenden lesen und setzen
        VisualClip c = clip("A", 10000, 30000);
        Fades b;
        REQUIRE(readFades(c, b));  // keine Kurve: keine Blenden
        CHECK(b.fadeInMs == 0);
        CHECK(b.fadeOutMs == 0);

        Fades soll;
        soll.fadeInMs = 3000;
        soll.fadeOutMs = 5000;
        soll.fadeInShape = CurveShape::Bezier;
        soll.fadeInBezier = {0.1, 0.8, 0.5, 1.0};
        soll.fadeOutShape = CurveShape::EaseOut;
        setFades(c, soll);
        REQUIRE(readFades(c, b));
        CHECK(b.fadeInMs == 3000);
        CHECK(b.fadeOutMs == 5000);
        CHECK(b.fadeInShape == CurveShape::Bezier);
        CHECK(b.fadeInBezier == soll.fadeInBezier);
        CHECK(b.fadeOutShape == CurveShape::EaseOut);
        CHECK(c.levelAt(0) == doctest::Approx(0.0));
        CHECK(c.levelAt(1500) == doctest::Approx(bezierValue(soll.fadeInBezier, 0.5)));
        CHECK(c.levelAt(1500) > 0.7);  // diese Kurve steigt frueh
        CHECK(c.levelAt(10000) == doctest::Approx(1.0));
        // die Ausblendung ist dieselbe Form, rueckwaerts gelesen (Entscheid S96)
        CHECK(c.levelAt(17500) == doctest::Approx(curveValue(CurveShape::EaseOut, 0.5)));
        CHECK(c.levelAt(20000) == doctest::Approx(0.0));

        // nur eine Seite; zusammen laenger als der Clip; keine
        soll = Fades{};
        soll.fadeOutMs = 4000;
        setFades(c, soll);
        REQUIRE(readFades(c, b));
        CHECK(b.fadeInMs == 0);
        CHECK(b.fadeOutMs == 4000);
        soll.fadeInMs = 15000;
        soll.fadeOutMs = 15000;  // zusammen laenger als der Clip
        setFades(c, soll);
        REQUIRE(readFades(c, b));
        CHECK(b.fadeInMs == 15000);  // eingestellt bleibt eingestellt ...
        CHECK(b.fadeOutMs == 15000);
        CHECK(c.distribution().in.toMs == 10000);  // ... gestaucht wird beim Rechnen
        CHECK(c.levelAt(5000) == doctest::Approx(0.5));
        setFades(c, Fades{});
        CHECK(c.isFullLevel());

        // die Fassung am Clip schreibt dasselbe
        c.setFades(2000, 2000, CurveShape::SCurve);
        REQUIRE(readFades(c, b));
        CHECK(b.fadeInMs == 2000);
        CHECK(b.fadeInShape == CurveShape::SCurve);
        CHECK(b.fadeOutShape == CurveShape::SCurve);
        // beim Ziehen einer Kante bleiben die Blenden: die Griffe gibt es weiter
        Composition k;
        Channel kanal;
        kanal.clips = {c};
        k.channels = {kanal};
        REQUIRE(dragEdge(k, 0, 0, false, 50000) == 0);
        REQUIRE(readFades(clips(k)[0], b));
        CHECK(b.fadeInMs == 2000);
        CHECK(b.fadeOutMs == 2000);

        // eine Form mit eigenen Punkten zeigt sich nicht als einfache Blende
        c.in.form.points.insert(c.in.form.points.begin() + 1, ShapePoint{0.5, 0.8});
        CHECK_FALSE(readFades(c, b));

        // --- Grundpegel und Stuecke (Entscheide S96): alle Teile sind freiwillig
        VisualClip d = clip("D", 0, 10000);
        d.baseLevel = 0.0;  // dunkel — und nur im Buckel zu sehen
        d.pieces = {ClipSegment{0.5, 2000, true, dip()}};
        CHECK(d.levelAt(0) == doctest::Approx(0.0));
        CHECK(d.levelAt(4000) == doctest::Approx(0.0));
        CHECK(d.levelAt(5000) == doctest::Approx(1.0));
        CHECK(d.levelAt(4500) == doctest::Approx(0.5));  // S-Kurve: zur Haelfte halb
        CHECK(d.levelAt(9999) == doctest::Approx(0.0));
        d.baseLevel = 1.0;
        d.pieces[0].flipped = false;  // die Delle im vollen Pegel
        CHECK(d.levelAt(3999) == doctest::Approx(1.0));
        CHECK(d.levelAt(5000) == doctest::Approx(0.0));
        d.baseLevel = 0.5;  // von der Mitte aus: Delle nach unten, Buckel nach oben
        CHECK(d.levelAt(5000) == doctest::Approx(0.0));
        CHECK(d.levelAt(1000) == doctest::Approx(0.5));
        d.pieces[0].flipped = true;
        CHECK(d.levelAt(5000) == doctest::Approx(1.0));
        CHECK(d.levelAt(4000) == doctest::Approx(0.5));  // am Rand ohne Sprung
        d.setFades(1000, 0);  // die Blende laeuft bis zum Grundpegel
        CHECK(d.levelAt(500) == doctest::Approx(0.25));
        CHECK(d.levelAt(1000) == doctest::Approx(0.5));

        // --- alte Dateien: die Punktliste wird uebersetzt, der Verlauf bleibt
        VisualClip alt = clip("A", 0, 20000);
        fromOldPoints(alt, {{0, 0.0, CurveShape::EaseIn}, {4000, 1.0}, {15000, 1.0, CurveShape::EaseIn},
                              {20000, 0.0}});
        CHECK(alt.in.durationMs == 4000);
        CHECK(alt.out.durationMs == 5000);
        CHECK(alt.pieces.empty());
        CHECK(alt.levelAt(2000) == doctest::Approx(0.25));
        CHECK(alt.levelAt(17500) == doctest::Approx(0.75));  // fiel mit Ease in: 1 − 0.25
        const BezierHandles griffe = {0.1, 0.8, 0.5, 1.0};
        fromOldPoints(alt, {{16000, 1.0, CurveShape::Bezier, griffe}, {20000, 0.0}});
        CHECK(alt.levelAt(17000) == doctest::Approx(1.0 - bezierValue(griffe, 0.25)).epsilon(0.001));
        fromOldPoints(alt, {{16000, 1.0, CurveShape::Exponential}, {20000, 0.0}});
        CHECK(alt.levelAt(18000) == doctest::Approx(1.0 - 0.125).epsilon(0.001));
        fromOldPoints(alt, {{16000, 1.0, CurveShape::Hold}, {20000, 0.0}});
        CHECK(alt.levelAt(19999) == doctest::Approx(1.0));
        // jede andere Kurve: ein Stueck ueber den ganzen Clip
        fromOldPoints(alt, {{0, 0.0}, {4000, 1.0}, {9000, 0.2}, {12000, 1.0}, {20000, 0.0}});
        CHECK(alt.in.durationMs == 0);
        REQUIRE(alt.pieces.size() == 1);
        CHECK(alt.pieces[0].extentMs == 20000);
        CHECK(alt.levelAt(2000) == doctest::Approx(0.5));
        CHECK(alt.levelAt(9000) == doctest::Approx(0.2));
        CHECK(alt.levelAt(16000) == doctest::Approx(0.5));
        fromOldPoints(alt, {{5000, 0.3}, {10000, 0.9}});
        CHECK(alt.levelAt(0) == doctest::Approx(0.3));  // vor dem ersten Punkt: dessen Pegel
        CHECK(alt.levelAt(7500) == doctest::Approx(0.6));
        CHECK(alt.levelAt(19000) == doctest::Approx(0.9));
        fromOldPoints(alt, {});
        CHECK(alt.isFullLevel());

        // --- Datei: die Anfasser stehen nur bei Bézier-Punkten; ohne Feld gilt die Vorgabe
        soll = Fades{};
        soll.fadeInMs = 3000;
        soll.fadeInShape = CurveShape::Bezier;
        soll.fadeInBezier = {0.25, 0.5, 0.75, 0.125};
        c = clip("A", 0, 20000);
        setFades(c, soll);
        c.baseLevel = 0.75;
        c.pieces = {ClipSegment{0.6, 2500, true, dip()}};
        kanal.clips = {c};
        k.channels = {kanal};
        const QJsonObject json = alsJson(k);
        const QJsonObject clipJson = json.value(QStringLiteral("channels")).toArray().at(0).toObject()
                                         .value(QStringLiteral("clips")).toArray().at(0).toObject();
        CHECK_FALSE(clipJson.contains(QStringLiteral("levels")));   // die alte Punktliste gibt es nicht mehr
        CHECK_FALSE(clipJson.contains(QStringLiteral("fadeOut")));  // nur, was der Clip hat
        CHECK(clipJson.value(QStringLiteral("base")).toDouble() == doctest::Approx(0.75));
        CHECK(clipJson.value(QStringLiteral("fadeIn")).toObject().value(QStringLiteral("ms")).toDouble() ==
              doctest::Approx(3000.0));
        CHECK(clipJson.value(QStringLiteral("shapes")).toArray().size() == 1);
        const QJsonArray punkte = clipJson.value(QStringLiteral("fadeIn")).toObject()
                                      .value(QStringLiteral("shape")).toObject()
                                      .value(QStringLiteral("points")).toArray();
        REQUIRE(punkte.size() == 2);
        CHECK(punkte.at(0).toObject().value(QStringLiteral("curve")).toInt() == 6);
        CHECK(punkte.at(0).toObject().value(QStringLiteral("bezier")).toArray().size() == 4);
        CHECK_FALSE(punkte.at(1).toObject().contains(QStringLiteral("bezier")));
        Composition gelesen;
        REQUIRE(fromJson(json, gelesen));
        REQUIRE(readFades(gelesen.channels[0].clips[0], b));
        CHECK(b.fadeInShape == CurveShape::Bezier);
        CHECK(b.fadeInBezier == soll.fadeInBezier);
        CHECK(same(gelesen, k));
        CHECK(QString::fromLatin1(curveShapeName(CurveShape::Bezier)) == QStringLiteral("Bezier"));
    }

    TEST_CASE("C4 Stuecke: anlegen, finden, schieben und in der Weite ziehen — sie halten an den Nachbarn an")
    {
        VisualClip c = clip("A", 10000, 30000);  // 20 s
        c.setFades(3000, 5000);
        CHECK(partAt(c, 1000) == Part{PartKind::In, -1});
        CHECK(partAt(c, 10000) == Part{});
        CHECK(partAt(c, 16000) == Part{PartKind::Off, -1});
        CHECK_FALSE(hasPart(c, {PartKind::Segment, 0}));

        // ein neues Stueck: eine Delle, 2 s breit, die Mitte an der Stelle
        REQUIRE(insertSegment(c, 10000) == 0);
        CHECK(c.pieces[0].placement == doctest::Approx(0.5));
        CHECK(c.pieces[0].extentMs == kNewSegmentMs);
        CHECK(hasPart(c, {PartKind::Segment, 0}));
        CHECK(partAt(c, 9500) == Part{PartKind::Segment, 0});
        CHECK(rangeOf(c, {PartKind::Segment, 0}).fromMs == 9000);
        CHECK(rangeOf(c, {PartKind::Segment, 0}).toMs == 11000);
        // in einem kurzen Clip hoechstens ein Viertel
        VisualClip kurz = clip("K", 0, 4000);
        REQUIRE(insertSegment(kurz, 2000) == 0);
        CHECK(kurz.pieces[0].extentMs == 1000);

        // der Spielraum: von der Einblendung bis zur Ausblendung
        CHECK(clearanceOf(c, 0).fromMs == 3000);
        CHECK(clearanceOf(c, 0).toMs == 15000);

        // schieben: frei im Spielraum, an den Blenden ist Schluss
        REQUIRE(moveSegment(c, 0, 6000));
        CHECK(rangeOf(c, {PartKind::Segment, 0}).fromMs == 5000);
        REQUIRE(moveSegment(c, 0, 500));
        CHECK(rangeOf(c, {PartKind::Segment, 0}).fromMs == 3000);  // buendig an der Einblendung
        CHECK_FALSE(c.distribution().in.compressed);
        REQUIRE(moveSegment(c, 0, 19000));
        CHECK(rangeOf(c, {PartKind::Segment, 0}).toMs == 15000);  // buendig an der Ausblendung
        CHECK_FALSE(c.distribution().out.compressed);

        // die Weite: die Mitte bleibt, breiter als bis zum naeheren Nachbarn wird es nicht
        REQUIRE(moveSegment(c, 0, 10000));
        REQUIRE(setSegmentExtent(c, 0, 6000));
        CHECK(rangeOf(c, {PartKind::Segment, 0}).fromMs == 7000);
        CHECK(rangeOf(c, {PartKind::Segment, 0}).toMs == 13000);
        REQUIRE(setSegmentExtent(c, 0, 30000));
        CHECK(c.pieces[0].extentMs == 10000);  // rechts sind es 5 s bis zur Ausblendung
        CHECK(rangeOf(c, {PartKind::Segment, 0}).toMs == 15000);
        REQUIRE(setSegmentExtent(c, 0, 10));
        CHECK(c.pieces[0].extentMs == kMinSegmentMs);

        // zwei Stuecke: keines schiebt sich durch das andere
        REQUIRE(setSegmentExtent(c, 0, 2000));  // 9–11 s
        REQUIRE(insertSegment(c, 13000) == 1);  // 12–14 s
        CHECK(clearanceOf(c, 0).toMs == 12000);
        CHECK(clearanceOf(c, 1).fromMs == 11000);
        REQUIRE(moveSegment(c, 0, 14000));
        CHECK(rangeOf(c, {PartKind::Segment, 0}).toMs == 12000);
        REQUIRE(moveSegment(c, 1, 4000));
        CHECK(rangeOf(c, {PartKind::Segment, 1}).fromMs == 12000);
        CHECK_FALSE(c.distribution().pieces[0].compressed);

        // ein gestauchtes Stueck anfassen: erst gilt, was zu sehen ist
        VisualClip eng = clip("E", 0, 6000);
        eng.setFades(4000, 0);
        eng.pieces = {ClipSegment{0.5, 4000, false, dip()}};  // 1–5 s gegen 0–4 s: beide gestaucht
        REQUIRE(eng.distribution().in.compressed);
        const std::int64_t einJetzt = eng.distribution().in.extentMs();
        REQUIRE(moveSegment(eng, 0, 5500));
        CHECK(eng.in.durationMs == einJetzt);  // die Einblendung behaelt, was sie zeigte
        CHECK_FALSE(eng.distribution().in.compressed);
        CHECK(rangeOf(eng, {PartKind::Segment, 0}).toMs == 6000);

        // loeschen; was es nicht gibt
        CHECK(deleteSegment(c, 0));
        CHECK(c.pieces.size() == 1);
        CHECK_FALSE(deleteSegment(c, 5));
        CHECK_FALSE(moveSegment(c, 3, 0));
        CHECK_FALSE(setSegmentExtent(c, -1, 1000));
    }

    TEST_CASE("C5 Ton-Clips: ein Clip-Typ fuer Bild und Ton — Einsatz, Song-Laenge, Kanten, alte Dateien")
    {
        // ein Audio-Kanal heisst A1; Songs gehen nur in Audio-Kanaele, Presets nur in Visual-Kanaele
        Composition k = newComposition();  // CH1
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 1);
        CHECK(k.channels[1].name == QStringLiteral("A1"));
        CHECK(k.channels[1].art == ChannelKind::Audio);
        CHECK(insertChannel(k, {}, ChannelKind::Audio) == 2);
        CHECK(k.channels[2].name == QStringLiteral("A2"));
        CHECK(insertSong(k, 0, QStringLiteral("s.mp3"), 0, 180000) == -1);
        CHECK(insertClip(k, 1, QStringLiteral("p.lvfx"), 0) == -1);
        const auto ton = [&k]() -> const std::vector<Clip>& { return k.channels[1].clips; };

        // ein Song: so lang wie er ist, Einsatz am Anfang, voller Pegel
        REQUIRE(insertSong(k, 1, QStringLiteral("eins.mp3"), 10000, 180000) == 0);
        CHECK(ton()[0].startMs == 10000);
        CHECK(ton()[0].endMs == 190000);
        CHECK(ton()[0].onsetMs == 0);
        CHECK(ton()[0].quellMs == 180000);
        CHECK(ton()[0].isFullLevel());
        CHECK(k.length() == 190000);  // das Ende der Komposition folgt auch dem Ton
        // ohne bekannte Laenge: 20 s
        Composition ohne = k;
        REQUIRE(insertSong(ohne, 2, QStringLiteral("x.mp3"), 0, 0) == 0);
        CHECK(ohne.channels[2].clips[0].durationMs() == kNewClipMs);
        CHECK(ohne.channels[2].clips[0].quellMs == 0);

        // welcher Kanal spielt, und was ist wo zu hoeren
        CHECK(k.audioChannel() == 1);
        CHECK(k.audioClipsAt(5000).empty());  // Stille vor dem Song
        REQUIRE(k.audioClipsAt(10000).size() == 1);
        CHECK(k.audioClipsAt(5000, 6000).size() == 1);  // mit Vorlauf: er beginnt gleich
        CHECK(k.audioClipsAt(70000)[0]->songPosition(70000 - 10000) == 60000);
        CHECK(k.audioClipsAt(190000).empty());  // das Ende gehoert nicht mehr dazu
        k.channels[1].an = false;
        CHECK(k.audioChannel() == 2);  // der naechste eingeschaltete
        CHECK(k.audioClipsAt(70000).empty());
        k.channels[2].an = false;
        CHECK(k.audioChannel() == -1);
        k.channels[1].an = true;

        // die rechte Kante: abschneiden geht, laenger als der Song nicht
        REQUIRE(dragEdge(k, 1, 0, false, 100000) == 0);
        CHECK(ton()[0].endMs == 100000);
        CHECK(ton()[0].onsetMs == 0);
        REQUIRE(dragEdge(k, 1, 0, false, 500000) == 0);
        CHECK(ton()[0].endMs == 190000);

        // die linke Kante: der Song beginnt spaeter — was bleibt, ist an derselben Stelle zu hoeren
        REQUIRE(dragEdge(k, 1, 0, true, 40000) == 0);
        CHECK(ton()[0].startMs == 40000);
        CHECK(ton()[0].onsetMs == 30000);
        CHECK(ton()[0].endMs == 190000);
        REQUIRE(k.audioClipsAt(70000).size() == 1);
        CHECK(k.audioClipsAt(70000)[0]->songPosition(70000 - 40000) == 60000);  // wie zuvor
        // ... und wieder nach links, aber nicht vor den Anfang des Songs
        REQUIRE(dragEdge(k, 1, 0, true, 0) == 0);
        CHECK(ton()[0].startMs == 10000);
        CHECK(ton()[0].onsetMs == 0);
        // mit Einsatz reicht die rechte Kante entsprechend weniger weit
        REQUIRE(dragEdge(k, 1, 0, true, 40000) == 0);
        REQUIRE(dragEdge(k, 1, 0, false, 100000) == 0);
        REQUIRE(dragEdge(k, 1, 0, false, 999000) == 0);
        CHECK(ton()[0].endMs == 40000 + (180000 - 30000));

        // verschieben: der Einsatz bleibt; die Pegelkurve gilt wie am Bild
        REQUIRE(moveClip(k, 1, 0, 0) == 0);
        CHECK(ton()[0].startMs == 0);
        CHECK(ton()[0].onsetMs == 30000);
        k.channels[1].clips[0].setFades(2000, 4000);
        CHECK(ton()[0].levelAt(1000) == doctest::Approx(0.5));
        CHECK(ton()[0].levelAt(150000 - 2000) == doctest::Approx(0.5));

        // ein zweiter Song dahinter; mit Ctrl darauf gezogen wird der erste gekuerzt — und,
        // wenn es seinen Anfang trifft, sein Einsatz vorgerueckt
        REQUIRE(insertSong(k, 1, QStringLiteral("zwei.mp3"), 200000, 60000) == 1);
        REQUIRE(moveClip(k, 1, 0, 180000, Collision::Shorten) == 0);  // eins liegt jetzt 180–330 s
        REQUIRE(ton().size() == 1);                                     // zwei ist ganz ueberdeckt: weg
        REQUIRE(insertSong(k, 1, QStringLiteral("drei.mp3"), 100000, 100000, Collision::Shorten) == 0);
        REQUIRE(ton().size() == 2);
        CHECK(ton()[1].startMs == 200000);       // eins beginnt, wo drei endet
        CHECK(ton()[1].onsetMs == 30000 + 20000);
        CHECK(geordnet(k));

        // Bild und Ton tauschen nicht den Kanal
        REQUIRE(insertClip(k, 0, QStringLiteral("p.lvfx"), 0) == 0);
        const Composition vorher = k;
        CHECK(shiftClip(k, 0, 0, 1, 500000) == -1);
        CHECK(shiftClip(k, 1, 0, 0, 500000) == -1);
        CHECK(same(k, vorher));
        CHECK(shiftClip(k, 1, 0, 2, 0) == 0);  // Ton zu Ton geht
        CHECK(k.channels[2].clips.size() == 1);

        // Datei: gelesen wie geschrieben
        Composition gelesen;
        REQUIRE(fromJson(alsJson(k), gelesen));
        CHECK(same(gelesen, k));

        // eine alte Datei (bis S95): ein Ton-Clip ohne Ende reicht bis zum Schluss seines Songs
        QJsonObject alt = alsJson(newComposition());
        QJsonObject kanal;
        kanal.insert(QStringLiteral("kind"), QStringLiteral("audio"));
        kanal.insert(QStringLiteral("name"), QStringLiteral("Audio"));
        QJsonObject clipAlt;
        clipAlt.insert(QStringLiteral("file"), QStringLiteral("C:/musik/alt.mp3"));
        clipAlt.insert(QStringLiteral("start"), 5000);
        clipAlt.insert(QStringLiteral("offset"), 20000);
        kanal.insert(QStringLiteral("clips"), QJsonArray{clipAlt});
        QJsonArray kanaele = alt.value(QStringLiteral("channels")).toArray();
        kanaele.append(kanal);
        alt.insert(QStringLiteral("channels"), kanaele);
        const SongLength laenge = [](const QString& datei) -> std::int64_t {
            return datei.endsWith(QStringLiteral("alt.mp3")) ? 120000 : 0;
        };
        REQUIRE(fromJson(alt, gelesen, {}, nullptr, laenge));
        REQUIRE(gelesen.channels[1].clips.size() == 1);
        CHECK(gelesen.channels[1].clips[0].startMs == 5000);
        CHECK(gelesen.channels[1].clips[0].quellMs == 120000);
        CHECK(gelesen.channels[1].clips[0].endMs == 5000 + (120000 - 20000));
        // ohne Auskunft ueber die Laenge: eine Sekunde, gemeldet
        QStringList bericht;
        REQUIRE(fromJson(alt, gelesen, {}, &bericht));
        CHECK(gelesen.channels[1].clips[0].durationMs() == 1000);
        CHECK(bericht.join(QLatin1Char('\n')).contains(QStringLiteral("had no length")));
        // ein Clip, der laenger ist als sein Song, wird beim Ergaenzen gekuerzt
        Composition lang = newComposition();
        (void)insertChannel(lang, {}, ChannelKind::Audio);
        REQUIRE(insertSong(lang, 1, QStringLiteral("C:/musik/alt.mp3"), 0, 0) == 0);  // Laenge unbekannt: 20 s
        lang.channels[1].clips[0].endMs = 500000;
        lang.completeAudio(laenge);
        CHECK(lang.channels[1].clips[0].quellMs == 120000);
        CHECK(lang.channels[1].clips[0].endMs == 120000);
    }

    TEST_CASE("C3a Laenge, Loeschen, Unsinn")
    {
        // eine gesetzte Laenge waechst mit; ohne gesetzte Laenge bleibt sie offen
        Composition k = probe();
        k.lengthMs = 45000;
        REQUIRE(moveClip(k, 0, 0, 15000, Collision::Move) == 0);
        CHECK(k.lengthMs == 50000);
        CHECK(k.length() == 50000);
        k = probe();
        REQUIRE(dragEdge(k, 0, 2, false, 60000) == 2);
        CHECK(k.lengthMs == 0);
        CHECK(k.length() == 60000);

        // loeschen
        k = probe();
        CHECK(deleteClip(k, 0, 1));
        CHECK(bild(k) == QStringLiteral("A[0,10000) C[30000,45000)"));
        CHECK_FALSE(deleteClip(k, 0, 2));
        CHECK_FALSE(deleteClip(k, 3, 0));
        CHECK_FALSE(deleteClip(k, -1, 0));

        // was es nicht gibt, aendert nichts
        const Composition vorher = k;
        CHECK(moveClip(k, 0, 9, 1000) == -1);
        CHECK(moveClip(k, 5, 0, 1000) == -1);
        CHECK(dragEdge(k, 0, -1, true, 1000) == -1);
        CHECK(same(k, vorher));
        CHECK_FALSE(same(k, probe()));

        // ein zweiter Kanal bleibt bei allem unberuehrt
        k = probe();
        Channel zweiter;
        zweiter.name = QStringLiteral("CH2");
        zweiter.clips = {clip("X", 5000, 25000)};
        k.channels.push_back(zweiter);
        REQUIRE(moveClip(k, 0, 0, 15000, Collision::Shorten) == 0);
        CHECK(k.channels[1].clips[0].startMs == 5000);
        CHECK(k.channels[1].clips[0].endMs == 25000);
        REQUIRE(moveClip(k, 1, 0, 0) == 0);
        CHECK(bild(k) == QStringLiteral("A[15000,25000) B[25000,30000) C[30000,45000)"));
    }

    TEST_CASE("S98 Kopie einfuegen: der Clip kommt mit allem, sein Anfang an die Stelle — nur in einen Kanal seiner Art")
    {
        Composition k = newComposition();  // CH1
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 1);
        REQUIRE(insertClip(k, 0, QStringLiteral("a.lvfx"), 0, 10000) == 0);
        REQUIRE(insertClip(k, 0, QStringLiteral("b.lvfx"), 20000, 10000) == 1);
        Clip vorlage = k.channels[0].clips[0];
        vorlage.setFades(2000, 3000);
        vorlage.baseLevel = 0.7;
        vorlage.mixMode = MixMode::Additive;

        // in freie Flaeche: der Anfang liegt, wo er hin soll; Laenge, Kurve und Mischart kommen mit
        REQUIRE(insertCopy(k, 0, ChannelKind::Visual, vorlage, 40000) == 2);
        const Clip& kopie = k.channels[0].clips[2];
        CHECK(kopie.startMs == 40000);
        CHECK(kopie.endMs == 50000);
        CHECK(kopie.file == QStringLiteral("a.lvfx"));
        CHECK(kopie.baseLevel == doctest::Approx(0.7));
        CHECK(kopie.mixMode == MixMode::Additive);
        CHECK(kopie.levelAt(1000) == doctest::Approx(0.35));  // die Einblendung haengt an seiner Kante
        CHECK(k.channels[0].clips[0].isFullLevel());            // das Original bleibt, wie es war

        // die Luecke 10–20 s ist genau so lang wie er: dort passt er hin
        REQUIRE(insertCopy(k, 0, ChannelKind::Visual, vorlage, 10000) == 1);
        CHECK(k.channels[0].clips[1].startMs == 10000);
        // auf einem Clip: er wird nicht gekuerzt, sondern landet in der naechsten Luecke, in die er passt
        const int platz = insertCopy(k, 0, ChannelKind::Visual, vorlage, 5000);
        REQUIRE(platz >= 0);
        CHECK(k.channels[0].clips[static_cast<std::size_t>(platz)].durationMs() == 10000);
        CHECK(k.channels[0].clips[static_cast<std::size_t>(platz)].startMs == 30000);

        // ein Bild-Clip geht nicht in einen Audio-Kanal, und umgekehrt; einen Kanal, den es nicht gibt, auch nicht
        CHECK(insertCopy(k, 1, ChannelKind::Visual, vorlage, 0) == -1);
        CHECK(insertCopy(k, 0, ChannelKind::Audio, vorlage, 0) == -1);
        CHECK(insertCopy(k, 7, ChannelKind::Visual, vorlage, 0) == -1);
        CHECK(k.channels[1].clips.empty());

        // ein Song behaelt Einsatz und Songlaenge
        REQUIRE(insertSong(k, 1, QStringLiteral("s.mp3"), 0, 60000) == 0);
        Clip song = k.channels[1].clips[0];
        song.onsetMs = 15000;
        song.endMs = 30000;
        REQUIRE(insertCopy(k, 1, ChannelKind::Audio, song, 100000) == 1);
        CHECK(k.channels[1].clips[1].onsetMs == 15000);
        CHECK(k.channels[1].clips[1].quellMs == 60000);
        CHECK(k.channels[1].clips[1].songPosition(0) == 15000);
        CHECK(k.channels[1].clips[1].durationMs() == 30000);
    }
}
