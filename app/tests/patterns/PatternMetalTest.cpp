#include "app.h"
#include "patterns/PatternMetal.h"

#include <doctest/doctest.h>

#include <vector>

using namespace iconsequence;

namespace {
constexpr InstrumentNumber plain{1}, withArp{2};

// Instrument 1 has Arp off, and instrument 2 has it on. Notes of both are heard only in their own slots.
Song songWithArp(const std::vector<std::pair<std::string, ControlValue>>& arp = {{"arpeggio_2", 4.0},
                                                                                 {"arpeggio_3", 7.0}})
{
    Song song;
    for (const auto* name : {"Plain", "With Arp"})
        song.instruments.push_back({.name = name, .isDrum = false, .controls = {{"sustain", 0.0}, {"decay", 5.0}}});
    song.instruments[0].controls["arpeggio_2"] = 12.0; // Says nothing while Arp is off.
    song.instruments[1].controls["arpeggio"] = std::string{"on"};
    for (const auto& [control, value] : arp)
        song.instruments[1].controls[control] = value;
    return song;
}

Note arpNote(const std::vector<int>& pitches, InstrumentNumber instrument = plain)
{
    Note note{.pitch = Pitch{60}, .instrument = instrument};
    note.arp.emplace();
    for (size_t place = 0; place < pitches.size(); ++place)
        note.arp->set(place, pitches[place]);
    return note;
}

// Each note in a slot of its own, from the first on. Then a stop, or the last arpeggio would run on.
Pattern patternOf(const std::vector<std::pair<int, Note>>& counts)
{
    Pattern pattern;
    int slot = 0;
    for (const auto& [count, note] : counts)
        for (int i = 0; i < count; ++i, ++slot)
            pattern.at({slot / stepCount, slot % stepCount}) = note;
    pattern.at({slot / stepCount, slot % stepCount}) = Stop{};
    return pattern;
}

patterns::PatternMetal metalOf(const std::vector<std::pair<int, Note>>& counts)
{
    return patterns::metalOf(patternOf(counts), patterns::SongSounds{songWithArp()});
}
} // namespace

TEST_CASE("a pattern without arp notes has no metal")
{
    CHECK(metalOf({}) == patterns::PatternMetal{});
    CHECK(metalOf({{40, Note{.pitch = Pitch{60}, .instrument = plain}}}) == patterns::PatternMetal{});
    CHECK(metalOf({{1, Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{99}}}}) == patterns::PatternMetal{});
}

TEST_CASE("the more of the filled slots belong to arp notes, the more metal, and a few of them show already")
{
    const Note other{.pitch = Pitch{60}, .instrument = plain};
    for (const auto& metallic : {arpNote({0, 4, 7}), Note{.pitch = Pitch{50}, .instrument = withArp}})
        for (const auto& [count, strength] : {std::pair{4, 0.25}, {10, 0.44}, {20, 0.66}, {40, 1.0}}) {
            CAPTURE(count);
            const auto metal = metalOf({{40 - count, other}, {count, metallic}});
            CHECK(metal.strength == doctest::Approx(strength).epsilon(0.02));
            CHECK(metal.chordHeight == 4); // Of 0, 4 and 7
        }
}

TEST_CASE("a slot in which an arp note still rings counts too")
{
    auto song = songWithArp();
    song.instruments[0].controls = {{"sustain", 100.0}};
    Pattern pattern;
    pattern.at({0, 0}) = arpNote({0, 4, 7});
    pattern.at({0, 10}) = Note{.pitch = Pitch{60}, .instrument = plain};
    pattern.at({0, 20}) = Stop{};
    const auto metalWith = [&] { return patterns::metalOf(pattern, patterns::SongSounds{song}); };
    CHECK(metalWith().strength == doctest::Approx(patterns::metalStrengthWith(0.5f)));
    pattern.at({0, 5}) = Stop{};
    CHECK(metalWith().strength == doctest::Approx(patterns::metalStrengthWith(5.0f / 15)));
}

TEST_CASE("the lights of the metal go by the average height of the chords, up to an octave")
{
    CHECK(metalOf({{1, arpNote({0, 12, 24})}}).chordHeight == 12);
    CHECK(metalOf({{1, arpNote({24, 36})}}).chordHeight == 12);
    CHECK(metalOf({{1, arpNote({-12, -5})}}).chordHeight == 0);
    CHECK(metalOf({{1, arpNote({0, 4, 8})}, {1, arpNote({8})}}).chordHeight == 6);
    CHECK(metalOf({{1, arpNote({9}, withArp)}}).chordHeight == 9); // The chord of the note, not that of Arp.
    CHECK(metalOf({{1, arpNote({})}}) == patterns::PatternMetal{.strength = 1, .chordHeight = 0});
}

TEST_CASE("two songs give patterns the same metal only with the same arpeggios")
{
    const patterns::SongSounds sounds{songWithArp()};
    CHECK(patterns::patternsLookAlike(sounds, patterns::SongSounds{songWithArp()}));
    CHECK_FALSE(patterns::patternsLookAlike(sounds, patterns::SongSounds{songWithArp({{"arpeggio_2", 5.0}})}));
    CHECK_FALSE(patterns::patternsLookAlike(
        sounds, patterns::SongSounds{songWithArp({{"arpeggio_2", 4.0}, {"arpeggio_3", 7.0}, {"arpeggio", "off"}})}));
    auto stillOff = songWithArp();
    stillOff.instruments[0].controls["arpeggio_3"] = 3.0;
    CHECK(patterns::patternsLookAlike(sounds, patterns::SongSounds{stillOff}));
}
