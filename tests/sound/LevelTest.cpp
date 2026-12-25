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
            CHECK(std::ranges::equal(tape.left, tape.right));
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
            CHECK(levelOf(song, note) / full == closeTo(velocity / 127.0, 0.01));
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
    CHECK(levelAt(80) / full == closeTo(0.8, 0.001));
    CHECK(levelAt(50) / full == closeTo(0.5, 0.001));
    CHECK(levelAt(1) / full == closeTo(0.01, 0.001));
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
    CHECK(after == closeTo(before / 2, 0.01));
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
        CHECK(left * left + right * right == closeTo(power, 0.001));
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

TEST_CASE("all tracks, loud and at 100%, stay loud, and no sample goes above -1 dBFS")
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

/// A soft tone on track 1, and for a tenth of a second a loud one on each of the others, which are louder on one
/// side. Only these tracks play.
Tape loudMoment(const std::vector<int>& tracks, double pan)
{
    Tape tape(songWith({sine(), sine({{"volume", 2.0}, {"release", 10.0}, {"pan", pan}})}));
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

constexpr double ceiling = 0.8912509; // -1 dBFS

/// Eight tracks through the limiter, and the same sound as it is without one: each track alone is too soft for it.
struct LimitedSound {
    static constexpr int tracks = 8;
    Tape tape;
    std::vector<double> left;
    std::vector<double> right;
    std::size_t firstTooLoud = 0;
    std::size_t lastTooLoud = 0;
    std::size_t loudest = 0;

    explicit LimitedSound(double pan)
        : tape(loudMoment({0, 1, 2, 3, 4, 5, 6, 7}, pan)), left(tape.left.size()), right(tape.left.size())
    {
        for (int track = 0; track < tracks; ++track) {
            const Tape alone = loudMoment({track}, pan);
            REQUIRE(std::max(loudestIn(alone.left), loudestIn(alone.right)) < 0.8);
            for (std::size_t frame = 0; frame < left.size(); ++frame) {
                left[frame] += alone.left[frame];
                right[frame] += alone.right[frame];
            }
        }
        for (std::size_t frame = 0; frame < left.size(); ++frame) {
            if (peakAt(frame) > peakAt(loudest))
                loudest = frame;
            if (peakAt(frame) > ceiling) {
                firstTooLoud = firstTooLoud == 0 ? frame : firstTooLoud;
                lastTooLoud = frame;
            }
        }
        REQUIRE(peakAt(loudest) > 1.5 * ceiling);
        REQUIRE(lastTooLoud + framesIn(0.2) < left.size());
    }

    std::size_t framesIn(double seconds) const { return static_cast<std::size_t>(tape.framesIn(seconds)); }

    /// Without the limiter.
    double peakAt(std::size_t frame) const { return std::max(std::abs(left[frame]), std::abs(right[frame])); }

    /// How far the level has to be turned down.
    double leastGain() const { return ceiling / peakAt(loudest); }

    /// How far it is turned down, worked out from the louder side.
    double gainAt(std::size_t frame) const
    {
        return std::abs(left[frame]) > std::abs(right[frame]) ? tape.left[frame] / left[frame]
                                                              : tape.right[frame] / right[frame];
    }

    /// The largest gain in a stretch of the sound. Samples near zero are too soft to tell.
    double largestGain(std::size_t from, std::size_t to) const
    {
        double largest = 0;
        for (std::size_t frame = from; frame < to; ++frame)
            if (peakAt(frame) > 0.05)
                largest = std::max(largest, gainAt(frame));
        REQUIRE(largest > 0);
        return largest;
    }
};

/// It goes down as far as it must, begins before the first peak, and takes its time afterwards.
void checkHowTheGainMoves(const LimitedSound& sound)
{
    const double least = sound.leastGain();
    CHECK(sound.gainAt(sound.loudest) == closeTo(least, 0.0001));
    // If it began to rise too early, clipping would hide that at the peak, but not right after it. It takes 100 ms
    // to come back, so with each sample it may rise by that share of the way.
    const double risePerSample = (1 - least) / static_cast<double>(sound.framesIn(0.1));
    CHECK(sound.gainAt(sound.loudest + 1) < least + risePerSample);
    CHECK(sound.gainAt(sound.loudest + 2) < least + 2 * risePerSample);
    CHECK(sound.largestGain(sound.firstTooLoud - sound.framesIn(0.0005), sound.firstTooLoud) < 0.999);
    const std::size_t halfway = sound.lastTooLoud + sound.framesIn(0.05);
    CHECK(sound.largestGain(halfway - sound.framesIn(0.005), halfway) < 0.9);
    const std::size_t nearlyBack = sound.lastTooLoud + sound.framesIn(0.095);
    CHECK(sound.largestGain(nearlyBack - sound.framesIn(0.005), nearlyBack) < 0.999);
}

/// It changes nothing before and after, treats both sides alike, and never jumps.
void checkTheWholeSound(const LimitedSound& sound)
{
    const Tape& tape = sound.tape;
    const std::size_t start = sound.firstTooLoud - sound.framesIn(0.002);
    const std::size_t end = sound.lastTooLoud + sound.framesIn(0.1);
    double changeOutside = 0;
    double most = 0;
    double least = 1;
    double sidesDiffer = 0;
    double largestStep = 0;
    double before = 1;
    for (std::size_t frame = 0; frame < sound.left.size(); ++frame) {
        const double left = sound.left[frame];
        const double right = sound.right[frame];
        if (frame < start || frame > end)
            changeOutside = std::max({changeOutside, std::abs(tape.left[frame] - left),
                std::abs(tape.right[frame] - right)});
        if (std::min(std::abs(left), std::abs(right)) < 0.05)
            continue; // Too soft to work out how far the level was turned down.
        const double gain = sound.gainAt(frame);
        most = std::max(most, gain);
        least = std::min(least, gain);
        sidesDiffer = std::max(sidesDiffer, std::abs(tape.left[frame] / left - tape.right[frame] / right));
        largestStep = std::max(largestStep, std::abs(gain - before));
        before = gain;
    }
    CHECK(changeOutside < 1e-6);
    CHECK(most < 1.0001);
    CHECK(least > sound.leastGain() - 0.0001);
    CHECK(sidesDiffer < 0.0001);
    CHECK(largestStep < 0.05); // In 2 ms it can go down by half, and some samples in between were left out.
    CHECK(std::max(loudestIn(tape.left), loudestIn(tape.right)) <= ceiling);
}

} // namespace

TEST_CASE("the limiter works from 2 ms before a loud moment to 100 ms after it, smoothly and no more than it must")
{
    for (const double pan : {40.0, -40.0}) { // Each side has to be heard.
        CAPTURE(pan);
        const LimitedSound sound(pan);
        checkHowTheGainMoves(sound);
        checkTheWholeSound(sound);
    }
}
