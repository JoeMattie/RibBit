// Which tracks are heard with MUTE and SOLO: a track on solo that is not muted, or, with no track on solo, every
// track that is not muted. The rules are in section "Mixer" of docs/spec/feature-spec.md.

#include "export/render/SongRender.h"
#include "tests/sound/Measuring.h"
#include "tests/sound/Tape.h"
#include "tests/sound/ThreadCheck.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <random>
#include <span>
#include <vector>

using namespace iconsequence;

namespace {

/// Every track plays, quietly enough for the limiter to do nothing. Some notes ring from step to step.
Song songOnAllTracks()
{
    Song song = songWith({{{"release", 200.0}}, sine({{"pan", -30.0}})});
    for (int track = 0; track < trackCount; ++track)
        for (int step = track % 4; step < stepCount; step += 5)
            write(song, {track, step},
                Note{.pitch = Pitch{45 + 4 * track + step % 7}, .instrument = InstrumentNumber{1 + track % 2},
                    .velocity = Velocity{25}, .glide = step % 3 == 0});
    return song;
}

Tape played(const Song& song, double seconds)
{
    Tape tape(song);
    tape.player.play(startOfSong(song));
    tape.recordSeconds(seconds);
    return tape;
}

using IsHeard = std::function<bool(int track)>;

/// The song with only these tracks in it. Their notes are gone, so this does not count on MUTE.
Song onlyWith(Song song, const IsHeard& isHeard)
{
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount && !isHeard(track); ++step)
            write(song, {track, step}, Empty{});
    for (TrackSettings& track : song.tracks)
        track.mute = track.solo = false;
    return song;
}

/// How far two sounds are apart at most, from one second to another.
double largestDifference(const Tape& one, const Tape& other, double from, double to)
{
    double largest = 0;
    for (int frame = one.framesIn(from); frame < one.framesIn(to); ++frame) {
        const auto place = static_cast<std::size_t>(frame);
        largest = std::max({largest, std::abs(double{one.left.at(place)} - other.left.at(place)),
            std::abs(double{one.right.at(place)} - other.right.at(place))});
    }
    return largest;
}

constexpr double nothing = 1e-6; ///< The order in which tracks are added up may change this much.

} // namespace

TEST_CASE("only the tracks that MUTE and SOLO let through are heard, and mute wins over solo")
{
    std::mt19937 dice(1);
    constexpr int rounds = IS_THREAD_CHECK ? 6 : 24;
    for (int round = 0; round < rounds; ++round) {
        CAPTURE(round);
        Song song = songOnAllTracks();
        const bool usesSolo = round % 3 > 0;
        for (TrackSettings& track : song.tracks) {
            track.mute = dice() % 3 == 0;
            track.solo = usesSolo && dice() % 3 == 0;
        }
        const bool anySolo = std::ranges::any_of(song.tracks, &TrackSettings::solo);
        const Song heard = onlyWith(song, [&](int number) {
            const TrackSettings& track = song.tracks.at(static_cast<std::size_t>(number));
            return !track.mute && (track.solo || !anySolo);
        });
        CHECK(largestDifference(played(song, 1), played(heard, 1), 0, 0.99) < nothing);
    }
}

TEST_CASE("one track that is muted and on solo silences everything")
{
    Song song = songOnAllTracks();
    song.tracks[3].solo = song.tracks[3].mute = true;
    const Tape tape = played(song, 1);
    CHECK(loudestIn(tape.left) == 0);
    CHECK(loudestIn(tape.right) == 0);
}

TEST_CASE("a track that is silenced while the song plays is gone within 20 ms and comes back in time")
{
    for (const bool bySolo : {false, true}) {
        CAPTURE(bySolo);
        const Song song = songOnAllTracks();
        Song silenced = song;
        for (int track = 0; track < trackCount; ++track)
            if (bySolo)
                silenced.tracks[static_cast<std::size_t>(track)].solo = track != 5;
            else
                silenced.tracks[static_cast<std::size_t>(track)].mute = track == 5;
        const Tape whole = played(song, 2);
        const Tape others = played(onlyWith(song, [](int track) { return track != 5; }), 2);
        REQUIRE(largestDifference(whole, others, 0.5, 1) > 0.01);

        Tape tape = played(song, 0.5);
        tape.change(silenced);
        tape.recordSeconds(0.5);
        tape.change(song);
        tape.recordSeconds(1);
        CHECK(largestDifference(tape, whole, 0, 0.499) < nothing);
        CHECK(largestDifference(tape, others, 0.521, 0.999) < nothing);
        CHECK(largestDifference(tape, whole, 1.021, 1.99) < nothing);
    }
}

TEST_CASE("MUTE and SOLO do not click")
{
    Song song = songWith({sine()});
    Song muted = song;
    muted.tracks[0].mute = true;
    Song other = song;
    other.tracks[1].solo = true;
    for (const Song& silent : {muted, other})
        for (int run = 0; run < 8; ++run) {
            CAPTURE(run);
            Tape tape(song);
            tape.player.sound(0, Note{.pitch = Pitch{108}});
            tape.record(3000 + 17 * run);
            tape.change(silent);
            tape.recordSeconds(0.05);
            tape.change(song);
            tape.recordSeconds(0.1);
            CHECK(std::ranges::equal(tape.left, tape.right)); // The sound is in the middle, so one side is enough.
            const std::vector<double> rest = above8kHz(tape.left, tape.sampleRate);
            double loudest = 0;
            for (std::size_t frame = 2500; frame < rest.size() - 1000; ++frame)
                loudest = std::max(loudest, std::abs(rest[frame]));
            CHECK(decibels(loudest) < -50);
        }
}

TEST_CASE("a key on a silent track is silent too, and is heard when the track comes back")
{
    Song song = songWith({sine()});
    song.tracks[2].mute = true;
    Tape tape(song);
    tape.player.sound(2, Note{});
    tape.recordSeconds(0.2);
    CHECK(loudestIn(tape.left) == 0);
    CHECK(loudestIn(tape.right) == 0);
    song.tracks[2].mute = false;
    tape.change(song);
    tape.recordSeconds(0.2);
    CHECK(rmsOf(tape.part(tape.framesIn(0.25), tape.framesIn(0.1))) > 0.05);
}

TEST_CASE("a break on a silent track still ends the column, and an export is what plays")
{
    for (const bool bySolo : {false, true}) {
        CAPTURE(bySolo);
        Song song = songOnAllTracks();
        write(song, {5, 7}, PatternBreak{});
        song.order.push_back({.patterns = song.order[0].patterns});
        if (bySolo)
            song.tracks[2].solo = true;
        else
            song.tracks[5].mute = true;
        const Song heard = onlyWith(song, [&](int track) { return bySolo ? track == 2 : track != 5; });
        Song withBreak = heard;
        write(withBreak, {5, 7}, PatternBreak{});
        Tape tape(song);
        tape.player.setOptions({.repeatSong = false});
        tape.player.play(startOfSong(song));
        tape.recordSeconds(3);
        Tape wanted(withBreak);
        wanted.player.setOptions({.repeatSong = false});
        wanted.player.play(startOfSong(withBreak));
        wanted.recordSeconds(3);
        CHECK(largestDifference(tape, wanted, 0, 2.99) < nothing);

        std::vector<float> exported;
        std::vector<float> exportedRight;
        const Status status = renderSong(song, {.sampleRate = 44100}, [&](StereoBlock block) -> Status {
            exported.insert(exported.end(), block.left.begin(), block.left.end());
            exportedRight.insert(exportedRight.end(), block.right.begin(), block.right.end());
            return Done{};
        });
        REQUIRE(status.ok());
        REQUIRE(exported.size() < tape.left.size());
        REQUIRE(loudestIn(exported) > 0.01);
        CHECK(std::ranges::equal(exported, std::span(tape.left).first(exported.size())));
        CHECK(std::ranges::equal(exportedRight, std::span(tape.right).first(exported.size())));
    }
}

TEST_CASE("a note that was silent when another song is opened stays silent")
{
    Song song = songWith({sine({{"release", 2000.0}})});
    song.tracks[1].mute = true;
    Tape tape(song);
    tape.player.sound(1, Note{});
    tape.recordSeconds(0.2);
    tape.change(songWith({sine()}));
    tape.recordSeconds(0.3);
    CHECK(loudestIn(tape.left) == 0);
    CHECK(loudestIn(tape.right) == 0);
}
