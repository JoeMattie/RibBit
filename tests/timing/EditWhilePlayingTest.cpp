// Tempo, shuffle and pattern edits while the song plays. A change counts from the start of the next
// block, and the music goes on from the place it has reached.

#include "tests/timing/HeardNotes.h"
#include "tests/timing/SequencerRun.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <random>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

class Dice {
public:
    explicit Dice(unsigned seed) : engine(seed) {}

    // Not std::uniform_int_distribution, whose results differ between standard libraries.
    int between(int low, int high) { return low + static_cast<int>(engine() % static_cast<unsigned>(high - low + 1)); }
    bool oneIn(int chances) { return between(1, chances) == 1; }

private:
    std::mt19937 engine;
};

Slot randomSlot(Dice& dice)
{
    const int kind = dice.between(0, 9);
    if (kind < 5)
        return Note{.pitch = Pitch{dice.between(36, 120)}, .velocity = Velocity{dice.between(1, 127)}, .glide = dice.oneIn(4)};
    if (kind < 7)
        return Hold{};
    return kind == 7 ? Slot{PatternBreak{}} : Slot{Empty{}};
}

/// Fills empty slots with hold marks, so that the notes in between get tails.
void putMarks(Pattern& pattern, SlotPosition from, int count)
{
    for (int step = from.step; step < std::min(from.step + count, stepCount); ++step)
        if (Slot& slot = pattern.at({from.track, step}); std::holds_alternative<Empty>(slot))
            slot = Hold{};
}

Song randomSong(Dice& dice)
{
    Song song = makeNewSong();
    song.tempo = Tempo{dice.between(40, 280)};
    song.shuffle = Shuffle{dice.oneIn(3) ? 0 : dice.between(0, 100)};
    for (int extra = dice.between(0, 3); extra > 0; --extra)
        addTo(song);
    for (Pattern& pattern : song.patterns)
        for (int filled = dice.between(0, 60); filled > 0; --filled)
            pattern.at({dice.between(0, 7), dice.between(0, 31)}) = randomSlot(dice);
    for (Pattern& pattern : song.patterns)
        for (int runs = dice.between(0, 24); runs > 0; --runs)
            putMarks(pattern, {dice.between(0, 7), dice.between(0, 31)}, dice.between(1, 8));
    for (int repeats = dice.between(0, 4); repeats > 0; --repeats)
        song.order.push_back(song.patterns[dice.between(0, static_cast<int>(song.patterns.size()) - 1)].id);
    return song;
}

void editAtRandom(Song& song, Dice& dice)
{
    Pattern& pattern = song.patterns[dice.between(0, static_cast<int>(song.patterns.size()) - 1)];
    const SlotPosition position{dice.between(0, 7), dice.between(0, 31)};
    switch (dice.between(0, 4)) {
    case 0: song.tempo = Tempo{dice.between(40, 280)}; break;
    case 1: song.tempo = Tempo::clamped(song.tempo.value() + dice.between(-2, 2)); break;
    case 2: song.shuffle = Shuffle{dice.between(0, 100)}; break;
    case 3: pattern.at(position) = randomSlot(dice); break;
    default: // Take the breaks out of one track, or patterns would only ever get shorter.
        for (Slot& slot : pattern.slots[position.track])
            if (std::holds_alternative<PatternBreak>(slot))
                slot = Empty{};
    }
}

/// The real sequencer and the reference, given the same song and the same commands.
struct Session {
    Session(Dice& diceToUse, int sampleRate) : dice(diceToUse), song(randomSong(dice)), run(sampleRate), player(sampleRate, {}) {}

    void playSomewhere()
    {
        const auto [place, step] = anywhere();
        run.sequencer.play(placeInSong(song, place, step));
        player.play(place, step);
    }

    void jumpSomewhere()
    {
        const auto [place, step] = anywhere();
        run.sequencer.jumpTo(placeInSong(song, place, step));
        player.jumpTo(place, step);
    }

    void stop()
    {
        run.sequencer.stop();
        player.stop();
    }

    void setLoop(bool loopPattern)
    {
        run.sequencer.setOptions({.loopPattern = loopPattern});
        player.setOptions({.loopPattern = loopPattern});
    }

    void block(int frames)
    {
        run.block(song, frames);
        player.render(song, frames, expected);
    }

    std::pair<int, int> anywhere()
    {
        const int place = dice.between(0, static_cast<int>(song.order.size()) - 1);
        return {place, dice.between(0, stepCount - 1)};
    }

    Dice& dice;
    Song song;
    SequencerRun run;
    reference::Player player;
    std::vector<reference::Expected> expected;
};

/// Plays a random song with random edits and commands between blocks, and compares every event, and also how
/// long each note is heard.
void checkRandomSession(unsigned seed, int blocks)
{
    Dice dice(seed);
    Session session(dice, std::array{44100, 48000, 96000}[dice.between(0, 2)]);
    session.playSomewhere();
    for (int block = 0; block < blocks; ++block) {
        if (dice.oneIn(12))
            editAtRandom(session.song, dice);
        if (dice.oneIn(40))
            session.setLoop(dice.oneIn(2));
        if (dice.oneIn(25))
            session.jumpSomewhere();
        if (dice.oneIn(100))
            session.stop();
        if (dice.oneIn(session.player.isPlaying() ? 100 : 5))
            session.playSomewhere();
        session.block(dice.oneIn(3) ? dice.between(1, 2048) : 512);
        if (session.player.isPlaying() != (session.run.sequencer.state() == PlayState::playing)) {
            FAIL_CHECK("seed " << seed << ", block " << block << ": only one of the two still plays");
            return;
        }
    }
    const auto& played = session.run.events;
    const auto [real, expected] = std::ranges::mismatch(played, session.expected);
    if (real != played.end() || expected != session.expected.end())
        FAIL_CHECK("seed " << seed << ", event " << real - played.begin() << ": started at "
                           << (real == played.end() ? -1 : real->frame) << ", expected "
                           << (expected == session.expected.end() ? -1 : expected->frame));

    const std::vector<HeardNote> heard = heardFrom(played);
    const std::vector<HeardNote> bySpec = heardBySpec(session.player.playedSteps());
    const auto [realNote, note] = std::ranges::mismatch(heard, bySpec);
    if (realNote != heard.end() && note != bySpec.end())
        FAIL_CHECK("seed " << seed << ": heard " << *realNote << ", expected " << *note);
    CHECK(heard.size() == bySpec.size());
}

} // namespace

TEST_CASE("a tempo change keeps the place in the music")
{
    Song song = fullSong(120, 0);
    SequencerRun run(48000);
    run.sequencer.play(placeInSong(song, 0));
    run.block(song, 4500); // Three quarters of a step of 6000 samples.
    song.tempo = Tempo{60};
    run.block(song, 40000); // The last quarter lasts 3000 samples, and then steps last 12000.
    song.tempo = Tempo{240};
    run.block(song, 6000);
    // The second change comes at frame 44500, 1000 samples or a twelfth into the step from 43500.
    // The other eleven twelfths of a 3000-sample step are 2750.
    CHECK(startsOnTrack(run.events, 0) == std::vector<std::int64_t>{0, 7500, 19500, 31500, 43500, 47250, 50250});
}

TEST_CASE("more shuffle delays the next even step, and less brings it forward but never into the past")
{
    Song song = fullSong(120, 0);
    SequencerRun run(48000);
    run.sequencer.play(placeInSong(song, 0));
    run.block(song, 3000);
    song.shuffle = Shuffle{100};
    run.block(song, 10000); // Step 2 is due at 9000 instead of 6000. Step 3 stays at 12000.
    run.block(song, 7000); // Up to frame 20000. Step 4 is due at 21000.
    song.shuffle = Shuffle{0};
    run.block(song, 5000); // Step 4 was due at 18000, so it starts at once. Step 5 stays at 24000.
    CHECK(startsOnTrack(run.events, 0) == std::vector<std::int64_t>{0, 9000, 12000, 20000, 24000});
}

TEST_CASE("a note entered ahead of the playhead plays this time round, and one behind it the next time")
{
    Song song = makeNewSong();
    SequencerRun run(48000);
    run.sequencer.play(placeInSong(song, 0));
    run.block(song, 6000 * 10);
    song.patterns[0].at({3, 20}) = Note{};
    song.patterns[0].at({3, 5}) = Note{};
    run.block(song, 6000 * 32);
    CHECK(startsOnTrack(run.events, 3) == std::vector<std::int64_t>{6000 * 20, 6000 * 37});
}

TEST_CASE("a break put on or before the step now playing ends the pattern after that step")
{
    for (const int breakStep : {0, 4, 9, 10}) {
        CAPTURE(breakStep);
        Song song = fullSong(120, 0);
        fillWithNotes(addTo(song));
        SequencerRun run(48000);
        run.sequencer.play(placeInSong(song, 0));
        run.block(song, 6000 * 10 + 1); // Step 11 has just started.
        song.patterns[0].at({1, breakStep}) = PatternBreak{};
        run.block(song, 5999);
        CHECK(run.sequencer.position() == placeInSong(song, 0, 10));
        run.block(song, 1);
        CHECK(run.sequencer.position() == placeInSong(song, 1, 0));
        CHECK(startsOnTrack(run.events, 0).back() == 6000 * 11);
    }
}

TEST_CASE("a break taken out ahead of the playhead lets the pattern go on")
{
    Song song = fullSong(120, 0);
    song.patterns[0].at({0, 8}) = PatternBreak{};
    song.patterns[0].at({0, 12}) = PatternBreak{};
    SequencerRun run(48000);
    run.sequencer.play(placeInSong(song, 0));
    run.block(song, 6000 * 7 + 3000);
    song.patterns[0].at({0, 8}) = Empty{};
    run.block(song, 6000 * 4);
    CHECK(run.sequencer.position().step == 11);
    run.block(song, 6000);
    CHECK(run.sequencer.position().step == 0);
}

TEST_CASE("random edits, jumps, stops and starts never move a note from its exact sample")
{
    for (unsigned seed = 1; seed <= 250; ++seed)
        checkRandomSession(seed, 600);
}
