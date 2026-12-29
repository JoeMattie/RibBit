// The click of METRO, as it comes out of the engine.

#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "synth/engine/LiveEngine.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <memory>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int stepFrames = 6000; // At 120 beats per minute.

struct Click {
    int frame; ///< Where its step begins, without the delay of the limiter.
    bool isHigh;

    friend bool operator==(const Click&, const Click&) = default;
};

/// The engine with an empty song, so that nothing but the click can be heard.
struct Rig {
    explicit Rig(int blockFramesToUse = 480) : blockFrames(blockFramesToUse)
    {
        engine.prepare(sampleRate, blockFrames);
        send();
    }

    void send() { engine.setSong(editor.snapshot()); }

    void change(const Command& command)
    {
        REQUIRE(editor.apply(command).ok());
        send();
    }

    void hear(int frames)
    {
        for (int done = 0; done < frames; done += blockFrames) {
            std::vector<float> left(static_cast<std::size_t>(std::min(blockFrames, frames - done))), right(left);
            engine.process(left.data(), right.data(), static_cast<int>(left.size()));
            REQUIRE(left == right);
            heard.insert(heard.end(), left.begin(), left.end());
        }
    }

    float loudest() const
    {
        float most = 0;
        for (const float sample : heard)
            most = std::max(most, std::abs(sample));
        return most;
    }

    /// Every click in what was heard. It begins with the first sample after a while of silence, and the sine wave of a
    /// high one crosses zero more often.
    std::vector<Click> clicks() const
    {
        constexpr int silentBefore = 100; // At the highest tempo, there are 170 between two clicks.
        const int measured = static_cast<int>(std::lround(0.02 * rate));
        constexpr int crossingsBetweenBoth = 56; // 48 at 1,200 and 64 at 1,600 Hz.
        std::vector<Click> found;
        int silent = silentBefore;
        for (int frame = 0; frame + measured < static_cast<int>(heard.size()); ++frame) {
            const auto sample = heard.begin() + frame;
            if (*sample != 0.0f && silent >= silentBefore) {
                int crossings = 0;
                for (int next = 0; next < measured; ++next)
                    crossings += sample[next] * sample[next + 1] < 0 ? 1 : 0;
                // A sine wave is still at 0 where it begins.
                found.push_back({frame - 1 - engine.delayFrames(), crossings > crossingsBetweenBoth});
            }
            silent = *sample == 0.0f ? silent + 1 : 0;
        }
        return found;
    }

    /// Where there should be clicks, by what the engine tells the screen about the playhead.
    std::vector<Click> clicksDue()
    {
        std::vector<Click> due;
        while (const auto crossing = engine.nextStepCrossing())
            if (crossing->from == 0 && crossing->position.step % 4 == 0)
                due.push_back({static_cast<int>(std::lround(crossing->start * sampleRate)),
                    crossing->position.step == 0});
        const int end = static_cast<int>(heard.size()) - 1500; // One that has only begun is not looked for.
        std::erase_if(due, [end](const Click& click) { return click.frame > end; });
        return due;
    }

    /// The sound device goes over to this many samples a second. What was heard before is forgotten.
    void changeRate(double newRate)
    {
        rate = newRate;
        engine.prepare(rate, blockFrames);
        heard.clear();
    }

    int blockFrames;
    double rate = sampleRate;
    Editor editor;
    LiveEngine engine;
    std::vector<float> heard;
};

Song withNotes(Volume master = Volume{100})
{
    Song song = songWithFourPatterns();
    song.masterVolume = master;
    for (int step = 0; step < stepCount; step += 3)
        slotIn(song, 0, {step % 5, step}) = Note{.pitch = Pitch{45 + step}, .velocity = Velocity{50}};
    return song;
}

std::vector<float> played(const Song& song, bool withMetronome, int frames)
{
    LiveEngine engine;
    engine.prepare(sampleRate, 480);
    engine.setSong(std::make_shared<const Song>(song));
    engine.setMetronome(withMetronome);
    engine.play({0, 0});
    std::vector<float> left(static_cast<std::size_t>(frames)), right(left);
    engine.process(left.data(), right.data(), frames);
    return left;
}

} // namespace

TEST_CASE("the metronome clicks on steps 1, 5, 9 and so on, and higher on step 1")
{
    for (const int blockFrames : {64, 441, 512, 8192, 60000}) {
        CAPTURE(blockFrames);
        Rig rig(blockFrames);
        rig.engine.setMetronome(true);
        rig.engine.play({0, 0});
        rig.hear(36 * stepFrames); // Past the end of the 32 steps.
        const std::vector<Click> clicks = rig.clicks();
        REQUIRE(clicks.size() == 9);
        for (int beat = 0; beat < 9; ++beat)
            CHECK(clicks[static_cast<std::size_t>(beat)] == Click{4 * beat * stepFrames, beat % 8 == 0});
    }
}

TEST_CASE("the metronome clicks when the screen shows the step, also while a maximizer brings the song later")
{
    Rig rig;
    rig.change(setMasterEffect(1, Maximizer{}));
    rig.engine.setMetronome(true);
    rig.engine.play({0, 0});
    rig.hear(16 * stepFrames);
    CHECK(rig.engine.delayFrames() == 96 + 144); // The limiter and the maximizer.
    CHECK(rig.clicks() == rig.clicksDue());
    CHECK(rig.clicks().size() == 4);
}

TEST_CASE("the metronome is off at first, and silent while nothing plays")
{
    Rig rig;
    rig.engine.play({0, 0});
    rig.hear(5 * stepFrames);
    CHECK(rig.loudest() == 0.0f);

    rig.engine.stop();
    rig.engine.setMetronome(true);
    rig.hear(5 * stepFrames);
    CHECK(rig.loudest() == 0.0f);

    rig.engine.play({0, 0}); // Stopped again before it is heard.
    rig.engine.stop();
    rig.hear(5 * stepFrames);
    CHECK(rig.loudest() == 0.0f);
}

TEST_CASE("the metronome can be switched while the song plays")
{
    Rig rig;
    rig.engine.play({0, 0});
    rig.hear(stepFrames / 2); // In step 1, which gets no late click.
    rig.engine.setMetronome(true);
    rig.hear(10 * stepFrames);
    rig.engine.setMetronome(false);
    rig.hear(10 * stepFrames);
    CHECK(rig.clicks() == std::vector<Click>{{4 * stepFrames, false}, {8 * stepFrames, false}});
}

TEST_CASE("the metronome counts from step 1 of each column, also of a short one")
{
    Rig rig;
    rig.change(setSlot(0, {2, 6}, PatternBreak{}));
    rig.engine.setMetronome(true);
    rig.engine.play({0, 0});
    rig.hear(17 * stepFrames);
    CHECK(rig.clicks()
        == std::vector<Click>{{0, true},
            {4 * stepFrames, false},
            {6 * stepFrames, true},
            {10 * stepFrames, false},
            {12 * stepFrames, true},
            {16 * stepFrames, false}});
}

TEST_CASE("the metronome keeps to the steps through shuffle, new tempos, jumps and Loop")
{
    for (const int blockFrames : {100, 480, 7000}) {
        CAPTURE(blockFrames);
        Rig rig(blockFrames);
        rig.change(setSlot(0, {2, 13}, PatternBreak{})); // An odd number of steps, which shuffle makes longer.
        rig.change(setShuffle(Shuffle{70}));
        rig.engine.setMetronome(true);
        rig.engine.setOptions({.loopPattern = true});
        rig.engine.play({0, 3});
        rig.hear(20 * stepFrames);
        rig.engine.jumpTo({0, 6});
        rig.hear(5 * stepFrames);
        rig.engine.jumpTo({0, 0});
        rig.hear(7 * stepFrames);
        for (const int tempo : {77, 280, 40, 133}) {
            rig.change(setTempo(Tempo{tempo}));
            rig.hear(9 * stepFrames + 1234);
        }
        rig.change(setShuffle(Shuffle{20}));
        rig.hear(20 * stepFrames);

        const std::vector<Click> clicks = rig.clicks(), due = rig.clicksDue();
        CHECK(due.size() > 20);
        REQUIRE(clicks.size() == due.size());
        for (std::size_t index = 0; index < due.size(); ++index) {
            CAPTURE(index);
            CHECK(std::abs(clicks[index].frame - due[index].frame) <= 1);
            CHECK(clicks[index].isHigh == due[index].isHigh);
        }
    }
}

TEST_CASE("a song of one step has a high click on each, and at the highest tempo none is lost")
{
    Rig rig;
    rig.change(setSlot(0, {0, 1}, PatternBreak{}));
    rig.change(setTempo(Tempo{Tempo::highest}));
    rig.engine.setMetronome(true);
    rig.engine.play({0, 0});
    rig.hear(static_cast<int>(sampleRate));
    const std::vector<Click> clicks = rig.clicks(), due = rig.clicksDue();
    CHECK(due.size() >= 17);
    CHECK(clicks == due);
}

TEST_CASE("only the volume of the song changes the click, and not the tracks, MUTE or SOLO")
{
    const auto clickWith = [](const std::function<void(Song&)>& change) {
        Song song = makeNewSong();
        change(song);
        return played(song, true, 5 * stepFrames);
    };
    const std::vector<float> usual = clickWith([](Song&) {});
    CHECK(clickWith([](Song& song) {
        for (TrackSettings& track : song.tracks)
            track = {.volume = Volume{0}, .mute = true};
        song.tracks[3].solo = true;
    }) == usual);

    const std::vector<float> half = clickWith([](Song& song) { song.masterVolume = Volume{50}; });
    bool isHalf = true;
    for (std::size_t frame = 0; frame < usual.size(); ++frame)
        isHalf = isHalf && half[frame] == usual[frame] / 2;
    CHECK(isHalf);
    const std::vector<float> none = clickWith([](Song& song) { song.masterVolume = Volume{0}; });
    CHECK(std::ranges::all_of(none, [](float sample) { return sample == 0.0f; }));
}

TEST_CASE("the click keeps the volume of the song that is set by hand while automation changes it")
{
    const auto clickWith = [](bool isAutomated, Volume volume) {
        Song song = makeNewSong();
        song.masterVolume = volume;
        if (isAutomated) {
            song.patterns[0].automation[{0, 0}].changes = {{"master.volume", 0.0}};
            song.patterns[0].automation[{2, 7}] = {.changes = {{"master.volume", 90.0}}, .glide = true};
        }
        Rig rig;
        rig.engine.setSong(std::make_shared<const Song>(song));
        rig.engine.setMetronome(true);
        rig.engine.play({0, 0});
        rig.hear(6 * stepFrames);
        song.masterVolume = Volume{40}; // While automation still holds it elsewhere.
        rig.engine.setSong(std::make_shared<const Song>(song));
        rig.hear(6 * stepFrames);
        return rig.heard;
    };
    for (const int volume : {100, 30}) {
        const std::vector<float> click = clickWith(true, Volume{volume});
        CHECK(std::ranges::max(click) > 0.05f);
        const bool isSame = click == clickWith(false, Volume{volume}); // A failure must not print every sample.
        CHECK(isSame);
    }
}

TEST_CASE("the metronome changes nothing in the song's own sound, and no track shows it")
{
    constexpr int frames = 40 * stepFrames;
    const std::vector<float> song = played(withNotes(), false, frames);
    const std::vector<float> both = played(withNotes(), true, frames);
    const std::vector<float> click = played(makeNewSong(), true, frames);
    float furthest = 0, loudest = 0;
    for (std::size_t frame = 0; frame < song.size(); ++frame) {
        furthest = std::max(furthest, std::abs(both[frame] - song[frame] - click[frame]));
        loudest = std::max(loudest, std::abs(both[frame]));
    }
    REQUIRE(loudest < Limiter::ceiling); // The limiter had nothing to do.
    CHECK(furthest < 1e-6f);

    Rig rig;
    rig.engine.setMetronome(true);
    rig.engine.play({0, 0});
    rig.hear(2 * stepFrames);
    const Levels levels = rig.engine.takeLevels();
    CHECK(std::ranges::all_of(levels.tracks, [](float level) { return level == 0.0f; }));
    CHECK(levels.song == 0.0f);
    CHECK(levels.left > 0.1f);
}

TEST_CASE("the metronome stays on and in its place when the sound device changes its sample rate")
{
    for (const double newRate : {24000.0, 44100.0, 96000.0}) {
        CAPTURE(newRate);
        const int newStepFrames = static_cast<int>(std::lround(newRate / 8));
        Rig rig;
        rig.engine.setMetronome(true);
        rig.engine.play({0, 0});
        rig.hear(30 * stepFrames + stepFrames / 2); // Into step 31, which starts again at the new rate.
        rig.changeRate(newRate);
        rig.hear(12 * newStepFrames);
        const std::vector<Click> clicks = rig.clicks();
        REQUIRE(clicks.size() == 3);
        for (int beat = 0; beat < 3; ++beat) {
            const Click& click = clicks[static_cast<std::size_t>(beat)];
            CHECK(std::abs(click.frame - std::lround((2 + 4 * beat) * newRate / 8)) <= 1);
            CHECK(click.isHigh == (beat == 0));
        }
    }
}

TEST_CASE("a click that cuts off another one begins without a jump in the sound")
{
    const auto steepest = [](const std::vector<float>& sound) {
        float most = 0;
        for (std::size_t frame = 1; frame < sound.size(); ++frame)
            most = std::max(most, std::abs(sound[frame] - sound[frame - 1]));
        return most;
    };
    Rig alone;
    alone.engine.setMetronome(true);
    alone.engine.play({0, 0});
    alone.hear(stepFrames);
    for (const int between : {7, 100, 200, 333, 1000}) { // 4 ms are 200.
        CAPTURE(between);
        Rig rig;
        rig.engine.setMetronome(true);
        rig.engine.play({0, 0});
        rig.hear(between);
        rig.engine.play({0, 0});
        rig.hear(stepFrames);
        CHECK(steepest(rig.heard) < 1.05f * steepest(alone.heard));
        CHECK(rig.heard.back() == 0.0f);
    }
}

TEST_CASE("the metronome allocates nothing on the sound thread")
{
    Rig rig;
    rig.change(setSlot(0, {2, 5}, PatternBreak{}));
    rig.engine.play({0, 0});
    std::vector<float> left(480), right(480);
    rig.engine.process(left.data(), right.data(), 480);
    float loudest = 0;
    std::size_t allocations = 0, releases = 0;
    for (int block = 0; block < 600; ++block) {
        if (block % 40 == 0)
            rig.engine.setMetronome(block % 80 == 0);
        const std::size_t allocatedBefore = allocationsOnThisThread(), releasedBefore = releasesOnThisThread();
        rig.engine.process(left.data(), right.data(), 480);
        allocations += allocationsOnThisThread() - allocatedBefore;
        releases += releasesOnThisThread() - releasedBefore;
        loudest = std::max(loudest, *std::ranges::max_element(left));
    }
    CHECK(loudest > 0.1f);
    CHECK(allocations == 0);
    CHECK(releases == 0);
}
