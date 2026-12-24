// How long notes last, measured in the sound itself: "How long notes last" and "Glide and instruments" in
// docs/spec/feature-spec.md. The songs are random, and keys are held over them.

#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "synth/engine/LiveEngine.h"
#include "synth/engine/SongPlayer.h"
#include "tests/timing/HeardNotes.h"
#include "tests/timing/SequencerRun.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <random>
#include <span>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int sampleRate = 48000;
constexpr int stepFrames = 6000;   // At 120 beats a minute, without shuffle.
constexpr int blockFrames = 120;   // Every step starts with a block when the shuffle is a multiple of 4%.
constexpr int settledAfter = 1200; // By then a decay and a release of 10 ms are over.

/// Loud for a moment, then steady. So a level tells whether a note has just started, or goes on, or is over,
/// and from which instrument it comes.
Instrument pluckedWithSustain(double percent)
{
    return {.name = "Test",
        .controls = {{"waveform", "sine"}, {"attack", 1.0}, {"decay", 10.0}, {"sustain", percent}, {"release", 10.0},
            {"glide_time", 0.25}}};
}

constexpr std::array sustains{0.2, 0.45};
constexpr float loudEnoughForAStart = 0.6f; // The first peak is lower for low notes, whose waves are longer.

class Dice {
public:
    explicit Dice(unsigned seed) : engine(seed) {}

    // Not std::uniform_int_distribution, whose results differ between standard libraries.
    int between(int low, int high) { return low + static_cast<int>(engine() % static_cast<unsigned>(high - low + 1)); }
    bool oneIn(int chances) { return between(1, chances) == 1; }

private:
    std::mt19937 engine;
};

/// High enough for several waves in a short time, and all equally loud.
Note randomNote(Dice& dice, bool glide)
{
    return {.pitch = Pitch{dice.between(72, 96)}, .instrument = InstrumentNumber{dice.between(1, 2)}, .glide = glide};
}

Slot randomSlot(Dice& dice)
{
    const int kind = dice.between(0, 99);
    if (kind < 45)
        return Hold{};
    if (kind < 80)
        return randomNote(dice, dice.oneIn(3));
    return kind < 81 ? Slot{PatternBreak{}} : Slot{Empty{}};
}

Song randomSong(Dice& dice, int tracks)
{
    Song song = makeNewSong();
    song.shuffle = Shuffle{4 * dice.between(0, 25)};
    song.instruments = {pluckedWithSustain(100 * sustains[0]), pluckedWithSustain(100 * sustains[1])};
    addTo(song);
    addTo(song);
    for (Pattern& pattern : song.patterns)
        for (int track = 0; track < tracks; ++track)
            for (Slot& slot : pattern.slots[track])
                slot = randomSlot(dice);
    song.order.push_back(song.patterns[dice.between(0, 2)].id);
    return song;
}

/// What must be heard on one track, one change after the other.
struct ExpectedTrack {
    enum class Owner { nobody, song, key };

    void start(const Note& note, Owner by, std::int64_t frame)
    {
        owner = by;
        instrument = note.instrument.value();
        startedAt = changedAt = frame;
    }

    void letGo(std::int64_t frame)
    {
        if (owner != Owner::nobody)
            changedAt = frame;
        owner = Owner::nobody;
    }

    void step(const Slot& slot, std::int64_t frame)
    {
        if (const auto* note = std::get_if<Note>(&slot)) {
            if (note->glide && owner != Owner::nobody)
                owner = Owner::song; // The same sound goes on, and belongs to the song from now on.
            else
                start(*note, Owner::song, frame);
        } else if (std::holds_alternative<Empty>(slot) && owner == Owner::song)
            letGo(frame);
    }

    Owner owner = Owner::nobody;
    int instrument = 1;
    std::int64_t changedAt = -settledAfter;
    std::int64_t startedAt = -settledAfter;
};

float loudestStart()
{
    Song song = makeNewSong();
    song.instruments = {pluckedWithSustain(100 * sustains[0])};
    song.patterns[0].at({0, 0}) = Note{.pitch = Pitch{84}};
    SongPlayer player(sampleRate);
    player.play(startOfSong(song));
    std::vector<float> left(settledAfter), right(settledAfter);
    return player.render(PlayableSong(std::make_shared<const Song>(song)), {left, right}).tracks[0];
}

/// A random song with keys, jumps and edits, played by the real player and followed on paper. The level of
/// every track is compared all the time.
class Listening {
public:
    explicit Listening(unsigned seed) : dice(seed), song(randomSong(dice, trackCount))
    {
        real.play(placeInSong(song, 0));
        paper.play(0, 0);
        changeSong();
    }

    /// False after the first difference.
    bool block()
    {
        if (frame > 0) // A key sent right after Play would come after the first step, and not before it.
            actAtRandom();
        const std::size_t stepsBefore = paper.playedSteps().size();
        paper.render(song, blockFrames, ignored);
        for (std::size_t index = stepsBefore; index < paper.playedSteps().size(); ++index)
            for (int track = 0; track < trackCount; ++track)
                expected[track].step(paper.playedSteps()[index].slots[track], paper.playedSteps()[index].frame);

        const Levels levels = real.render(*playable, {left, right});
        frame += blockFrames;
        for (int track = 0; track < trackCount; ++track) {
            std::ranges::rotate(recent[track], recent[track].begin() + 1);
            recent[track].back() = levels.tracks[track];
            if (!soundsRight(track))
                return false;
        }
        return true;
    }

private:
    void actAtRandom()
    {
        const int track = dice.between(0, trackCount - 1);
        if (dice.oneIn(40)) {
            const Note note = randomNote(dice, false);
            real.sound(track, note);
            expected[track].start(note, ExpectedTrack::Owner::key, frame);
        }
        if (const int key = dice.between(0, trackCount - 1); dice.oneIn(60)) {
            real.letGo(key);
            if (expected[key].owner == ExpectedTrack::Owner::key)
                expected[key].letGo(frame);
        }
        if (dice.oneIn(300)) {
            const int place = dice.between(0, static_cast<int>(song.order.size()) - 1);
            const int step = dice.between(0, stepCount - 1);
            real.jumpTo(placeInSong(song, place, step));
            paper.jumpTo(place, step);
        }
        if (dice.oneIn(100)) {
            Pattern& pattern = song.patterns[dice.between(0, 2)];
            pattern.at({dice.between(0, trackCount - 1), dice.between(0, stepCount - 1)}) = randomSlot(dice);
            changeSong();
        }
    }

    void changeSong() { playable = std::make_unique<const PlayableSong>(std::make_shared<const Song>(song)); }

    bool soundsRight(int track) const
    {
        const ExpectedTrack& paperTrack = expected[track];
        const float level = std::ranges::max(recent[track]) / full;
        const auto windowFrames = static_cast<std::int64_t>(recent[track].size()) * blockFrames;
        CAPTURE(track);
        CAPTURE(frame);
        CAPTURE(level);
        const bool hasJustStarted = paperTrack.changedAt == paperTrack.startedAt;
        if (hasJustStarted && frame - paperTrack.startedAt == windowFrames && level < loudEnoughForAStart) {
            FAIL_CHECK("a note did not start");
            return false;
        }
        if (frame - windowFrames - paperTrack.changedAt < settledAfter)
            return true;
        const double sustain = sustains.at(static_cast<std::size_t>(paperTrack.instrument - 1));
        const double steady = paperTrack.owner == ExpectedTrack::Owner::nobody ? 0 : sustain;
        if (std::abs(level - steady) > 0.05) {
            FAIL_CHECK("the level should be " << steady);
            return false;
        }
        return true;
    }

    const float full = loudestStart();
    Dice dice;
    Song song;
    std::unique_ptr<const PlayableSong> playable;
    SongPlayer real{sampleRate};
    reference::Player paper{sampleRate, {}};
    std::vector<reference::Expected> ignored;
    std::array<ExpectedTrack, trackCount> expected;
    std::array<std::array<float, 4>, trackCount> recent{}; ///< The level of the last blocks.
    std::array<float, blockFrames> left{};
    std::array<float, blockFrames> right{};
    std::int64_t frame = 0;
};

/// From the times at which the wave goes up through zero. Zero without such a wave.
double hertzOf(std::span<const float> wave)
{
    double first = 0;
    double last = 0;
    int count = 0;
    for (std::size_t index = 1; index < wave.size(); ++index)
        if (wave[index - 1] < 0 && wave[index] >= 0) {
            last = static_cast<double>(index) - wave[index] / (wave[index] - wave[index - 1]);
            if (count++ == 0)
                first = last;
        }
    return count < 2 ? 0 : (count - 1) * sampleRate / (last - first);
}

double hertzOfPitch(Pitch pitch) { return 440 * std::exp2((pitch.value() - 69) / 12.0); }

/// Two held notes on different tracks, of which one goes away while it sounds.
struct TwoNotes {
    using Edit = std::function<void(Editor&)>;

    static constexpr int editedTrack = 0;
    static constexpr int otherTrack = 5;

    /// Plays 16 steps, with the edit in the middle of step index 4.
    static std::vector<float> play(bool withEdited, bool withOther, const Edit& edit)
    {
        Song song = makeNewSong();
        song.instruments = {pluckedWithSustain(100)};
        Editor editor(song);
        if (withOther)
            typeHeldNote(editor, otherTrack, Pitch{76});
        if (withEdited)
            typeHeldNote(editor, editedTrack, Pitch{81});

        LiveEngine engine;
        engine.prepare(sampleRate, 512);
        editor.onChange = [&] { engine.setSong(editor.snapshot()); };
        editor.onChange();
        engine.play(startOfSong(editor.song()));
        std::vector<float> left(16 * stepFrames), right(left.size());
        for (std::size_t done = 0; done < left.size(); done += 100) {
            if (done == 4 * stepFrames + 3000 && withEdited)
                edit(editor);
            engine.process(&left[done], &right[done], 100);
        }
        return left;
    }

    /// Quiet enough to keep the limiter out of it.
    static void typeHeldNote(Editor& editor, int track, Pitch pitch)
    {
        const PatternId pattern = editor.song().patterns[0].id;
        editor.beginGroup();
        REQUIRE(editor.apply(setSlot(pattern, {track, 0}, Note{.pitch = pitch, .velocity = Velocity{30}})).ok());
        for (int step = 1; step < stepCount; ++step)
            REQUIRE(editor.apply(setSlot(pattern, {track, step}, Hold{})).ok());
        editor.endGroup();
    }
};

float loudest(std::span<const float> part)
{
    float most = 0;
    for (const float sample : part)
        most = std::max(most, std::abs(sample));
    return most;
}

} // namespace

TEST_CASE("in random songs with keys held over them, every track sounds, is silent and starts a note when it should")
{
    for (unsigned seed = 1; seed <= 12; ++seed) {
        CAPTURE(seed);
        Listening listening(seed);
        for (int block = 0; block < 60 * stepFrames / blockFrames; ++block)
            if (!listening.block())
                break;
    }
}

TEST_CASE("a sound ends each step at the pitch of the last note that it slid to")
{
    for (unsigned seed = 1; seed <= 12; ++seed) {
        CAPTURE(seed);
        Dice dice(seed);
        const Song song = randomSong(dice, 1);
        constexpr int frames = 60 * stepFrames;

        std::vector<float> left(frames), right(frames);
        SongPlayer player(sampleRate);
        player.play(startOfSong(song));
        player.render(PlayableSong(std::make_shared<const Song>(song)), {left, right});

        reference::Player paper(sampleRate, {});
        std::vector<reference::Expected> ignored;
        paper.play(0, 0);
        paper.render(song, frames, ignored);
        const auto& steps = paper.playedSteps();
        const std::vector<HeardNote> heard = heardBySpec(steps);

        for (std::size_t index = 1; index < steps.size(); ++index) {
            const std::int64_t end = steps[index].frame;
            double expected = 0;
            for (const HeardNote& sound : heard)
                if (sound.start < end && (!sound.end || *sound.end >= end)) {
                    expected = hertzOfPitch(sound.note.pitch);
                    for (const HeardNote::Bend& bend : sound.bends)
                        if (bend.frame < end)
                            expected = hertzOfPitch(bend.to.pitch);
                }
            CAPTURE(end);
            const auto lastPart = std::span<const float>(left).subspan(static_cast<std::size_t>(end - 1200), 1200);
            if (expected == 0)
                CHECK(loudest(lastPart) == 0);
            else
                CHECK(std::abs(1200 * std::log2(hertzOf(lastPart) / expected)) < 10); // In cents.
        }
    }
}

TEST_CASE("a held note that is taken away while it sounds ends with the step, and the other track loses no sample")
{
    TwoNotes::Edit takeAway;
    const auto pattern = PatternId{1};
    SUBCASE("cut with its marks")
    {
        takeAway = [=](Editor& editor) {
            REQUIRE(editor.apply(cutSlots(pattern, {.track = 0, .step = 0, .tracks = 1, .steps = stepCount})).ok());
        };
    }
    SUBCASE("the note alone is deleted")
    {
        takeAway = [=](Editor& editor) { REQUIRE(editor.apply(clearSlots(pattern, {.track = 0, .step = 0})).ok()); };
    }
    SUBCASE("the marks after the playhead are deleted")
    {
        takeAway = [=](Editor& editor) { REQUIRE(editor.apply(clearSlots(pattern, {.track = 0, .step = 5})).ok()); };
    }
    SUBCASE("undone")
    {
        takeAway = [](Editor& editor) { REQUIRE(editor.undo().has_value()); };
    }

    const std::vector<float> edited = TwoNotes::play(true, false, takeAway);
    const std::span<const float> part(edited);
    CHECK(loudest(part.subspan(5 * stepFrames - 500, 500)) > 0.01f);
    CHECK(loudest(part.subspan(5 * stepFrames + settledAfter)) == 0);

    const std::vector<float> other = TwoNotes::play(false, true, takeAway);
    const std::vector<float> both = TwoNotes::play(true, true, takeAway);
    float greatest = 0;
    for (std::size_t index = 0; index < both.size(); ++index)
        greatest = std::max(greatest, std::abs(both[index] - edited[index] - other[index]));
    CHECK(greatest < 1e-6f);
    CHECK(loudest(std::span(other).last(500)) > 0.01f);
}
