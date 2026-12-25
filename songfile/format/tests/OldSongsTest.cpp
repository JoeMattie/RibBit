// Songs of format version 1, with patterns of 8 tracks, become songs of today that sound the same.

#include "songfile/format/OldSongs.h"
#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <iterator>
#include <map>
#include <random>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

/// A song as the app of those days wrote it.
struct OldSong {
    std::map<int, OldPattern> patterns;
    std::vector<int> order;
};

int between(std::mt19937& random, int lowest, int highest)
{
    return lowest + static_cast<int>(random() % static_cast<unsigned>(highest - lowest + 1));
}

/// Some patterns have whole rows without anything in them, some hold nothing, and some never play.
OldSong randomOldSong(std::mt19937& random)
{
    OldSong song;
    const int count = between(random, 1, 12);
    for (int added = 0; added < count; ++added) {
        OldPattern pattern{};
        const int fullness = between(random, 0, 40);
        const int firstTrack = between(random, 0, 7);
        for (int slot = 0; slot < fullness; ++slot) {
            Slot& place = pattern.at(between(random, firstTrack, 7)).at(between(random, 0, 31));
            switch (between(random, 0, 9)) {
            case 0: place = Stop{}; break;
            case 1: place = PatternBreak{}; break;
            default:
                place = Note{.pitch = Pitch{between(random, Pitch::lowest, Pitch::highest)},
                    .instrument = InstrumentNumber{between(random, 1, 3)},
                    .velocity = Velocity{between(random, 1, 127)},
                    .glide = between(random, 0, 3) == 0};
            }
        }
        song.patterns[between(random, 0, 99)] = pattern;
    }
    const int last = static_cast<int>(song.patterns.size()) - 1;
    for (int places = between(random, 1, 20); places > 0; --places)
        song.order.push_back(std::next(song.patterns.begin(), between(random, 0, last))->first);
    return song;
}

std::string cellText(int track, int step, const Slot& slot)
{
    std::string text = "{\"track\":" + std::to_string(track + 1) + ",\"step\":" + std::to_string(step + 1);
    if (const auto* note = std::get_if<Note>(&slot))
        return text + ",\"type\":\"note\",\"pitch\":" + std::to_string(note->pitch.value())
            + ",\"instrument\":" + std::to_string(note->instrument.value())
            + ",\"velocity\":" + std::to_string(note->velocity.value())
            + ",\"glide\":" + (note->glide ? "true}" : "false}");
    return text + ",\"type\":\"" + (std::holds_alternative<Stop>(slot) ? "stop" : "break") + "\"}";
}

/// Written here and not by the app, which cannot do it any more.
std::string textOf(const OldSong& song)
{
    std::string text = R"({"format":"pattern-song","formatVersion":1,"oldestReader":1,"savedBy":"test",)"
                       R"("song":{"title":"Old","author":"","comment":"","tempo":120,"shuffle":0},"tracks":[)";
    for (int track = 0; track < 8; ++track)
        text += std::string(track > 0 ? "," : "") + "{\"volume\":" + std::to_string(20 + track)
            + ",\"mute\":false,\"solo\":false}";
    text += R"(],"master":{"volume":100},"instruments":[{"number":1,"name":"Bass","drum":false,"synthVersion":1,)"
            R"("settings":{}}],"patterns":[)";
    std::string comma;
    for (const auto& [number, pattern] : song.patterns) {
        text += comma + "{\"number\":" + std::to_string(number) + ",\"cells\":[";
        comma.clear();
        for (int track = 0; track < 8; ++track)
            for (int step = 0; step < 32; ++step)
                if (const Slot& slot = pattern.at(track).at(step); !std::holds_alternative<Empty>(slot)) {
                    text += comma + cellText(track, step, slot);
                    comma = ",";
                }
        text += "]}";
        comma = ",";
    }
    text += "],\"order\":[";
    comma.clear();
    for (const int number : song.order) {
        text += comma + std::to_string(number);
        comma = ",";
    }
    return text + "]}";
}

} // namespace

TEST_CASE("in an old song, every place plays the same slots on the same tracks, and the new tracks hold nothing")
{
    std::mt19937 random(12);
    for (int round = 0; round < 300; ++round) {
        CAPTURE(round);
        const OldSong old = randomOldSong(random);
        const auto opened = songFromText(textOf(old), test::synthRules());
        REQUIRE(opened.ok());
        REQUIRE(opened.value().report.repairs.empty());
        const Song& song = opened.value().song;
        REQUIRE(song.order.size() == old.order.size());

        std::map<int, Column> columns;
        for (std::size_t place = 0; place < old.order.size(); ++place) {
            const OldPattern& pattern = old.patterns.at(old.order[place]);
            SlotGrid expected;
            std::ranges::copy(pattern, expected.slots.begin());
            CHECK(slotsOf(song, song.order[place]) == expected);
            CHECK_FALSE(song.order[place].at(3));
            // A pattern that plays twice still is one pattern in each row.
            CHECK(columns.emplace(old.order[place], song.order[place]).first->second == song.order[place]);
        }
        for (int track = 0; track < trackCount; ++track)
            CHECK(song.tracks.at(track) == (track < 8 ? TrackSettings{.volume = Volume{20 + track}} : TrackSettings{}));

        // As a song of today, it is saved and opened like any other.
        const auto saved = songToText(song, test::synthRules());
        REQUIRE(saved.ok());
        const auto again = songFromText(saved.value(), test::synthRules());
        REQUIRE(again.ok());
        CHECK(again.value().song == song);
        CHECK_FALSE(again.value().report.keepOriginal());
    }
}

TEST_CASE("the patterns of an old song that never play keep their notes")
{
    OldSong old;
    old.patterns[4][7][31] = Note{};
    old.patterns[9][0][0] = Note{};
    old.order = {9};
    const auto opened = songFromText(textOf(old), test::synthRules());
    REQUIRE(opened.ok());
    const Song& song = opened.value().song;
    REQUIRE(song.patterns.size() == 2);
    CHECK(song.patterns[0].at(inPattern({7, 31})) == Slot{Note{}});
    CHECK(song.patterns[1].at({0, 0}) == Slot{Note{}});
    CHECK(song.order == std::vector{Column::with(patternWithNumber(1))});
}

TEST_CASE("an old song with 100 full patterns fits")
{
    OldSong old;
    for (int number = 0; number < 100; ++number) {
        for (auto& track : old.patterns[number])
            track.fill(Note{});
        old.order.push_back(number);
    }
    const auto opened = songFromText(textOf(old), test::synthRules());
    REQUIRE(opened.ok());
    CHECK(opened.value().song.patterns.size() == 100 * (rowOf(7) + 1));
    CHECK(opened.value().song.order.size() == 100);
}
