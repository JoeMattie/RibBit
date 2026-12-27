// Instrument Track Lock Mode in the song file.

#include "core/edit/Editor.h"
#include "core/edit/TrackLockCommands.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::with;
using test::withoutAppVersion;

namespace {

const SoundRules& rules = test::synthRules();

bool has(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

OpenedSong opened(const std::string& text)
{
    auto song = songFromText(text, rules);
    REQUIRE(song.ok());
    return std::move(song).value();
}

std::string textOfSong(const Song& song)
{
    return songToText(song, rules).value();
}

Song locked(Song song)
{
    Editor editor(std::move(song));
    REQUIRE(editor.apply(switchTrackLockOn(finishedSound({.name = "Start", .controls = {}}, rules))).ok());
    return editor.song();
}

} // namespace

TEST_CASE("the sample song with Track Lock opens, and is written back as it is")
{
    const std::string text = test::songWithTrackLock();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(song.song.trackLock);
    CHECK(withoutAppVersion(textOfSong(song.song)) == withoutAppVersion(text));

    Song expected = locked(opened(test::sampleSong()).song);
    REQUIRE(expected.instruments.size() == 16);
    expected.instruments = song.song.instruments;
    CHECK(song.song == expected);
}

TEST_CASE("only a song with Track Lock on gets the new number, so older releases open all others without a message")
{
    const Song before = opened(test::sampleSong()).song;
    const std::string text = textOfSong(before);
    CHECK(has(text, "\"formatVersion\": 2,"));
    CHECK_FALSE(has(text, "instrumentTrackLock"));

    const std::string withLock = textOfSong(locked(before));
    CHECK(has(withLock, "\"formatVersion\": 5,"));
    CHECK(has(withLock, "\"oldestReader\": 2,"));
    CHECK(has(withLock, "\"instrumentTrackLock\": true"));

    Editor editor(opened(withLock).song);
    REQUIRE(editor.apply(switchTrackLockOff()).ok());
    const std::string offAgain = textOfSong(editor.song());
    CHECK(has(offAgain, "\"formatVersion\": 2,"));
    CHECK_FALSE(has(offAgain, "instrumentTrackLock"));
}

TEST_CASE("random songs with Track Lock on come back with every value the same")
{
    std::mt19937 random(5);
    for (int round = 0; round < 30; ++round) {
        CAPTURE(round);
        const Song song = finishedSong(locked(test::randomSong(random)), rules);
        const OpenedSong again = opened(textOfSong(song));
        CHECK(again.report.repairs.empty()); // Some of these songs hold settings of a newer app, which is no repair.
        CHECK(again.song == song);
    }
}

TEST_CASE("a file with Track Lock that another program has written wrong is repaired")
{
    const std::string text = test::songWithTrackLock();
    for (const char* wrong : {"\"yes\"", "1", "null"}) {
        CAPTURE(wrong);
        const OpenedSong song = opened(with(text, "\"instrumentTrackLock\": true",
                                            std::string("\"instrumentTrackLock\": ") + wrong));
        CHECK_FALSE(song.song.trackLock);
        CHECK(song.report.repairs.kept() == std::vector<std::string>{"The song: instrumentTrackLock"});
    }

    // Two instruments for 16 tracks.
    const OpenedSong song = opened(with(test::sampleSong(), "\"shuffle\": 37", "\"shuffle\": 37, \"instrumentTrackLock\": true"));
    CHECK(song.song.trackLock);
    CHECK(song.song.instruments.size() == 16);
    CHECK(song.report.repairs.count() == 14);
    CHECK(song.report.repairs.kept().front() == "Instrument 3: missing, and now has the starting sound");
    // The number in a note does not count, so nobody has to hear about it.
    const auto& note = std::get<Note>(song.song.findPattern(patternWithNumber(0))->at({3, stepCount - 1}));
    CHECK(note.instrument == InstrumentNumber{4});
}
