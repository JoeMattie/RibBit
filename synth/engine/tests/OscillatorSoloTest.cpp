// Solo for one oscillator of a sound, as it comes out of the engine. What is heard has to be the same as from a song
// whose sound has only that oscillator.

#include "synth/engine/LiveEngine.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int track = 2, otherTrack = 3;
constexpr int framesToChange = 960 + 96; // 20 ms, and the 2 ms that the limiter looks ahead.
constexpr float inaudible = 1e-5f;
constexpr Note c2{.pitch = Pitch{60}};
constexpr Note ofOtherSound{.pitch = Pitch{67}, .instrument = InstrumentNumber{2}};

ControlValues oscillator(std::size_t number)
{
    const std::array<std::string, mostOscillators> waves{"saw", "pulse", "organ", "hiss"};
    const double step = static_cast<double>(number);
    return {{"waveform", waves[number]}, {"tune", 5 * step}, {"pan", 40 * step - 60}, {"release", 100.0},
        {"volume", 0.3}};
}

/// Two sounds with four oscillators each, which play in turns.
Song songWithTwoSounds()
{
    Song song = makeNewSong();
    song.instruments.resize(2, song.instruments.front());
    for (Instrument& instrument : song.instruments) {
        instrument.sound = Identity();
        instrument.controls = oscillator(0);
        for (std::size_t other = 1; other < mostOscillators; ++other)
            instrument.otherOscillators[other - 1] = oscillator(other);
    }
    for (int step = 0; step < stepCount; step += 4) {
        slotIn(song, 0, {track, step}) = Note{.pitch = Pitch{48 + step}};
        slotIn(song, 0, {otherTrack, step + 1}) = ofOtherSound;
    }
    return song;
}

/// The first sound has only this oscillator, and the second one has all.
Song withOnly(std::size_t number, Song song)
{
    song.instruments.front().controls = oscillator(number);
    song.instruments.front().otherOscillators = {};
    return song;
}

OscillatorSolo soloOf(const Song& song, std::size_t number)
{
    return {.sound = song.instruments.front().sound.tag(), .oscillator = number};
}

struct Heard {
    std::vector<float> left, right;

    float loudest() const
    {
        float most = 0;
        for (const auto* side : {&left, &right})
            for (const float sample : *side)
                most = std::max(most, std::abs(sample));
        return most;
    }

    friend bool operator==(const Heard&, const Heard&) = default;
};

float largestGap(const Heard& one, const Heard& other)
{
    float largest = 0;
    for (std::size_t frame = 0; frame < one.left.size(); ++frame)
        largest = std::max({largest, std::abs(one.left[frame] - other.left[frame]),
            std::abs(one.right[frame] - other.right[frame])});
    return largest;
}

struct Player {
    explicit Player(const Song& song)
    {
        engine.prepare(sampleRate, 480);
        engine.setSong(std::make_shared<const Song>(song));
    }

    Heard hear(int frames)
    {
        const std::vector<float> silence(static_cast<std::size_t>(frames));
        Heard heard{silence, silence};
        const std::size_t before = allocationsOnThisThread();
        engine.process(heard.left.data(), heard.right.data(), frames);
        CHECK(allocationsOnThisThread() == before);
        return heard;
    }

    LiveEngine engine;
};

/// Two players that have to sound the same while the same happens to both.
struct Pair {
    Pair(const Song& one, const Song& other) : first(one), second(other) {}

    void tell(const std::function<void(LiveEngine&)>& action)
    {
        action(first.engine);
        action(second.engine);
    }

    void checkBothSoundTheSame(int frames)
    {
        const Heard heard = first.hear(frames);
        CHECK(heard.loudest() > 0.01f);
        CHECK(largestGap(heard, second.hear(frames)) < inaudible);
    }

    Player first, second;
};

} // namespace

TEST_CASE("each of four oscillators is heard as it sounds alone, in the song, by a key and in a note that is tried out")
{
    const Song song = songWithTwoSounds();
    for (std::size_t number = 0; number < mostOscillators; ++number) {
        CAPTURE(number);
        Pair pair(song, withOnly(number, song));
        pair.first.engine.setSolo(soloOf(song, number));
        pair.tell([](LiveEngine& engine) { engine.play({0, 0}); });
        pair.checkBothSoundTheSame(60000);
        pair.tell([](LiveEngine& engine) {
            engine.stop();
            engine.keyDown(track, c2);
        });
        pair.checkBothSoundTheSame(10000);
        pair.tell([](LiveEngine& engine) {
            engine.keyUp(track);
            engine.previewDown(track, c2);
        });
        pair.checkBothSoundTheSame(10000);
    }
}

TEST_CASE("another oscillator, or all of them, are heard within 20 ms in a note that sounds, without a new start")
{
    const Song song = songWithTwoSounds();
    Player changing(song), whole(song);
    std::deque<Player> alone;
    for (std::size_t number = 0; number < mostOscillators; ++number)
        alone.emplace_back(withOnly(number, song));
    std::vector<Player*> all{&changing, &whole};
    for (Player& each : alone)
        all.push_back(&each);
    const auto hear = [&](int frames) {
        std::vector<Heard> heard;
        for (Player* each : all)
            heard.push_back(each->hear(frames));
        return heard;
    };

    for (Player* each : all)
        each->engine.keyDown(track, c2);
    hear(10000);
    for (const std::size_t number : {2u, 0u, 3u, 1u}) {
        CAPTURE(number);
        changing.engine.setSolo(soloOf(song, number));
        hear(framesToChange);
        const auto heard = hear(5000);
        CHECK(heard[0].loudest() > 0.01f);
        CHECK(largestGap(heard[0], heard[2 + number]) < inaudible);
    }
    changing.engine.setSolo(std::nullopt);
    hear(framesToChange);
    const auto heard = hear(5000);
    CHECK(largestGap(heard[0], heard[1]) < inaudible);
}

TEST_CASE("while the oscillator that is on solo is off, nothing is heard of its sound, and all of the other sounds")
{
    Song song = songWithTwoSounds();
    song.instruments.front().otherOscillators[2] = {};
    Pair pair(song, song);
    pair.first.engine.setSolo(soloOf(song, 3));
    pair.first.engine.keyDown(track, c2);
    CHECK(pair.first.hear(10000).loudest() == 0);
    pair.second.hear(10000);
    pair.tell([](LiveEngine& engine) { engine.keyDown(otherTrack, ofOtherSound); });
    pair.checkBothSoundTheSame(10000);
}

TEST_CASE("without a solo, and with one of a sound that the song has not, all is the same to the last bit")
{
    const Song song = songWithTwoSounds();
    Player plain(song), other(song);
    other.engine.setSolo(OscillatorSolo{.sound = Identity().tag(), .oscillator = 1});
    for (Player* each : {&plain, &other})
        each->engine.play({0, 0});
    const Heard heard = plain.hear(60000);
    CHECK(heard.loudest() > 0.01f);
    CHECK(heard == other.hear(60000));
}

TEST_CASE("a sound that takes the place of the one on solo is heard with all of its oscillators")
{
    const Song song = songWithTwoSounds();
    Song other = song;
    other.instruments.front().sound = Identity();
    Pair pair(song, other);
    pair.first.engine.setSolo(soloOf(song, 1));
    pair.first.hear(480);
    pair.second.hear(480);
    pair.first.engine.setSong(std::make_shared<const Song>(other));
    pair.tell([](LiveEngine& engine) { engine.keyDown(track, c2); });
    pair.checkBothSoundTheSame(10000);
}

TEST_CASE("a solo arrives when no command does any more, and stays when the sound device gets another sample rate")
{
    const Song song = songWithTwoSounds();
    Pair pair(song, withOnly(1, song));
    while (pair.first.engine.keyUp(trackCount - 1)) {
    }
    pair.first.engine.setSolo(soloOf(song, 1));
    pair.first.hear(1);
    pair.second.hear(1);
    pair.tell([](LiveEngine& engine) { engine.keyDown(track, c2); });
    pair.checkBothSoundTheSame(10000);
    pair.tell([](LiveEngine& engine) {
        engine.prepare(44100, 480);
        engine.keyDown(track, c2);
    });
    pair.checkBothSoundTheSame(10000);
}
