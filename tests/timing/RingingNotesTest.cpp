// How long a note is heard, measured in the sound itself: until the next note or stop on its track, whatever
// happens in between. A glide note bends the sound and lets it go on. The rules are under "What happens when"
// in docs/spec/synth-proposal.md. The songs are random, and keys are held over them.

#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "synth/engine/LiveEngine.h"
#include "synth/engine/SongPlayer.h"
#include "tests/support/Songs.h"
#include "tests/timing/Dice.h"
#include "tests/timing/SequencerRun.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <variant>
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
constexpr float loudEnoughForAStart = 0.6f; // The decay has begun by the first peak, most of all for low notes.

/// High enough for several waves in a short time, and all equally loud.
Note randomNote(Dice& dice, bool glide)
{
    return {.pitch = Pitch{dice.between(72, 96)}, .instrument = InstrumentNumber{dice.between(1, 2)}, .glide = glide};
}

Slot randomSlot(Dice& dice)
{
    const int kind = dice.between(0, 99);
    if (kind < 20)
        return randomNote(dice, dice.oneIn(3));
    if (kind < 30)
        return Stop{};
    return kind < 31 ? Slot{PatternBreak{}} : Slot{Empty{}};
}

Song randomSong(Dice& dice, int tracks)
{
    Song song = songWithFourPatterns();
    song.shuffle = Shuffle{4 * dice.between(0, 25)};
    song.instruments = {pluckedWithSustain(100 * sustains[0]), pluckedWithSustain(100 * sustains[1])};
    for (int row = 0; row < rowCount; ++row)
        song.patterns.push_back({.id = patternWithNumber(rowCount + row)});
    const auto idOf = [](int number) { return std::optional(patternWithNumber(number)); };
    song.order.push_back({.patterns = {idOf(4), idOf(5), idOf(6), idOf(7)}});
    song.order.push_back({.patterns = {idOf(1), idOf(4), std::nullopt, idOf(6)}});
    song.order.push_back(again(song.order[dice.between(0, 1)]));
    for (int place = 0; place < 2; ++place)
        for (int track = 0; track < tracks; ++track)
            for (int step = 0; step < stepCount; ++step)
                slotIn(song, place, {track, step}) = randomSlot(dice);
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

    /// A note or a stop of the song. Both also end a key that is held.
    void hear(const Slot& slot, std::int64_t frame)
    {
        const auto* note = std::get_if<Note>(&slot);
        if (!note)
            letGo(frame);
        else if (note->glide && owner != Owner::nobody)
            owner = Owner::song; // The same sound goes on, and belongs to the song from now on.
        else
            start(*note, Owner::song, frame);
    }

    Owner owner = Owner::nobody;
    int instrument = 1;
    std::int64_t changedAt = -settledAfter;
    std::int64_t startedAt = -settledAfter;
};

/// The level of a note that does not fall at all after its attack.
float fullLevel()
{
    Song song = makeNewSong();
    song.instruments = {pluckedWithSustain(100)};
    song.patterns[0].at({0, 0}) = Note{.pitch = Pitch{84}};
    SongPlayer player(sampleRate);
    player.play(startOfSong(song));
    std::vector<float> left(settledAfter), right(settledAfter);
    return player.render(PlayableSong(std::make_shared<const Song>(song)), {left, right}).tracks[0];
}

/// A random song with keys, jumps, loops and edits, played by the real player and followed on paper. The level
/// of every track is compared all the time.
class Listening {
public:
    explicit Listening(unsigned seed) : dice(seed), editor(randomSong(dice, trackCount))
    {
        editor.onChange = [this] { playable = std::make_unique<const PlayableSong>(editor.snapshot()); };
        editor.onChange();
    }

    /// False after the first difference.
    bool block()
    {
        if (paper.isPlaying())
            actAtRandom();
        else // Without a key in the same block, which would come after the first step.
            playSomewhere();

        events.clear();
        paper.render(editor.song(), blockFrames, events);
        for (const reference::Expected& event : events)
            expected[event.track].hear(event.slot, event.frame);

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
        if (dice.oneIn(40)) {
            const int track = anyTrack();
            const Note note = randomNote(dice, false);
            real.sound(track, note);
            expected[track].start(note, ExpectedTrack::Owner::key, frame);
        }
        if (dice.oneIn(60)) {
            const int track = anyTrack();
            real.letGo(track);
            if (expected[track].owner == ExpectedTrack::Owner::key)
                expected[track].letGo(frame);
        }
        if (dice.oneIn(300)) {
            const auto [place, step] = anywhere();
            real.jumpTo(placeInSong(editor.song(), place, step));
            paper.jumpTo(place, step);
        }
        if (dice.oneIn(400)) {
            const bool loops = dice.oneIn(3);
            real.setOptions({.loopPattern = loops});
            paper.setOptions({.loopPattern = loops});
        }
        if (dice.oneIn(50))
            edit();
    }

    /// Nothing that already sounds may change by this.
    void edit()
    {
        const int place = dice.between(0, static_cast<int>(editor.song().order.size()) - 1);
        const SlotPosition slot{anyTrack(), dice.between(0, stepCount - 1)};
        const SlotRect block{.track = slot.track,
            .step = slot.step,
            .tracks = std::min(dice.between(1, 4), trackCount - slot.track),
            .steps = std::min(dice.between(1, 12), stepCount - slot.step)};
        switch (dice.between(0, 3)) {
        case 0: REQUIRE(editor.apply(setSlot(place, slot, randomSlot(dice))).ok()); break;
        case 1: REQUIRE(editor.apply(cutSlots(place, block)).ok()); break;
        case 2: editor.redo(); break;
        default: editor.undo();
        }
    }

    void playSomewhere()
    {
        const auto [place, step] = anywhere();
        real.play(placeInSong(editor.song(), place, step));
        paper.play(place, step);
    }

    struct Place {
        int place;
        int step;
    };

    Place anywhere()
    {
        const int place = dice.between(0, static_cast<int>(editor.song().order.size()) - 1);
        return {place, dice.between(0, stepCount - 1)};
    }

    int anyTrack() { return dice.between(0, trackCount - 1); }

    bool soundsRight(int track) const
    {
        const ExpectedTrack& onPaper = expected[track];
        const float level = std::ranges::max(recent[track]) / full;
        const auto windowFrames = static_cast<std::int64_t>(recent[track].size()) * blockFrames;
        CAPTURE(track);
        CAPTURE(frame);
        CAPTURE(level);
        // A key and a stop of the song can come at the same frame. Then nothing starts.
        const bool hasJustStarted
            = onPaper.owner != ExpectedTrack::Owner::nobody && onPaper.changedAt == onPaper.startedAt;
        if (hasJustStarted && frame - onPaper.startedAt == windowFrames && level < loudEnoughForAStart) {
            FAIL_CHECK("a note did not start");
            return false;
        }
        if (frame - windowFrames - onPaper.changedAt < settledAfter)
            return true;
        const double sustain = sustains.at(static_cast<std::size_t>(onPaper.instrument - 1));
        const double steady = onPaper.owner == ExpectedTrack::Owner::nobody ? 0 : sustain;
        if (std::abs(level - steady) > 0.05) {
            FAIL_CHECK("the level should be " << steady);
            return false;
        }
        return true;
    }

    const float full = fullLevel();
    Dice dice;
    Editor editor;
    std::unique_ptr<const PlayableSong> playable;
    SongPlayer real{sampleRate};
    reference::Player paper{sampleRate, {}};
    std::vector<reference::Expected> events;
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

float loudestOf(std::span<const float> part)
{
    float most = 0;
    for (const float sample : part)
        most = std::max(most, std::abs(sample));
    return most;
}

using Edit = std::function<void(Editor&)>;

/// A note on step 1 of tracks 1 and 6. The one on track 1 rings until the stop, if there is one. The edit
/// comes in the middle of step 5. Typing the note on track 1 is the last thing that undo can take back.
std::vector<float> soundOf16Steps(std::optional<int> stopAt, const Edit& edit = nullptr)
{
    Song song = songWithFourPatterns();
    song.instruments = {pluckedWithSustain(100)};
    slotIn(song, 0, {5, 0}) = Note{.pitch = Pitch{76}};
    if (stopAt)
        song.patterns[0].at({0, *stopAt}) = Stop{};
    Editor editor(song);
    REQUIRE(editor.apply(setSlot(0, {0, 0}, Note{.pitch = Pitch{81}})).ok());

    LiveEngine engine;
    engine.prepare(sampleRate, 512);
    editor.onChange = [&] { engine.setSong(editor.snapshot()); };
    editor.onChange();
    engine.play(startOfSong(editor.song()));
    std::vector<float> left(16 * stepFrames), right(left.size());
    for (std::size_t done = 0; done < left.size(); done += 100) {
        if (edit && done == 4 * stepFrames + 3000)
            edit(editor);
        engine.process(&left[done], &right[done], 100);
    }
    return left;
}

} // namespace

TEST_CASE("in random songs with keys held over them, every track sounds, is silent and starts a note when it should")
{
    for (unsigned seed = 1; seed <= 3; ++seed) {
        CAPTURE(seed);
        Listening listening(seed);
        for (int block = 0; block < 60 * stepFrames / blockFrames; ++block)
            if (!listening.block())
                break;
    }
}

TEST_CASE("a sound rings at the pitch of the last note that it slid to")
{
    for (unsigned seed = 1; seed <= 5; ++seed) {
        CAPTURE(seed);
        Dice dice(seed);
        Song song = randomSong(dice, 1);
        for (Column& column : song.order)
            column.patterns = {column.patterns[0]}; // Another row would sound on another track.
        constexpr int frames = 60 * stepFrames;
        std::vector<float> left(frames), right(frames);
        SongPlayer player(sampleRate);
        player.play(startOfSong(song));
        player.render(PlayableSong(std::make_shared<const Song>(song)), {left, right});

        std::vector<reference::Expected> events;
        reference::Player paper(sampleRate, {});
        paper.play(0, 0);
        paper.render(song, frames, events);

        std::optional<Pitch> ringing;
        for (const reference::Expected& event : events) {
            CAPTURE(event.frame);
            if (event.frame > 0) {
                const auto from = static_cast<std::size_t>(event.frame - 1200);
                const auto before = std::span<const float>(left).subspan(from, 1200);
                if (ringing)
                    CHECK(std::abs(1200 * std::log2(hertzOf(before) / hertzOfPitch(*ringing))) < 10); // In cents.
                else
                    CHECK(loudestOf(before) == 0);
            }
            const auto* note = std::get_if<Note>(&event.slot);
            ringing = note ? std::optional(note->pitch) : std::nullopt;
        }
    }
}

TEST_CASE("a note that is taken out of the grid while it sounds rings on until the next stop, like any other")
{
    constexpr SlotRect theNote{.track = 0, .step = 0, .tracks = 1, .steps = 1};
    constexpr SlotRect noteAndStop{.track = 0, .step = 0, .tracks = 1, .steps = 9};
    const auto apply = [](Command command) {
        return [=](Editor& editor) { REQUIRE(editor.apply(command).ok()); };
    };
    const std::vector<float> undisturbed = soundOf16Steps(8);
    SUBCASE("cut") { CHECK(soundOf16Steps(8, apply(cutSlots(0, theNote))) == undisturbed); }
    SUBCASE("cleared") { CHECK(soundOf16Steps(8, apply(clearSlots(0, theNote))) == undisturbed); }
    SUBCASE("moved to another track, behind the playhead")
    {
        CHECK(soundOf16Steps(8, apply(moveSlots(0, theNote, {.tracks = 2, .steps = 1}))) == undisturbed);
    }
    SUBCASE("undone")
    {
        const auto undo = [](Editor& editor) { REQUIRE(editor.undo().has_value()); };
        CHECK(soundOf16Steps(8, undo) == undisturbed);
    }
    SUBCASE("cut together with its stop, so nothing ends it")
    {
        const std::vector<float> endless = soundOf16Steps(std::nullopt);
        CHECK(soundOf16Steps(8, apply(cutSlots(0, noteAndStop))) == endless);
        CHECK(endless != undisturbed);
    }
    SUBCASE("with a new stop, which ends it earlier")
    {
        const auto stopEarlier = [&](Editor& editor) {
            apply(cutSlots(0, theNote))(editor);
            apply(setSlot(0, {0, 6}, Stop{}))(editor);
        };
        CHECK(soundOf16Steps(8, stopEarlier) == soundOf16Steps(6));
    }
}
