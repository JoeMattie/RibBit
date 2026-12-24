#include "core/playback/Sequencer.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <vector>

using namespace iconsequence;

namespace {

/// Plays a song in blocks of one size and lists the frame of every note start.
std::vector<std::int64_t> noteStarts(const Song& song, int blockSize, std::int64_t frames)
{
    Sequencer sequencer(44100.0);
    sequencer.play(startOfSong(song));
    std::vector<std::int64_t> starts;
    std::vector<NoteEvent> events;
    for (std::int64_t blockStart = 0; blockStart < frames; blockStart += blockSize) {
        events.clear();
        sequencer.render(song, blockSize, events);
        for (const NoteEvent& event : events)
            if (std::holds_alternative<NoteStart>(event.action))
                starts.push_back(blockStart + event.frame);
    }
    return starts;
}

Song songWithNoteOnEveryStep()
{
    Song song = makeNewSong();
    for (int step = 0; step < stepCount; ++step)
        song.patterns[0].at({0, step}) = Note{};
    return song;
}

} // namespace

TEST_CASE("each step starts on the nearest sample, in blocks of any size")
{
    // At 120 beats a minute a step is 5512.5 samples.
    for (const int blockSize : {1, 64, 511, 4096, 60000}) {
        const auto starts = noteStarts(songWithNoteOnEveryStep(), blockSize, 60000);
        REQUIRE(starts.size() >= 5);
        CHECK(starts[0] == 0);
        CHECK(starts[1] == 5513);
        CHECK(starts[2] == 11025);
        CHECK(starts[3] == 16538);
        CHECK(starts[4] == 22050);
    }
}

TEST_CASE("timing does not drift")
{
    // At 97 beats a minute a step is 6819.587... samples. Step 9700 is due after exactly 1500 seconds.
    Song song = songWithNoteOnEveryStep();
    song.tempo = Tempo{97};
    const auto starts = noteStarts(song, 4096, 66150001);
    REQUIRE(starts.size() > 9700);
    CHECK(starts[9700] == 66150000);
}

TEST_CASE("a tempo change is heard from where the music has got to")
{
    Song song = songWithNoteOnEveryStep();
    Sequencer sequencer(48000.0);
    sequencer.play(startOfSong(song));
    std::vector<NoteEvent> events;
    sequencer.render(song, 9000, events); // One and a half steps of 6000 samples.
    song.tempo = Tempo{60};
    events.clear();
    sequencer.render(song, 6001, events); // Half a step of 12000 samples is left.
    REQUIRE(events.size() == 1);
    CHECK(events[0].frame == 6000);
    CHECK(std::get<NoteStart>(events[0].action).framesPerStep == 12000.0);
}

TEST_CASE("full shuffle makes every second step late by half a step")
{
    Song song = songWithNoteOnEveryStep();
    song.shuffle = Shuffle{100};
    const auto starts = noteStarts(song, 512, 60000);
    CHECK(starts[1] == 8269); // 5512.5 x 1.5 = 8268.75
    CHECK(starts[2] == 11025);
    CHECK(starts[3] == 19294); // 11025 + 8268.75 = 19293.75
}

TEST_CASE("a break ends the pattern early and the next one starts there")
{
    Song song = songWithNoteOnEveryStep();
    song.patterns[0].at({5, 3}) = PatternBreak{};
    Sequencer sequencer(44100.0);
    sequencer.play(startOfSong(song));
    std::vector<NoteEvent> events;
    sequencer.render(song, 16538, events);
    CHECK(sequencer.position().step == 2);
    sequencer.render(song, 1, events);
    CHECK(sequencer.position().step == 0);
}

TEST_CASE("playback ends with a reason when nothing can play")
{
    Song song = makeNewSong();
    song.patterns[0].at({0, 0}) = PatternBreak{};
    Sequencer sequencer(44100.0);
    sequencer.play(startOfSong(song));
    std::vector<NoteEvent> events;
    sequencer.render(song, 512, events);
    CHECK(sequencer.state() == PlayState::nothingToPlay);
}

TEST_CASE("an edit that puts a break before the playhead moves on to the next pattern")
{
    Song song = songWithNoteOnEveryStep();
    Sequencer sequencer(44100.0);
    sequencer.play({song.order[0], 0, 10});
    std::vector<NoteEvent> events;
    sequencer.render(song, 512, events);
    REQUIRE(sequencer.position().step == 10);
    song.patterns[0].at({0, 4}) = PatternBreak{};
    sequencer.render(song, 5512, events);
    CHECK(sequencer.position().step == 0);
}

TEST_CASE("a song that does not repeat ends and lets go of every track")
{
    const Song song = songWithNoteOnEveryStep();
    Sequencer sequencer(44100.0);
    sequencer.setOptions({.loopPattern = false, .repeatSong = false});
    sequencer.play(startOfSong(song));
    std::vector<NoteEvent> events;
    sequencer.render(song, 176400, events); // 32 steps of 5512.5 samples
    CHECK(sequencer.state() == PlayState::playing);
    events.clear();
    sequencer.render(song, 1, events);
    CHECK(sequencer.state() == PlayState::songEnded);
    CHECK(events.size() == trackCount);
}
