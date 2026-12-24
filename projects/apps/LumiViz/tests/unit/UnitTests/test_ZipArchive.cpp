/**
 * @file test_ZipArchiv.cpp
 * @brief Ein Zip schreiben und wieder lesen (docs/core-services/
 *        Datenablage_Konzept.md, Stufe A4) — ohne App, in einem Wegwerf-Ordner.
 *
 * `LUMIVIZ_ZIP_PROBE=<datei.zip>` legt das Archiv des ersten Falls ab, damit
 * ein fremdes Werkzeug es entpacken kann (der Beleg, dass es ein Zip ist und
 * nicht nur etwas, das wir selbst wieder lesen).
 */

#include <doctest.h>

#include "core/ZipArchive.hpp"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

namespace
{

using lumi::core::ZipEntry;

std::vector<ZipEntry> probe()
{
    QByteArray large;
    for (int i = 0; i < 20000; ++i) large += "LumiViz ";  // 160 000 Byte, gut zu packen
    QByteArray binary;
    for (int i = 0; i < 4096; ++i) binary += static_cast<char>((i * 37 + 11) & 0xFF);  // auch Nullen
    const QDateTime time(QDate(2026, 10, 3), QTime(14, 30, 20));
    return {
        {QStringLiteral("manifest.json"), QByteArray(R"({"format":"lumiviz-data"})"), time},
        {QStringLiteral("data/presets/visuals/equalizer/Neon bars.json"), large, time},
        {QStringLiteral("data/karaoke/trails/Glühen äöü.lvtrail"), binary, time},
        {QStringLiteral("data/lyrics/leer.txt"), QByteArray(), time},
    };
}

}  // namespace

TEST_CASE("ZipArchive: writing and reading gives the same entries — names; bytes; time")
{
    const std::vector<ZipEntry> intoSegment = probe();
    QString errorText;
    const QByteArray zip = lumi::core::alsZip(intoSegment, &errorText);
    REQUIRE_MESSAGE(!zip.isEmpty(), errorText.toStdString());
    CHECK(errorText.isEmpty());
    // gepackt: deutlich kleiner als die 160 000 Byte des grossen Eintrags
    CHECK(zip.size() < 20000);
    CHECK(zip.startsWith("PK"));

    std::vector<ZipEntry> extracted;
    REQUIRE_MESSAGE(lumi::core::fromZip(zip, extracted, &errorText), errorText.toStdString());
    REQUIRE(extracted.size() == intoSegment.size());
    for (std::size_t i = 0; i < intoSegment.size(); ++i)
    {
        CAPTURE(intoSegment[i].name.toStdString());
        CHECK(extracted[i].name == intoSegment[i].name);
        CHECK(extracted[i].data == intoSegment[i].data);
        // ein Zip haelt die Zeit auf zwei Sekunden genau
        CHECK(qAbs(extracted[i].changed.secsTo(intoSegment[i].changed)) <= 2);
    }

    if (const QString target = qEnvironmentVariable("LUMIVIZ_ZIP_PROBE"); !target.isEmpty())
    {
        REQUIRE(lumi::core::writeZip(target, intoSegment, &errorText));
        MESSAGE("archive stored: " << target.toStdString());
    }
}

TEST_CASE("ZipArchive: into a file and back; also with umlauts in the path")
{
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    REQUIRE(QDir(tmp.path()).mkpath(QStringLiteral("Sicherung äöü")));
    const QString filePath = QDir(tmp.path()).filePath(QStringLiteral("Sicherung äöü/LumiViz ü.lvdata"));

    QString errorText;
    REQUIRE_MESSAGE(lumi::core::writeZip(filePath, probe(), &errorText), errorText.toStdString());
    REQUIRE(QFile::exists(filePath));

    std::vector<ZipEntry> extracted;
    REQUIRE_MESSAGE(lumi::core::readZip(filePath, extracted, &errorText), errorText.toStdString());
    CHECK(extracted == [] {
        // die Zeit kommt auf zwei Sekunden gerundet zurueck: die Probe hat eine gerade Sekunde
        return probe();
    }());
}

TEST_CASE("ZipArchive: an empty archive is an archive")
{
    QString errorText;
    const QByteArray zip = lumi::core::alsZip({}, &errorText);
    REQUIRE_MESSAGE(!zip.isEmpty(), errorText.toStdString());
    std::vector<ZipEntry> extracted{{QStringLiteral("vorher"), QByteArray("x"), {}}};
    REQUIRE(lumi::core::fromZip(zip, extracted, &errorText));
    CHECK(extracted.empty());
}

TEST_CASE("ZipArchive: what is no zip is rejected and reported — the list stays")
{
    std::vector<ZipEntry> extracted{{QStringLiteral("vorher"), QByteArray("x"), {}}};
    QString errorText;
    CHECK_FALSE(lumi::core::fromZip(QByteArray("das ist kein Archiv"), extracted, &errorText));
    CHECK_FALSE(errorText.isEmpty());
    CHECK(extracted.size() == 1);

    CHECK_FALSE(lumi::core::fromZip(QByteArray(), extracted, &errorText));
    CHECK(extracted.size() == 1);

    // ein abgeschnittenes Archiv: das Verzeichnis am Ende fehlt
    const QByteArray whole = lumi::core::alsZip(probe());
    REQUIRE(whole.size() > 100);
    CHECK_FALSE(lumi::core::fromZip(whole.left(whole.size() / 2), extracted, &errorText));
    CHECK(extracted.size() == 1);

    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    CHECK_FALSE(lumi::core::readZip(QDir(tmp.path()).filePath(QStringLiteral("gibt_es_nicht.lvdata")), extracted, &errorText));
    CHECK_FALSE(errorText.isEmpty());
}

TEST_CASE("ZipArchive: a damaged entry is noticed when unpacking")
{
    // ein Byte mitten in den gepackten Daten des grossen Eintrags umdrehen:
    // die Pruefsumme des Eintrags stimmt dann nicht mehr
    QByteArray zip = lumi::core::alsZip(probe());
    REQUIRE(zip.size() > 400);
    zip[200] = static_cast<char>(zip[200] ^ 0x5A);
    std::vector<ZipEntry> extracted;
    QString errorText;
    CHECK_FALSE(lumi::core::fromZip(zip, extracted, &errorText));
    CHECK_FALSE(errorText.isEmpty());
}
