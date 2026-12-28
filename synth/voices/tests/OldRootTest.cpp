// In test 54, the arpeggiator could begin with another pitch than the note itself.

#include "synth/instruments/OldChords.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

using Chord = std::vector<std::optional<int>>;
constexpr std::optional<int> off;

ArpPitches chordOf(const Chord& pitches)
{
    ArpPitches chord;
    for (std::size_t place = 0; place < pitches.size(); ++place)
        chord.set(place, pitches[place]);
    return chord;
}

Instrument soundWith(const ControlValues& settings)
{
    ControlValues all{{"arpeggio", "on"}, {"arpeggio_1", 0.0}, {"arpeggio_2", 4.0}, {"arpeggio_3", 7.0},
                      {"arpeggio_4", "off"}, {"arpeggio_5", "off"}, {"cutoff", 900.0}};
    for (const auto& [id, value] : settings)
        all[id] = value;
    return {.name = "Test", .controls = all};
}

Song songWith(const Instrument& sound)
{
    Song song = makeNewSong();
    song.instruments = {sound, soundWith({})};
    return song;
}

void put(Song& song, int step, const Note& note)
{
    song.patterns.front().at({0, step}) = note;
}

} // namespace

TEST_CASE("the note itself takes the place of the old first pitch in sounds, arp notes and automation notes")
{
    Song song = songWith(soundWith({{"arpeggio_1", 5.0}}));
    song.savedSounds = {soundWith({{"arpeggio_1", "off"}})};
    put(song, 0, Note{.arp = chordOf({-12, 4, off, 9, 84})});
    put(song, 1, Note{.arp = chordOf({off, off, off, off, off})});
    put(song, 2, Note{.pitch = Pitch{50}});
    ControlChanges& changes = song.patterns.front().automation[{0, 8}].changes;
    changes = {{"instrument.1.arpeggio_1", 3.0}, {"own_instrument.2.arpeggio_1", "off"}, {"instrument.1.arpeggio_2", 3.0},
               {"instrument.1.cutoff", 300.0}, {"track.1.volume", 30.0}};
    song.patterns.front().automation[{0, 9}].changes = {{"instrument.2.arpeggio_1", 3.0}};

    Song expected = song;
    expected.instruments[0] = expected.savedSounds[0] = soundWith({});
    put(expected, 0, Note{.arp = chordOf({0, 4, off, 9, 84})});
    put(expected, 1, Note{.arp = chordOf({0, off, off, off, off})});
    expected.patterns.front().automation[{0, 8}].changes = {
        {"instrument.1.arpeggio_2", 3.0}, {"instrument.1.cutoff", 300.0}, {"track.1.volume", 30.0}};
    expected.patterns.front().automation[{0, 9}].changes = {};
    CHECK(broughtUpToDate(song) == expected);
    CHECK(broughtUpToDate(expected) == expected);
    CHECK(broughtUpToDate(song.instruments[0]) == soundWith({}));
}

TEST_CASE("a song in which the note itself always came first stays as it is, and nobody hears about it")
{
    for (const char* arp : {"on", "off"}) {
        Song song = songWith(soundWith({{"arpeggio", arp}, {"arpeggio_4", -5.0}, {"arpeggio_speed", "all_at_once"}}));
        song.savedSounds = {song.instruments.front()};
        put(song, 0, Note{.arp = chordOf({0, 4, off, 9})});
        song.patterns.front().automation[{0, 8}].changes = {
            {"instrument.1.arpeggio", "on"}, {"instrument.1.arpeggio_2", "off"}};
        CHECK(broughtUpToDate(song) == song);
        CHECK_FALSE(soundsDifferentNow(song.instruments[0], song, 1));
        CHECK_FALSE(soundsDifferentNow(song.instruments[1], song, 2));
        CHECK_FALSE(soundsDifferentNow(song.savedSounds[0], song, 0));
    }
}

TEST_CASE("a sound differs from what it was when its arpeggiator could begin with something else")
{
    const auto differs = [](const ControlValues& settings, const ControlChanges& changes = {}) {
        Song song = songWith(soundWith(settings));
        if (!changes.empty())
            song.patterns.front().automation[{0, 8}].changes = changes;
        CHECK_FALSE(soundsDifferentNow(song.instruments[1], song, 2));
        return soundsDifferentNow(song.instruments[0], song, 1);
    };
    const ControlValues allOff{{"arpeggio_1", "off"}, {"arpeggio_2", "off"}, {"arpeggio_3", "off"}};
    CHECK(differs({{"arpeggio_1", 5.0}}));
    CHECK(differs({{"arpeggio_1", "off"}}));
    CHECK_FALSE(differs(allOff)); // It played the note itself then.
    CHECK_FALSE(differs({{"arpeggio_1", 5.0}, {"arpeggio", "off"}}));

    CHECK(differs({{"arpeggio_1", 5.0}, {"arpeggio", "off"}}, {{"instrument.1.arpeggio", "on"}}));
    CHECK(differs({}, {{"instrument.1.arpeggio_1", -12.0}}));
    CHECK(differs(allOff, {{"instrument.1.arpeggio_4", 7.0}}));
    CHECK_FALSE(differs({}, {{"instrument.1.arpeggio_1", 0.0}, {"instrument.3.arpeggio_1", 5.0}}));

    const Instrument saved = soundWith({{"arpeggio_1", 5.0}});
    CHECK(soundsDifferentNow(saved, songWith(soundWith({})), 0));
}

TEST_CASE("a sound also differs when one of its arp notes began with something else")
{
    const auto differs = [](const Chord& chord) {
        Song song = songWith(soundWith({{"arpeggio", "off"}}));
        put(song, 3, Note{.arp = chordOf(chord)});
        CHECK_FALSE(soundsDifferentNow(song.instruments[1], song, 2));
        CHECK_FALSE(soundsDifferentNow(song.instruments[0], song, 0)); // As a saved sound.
        return soundsDifferentNow(song.instruments[0], song, 1);
    };
    CHECK(differs({4, 7}));
    CHECK(differs({off, 7}));
    CHECK(differs({-12, off, off, off, off}));
    CHECK_FALSE(differs({0, 7}));
    CHECK_FALSE(differs({off, off, off, off, off}));
}
