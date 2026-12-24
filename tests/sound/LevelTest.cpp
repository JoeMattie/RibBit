// How loud things are: one note, velocity, the track faders, tracks together, and the limiter.
// The limits come from docs/spec/synth-proposal.md and from section "Mixer" of docs/spec/feature-spec.md.

#include "tests/sound/Measuring.h"
#include "tests/sound/Tape.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr Note c2{.pitch = Pitch{60}};

/// The level of one held note, long after its start. A whole number of cycles would change little.
double levelOf(const Song& song, const Note& note, int track = 0)
{
    Tape tape(song);
    tape.player.sound(track, note);
    tape.recordSeconds(0.6);
    return rmsOf(tape.part(tape.framesIn(0.1), tape.length()));
}

} // namespace

TEST_CASE("a full note plays at -18 dBFS in each channel, within 1.5 dB")
{
    for (const Settings& settings : {Settings{}, sine()})
        for (int track = 0; track < trackCount; ++track) {
            CAPTURE(track);
            Tape tape(songWith({settings}));
            tape.player.sound(track, c2);
            tape.recordSeconds(0.6);
            CHECK(std::abs(decibels(rmsOf(tape.part(4410, tape.length()))) + 18) < 1.5);
            CHECK(tape.left == tape.right);
        }
}

TEST_CASE("the level follows the velocity in a straight line, within 1%")
{
    for (const Settings& settings : {Settings{}, sine()}) {
        const Song song = songWith({settings});
        const double full = levelOf(song, c2);
        for (const int velocity : {1, 32, 64, 95, 126}) {
            CAPTURE(velocity);
            Note note = c2;
            note.velocity = Velocity{velocity};
            CHECK(levelOf(song, note) / full == doctest::Approx(velocity / 127.0).epsilon(0.01));
        }
    }
}

TEST_CASE("a track fader at 100% lets all of the sound through, at 50% half of it, and at 0% none")
{
    Song song = songWith({sine()});
    const auto levelAt = [&](int percent) {
        song.tracks[2].volume = Volume{percent};
        return levelOf(song, c2, 2);
    };
    const double full = levelAt(100);
    CHECK(levelAt(80) / full == doctest::Approx(0.8).epsilon(0.001));
    CHECK(levelAt(50) / full == doctest::Approx(0.5).epsilon(0.001));
    CHECK(levelAt(1) / full == doctest::Approx(0.01).epsilon(0.001));
    CHECK(levelAt(0) == 0);
}

TEST_CASE("a fader that moves during playback gets there in 20 ms, without a jump")
{
    Song song = songWith({sine()});
    Tape tape(song);
    tape.player.sound(0, Note{.pitch = Pitch{108}});
    tape.recordSeconds(0.2);
    const int change = tape.length();
    song.tracks[0].volume = Volume{40};
    tape.change(song);
    tape.recordSeconds(0.2);
    const std::vector<double> envelope = envelopeOf(tape.left, hertzOfNote(108), tape.sampleRate);
    const double before = envelope[static_cast<std::size_t>(change - 100)];
    const double halfway = envelope[static_cast<std::size_t>(change + tape.framesIn(0.01))];
    const double after = envelope[static_cast<std::size_t>(change + tape.framesIn(0.021))];
    CHECK(halfway > 0.55 * before);
    CHECK(halfway < 0.95 * before);
    CHECK(after == doctest::Approx(before / 2).epsilon(0.01));
}

TEST_CASE("pan keeps the power, and at its ends only one side is left")
{
    const auto levels = [](double pan) {
        Tape tape(songWith({sine({{"pan", pan}})}));
        tape.player.sound(0, c2);
        tape.recordSeconds(0.6);
        return std::pair{rmsOf(std::span(tape.left).subspan(4410)), rmsOf(std::span(tape.right).subspan(4410))};
    };
    const auto [middleLeft, middleRight] = levels(0);
    const double power = middleLeft * middleLeft + middleRight * middleRight;
    for (const double pan : {-100.0, -70.0, -20.0, 35.0, 80.0, 100.0}) {
        CAPTURE(pan);
        const auto [left, right] = levels(pan);
        CHECK(left * left + right * right == doctest::Approx(power).epsilon(0.001));
        CHECK((pan < 0) == (left > right));
    }
    CHECK(levels(-100).second < 1e-6);
    CHECK(levels(100).first < 1e-6);
}

TEST_CASE("tracks do not disturb each other: together they are the sum of each alone")
{
    // Quiet enough for the limiter to do nothing. All use the same instrument, some with gliding notes.
    Song all = songWith({{}});
    std::vector<double> sum;
    std::vector<Song> alone(trackCount, all);
    for (int track = 0; track < trackCount; ++track)
        for (int step = track % 3; step < 16; step += 3) {
            const Slot slot = step % 5 == 4 ? Slot{Stop{}}
                                            : Slot{Note{.pitch = Pitch{45 + 5 * track + step}, .velocity = Velocity{20},
                                                .glide = step % 2 == 1}};
            write(all, {track, step}, slot);
            write(alone[static_cast<std::size_t>(track)], {track, step}, slot);
        }
    const auto recordingOf = [](const Song& song) {
        Tape tape(song);
        tape.player.play(startOfSong(song));
        tape.recordSeconds(2);
        return tape.left;
    };
    const std::vector<float> together = recordingOf(all);
    CHECK(loudestIn(together) < 0.8);
    sum.resize(together.size());
    for (const Song& song : alone) {
        const std::vector<float> part = recordingOf(song);
        CHECK(loudestIn(part) > 0.01);
        for (std::size_t frame = 0; frame < sum.size(); ++frame)
            sum[frame] += part[frame];
    }
    double largest = 0;
    for (std::size_t frame = 0; frame < sum.size(); ++frame)
        largest = std::max(largest, std::abs(sum[frame] - together[frame]));
    CHECK(largest < 1e-6);
}

TEST_CASE("a note whose instrument does not exist is silent and lets the sounding note go")
{
    Song song = songWith({sine({{"release", 50.0}})});
    Tape tape(song);
    tape.player.sound(0, c2);
    tape.recordSeconds(0.2);
    Note missing = c2;
    missing.instrument = InstrumentNumber{4};
    tape.player.sound(0, missing);
    tape.recordSeconds(0.3);
    CHECK(rmsOf(tape.part(tape.framesIn(0.1), tape.framesIn(0.05))) > 0.1);
    CHECK(loudestIn(tape.part(tape.framesIn(0.35), tape.length())) == 0);
}

TEST_CASE("eight loud tracks at 100% stay loud, and no sample goes above -1 dBFS")
{
    Song song = songWith({{{"volume", 2.0}}});
    for (int track = 0; track < trackCount; ++track) {
        song.tracks[static_cast<std::size_t>(track)].volume = Volume{100};
        for (int step = 0; step < 32; step += 4)
            write(song, {track, step}, Note{.pitch = Pitch{36 + 12 * (track % 4) + step / 4}});
    }
    for (const double sampleRate : {8000.0, 44100.0, 192000.0}) {
        CAPTURE(sampleRate);
        Tape tape(song, sampleRate);
        tape.player.play(startOfSong(song));
        tape.recordSeconds(sampleRate == 44100 ? 4 : 1);
        CHECK(rmsOf(tape.left) > 0.2);
        CHECK(decibels(loudestIn(tape.left)) <= -1);
        CHECK(decibels(loudestIn(tape.right)) <= -1);
    }
}

namespace {

/// A soft tone on track 1, and for a tenth of a second a loud one on each of the others. Only these tracks play.
Tape loudMoment(const std::vector<int>& tracks)
{
    Tape tape(songWith({sine(), sine({{"volume", 2.0}, {"release", 10.0}, {"pan", 40.0}})}));
    const auto onLoudTracks = [&](auto act) {
        for (const int track : tracks)
            if (track > 0)
                act(track);
    };
    if (std::ranges::count(tracks, 0) > 0)
        tape.player.sound(0, c2);
    tape.recordSeconds(0.1);
    onLoudTracks([&](int track) {
        tape.player.sound(track, Note{.pitch = Pitch{50 + 7 * track}, .instrument = InstrumentNumber{2}});
    });
    tape.recordSeconds(0.1);
    onLoudTracks([&](int track) { tape.player.letGo(track); });
    tape.recordSeconds(0.3);
    return tape;
}

} // namespace

TEST_CASE("the limiter works from 2 ms before a loud moment to 100 ms after it, smoothly and no more than it must")
{
    const Tape limited = loudMoment({0, 1, 2, 3, 4, 5, 6, 7});
    std::vector<double> left(limited.left.size());
    std::vector<double> right(limited.left.size());
    for (int track = 0; track < trackCount; ++track) { // Each alone is too soft for the limiter.
        const Tape alone = loudMoment({track});
        REQUIRE(std::max(loudestIn(alone.left), loudestIn(alone.right)) < 0.8);
        for (std::size_t frame = 0; frame < left.size(); ++frame) {
            left[frame] += alone.left[frame];
            right[frame] += alone.right[frame];
        }
    }

    const double ceiling = std::pow(10, -1 / 20.0);
    std::vector<int> tooLoud;
    double loudest = 0;
    for (std::size_t frame = 0; frame < left.size(); ++frame) {
        const double peak = std::max(std::abs(left[frame]), std::abs(right[frame]));
        loudest = std::max(loudest, peak);
        if (peak > ceiling)
            tooLoud.push_back(static_cast<int>(frame));
    }
    REQUIRE(loudest > 1.5 * ceiling);
    const int start = tooLoud.front() - limited.framesIn(0.002);
    const int end = tooLoud.back() + limited.framesIn(0.1);
    REQUIRE(end + 4410 < static_cast<int>(left.size()));

    double changeOutside = 0;
    double mostGain = 0;
    double leastGain = 1;
    double largestStep = 0;
    double sidesDiffer = 0;
    double before = 1;
    for (std::size_t frame = 0; frame < left.size(); ++frame) {
        const auto place = static_cast<int>(frame);
        if (place < start || place > end)
            changeOutside = std::max({changeOutside, std::abs(limited.left[frame] - left[frame]),
                std::abs(limited.right[frame] - right[frame])});
        if (std::min(std::abs(left[frame]), std::abs(right[frame])) < 0.05)
            continue; // Too soft to work out how far the level was turned down.
        const double gain = limited.right[frame] / right[frame];
        mostGain = std::max(mostGain, gain);
        leastGain = std::min(leastGain, gain);
        sidesDiffer = std::max(sidesDiffer, std::abs(gain - limited.left[frame] / left[frame]));
        largestStep = std::max(largestStep, std::abs(gain - before));
        before = gain;
    }
    CHECK(changeOutside < 1e-6);
    CHECK(mostGain < 1.0001);
    CHECK(leastGain > ceiling / loudest - 0.0001);
    CHECK(sidesDiffer < 0.0001);
    CHECK(largestStep < 0.05); // In 2 ms it can go down by half, and some samples in between were left out.
}
