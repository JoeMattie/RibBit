// What the sequencer says of the notes that come next, against what it then plays.

#include "core/playback/Sequencer.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <map>
#include <variant>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;

/// The tracks on which a note begins, by frame since Play. A step without a note is not in it.
using Notes = std::map<std::int64_t, std::bitset<trackCount>>;

/// Three columns of different lengths, in which many steps are empty.
Song unevenSong()
{
    Song song = songWithFourPatterns();
    song.tempo = Tempo{97};
    song.shuffle = Shuffle{37};
    song.order = {song.order.front(), Column::with(song.patterns[1].id), Column::with(song.patterns[2].id)};
    for (const int step : {0, 3, 6, 9, 11})
        song.patterns[0].at({2, step}) = Note{};
    song.patterns[3].at({3, 3}) = Note{};
    song.patterns[0].at({0, 13}) = PatternBreak{};
    song.patterns[1].at({1, 1}) = Note{};
    song.patterns[1].at({1, 2}) = PatternBreak{};
    song.patterns[2].at({0, 0}) = Note{};
    song.patterns[2].at({0, 30}) = Note{};
    return song;
}

} // namespace

TEST_CASE("the notes that the sequencer sees ahead come exactly when it says, through the whole song and both ways")
{
    const Song song = unevenSong();
    PlayOptions options;
    SUBCASE("the song repeats") {}
    SUBCASE("the song ends") { options.repeatSong = false; }
    SUBCASE("a pattern repeats") { options.loopPattern = true; }
    for (const PlayDirection direction : {PlayDirection::forwards, PlayDirection::backwards}) {
        CAPTURE(static_cast<int>(direction));
        Sequencer sequencer(sampleRate);
        sequencer.setOptions(options);
        sequencer.setDirection(direction);
        sequencer.play(direction == PlayDirection::forwards ? PlayPosition{0, 0} : PlayPosition{2, stepCount - 1});

        struct Sight {
            std::int64_t from;
            std::int64_t to;
            Notes notes;
        };
        std::vector<Sight> sights;
        Notes played;
        std::vector<NoteEvent> events;
        events.reserve(Sequencer::mostEvents(700, sampleRate));
        std::int64_t now = 0;
        for (int block = 0; block < 900; ++block) {
            constexpr int frames = 700;
            events.clear();
            sequencer.render(song, frames, events);
            for (const NoteEvent& event : events)
                if (std::holds_alternative<NoteStart>(event.action))
                    played[now + event.frame].set(static_cast<std::size_t>(event.track));

            std::array<StepAhead, 20> room;
            const std::size_t allocations = allocationsOnThisThread();
            const auto ahead = sequencer.stepsAhead(song, frames, room);
            CHECK(allocationsOnThisThread() == allocations);
            CHECK((options.repeatSong ? ahead.size() == room.size() : ahead.size() <= room.size()));
            if (!ahead.empty()) {
                Sight sight{now + frames, now + ahead.back().framesUntil, {}};
                for (const StepAhead& step : ahead)
                    if (step.notes.any())
                        sight.notes[now + step.framesUntil] = step.notes;
                sights.push_back(sight);
            }
            now += frames;
        }
        CHECK(sights.size() > 300);
        for (const Sight& sight : sights)
            if (sight.to < now)
                CHECK(sight.notes == Notes(played.lower_bound(sight.from), played.upper_bound(sight.to)));
    }
}

TEST_CASE("nothing is ahead while the song stands still")
{
    const Song song = unevenSong();
    Sequencer sequencer(sampleRate);
    std::array<StepAhead, 4> room;
    CHECK(sequencer.stepsAhead(song, 0, room).empty());
}
