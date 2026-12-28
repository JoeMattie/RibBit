#include "SongPreview.h"
#include "SynthRules.h"
#include "songfile/storage/SongFile.h"

namespace iconsequence {

namespace {
// Somebody who holds an arrow key goes past many songs. Each one that is read needs a thread, and on a drive that does
// not answer that thread stays.
constexpr int millisecondsOfRest = 150;
} // namespace

SeenSong lookAtSong(Disk& disk, const std::filesystem::path& file, const SoundRules& rules)
{
    const auto real = disk.resolved(file);
    if (disk.isOnlyInCloud(real))
        return {.song = {}, .message = "This song is only in the cloud, not on this computer. Open downloads it."};
    auto read = openSongFile(disk, real, rules);
    if (!read)
        return {.song = {},
                .message = toText(read.error().message),
                .isDamaged = read.error().kind != ErrorKind::fileMissing && read.error().kind != ErrorKind::cannotRead};
    auto found = std::move(read).value();
    found.report.differentSounds = {}; // Opening the song says it, and names them.
    return {.song = std::make_shared<const Song>(std::move(found.song)),
            .message = questions::hasSomethingToSay(found.report) ? toText(openingMessage(found.report, songFile))
                                                                  : juce::String{}};
}

SongPreview::SongPreview(const BrowsedDisk& browsed)
    : disk(browsed), rules(std::make_shared<const SoundRules>(soundRulesOf(controlTable())))
{
    forSong.changed = [this] { changed(); };
}

void SongPreview::show(const SongBrowser::Row& song)
{
    const auto isSameFile = shown && shown->path == song.path && shown->changed == song.changed &&
                            shown->leadsTo == song.leadsTo;
    if (!isSameFile)
        showNothing();
    shown = song; // The other versions can be new.
    if (isSameFile)
        return;
    const auto now = juce::Time::getMillisecondCounter();
    const auto isHurrying = now - std::exchange(askedAt, now) < static_cast<juce::uint32>(millisecondsOfRest);
    isHurrying ? startTimer(millisecondsOfRest) : read();
}

void SongPreview::showNothing()
{
    stopTimer();
    reading.forget();
    forSong.end();
    shown.reset();
    seen = {};
}

void SongPreview::timerCallback()
{
    stopTimer();
    read();
}

void SongPreview::read()
{
    forSong.begin(disk);
    reading.ask([&drive = disk.disk, file = shown->path, known = rules] { return lookAtSong(drive, file, *known); },
                [this](SeenSong found) {
                    forSong.end();
                    seen = std::move(found);
                    changed();
                });
}

juce::String SongPreview::title() const
{
    return seen.song != nullptr ? shown->fileName() : juce::String{};
}

juce::String SongPreview::message() const
{
    const auto waiting = forSong.text();
    if (waiting.isNotEmpty())
        return waiting;
    const auto hasOlder = seen.isDamaged && !shown->versions.empty();
    return hasOlder ? seen.message + " Turn off Version mode to open an older version." : seen.message;
}

} // namespace iconsequence
