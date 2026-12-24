/**
 ****************************************************************************************
 * @file   test_AlbumCover.cpp
 * @brief  Reading album covers (S84): ID3v2.2/2.3/2.4, FLAC, MP4, folder file
 *
 * @details
 * The files are built here byte by byte according to the specification — so
 * every special case (unsynchronisation, UTF-16 description, front before back
 * cover, FLAC behind ID3) can be checked specifically, without real music in the repo. The
 * "pictures" are arbitrary bytes WITH 0xFF in them: they are compared byte for byte,
 * nothing is decoded.
 ****************************************************************************************
 */

#include <doctest.h>

#include "audio/AlbumCover.hpp"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

using lumi::audio::embeddedCover;
using lumi::audio::folderCover;

namespace
{

QByteArray be32(quint32 v)
{
    QByteArray b(4, '\0');
    b[0] = static_cast<char>((v >> 24) & 0xFF);
    b[1] = static_cast<char>((v >> 16) & 0xFF);
    b[2] = static_cast<char>((v >> 8) & 0xFF);
    b[3] = static_cast<char>(v & 0xFF);
    return b;
}

QByteArray be24(quint32 v)
{
    return be32(v).mid(1);
}

QByteArray syncsafe(quint32 v)
{
    QByteArray b(4, '\0');
    b[0] = static_cast<char>((v >> 21) & 0x7F);
    b[1] = static_cast<char>((v >> 14) & 0x7F);
    b[2] = static_cast<char>((v >> 7) & 0x7F);
    b[3] = static_cast<char>(v & 0x7F);
    return b;
}

/// Distinguishable "pictures" with 0xFF bytes (unsynchronisation case).
const QByteArray kFront = QByteArray::fromHex("FFD8FFE000104A464946FF00FFAA01");
const QByteArray kBack = QByteArray::fromHex("89504E470D0A1A0A0000FFEE");

QByteArray apic(int type, const QByteArray& image, int encoding = 0,
                const QByteArray& description = QByteArray("\0", 1))
{
    QByteArray r;
    r.append(static_cast<char>(encoding));
    r.append("image/jpeg");
    r.append('\0');
    r.append(static_cast<char>(type));
    r.append(description);
    r.append(image);
    return r;
}

QByteArray id3Tag(int version, const QList<QPair<QByteArray, QByteArray>>& frame,
                  bool unsync = false)
{
    QByteArray body;
    for (const auto& [id, content] : frame)
    {
        body.append(id);
        body.append(version == 4 ? syncsafe(static_cast<quint32>(content.size()))
                                    : be32(static_cast<quint32>(content.size())));
        body.append(QByteArray(2, '\0'));
        body.append(content);
    }
    if (unsync)
    {
        QByteArray u;
        for (char c : body)
        {
            u.append(c);
            if (static_cast<unsigned char>(c) == 0xFF) u.append('\0');
        }
        body = u;
    }
    body.append(QByteArray(16, '\0'));  // padding
    QByteArray tag("ID3");
    tag.append(static_cast<char>(version));
    tag.append('\0');
    tag.append(static_cast<char>(unsync ? 0x80 : 0x00));
    tag.append(syncsafe(static_cast<quint32>(body.size())));
    return tag + body;
}

QString write(const QTemporaryDir& dir, const QString& name, const QByteArray& content)
{
    const QString filePath = dir.filePath(name);
    QFile f(filePath);
    REQUIRE(f.open(QIODevice::WriteOnly));
    f.write(content);
    return filePath;
}

QByteArray flacImage(int type, const QByteArray& image)
{
    QByteArray b = be32(static_cast<quint32>(type));
    const QByteArray mime("image/jpeg");
    b += be32(static_cast<quint32>(mime.size())) + mime;
    b += be32(0);                    // description empty
    b += QByteArray(16, '\0');       // width, height, depth, colors
    b += be32(static_cast<quint32>(image.size())) + image;
    return b;
}

QByteArray flacFile(const QList<QPair<int, QByteArray>>& images)
{
    QByteArray f("fLaC");
    const bool infoOnly = images.isEmpty();
    f.append(static_cast<char>(infoOnly ? 0x80 : 0x00));  // STREAMINFO
    f += be24(34) + QByteArray(34, '\0');
    for (qsizetype i = 0; i < images.size(); ++i)
    {
        const QByteArray block = flacImage(images[i].first, images[i].second);
        const bool last = i + 1 == images.size();
        f.append(static_cast<char>((last ? 0x80 : 0x00) | 6));
        f += be24(static_cast<quint32>(block.size())) + block;
    }
    return f + QByteArray("audio-frames");
}

QByteArray box(const QByteArray& type, const QByteArray& content)
{
    return be32(static_cast<quint32>(8 + content.size())) + type + content;
}

}  // namespace

TEST_SUITE("AlbumCover")
{
    TEST_CASE("ID3v2.3: front cover wins over the back side")
    {
        QTemporaryDir dir;
        const QString p = write(
            dir, QStringLiteral("a.mp3"),
            id3Tag(3, {{"TIT2", QByteArray("\0Titel", 6)},
                       {"APIC", apic(4, kBack)},
                       {"APIC", apic(3, kFront)}}) + QByteArray("MPEG"));
        CHECK(embeddedCover(p) == kFront);
    }

    TEST_CASE("ID3v2.3: without a front cover the first image")
    {
        QTemporaryDir dir;
        const QString p = write(dir, QStringLiteral("a.mp3"),
                                   id3Tag(3, {{"APIC", apic(4, kBack)},
                                              {"APIC", apic(0, kFront)}}));
        CHECK(embeddedCover(p) == kBack);
    }

    TEST_CASE("ID3v2.3 with unsynchronisation: 0xFF 0x00 is reversed")
    {
        QTemporaryDir dir;
        const QString p = write(dir, QStringLiteral("a.mp3"),
                                   id3Tag(3, {{"APIC", apic(3, kFront)}}, true));
        CHECK(embeddedCover(p) == kFront);
    }

    TEST_CASE("ID3v2.4: syncsafe frame size and UTF-16 description")
    {
        QTemporaryDir dir;
        // UTF-16 with BOM: "ab" + two zero bytes as the end
        const QByteArray description = QByteArray::fromHex("FFFE610062000000");
        QByteArray large = kFront;
        large += QByteArray(200, 'x');  // > 127: syncsafe differs from be32
        const QString p = write(dir, QStringLiteral("a.mp3"),
                                   id3Tag(4, {{"APIC", apic(3, large, 1, description)}}));
        CHECK(embeddedCover(p) == large);
    }

    TEST_CASE("ID3v2.2: frame PIC with 3-character format")
    {
        QTemporaryDir dir;
        QByteArray pic;
        pic.append('\0');
        pic.append("JPG");
        pic.append(static_cast<char>(3));
        pic.append('\0');
        pic.append(kFront);
        QByteArray body = QByteArray("PIC") + be24(static_cast<quint32>(pic.size())) + pic;
        QByteArray tag("ID3");
        tag.append(static_cast<char>(2));
        tag.append('\0');
        tag.append('\0');
        tag.append(syncsafe(static_cast<quint32>(body.size())));
        const QString p = write(dir, QStringLiteral("a.mp3"), tag + body);
        CHECK(embeddedCover(p) == kFront);
    }

    TEST_CASE("ID3: a link (MIME '-->') is not an image")
    {
        QTemporaryDir dir;
        QByteArray link;
        link.append('\0');
        link.append("-->");
        link.append('\0');
        link.append(static_cast<char>(3));
        link.append('\0');
        link.append("http://example.org/cover.jpg");
        const QString p =
            write(dir, QStringLiteral("a.mp3"), id3Tag(3, {{"APIC", link}}));
        CHECK(embeddedCover(p).isEmpty());
    }

    TEST_CASE("FLAC: PICTURE block with front preferred — also behind an ID3 header")
    {
        QTemporaryDir dir;
        const QByteArray flac = flacFile({{4, kBack}, {3, kFront}});
        CHECK(embeddedCover(write(dir, QStringLiteral("a.flac"), flac)) == kFront);
        const QByteArray withId3 = id3Tag(3, {{"TIT2", QByteArray("\0x", 2)}}) + flac;
        CHECK(embeddedCover(write(dir, QStringLiteral("b.flac"), withId3)) == kFront);
        CHECK(embeddedCover(write(dir, QStringLiteral("c.flac"), flacFile({})))
                  .isEmpty());
    }

    TEST_CASE("MP4: moov/udta/meta/ilst/covr/data")
    {
        QTemporaryDir dir;
        const QByteArray data = box("data", be32(13) + be32(0) + kFront);
        const QByteArray ilst = box("ilst", box("covr", data));
        const QByteArray meta = box("meta", be32(0) + box("hdlr", QByteArray(25, '\0')) + ilst);
        const QByteArray moov = box("moov", box("mvhd", QByteArray(100, '\0')) +
                                                box("udta", meta));
        const QByteArray file =
            box("ftyp", QByteArray("M4A ") + be32(0)) + box("mdat", QByteArray(500, 'm')) + moov;
        CHECK(embeddedCover(write(dir, QStringLiteral("a.m4a"), file)) == kFront);

        // Counter-check: no picture without covr
        const QByteArray without = box("ftyp", QByteArray("M4A ") + be32(0)) +
                                box("moov", box("udta", box("meta", be32(0))));
        CHECK(embeddedCover(write(dir, QStringLiteral("b.m4a"), without)).isEmpty());
    }

    TEST_CASE("No tag or broken sizes: empty instead of a crash")
    {
        QTemporaryDir dir;
        CHECK(embeddedCover(write(dir, QStringLiteral("a.wav"), "RIFF....WAVE"))
                  .isEmpty());
        // ID3 with a frame that claims to be longer than the tag
        QByteArray broken("ID3");
        broken.append(static_cast<char>(3));
        broken.append(QByteArray(2, '\0'));
        broken.append(syncsafe(20));
        broken.append("APIC");
        broken.append(be32(100000));
        broken.append(QByteArray(12, '\0'));
        CHECK(embeddedCover(write(dir, QStringLiteral("b.mp3"), broken)).isEmpty());
        CHECK(embeddedCover(dir.filePath(QStringLiteral("gibtsnicht.mp3"))).isEmpty());
    }

    TEST_CASE("Folder cover: cover before folder and case does not matter")
    {
        QTemporaryDir dir;
        CHECK(folderCover(dir.path()).isEmpty());
        write(dir, QStringLiteral("Folder.JPG"), "x");
        CHECK(QFileInfo(folderCover(dir.path())).fileName() == QStringLiteral("Folder.JPG"));
        write(dir, QStringLiteral("cover.png"), "x");
        CHECK(QFileInfo(folderCover(dir.path())).fileName() == QStringLiteral("cover.png"));
    }
}
