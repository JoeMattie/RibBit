#include "synth/engine/SongPlayer.h"
#include "synth/voices/tests/Measure.h"
#include "tests/support/AllocationCount.h"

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
    Song song = makeNewSong();
    song.tempo = Tempo{beatsPerMinute};
    song.shuffle = Shuffle{100};
    song.instruments[0].controls = {{"volume", 2.0}, {"release", 10000.0}};
    for (int track = 0; track < trackCount; ++track) {
        song.tracks[static_cast<std::size_t>(track)].volume = Volume{100};
        for (int step = 0; step < stepCount; ++step)
            song.patterns[0].at({track, step}) =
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
    song.patterns[0].at({0, 0}) = Note{};
    for (int step = 1; step < 8; ++step) // A step lasts an eighth of a second.
        song.patterns[0].at({0, step}) = Hold{};
    const Sound sound = playSong(song, 1, 512);
    CHECK(std::abs(decibels(powerOf(std::span(sound.left).subspan(4410))) + 18) < 0.2);
}

TEST_CASE("eight loud tracks stay below full scale")
{
    const Sound sound = playSong(busySong(), 5, 512);
    CHECK(peakOf(sound.left) <= 0.9701);
    CHECK(peakOf(sound.right) <= 0.9701);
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
    Song song = makeNewSong();
    song.instruments[0] = instrument;
    return song;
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
        playing.record(longestCut);

        Playing keyOnly(song);
        keyOnly.player.sound(0, Note{.instrument = InstrumentNumber{2}});
        keyOnly.record(longestCut);
        CHECK(playing.record(8000) == keyOnly.record(8000));
    }
}

namespace {

/// Uses every part of the voice, and ends soon after it is let go.
const Settings fullSound{{"waveform", "saw"}, {"chord", "minor_7"}, {"sub_level", 40}, {"cutoff", 900}, {"resonance", 30},
    {"sweep_to_cutoff", 2}, {"sweep_time", 300}, {"attack", 20}, {"decay", 400}, {"sustain", 60}, {"release", 60},
    {"glide_time", 2}, {"lfo_target", "cutoff"}, {"lfo_amount", 40}};

Song songWithFullSound()
{
    Instrument instrument{.name = "Full"};
    for (const auto& [id, setting] : fullSound)
        instrument.controls[id] = setting.value;
    return songWith(instrument);
}

void hold(Pattern& pattern, int track, int firstStep, int lastStep)
{
    for (int step = firstStep; step <= lastStep; ++step)
        pattern.at({track, step}) = Hold{};
}

} // namespace

TEST_CASE("a held note, a glide and their hold marks play the full voice as if by hand")
{
    const Note first{.pitch = Pitch{48}};
    const Note glide{.pitch = Pitch{55}, .velocity = Velocity{80}, .glide = true};
    Song song = songWithFullSound();
    song.patterns[0].at({0, 0}) = first;
    hold(song.patterns[0], 0, 1, 3);
    song.patterns[0].at({0, 4}) = glide;
    hold(song.patterns[0], 0, 5, 7);
    Playing playing(song);
    playing.player.play(startOfSong(song));
    const std::vector<float> played = playing.record(66150); // 12 steps.

    Recorder byHand({fullSound});
    byHand.start(first);
    byHand.record(22050);
    byHand.start(glide);
    byHand.record(22050);
    byHand.release();
    byHand.record(22050);

    constexpr float mixerGain = 0.25f; // Of one track, with its fader where it starts.
    float worst = 0;
    for (std::size_t frame = 0; frame < played.size(); ++frame)
        worst = std::max(worst, std::abs(played[frame] - mixerGain * byHand.left[frame]));
    CHECK(worst < 1e-6f);
    CHECK(peakOf(std::span(played).subspan(38000, 6000)) > 0.02); // The last mark still sounds.
    CHECK(peakOf(std::span(played).last(5000)) == 0);
}

TEST_CASE("a held note of the full voice ends when it is cut with its hold marks while it sounds")
{
    Song before = songWithFullSound();
    for (const int track : {0, 2}) {
        before.patterns[0].at({track, 0}) = Note{.pitch = Pitch{48 + track}};
        hold(before.patterns[0], track, 1, stepCount - 1);
    }
    Song after = before;
    for (int step = 0; step < stepCount; ++step)
        after.patterns[0].at({0, step}) = Empty{};

    Playing cut(before);
    Playing uncut(before);
    Playing onlyOther(after);
    for (Playing* playing : {&cut, &uncut, &onlyOther}) {
        playing->player.play(startOfSong(before));
        playing->record(14000); // Into step 3.
    }
    cut.change(after);
    CHECK(cut.record(2500) == uncut.record(2500)); // Until just before step 4.
    onlyOther.record(2500);
    for (Playing* playing : {&cut, &uncut, &onlyOther})
        playing->record(6000); // It fades out within 100 ms.
    const std::vector<float> rest = cut.record(20000);
    CHECK(rest == onlyOther.record(20000));
    CHECK(rest != uncut.record(20000));
}
