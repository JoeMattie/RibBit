// The Length control: a note lets itself go after a set time, exactly as a stop would have done there. So most tests
// compare it, byte for byte, with a sound without a length that is let go on that sample.

#include "core/playback/Sequencer.h"
#include "core/playback/Timing.h"
#include "synth/engine/SongPlayer.h"
#include "synth/engine/Synth.h"
#include "synth/instruments/Presets.h"
#include "synth/voices/HeldTime.h"
#include "synth/voices/tests/Measure.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::measure;

namespace {

/// Long enough to be heard when it is let go, and with something that moves all the time.
const Settings ringing{{"decay", 400.0}, {"sustain", 60.0}, {"release", 80.0}, {"lfo_target", "cutoff"},
    {"lfo_amount", 40.0}, {"cutoff", 2000.0}, {"glide_time", 0.5}};

Settings with(Settings settings, const Settings& more)
{
    for (const auto& [id, setting] : more)
        settings.insert_or_assign(id, setting);
    return settings;
}

Settings inMs(double ms)
{
    return with(ringing, {{"length_ms", ms}});
}

const Settings neverOver = inMs(9000); // Longer than any recording here.

Settings inSteps(const char* steps)
{
    return with(ringing, {{"length_sync", "on"}, {"length_steps", steps}});
}

/// A note that is let go at this sample, and what comes after it.
std::vector<float> letGoAt(int frame, int frames, const Settings& settings = ringing, double rate = sampleRate)
{
    Recorder recorder({settings}, rate);
    recorder.start(Note{});
    recorder.record(frame);
    recorder.release();
    recorder.record(frames - frame);
    return recorder.left;
}

std::vector<float> leftAlone(int frames, const Settings& settings, double rate = sampleRate)
{
    Recorder recorder({settings}, rate);
    recorder.start(Note{});
    recorder.record(frames);
    return recorder.left;
}

/// A note whose knobs are turned at this sample, and that is also let go by hand if a sample is given for it.
/// Compare only with another one turned at the same sample, because each turn starts a new stretch of smoothing.
std::vector<float> turnAt(
    int frame, const Settings& before, const Settings& after, int frames, std::optional<int> letGoAt = std::nullopt)
{
    Recorder recorder({before});
    recorder.start(Note{});
    const auto recordUntil = [&](int end) { recorder.record(end - recorder.length()); };
    const auto letGo = [&] {
        recordUntil(*letGoAt);
        recorder.release();
    };
    if (letGoAt && *letGoAt <= frame)
        letGo();
    recordUntil(frame);
    recorder.set(1, after);
    if (letGoAt && *letGoAt > frame)
        letGo();
    recordUntil(frames);
    return recorder.left;
}

Instrument instrumentWith(const Settings& settings)
{
    Instrument instrument{.name = "Test"};
    for (const auto& [id, setting] : settings)
        instrument.controls[id] = setting.value;
    return instrument;
}

Song songWith(const Settings& settings, const std::map<int, Slot>& firstTrack = {})
{
    Song song = songWithFourPatterns();
    song.instruments[0] = instrumentWith(settings);
    for (const auto& [step, slot] : firstTrack)
        song.patterns[0].at({0, step}) = slot;
    return song;
}

/// The song as it is from each of these samples on.
using Edits = std::map<int, Song>;

Edits atTempos(Song song, const std::map<int, int>& tempos)
{
    Edits edits{{0, song}};
    for (const auto& [frame, tempo] : tempos) {
        song.tempo = Tempo{tempo};
        edits.insert_or_assign(frame, song);
    }
    return edits;
}

/// Plays a song without the mixer, lets go of the first track at these samples as well, and says when its notes began.
struct Played {
    std::vector<float> left;
    std::vector<int> starts;
};
Played play(const Edits& edits, int frames, double rate, const std::vector<int>& stops = {})
{
    Sequencer sequencer(rate);
    Synth synth(rate);
    Played played;
    sequencer.play(startOfSong(edits.at(0)));
    for (auto edit = edits.begin(); edit != edits.end() && edit->first < frames; ++edit) {
        const auto& [from, song] = *edit;
        const int to = std::next(edit) == edits.end() ? frames : std::min(std::next(edit)->first, frames);
        std::vector<NoteEvent> events;
        sequencer.render(song, to - from, events);
        for (const NoteEvent& event : events)
            if (std::holds_alternative<NoteStart>(event.action))
                played.starts.push_back(from + event.frame);
        for (const int stop : stops)
            if (stop >= from && stop < to)
                events.push_back({stop - from, 0, NoteRelease{}});
        std::ranges::stable_sort(events, {}, &NoteEvent::frame);

        TrackBuffers now(to - from), before(to - from);
        const TrackBlocks tracks = now.blocks(to - from);
        const PlayableSong playable(std::make_shared<const Song>(song));
        synth.render(events, playable.instruments(), framesPerStep(song.tempo, rate), tracks, before.blocks(to - from));
        played.left.insert(played.left.end(), tracks[0].left.begin(), tracks[0].left.end());
    }
    return played;
}

Played play(const Song& song, int frames, double rate, const std::vector<int>& stops = {})
{
    return play(Edits{{0, song}}, frames, rate, stops);
}

/// Any tempo at the start, and often another one after some blocks of 512 samples.
std::map<int, int> anyTempos(std::mt19937& random, int frames, bool changes)
{
    const auto anyTempo = [&] {
        constexpr unsigned count = Tempo::highest - Tempo::lowest + 1;
        return Tempo::lowest + static_cast<int>(random() % count);
    };
    std::map<int, int> tempos{{0, anyTempo()}};
    for (int frame = 512; changes && frame < frames; frame += 512 * (1 + static_cast<int>(random() % 8)))
        tempos[frame] = anyTempo();
    return tempos;
}

/// What the player makes of a song, in blocks of this size, from the first sample of step 1.
std::vector<float> playInBlocks(const Song& song, int frames, int blockFrames, double rate = sampleRate)
{
    const PlayableSong playable(std::make_shared<const Song>(song));
    SongPlayer player(rate);
    player.play(startOfSong(song));
    const int all = player.delayFrames() + frames;
    std::vector<float> left(static_cast<std::size_t>(all)), right(left);
    const StereoBlock whole{left, right};
    const std::size_t before = allocationsOnThisThread();
    for (int start = 0; start < all; start += blockFrames)
        player.render(playable, whole.part(start, std::min(blockFrames, all - start)));
    CHECK(allocationsOnThisThread() == before);
    return {left.end() - frames, left.end()};
}

} // namespace

TEST_CASE("a length in milliseconds lets the note go on its sample, exactly as a stop there")
{
    for (const auto& [rate, ms, frame] : {std::tuple(44100.0, 10.0, 441), std::tuple(44100.0, 62.5, 2757),
             std::tuple(44100.0, 250.0, 11025), std::tuple(48000.0, 62.5, 3000), std::tuple(48000.0, 1000.0, 48000)}) {
        CAPTURE(rate);
        CAPTURE(ms);
        const int frames = frame + 8000;
        const std::vector<float> stopped = letGoAt(frame, frames, ringing, rate);
        CHECK(leftAlone(frames, inMs(ms), rate) == stopped);
        CHECK(letGoAt(frame - 1, frames, ringing, rate) != stopped);
        CHECK(letGoAt(frame + 1, frames, ringing, rate) != stopped);
    }
}

TEST_CASE("a length in steps follows the tempo and lets the note go on its sample, whatever the shuffle")
{
    // The second note stands on an even step, which the shuffle makes late. The length stays that of a plain step.
    struct Example {
        int tempo;
        const char* id;
        double steps;
    };
    for (const auto& [tempo, id, steps] : {Example{120, "3_steps", 3}, Example{120, "0.1_steps", 0.1},
             Example{200, "3_steps", 3}, Example{173, "1.3_steps", 1.3}})
        for (const int shuffle : {0, 67}) {
            CAPTURE(tempo);
            CAPTURE(id);
            CAPTURE(shuffle);
            const std::map<int, Slot> notes{{0, Note{}}, {9, Note{.pitch = Pitch{67}}}};
            Song song = songWith(inSteps(id), notes);
            Song plain = songWith(ringing, notes);
            song.tempo = plain.tempo = Tempo{tempo};
            song.shuffle = plain.shuffle = Shuffle{shuffle};

            std::vector<int> ends;
            for (const int step : {0, 9}) {
                const auto start = static_cast<double>(stepStartTick(step, song.shuffle));
                const double end = exactFrame(start + steps * ticksPerStep, song.tempo, 48000);
                ends.push_back(static_cast<int>(std::lround(end)));
            }
            CHECK(play(song, 90000, 48000).left == play(plain, 90000, 48000, ends).left);
        }
}

TEST_CASE("a length in whole steps sounds like a stop on that step, whatever the tempo does")
{
    std::mt19937 random(1);
    for (int example = 0; example < 24; ++example) {
        CAPTURE(example);
        const int length = std::array{1, 2, 4}[static_cast<std::size_t>(example % 3)];
        const int step = 1 + example % 4;
        const int shuffle = length == 1 ? 0 : 4 * example; // Only without it, the next step is one plain step away.
        const double rate = example % 2 == 0 ? 44100 : 48000;
        constexpr int frames = 60000;
        const std::map<int, int> tempos = anyTempos(random, frames, example % 4 != 0);

        Song timed = songWith(inSteps((std::to_string(length) + "_steps").c_str()), {{step, Note{}}});
        Song stopped = songWith(ringing, {{step, Note{}}, {step + length, Stop{}}});
        timed.shuffle = stopped.shuffle = Shuffle{shuffle};
        CHECK(play(atTempos(timed, tempos), frames, rate).left == play(atTempos(stopped, tempos), frames, rate).left);
    }
}

TEST_CASE("a length in whole steps ends on the sample of the step that is due then, at any tempos")
{
    // Without the sound, so that there is time for many.
    std::mt19937 random(2);
    int wrong = 0;
    for (int example = 0; example < 1500; ++example) {
        const int length = std::array{1, 2, 4}[static_cast<std::size_t>(example % 3)];
        const InstrumentSound sound(instrumentWith(inSteps((std::to_string(length) + "_steps").c_str())));
        const double rate = std::array{8000, 44100, 48000, 192000}[random() % 4];
        const int step = static_cast<int>(random() % 8);
        Song song = songWith(ringing, {{step, Note{}}, {step + length, Stop{}}});
        song.shuffle = Shuffle{length == 1 ? 0 : static_cast<int>(random() % 101)};
        const std::map<int, int> tempos = anyTempos(random, 512 * 800, example % 4 != 0);

        Sequencer sequencer(rate);
        sequencer.play(startOfSong(song));
        HeldTime held;
        held.prepare(rate);
        held.setLength(sound);
        std::optional<std::int64_t> end;
        std::optional<int> stop;
        bool isHeld = false;
        std::vector<NoteEvent> events;
        for (int from = 0; !stop && from < 512 * 4000; from += 512) {
            if (tempos.contains(from))
                song.tempo = Tempo{tempos.at(from)};
            events.clear();
            sequencer.render(song, 512, events);
            int heardFrom = 0;
            for (const NoteEvent& event : events) {
                if (const auto* note = std::get_if<NoteStart>(&event.action)) {
                    held.start(note->stepsLate);
                    isHeld = true;
                    heardFrom = event.frame;
                } else {
                    stop = from + event.frame;
                }
            }
            if (!isHeld)
                continue;
            held.setStepLength(framesPerStep(song.tempo, rate));
            if (const std::int64_t left = held.framesLeft(); !end && left < 512 - heardFrom)
                end = from + heardFrom + left;
            held.moveOn(512 - heardFrom);
        }
        REQUIRE(stop.has_value());
        wrong += end == *stop ? 0 : 1;
    }
    CHECK(wrong == 0);
}

TEST_CASE("a note that comes late because the shuffle was turned down sounds for its whole length")
{
    // Step 2 is due at 9000 with full shuffle, and at 6000 without. 0.1 steps are 600 samples.
    Song timed = songWith(inSteps("0.1_steps"), {{1, Note{}}});
    Song plain = songWith(ringing, {{1, Note{}}});
    timed.shuffle = plain.shuffle = Shuffle{100};
    Edits edits{{0, timed}, {8000, timed}}, plainEdits{{0, plain}, {8000, plain}};
    edits.at(8000).shuffle = plainEdits.at(8000).shuffle = Shuffle{0};
    const Played played = play(edits, 20000, 48000);
    REQUIRE(played.starts == std::vector{8000});
    CHECK(played.left == play(plainEdits, 20000, 48000, {8600}).left);
    CHECK(peakOf(played.left) > 0.05);
}

TEST_CASE("a glide note right at the end of the length slides, also when the tempo changes during the note")
{
    // In a pattern of 16 steps that repeats, the tempo changes during the note, at the start of any block.
    struct Example {
        double rate;
        int from, to;
        int step;
        std::size_t round;
    };
    for (const auto& [rate, from, to, step, round] :
        {Example{44100, 95, 80, 9, 0}, Example{48000, 165, 110, 7, 0}, Example{44100, 121, 120, 10, 1}}) {
        CAPTURE(from);
        const Note glide{.pitch = Pitch{67}, .instrument = InstrumentNumber{2}, .glide = true};
        const std::map<int, Slot> notes{{step, Note{}}, {step + 1, glide}, {16, PatternBreak{}}};
        Song timed = songWith(inSteps("1_steps"), notes);
        Song stopped = songWith(ringing, notes);
        stopped.patterns[0].at({0, step + 2}) = Stop{};
        for (Song* song : {&timed, &stopped}) {
            song->instruments.push_back(instrumentWith({{"waveform", "pulse"}, {"attack", 50.0}}));
            song->tempo = Tempo{from};
        }
        const int oneStep = static_cast<int>(framesPerStep(timed.tempo, rate));
        const int start = play(stopped, 32 * oneStep, rate).starts.at(2 * round);
        const int frames = start + 5 * oneStep;
        for (int change = (start / 512 + 1) * 512; change < start + oneStep; change += 512) {
            CAPTURE(change);
            const std::vector<float> wanted = play(atTempos(stopped, {{change, to}}), frames, rate).left;
            CHECK(play(atTempos(timed, {{change, to}}), frames, rate).left == wanted);
        }
    }
}

TEST_CASE("a length sounds the same as a stop in the grid at that place")
{
    // A step is 6000 samples, or 125 ms.
    const Song stopped = songWith(ringing, {{0, Note{}}, {2, Stop{}}, {5, Note{}}, {7, Stop{}}});
    const std::vector<float> wanted = play(stopped, 60000, 48000).left;
    for (const Settings& settings : {inMs(250), inSteps("2_steps")})
        CHECK(play(songWith(settings, {{0, Note{}}, {5, Note{}}}), 60000, 48000).left == wanted);
}

TEST_CASE("a stop and the next note still end a note before its time")
{
    const std::map<int, Slot> slots{
        {0, Note{}}, {2, Stop{}}, {8, Note{}}, {10, Note{.pitch = Pitch{67}}}, {11, Stop{}}};
    const std::vector<float> plain = play(songWith(ringing, slots), 90000, 48000).left;
    CHECK(play(songWith(inMs(260), slots), 90000, 48000).left == plain);
    CHECK(play(songWith(inSteps("3_steps"), slots), 90000, 48000).left == plain);
}

TEST_CASE("a length that is Off holds the note, and that is how every sound starts")
{
    const std::vector<float> plain = leftAlone(500000, ringing); // More than 11 seconds.
    CHECK(leftAlone(500000, with(ringing, {{"length_ms", "off"}})) == plain);
    CHECK(leftAlone(500000, with(ringing, {{"length_sync", "on"}, {"length_steps", "off"}})) == plain);
    CHECK(peakOf(std::span(plain).last(4000)) > 0.05);
    CHECK(leftAlone(500000, inMs(10000)) == letGoAt(441000, 500000)); // The longest one is not Off.
}

TEST_CASE("only the length that the switch chooses counts, and the other one keeps its value")
{
    const Settings both = with(ringing, {{"length_ms", 100.0}, {"length_steps", "2_steps"}});
    CHECK(leftAlone(20000, both) == letGoAt(4410, 20000));
    CHECK(leftAlone(20000, with(both, {{"length_sync", "on"}})) == letGoAt(11025, 20000));
}

TEST_CASE("a glide note starts the time again")
{
    for (const Settings& settings : {inMs(100), inSteps("0.8_steps")}) { // Both are 4410 samples.
        Recorder timed({settings});
        Recorder stopped({ringing});
        for (Recorder* recorder : {&timed, &stopped}) {
            recorder->start(Note{});
            recorder->record(3000);
            recorder->start(Note{.pitch = Pitch{72}, .glide = true});
            recorder->record(4410);
        }
        stopped.release();
        timed.record(8000);
        stopped.record(8000);
        CHECK(timed.left == stopped.left);
        CHECK(timed.activeVoices() <= 1);
    }
}

TEST_CASE("a glide note after the time is over starts as a new note")
{
    for (const bool glides : {false, true}) {
        CAPTURE(glides);
        Recorder timed({inMs(50)});
        Recorder stopped({ringing});
        timed.start(Note{});
        timed.record(2300); // The time is over after 2205.
        stopped.start(Note{});
        stopped.record(2205);
        stopped.release();
        stopped.record(95);
        for (Recorder* recorder : {&timed, &stopped}) {
            recorder->start(Note{.pitch = Pitch{72}, .glide = glides});
            CHECK(recorder->activeVoices() == 2);
            recorder->record(2205);
        }
        stopped.release();
        timed.record(8000);
        stopped.record(8000);
        CHECK(timed.left == stopped.left);
    }
}

TEST_CASE("a glide note right at the end of the length carries the sound on, on every step")
{
    // At 44,100 a step of 5512.5 samples is played with 5512 and 5513 in turn.
    std::map<int, Slot> slots;
    for (int step = 0; step < 12; ++step)
        slots[step] = Note{.pitch = Pitch{60 + step}, .glide = step > 0};
    slots[12] = Stop{};
    for (const int tempo : {120, 97, 133}) {
        CAPTURE(tempo);
        Song song = songWith(inSteps("1_steps"), slots);
        Song plain = songWith(ringing, slots);
        song.tempo = plain.tempo = Tempo{tempo};
        CHECK(play(song, 90000, sampleRate).left == play(plain, 90000, sampleRate).left);
    }
}

TEST_CASE("a held key ends at the same time as a note of the song")
{
    for (const Settings& settings : {inMs(250), inSteps("2_steps")}) { // Both are 11,025 samples.
        const auto holdKey = [](const Settings& sound, int letGoAfter) {
            const PlayableSong playable(std::make_shared<const Song>(songWith(sound)));
            SongPlayer player(sampleRate);
            std::vector<float> left(30000), right(left);
            const StereoBlock whole{left, right};
            player.sound(3, Note{});
            player.render(playable, whole.part(0, letGoAfter));
            player.letGo(3);
            player.render(playable, whole.part(letGoAfter, whole.frames() - letGoAfter));
            return left;
        };
        const std::vector<float> letGoInTime = holdKey(ringing, 11025);
        CHECK(holdKey(settings, 11025 + 9000) == letGoInTime);
        CHECK(holdKey(settings, 5000) == holdKey(ringing, 5000)); // Letting go sooner still ends it.
    }
}

TEST_CASE("turning the length below the age of a note lets it go at once")
{
    for (const Settings& shorter : {inMs(50), inSteps("0.4_steps")})
        CHECK(turnAt(5001, ringing, shorter, 14001) == turnAt(5001, ringing, neverOver, 14001, 5001));
}

TEST_CASE("turning the length to a longer time or to Off holds a note on, and what is let go stays so")
{
    const int frames = 20000;
    const Settings off = with(ringing, {{"length_ms", "off"}});
    CHECK(turnAt(3000, inMs(100), inMs(300), frames) == turnAt(3000, ringing, neverOver, frames, 13230));
    CHECK(turnAt(3000, inMs(100), off, frames) == turnAt(3000, ringing, neverOver, frames));
    for (const Settings& longer : {inMs(300), off}) // After its end, which is at 4410.
        CHECK(turnAt(4500, inMs(100), longer, frames) == turnAt(4500, ringing, neverOver, frames, 4410));
}

TEST_CASE("a new tempo changes what is left of a length in steps, and nothing in milliseconds")
{
    // One of the two steps at 120 beats a minute, and the other at half that speed.
    for (const auto& [settings, frame] : {std::pair(inSteps("2_steps"), 6000 + 12000), std::pair(inMs(250), 12000)}) {
        Recorder timed({settings}, 48000);
        Recorder stopped({ringing}, 48000);
        for (Recorder* recorder : {&timed, &stopped}) {
            recorder->start(Note{});
            recorder->record(6000);
            recorder->framesPerStep *= 2;
            recorder->record(frame - 6000);
        }
        stopped.release();
        timed.record(8000);
        stopped.record(8000);
        CHECK(timed.left == stopped.left);
    }
}

TEST_CASE("a note keeps its length when another sound comes into its slot or another song is opened")
{
    const Song song = songWith(inMs(200));
    Song otherSound = song;
    otherSound.instruments[0] = instrumentWith(inMs(20)); // With an Identity of its own.
    for (const Song& next : {otherSound, songWith(inMs(20)), songWith(ringing)}) {
        std::vector<std::vector<float>> recordings;
        for (const Song& second : {song, next}) {
            SongPlayer player(sampleRate);
            std::vector<float> left(30000), right(left);
            const StereoBlock whole{left, right};
            player.sound(0, Note{});
            player.render(PlayableSong(std::make_shared<const Song>(song)), whole.part(0, 3000));
            player.render(PlayableSong(std::make_shared<const Song>(second)), whole.part(3000, 27000));
            recordings.push_back(left);
        }
        CHECK(recordings[0] == recordings[1]);
        CHECK(peakOf(std::span(recordings[0]).last(1000)) == 0.0);
    }
}

TEST_CASE("a bass with a short length plays a row of notes with a silent gap after each, and without a click")
{
    // The same note on 16 steps in a row, at 120 beats a minute, with the shortest Release.
    constexpr int step = 6000, length = 2880; // At 48,000 samples a second.
    for (const char* name : {"Round Bass", "Buzz Bass", "Wobble Bass"})
        for (const int pitch : {36, 48}) {
            CAPTURE(name);
            CAPTURE(pitch);
            const auto preset = std::ranges::find(builtInPresets(), name, [](const Preset& p) { return p.sound.name; });
            REQUIRE(preset != builtInPresets().end());
            Song song = makeNewSong();
            song.instruments[0] = preset->sound;
            song.instruments[0].controls.insert_or_assign("length_ms", 60.0);
            song.instruments[0].controls.insert_or_assign("release", 10.0);
            for (int at = 0; at < 16; ++at)
                song.patterns[0].at({0, at}) = Note{.pitch = Pitch{pitch}};

            const std::vector<float> sound = playInBlocks(song, 16 * step, 512, 48000);
            const std::span<const float> firstNote = std::span(sound).first(step);
            CHECK(peakOf(firstNote.first(480)) > 0.03); // Heard within 10 ms.
            CHECK(peakOf(firstNote.subspan(length - 480, 480)) > 0.03);
            CHECK(peakOf(firstNote.subspan(length + 960)) == 0.0); // 45 ms of silence, from 20 ms after the end.
            for (int note = 1; note < 16; ++note) // Each has its full attack.
                CHECK(std::ranges::equal(std::span(sound).subspan(note * step, step), firstNote));

            // The end makes no more high sound than the note itself, or than can be heard.
            const std::vector<double> highs = highsOf(firstNote, 8000, 48000);
            const auto loudest = [&](int from, int to) {
                double peak = 0;
                for (int frame = from; frame < to; ++frame)
                    peak = std::max(peak, std::abs(highs[static_cast<std::size_t>(frame)]));
                return peak;
            };
            const double audible = 0.003; // -50 dBFS.
            CHECK(loudest(length - 48, length + 960) < std::max(loudest(480, length - 240), audible));
        }
}

TEST_CASE("notes with a length end on the same sample with every buffer size, and nothing is allocated")
{
    Song song = songWith(inSteps("0.7_steps"));
    song.instruments.push_back(instrumentWith(inMs(41.3)));
    song.tempo = Tempo{133};
    song.shuffle = Shuffle{35};
    for (int track = 0; track < trackCount; ++track)
        for (int step = track % 3; step < stepCount; step += 3)
            slotIn(song, 0, {track, step}) = Note{.pitch = Pitch{40 + 3 * track + step},
                .instrument = InstrumentNumber{1 + track % 2}, .glide = step % 4 == 3};
    const std::vector<float> whole = playInBlocks(song, 60000, 60000);
    CHECK(peakOf(whole) > 0.1);
    for (const int blockFrames : {1, 37, 441, 512, 4096}) {
        CAPTURE(blockFrames);
        CHECK(playInBlocks(song, 60000, blockFrames) == whole);
    }
}
