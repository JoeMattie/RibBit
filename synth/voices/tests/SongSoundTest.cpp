#include "synth/engine/SongPlayer.h"
#include "synth/mix/Limiter.h"
#include "synth/voices/tests/Measure.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::measure;

namespace {

/// Every track plays a new note on every step but the glides, as loud as it goes.
Song busySong(int beatsPerMinute = 280)
{
    Song song = songWithFourPatterns();
    song.tempo = Tempo{beatsPerMinute};
    song.shuffle = Shuffle{100};
    song.instruments[0].controls = {{"volume", 2.0}, {"release", 10000.0}};
    for (int track = 0; track < trackCount; ++track) {
        song.tracks[static_cast<std::size_t>(track)].volume = Volume{100};
        for (int step = 0; step < stepCount; ++step)
            slotIn(song, 0, {track, step}) =
                Note{.pitch = Pitch{36 + (track * 11 + step * 5) % 84}, .glide = step % 5 == 4};
    }
    return song;
}

struct Sound {
    std::vector<float> left;
    std::vector<float> right;
};

/// `framesBefore` is how long the player already runs when the song starts.
Sound playSong(const Song& song, double seconds, int blockFrames, int framesBefore = 0)
{
    const PlayableSong playable(std::make_shared<const Song>(song));
    SongPlayer player(sampleRate);
    std::vector<float> silence(static_cast<std::size_t>(2 * framesBefore));
    player.render(playable, {std::span(silence).first(silence.size() / 2), std::span(silence).last(silence.size() / 2)});
    player.play(startOfSong(song));

    const auto frames = static_cast<std::size_t>(framesIn(seconds));
    Sound sound{std::vector<float>(frames), std::vector<float>(frames)};
    const StereoBlock whole{sound.left, sound.right};
    const std::size_t before = allocationsOnThisThread();
    for (int start = 0; start < whole.frames(); start += blockFrames)
        player.render(playable, whole.part(start, std::min(blockFrames, whole.frames() - start)));
    CHECK(allocationsOnThisThread() == before);
    return sound;
}

} // namespace

TEST_CASE("one note at full velocity plays 18 dB below full scale")
{
    Song song = makeNewSong();
    song.tracks[0].volume = Volume{80};
    song.patterns[0].at({0, 0}) = Note{};
    const Sound sound = playSong(song, 1, 512);
    CHECK(std::abs(decibels(powerOf(std::span(sound.left).subspan(4410))) + 18) < 0.2);
}

TEST_CASE("all tracks, as loud as they go, stay at or below -1 dBFS")
{
    const Sound sound = playSong(busySong(), 5, 512);
    CHECK(peakOf(sound.left) <= static_cast<double>(Limiter::ceiling));
    CHECK(peakOf(sound.right) <= static_cast<double>(Limiter::ceiling));
    CHECK(powerOf(sound.left) > 0.1);
}

TEST_CASE("a song sounds the same with every buffer size, to the last bit")
{
    // The tempos put the notes and the glides on every place between two updates of the controls.
    for (const int beatsPerMinute : {133, 252, 280}) {
        const Song song = busySong(beatsPerMinute);
        const Sound whole = playSong(song, 0.5, 1 << 20);
        for (const int blockFrames : {1, 37, 512}) {
            CAPTURE(beatsPerMinute);
            CAPTURE(blockFrames);
            const Sound parts = playSong(song, 0.5, blockFrames);
            CHECK(parts.left == whole.left);
            CHECK(parts.right == whole.right);
        }
    }
}

TEST_CASE("a song sounds the same whenever it starts, to the last bit")
{
    const Sound whole = playSong(busySong(), 0.3, 512);
    for (int framesBefore = 1; framesBefore < 16; ++framesBefore) {
        CAPTURE(framesBefore);
        const Sound later = playSong(busySong(), 0.3, 512, framesBefore);
        CHECK(later.left == whole.left);
        CHECK(later.right == whole.right);
    }
}

namespace {

constexpr int longestCut = 221; // 5 ms.

/// Plays one song after another with the same player, and keeps the left side.
class Playing {
public:
    explicit Playing(const Song& song) { change(song); }

    void change(const Song& song) { playable = std::make_unique<PlayableSong>(std::make_shared<const Song>(song)); }

    std::vector<float> record(int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames));
        std::vector<float> right(left.size());
        player.render(*playable, {left, right});
        return left;
    }

    SongPlayer player{sampleRate};

private:
    std::unique_ptr<PlayableSong> playable;
};

Song songWith(const Instrument& instrument)
{
    Song song = songWithFourPatterns();
    song.instruments[0] = instrument;
    return song;
}

Song longNoteAt(Volume volume)
{
    Song song = songWith({.name = "Long", .controls = {{"waveform", "sine"}, {"release", 10000.0}}});
    song.tracks[0].volume = volume;
    return song;
}

enum class Moment { held, fading };

/// Plays a note on track 1 up to this moment.
void startNote(Playing& playing, Moment moment)
{
    playing.player.sound(0, Note{});
    playing.record(4000);
    if (moment == Moment::fading)
        playing.player.letGo(0);
    playing.record(500);
}

} // namespace

TEST_CASE("a note that fades out keeps its sound when another song is opened")
{
    const Song silent = songWith({.name = "Silent", .controls = {{"volume", 0.0}}});
    const Song loud = songWith({.name = "Loud", .controls = {{"waveform", "sine"}, {"volume", 2.0}, {"release", 900.0}}});
    for (const auto& [first, second] : {std::pair(silent, loud), std::pair(loud, silent)})
        for (const int sinceStop : {0, 1, 500}) {
            CAPTURE(first.instruments[0].name);
            CAPTURE(sinceStop);
            Playing undisturbed(first);
            Playing changed(first);
            for (Playing* playing : {&undisturbed, &changed}) {
                playing->player.sound(0, Note{});
                playing->record(4000);
                playing->player.letGo(0);
                playing->record(sinceStop);
            }
            changed.change(second);
            CHECK(changed.record(20000) == undisturbed.record(20000));
        }
}

TEST_CASE("a note that fades out keeps the fader of its own song when another one is opened")
{
    for (const auto& [first, second] : {std::pair(0, 80), std::pair(80, 0), std::pair(20, 100)}) {
        CAPTURE(first);
        CAPTURE(second);
        const Song firstSong = longNoteAt(Volume{first});
        Playing undisturbed(firstSong);
        Playing changed(firstSong);
        startNote(undisturbed, Moment::fading);
        startNote(changed, Moment::fading);
        changed.player.stop();
        Song withoutSounds = longNoteAt(Volume{50});
        withoutSounds.instruments.clear();
        for (const Song& next : {longNoteAt(Volume{second}), withoutSounds, firstSong}) {
            changed.change(next);
            CHECK(changed.record(8000) == undisturbed.record(8000));
        }
    }
}

TEST_CASE("a note that fades out keeps the master volume of its own song when another one is opened")
{
    for (const auto& [first, second] : {std::pair(40, 100), std::pair(100, 20), std::pair(0, 100)}) {
        CAPTURE(first);
        CAPTURE(second);
        Song firstSong = longNoteAt(Volume{80});
        firstSong.masterVolume = Volume{first};
        Song secondSong = longNoteAt(Volume{50});
        secondSong.masterVolume = Volume{second};
        Playing undisturbed(firstSong);
        Playing changed(firstSong);
        startNote(undisturbed, Moment::fading);
        startNote(changed, Moment::fading);
        changed.change(secondSong);
        const std::vector<float> wanted = undisturbed.record(8000);
        const std::vector<float> heard = changed.record(8000);
        CHECK((peakOf(wanted) > 0.01) == (first > 0));
        CHECK(std::ranges::equal(heard, wanted, [](float a, float b) { return std::abs(a - b) < 1e-6f; }));

        // A note of the new song has the new master volume at once.
        Playing alone(secondSong);
        startNote(alone, Moment::held);
        Playing afterSilence(firstSong);
        afterSilence.record(1000);
        afterSilence.change(secondSong);
        startNote(afterSilence, Moment::held);
        CHECK(afterSilence.record(1000) == alone.record(1000));
    }
}

TEST_CASE("the ends of notes that came too fast keep the fader of their own song too")
{
    const Song silent = longNoteAt(Volume{0});
    Playing playing(silent);
    for (int note = 0; note < 12; ++note) {
        playing.player.sound(0, Note{.pitch = Pitch{40 + note}});
        playing.record(20);
    }
    playing.change(longNoteAt(Volume{100}));
    CHECK(peakOf(playing.record(8000)) == 0.0);
}

TEST_CASE("the first note of a song that is opened has the new fader at once, and does not glide from the old song")
{
    const Song silent = longNoteAt(Volume{0}), loud = longNoteAt(Volume{80});
    for (const Moment moment : {Moment::held, Moment::fading})
        for (const bool glides : {false, true}) {
            CAPTURE(static_cast<int>(moment));
            CAPTURE(glides);
            Playing afterSilent(silent);
            startNote(afterSilent, moment);
            afterSilent.change(loud);
            Playing alone(loud);
            for (Playing* playing : {&afterSilent, &alone})
                playing->player.sound(0, Note{.pitch = Pitch{72}, .glide = glides});
            CHECK(afterSilent.record(8000) == alone.record(8000));
        }
}

TEST_CASE("a note that fades out follows the fader of its own song")
{
    Song song = longNoteAt(Volume{80});
    Playing playing(song);
    startNote(playing, Moment::fading);
    song.tracks[0].volume = Volume{0};
    playing.change(song);
    playing.record(4000);
    CHECK(peakOf(playing.record(1000)) == 0.0);
}

TEST_CASE("a slot that is held when another song is opened keeps its sound and its fader until it is let go")
{
    const Song quiet = songWith({.name = "Quiet", .controls = {{"waveform", "sine"}, {"volume", 0.05}}});
    Song loud = songWith({.name = "Loud", .controls = {{"waveform", "saw"}, {"volume", 2.0}}});
    loud.tracks[0].volume = Volume{100};
    for (const auto& [first, second] : {std::pair(quiet, loud), std::pair(loud, quiet)}) {
        CAPTURE(first.instruments[0].name);
        Playing undisturbed(first);
        Playing changed(first);
        startNote(undisturbed, Moment::held);
        startNote(changed, Moment::held);
        changed.player.stop(); // The song does not play, so this leaves the slot alone.
        changed.change(second);
        CHECK(changed.record(8000) == undisturbed.record(8000));
        undisturbed.player.letGo(0);
        changed.player.letGo(0);
        CHECK(changed.record(44100) == undisturbed.record(44100));
        CHECK(peakOf(changed.record(1000)) == 0.0);
    }
}

TEST_CASE("a note follows its own controls and undo, held or fading")
{
    for (const Moment moment : {Moment::held, Moment::fading}) {
        CAPTURE(static_cast<int>(moment));
        const Song before = longNoteAt(Volume{80});
        Song after = before;
        after.instruments[0].controls["volume"] = 0.0;
        Playing undisturbed(before);
        Playing changed(before);
        startNote(undisturbed, moment);
        startNote(changed, moment);

        changed.change(after);
        changed.record(8000);
        CHECK(peakOf(changed.record(1000)) < 1e-6);
        changed.change(before);
        changed.record(8000);
        undisturbed.record(17000);
        CHECK(peakOf(changed.record(1000)) == doctest::Approx(peakOf(undisturbed.record(1000))).epsilon(0.001));
    }
}

TEST_CASE("another sound in the slot, and undo of that, leave a note alone, held or fading")
{
    for (const Moment moment : {Moment::held, Moment::fading}) {
        CAPTURE(static_cast<int>(moment));
        const Song before = longNoteAt(Volume{80});
        Song after = before;
        after.instruments[0] = Instrument{.name = "Other", .controls = {{"waveform", "saw"}, {"release", 5.0}}};
        Playing undisturbed(before);
        Playing changed(before);
        startNote(undisturbed, moment);
        startNote(changed, moment);
        for (const Song& next : {after, before}) {
            changed.change(next);
            CHECK(changed.record(8000) == undisturbed.record(8000));
        }
    }
}

TEST_CASE("a glide note is heard when the instrument of the held note is removed at the same moment")
{
    Song song = makeNewSong();
    song.instruments.push_back(song.instruments[0]);
    Playing playing(song);
    playing.player.sound(0, Note{.instrument = InstrumentNumber{2}});
    playing.record(4000);
    song.instruments.pop_back();
    playing.change(song);
    playing.player.sound(0, Note{.glide = true});
    playing.record(4000);
    CHECK(peakOf(playing.record(4000)) > 0.01);
}

TEST_CASE("play cuts off what still fades on a track where a key is held, and leaves the key's note alone")
{
    Song song = songWith({.name = "Loud", .controls = {{"release", 10000.0}}});
    song.instruments.push_back({.name = "Held", .controls = {{"waveform", "sine"}, {"volume", 0.0}}});
    for (const bool keyIsHeard : {false, true}) {
        CAPTURE(keyIsHeard);
        song.instruments[1].controls["volume"] = keyIsHeard ? 1.0 : 0.0;
        Playing playing(song);
        playing.player.sound(0, Note{});
        playing.record(4000);
        playing.player.sound(0, Note{.instrument = InstrumentNumber{2}});
        playing.player.play(startOfSong(song));
        const int untilCut = longestCut + playing.player.delayFrames();
        playing.record(untilCut);

        Playing keyOnly(song);
        keyOnly.player.sound(0, Note{.instrument = InstrumentNumber{2}});
        keyOnly.record(untilCut);
        CHECK(playing.record(8000) == keyOnly.record(8000));
    }
}
