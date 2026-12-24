/**
 * @file Offen.cpp
 * @brief Loop: der Loop, den das Loop-Panel gerade offen hat
 */

#include "loop/OpenLoops.hpp"

#include <QFileInfo>

#include <cmath>
#include <optional>
#include <utility>

namespace lumi::loop
{

namespace
{

struct Store
{
    QString file;
    Loop loop;
    std::uint64_t version = 0;
};

Store& store()
{
    static Store one;
    return one;
}

}  // namespace

void reportOpen(const QString& file, const Loop& loop)
{
    Store& a = store();
    a.file = file;
    a.loop = loop;
    ++a.version;
}

std::uint64_t openVersion()
{
    return store().version;
}

bool getOpenLoop(const QString& file, Loop& loop)
{
    const Store& a = store();
    // dieselbe Datei, gleich wie der Pfad geschrieben ist
    if (a.file.isEmpty() || file.isEmpty() || QFileInfo(a.file) != QFileInfo(file)) return false;
    loop = a.loop;
    return true;
}

TrackInfo loopAlsSong(const Loop& loop, const QString& file, int rate)
{
    TrackInfo song;
    song.filePath = file;
    song.title = loop.tags.title.isEmpty() ? QFileInfo(file).completeBaseName() : loop.tags.title;
    song.artist = loop.tags.artist;
    song.album = loop.tags.album;
    song.year = loop.tags.year;
    song.genre = loop.tags.genre;
    song.trackNumber = loop.tags.trackNumber;
    song.lyricsPlain = loop.tags.text;
    song.durationMs = static_cast<int>(std::lround(loop.passMs()));
    song.sampleRate = rate;
    song.channels = 2;
    return song;
}

namespace
{
std::optional<TrackInfo>& runningTitle()
{
    static std::optional<TrackInfo> single;
    return single;
}
}  // namespace

void reportRunningLoop(const TrackInfo* song)
{
    if (song != nullptr)
        runningTitle() = *song;
    else
        runningTitle().reset();
}

const TrackInfo* runningLoop()
{
    return runningTitle().has_value() ? &*runningTitle() : nullptr;
}

namespace
{

struct QuitPrompt
{
    const void* who = nullptr;
    std::function<bool(const QString&)> prompt;
};

QuitPrompt& quitPrompt()
{
    static QuitPrompt one;
    return one;
}

}  // namespace

void registerQuitPrompt(const void* who, std::function<bool(const QString& title)> prompt)
{
    quitPrompt() = {who, std::move(prompt)};
}

void forgetQuitPrompt(const void* who)
{
    if (quitPrompt().who == who) quitPrompt() = {};
}

bool mayQuit(const QString& title)
{
    const QuitPrompt& b = quitPrompt();
    return !b.prompt || b.prompt(title);
}

}  // namespace lumi::loop
