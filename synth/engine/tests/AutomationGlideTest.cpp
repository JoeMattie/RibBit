// Automation notes with Glide: the control is on its way before the note, and there on its step. Most tests compare with
// a person who moves the slider evenly, 64 samples after 64 samples.

#include "synth/engine/tests/AutomationRig.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr int framesPerMove = 64;

/// A slider that moves evenly from one value to another, and only then stays. Volumes and widths are whole on the way.
struct Way {
    std::string name;
    float from;
    float to;
    double beginStep; ///< Steps count from the start of the song, also when it is longer than a column.
    double endStep;

    ControlValue at(double step) const
    {
        const double share = std::clamp((step - beginStep) / (endStep - beginStep), 0.0, 1.0);
        if (share == 0 || share == 1)
            return double{share == 0 ? from : to};
        const bool isOfInstrument = name.starts_with("instrument.");
        if (!isOfInstrument || name.ends_with(".width"))
            return std::round(std::lerp(double{from}, double{to}, share));
        const ControlInfo& info = controlInfo(*findControl(name.substr(name.find_last_of('.') + 1)));
        return double{static_cast<float>(valueAt(info, std::lerp(positionOf(info, from), positionOf(info, to), share)))};
    }
};

/// Plays the song without automation, while a person moves these sliders. `firstStep` is where the play begins.
std::vector<float> movedByHand(const Song& song, const std::vector<Way>& ways, int steps, PlayOptions options = {},
                               const PlayPosition& from = {0, 0}, int firstStep = 0,
                               PlayDirection direction = PlayDirection::forwards)
{
    const bool isBackwards = direction == PlayDirection::backwards;
    Recorder hand(options);
    hand.player->add(SetDirection{direction});
    hand.player->play(from);
    const Song plain = withoutAutomation(song);
    for (int frame = 0; frame < steps * framesInStep;) {
        const int inStep = frame % framesInStep;
        const int count = std::min(framesPerMove - inStep % framesPerMove, framesInStep - inStep);
        const double played = static_cast<double>(frame) / framesInStep;
        const double step = isBackwards ? firstStep + 1 - played : firstStep + played;
        Settings settings;
        for (const Way& way : ways)
            if (isBackwards ? step > way.beginStep : step >= way.beginStep)
                settings[way.name] = way.at(step);
        hand.record(*playable(setByHand(plain, settings)), count);
        frame += count;
    }
    return hand.sound;
}

/// Only pattern 1 plays in the first column, and the others are free for more columns.
Song oneRow()
{
    Song song = ringingSong();
    song.order[0] = Column::with(patternWithNumber(0));
    return song;
}

float loudestIn(const std::vector<float>& sound)
{
    return std::accumulate(sound.begin(), sound.end(), 0.0f,
        [](float most, float sample) { return std::max(most, std::abs(sample)); });
}

/// For a slow slide of a fader. A person has only whole numbers, and automation goes evenly between these. So the two
/// differ by less than one number out of 100.
bool isNear(const std::vector<float>& sound, const std::vector<float>& hand, const Song& song, const std::string& fader)
{
    REQUIRE(sound.size() == hand.size());
    std::vector<float> apart(sound.size());
    std::ranges::transform(sound, hand, apart.begin(), std::minus{});
    const Song wideOpen = setByHand(withoutAutomation(song), {{fader, 100.0}});
    return loudestIn(apart) < 0.01f * loudestIn(played(wideOpen, static_cast<int>(sound.size() / 2)));
}

AutomationNote gliding(std::string name, ControlValue value)
{
    return {.changes = {{std::move(name), std::move(value)}}, .glide = true};
}

} // namespace

TEST_CASE("a control slides from the last automation note before to the one with Glide")
{
    const std::vector<Way> ways{{"instrument.1.cutoff", 400, 9000, 3, 10},
                                {"instrument.1.resonance", 0, 80, 3, 10},
                                {"instrument.1.volume", 1.5f, 0.2f, 3, 10},
                                {"instrument.2.tune", -7, 12, 3, 10},
                                {"instrument.2.width", 45, 9, 3, 10},
                                {"instrument.2.lfo_amount", -60, 90, 3, 10}};
    for (const Way& way : ways) {
        CAPTURE(way.name);
        Song song = ringingSong();
        for (Pattern& pattern : song.patterns)
            pattern.at({3, 4}) = Note{.instrument = InstrumentNumber{2}};
        song.patterns[0].automation[{1, 3}].changes[way.name] = way.from;
        song.patterns[1].automation[{0, 10}] = gliding(way.name, way.to);
        const std::vector<float> sound = played(song, 15 * framesInStep);
        CHECK(isSame(sound, movedByHand(song, {way}, 15)));
        CHECK(isSame(played(song, 15 * framesInStep, {0, 14}, {}, PlayDirection::backwards),
            movedByHand(song, {way}, 15, {}, {0, 14}, 14, PlayDirection::backwards)));

        Song jumping = song;
        jumping.patterns[1].automation[{0, 10}].glide = false;
        const std::vector<float> jump = played(jumping, 15 * framesInStep);
        const auto parts = (std::ranges::mismatch(sound, jump).in1 - sound.begin()) / 2;
        CHECK(parts >= 3 * framesInStep);
        CHECK(parts < 10 * framesInStep);
    }
}

TEST_CASE("a control of another oscillator slides in the same way, and one of the whole sound slides for all")
{
    const Song song = songWithOscillators();
    for (const Way& way : std::vector<Way>{{"instrument.2.oscillator.2.cutoff", 400, 9000, 3, 10},
                                           {"instrument.2.oscillator.4.width", 45, 9, 3, 10},
                                           {"instrument.2.sound_volume", 1.5f, 0.2f, 3, 10}}) {
        CAPTURE(way.name);
        Song automated = song;
        automated.patterns[0].automation[{2, 3}].changes[way.name] = way.from;
        automated.patterns[0].automation[{2, 10}] = gliding(way.name, way.to);
        automated.patterns[0].at({1, 4}) = Note{.instrument = InstrumentNumber{2}};
        CHECK(isSame(played(automated, 15 * framesInStep), movedByHand(automated, {way}, 15)));
    }

    Song off = song;
    off.instruments[1].otherOscillators[2]["oscillator"] = std::string("off");
    Song automated = off;
    automated.patterns[0].automation[{2, 10}] = gliding("instrument.2.oscillator.4.width", 9.0);
    CHECK(isSame(played(automated, 15 * framesInStep), played(off, 15 * framesInStep)));
}

TEST_CASE("the width of a drawn wave slides like that of the others")
{
    Song song = songWithOscillators();
    for (ControlValues* oscillator : {&song.instruments[1].controls, &song.instruments[1].otherOscillators[2]}) {
        (*oscillator)["drawn_wave"] = DrawnWave{"Mine", {0, 10'000, 4'000, -10'000, 0}};
        (*oscillator)["waveform"] = std::string("drawn");
    }
    song.patterns[0].at({1, 4}) = Note{.instrument = InstrumentNumber{2}};
    for (const std::string name : {"instrument.2.width", "instrument.2.oscillator.4.width"}) {
        CAPTURE(name);
        Song automated = song;
        automated.patterns[0].automation[{2, 3}].changes[name] = 45.0;
        automated.patterns[0].automation[{2, 10}] = gliding(name, 9.0);
        const std::vector<float> sound = played(automated, 15 * framesInStep);
        CHECK(isSame(sound, movedByHand(automated, {{name, 45, 9, 3, 10}}, 15)));
        CHECK_FALSE(isSame(sound, played(song, 15 * framesInStep)));
    }
}

TEST_CASE("without an automation note before, it slides from the setting of the song and from the start of its column")
{
    Song song = oneRow();
    song.order.push_back(Column::with(song.patterns[2].id));
    song.patterns[2].at({0, 0}) = Note{};
    song.patterns[2].at({0, 6}) = Note{};
    song.patterns[2].automation[{0, 8}] = gliding("instrument.1.cutoff", 200.0);
    song.patterns[2].automation[{1, 12}] = gliding("instrument.1.cutoff", 6000.0);
    const std::vector<Way> ways{{"instrument.1.cutoff", 3000, 200, 32, 40}, {"instrument.1.cutoff", 200, 6000, 40, 44}};
    CHECK(isSame(played(song, 50 * framesInStep), movedByHand(song, ways, 50)));
}

TEST_CASE("a way goes on over the ends of columns, and a start in the middle finds the control where it is")
{
    Song song = oneRow();
    song.patterns[0].at({3, 26}) = PatternBreak{};
    for (const int pattern : {2, 3})
        song.order.push_back(Column::with(patternWithNumber(pattern)));
    song.patterns[2].at({0, 0}) = Note{};
    song.patterns[2].at({0, 10}) = PatternBreak{};
    song.patterns[3].at({0, 0}) = Note{};
    song.patterns[0].automation[{0, 20}].changes["instrument.1.cutoff"] = 300.0;
    song.patterns[3].automation[{0, 4}] = gliding("instrument.1.cutoff", 12000.0);
    const Way way{"instrument.1.cutoff", 300, 12000, 20, 26 + 10 + 4};
    CHECK(isSame(played(song, 46 * framesInStep), movedByHand(song, {way}, 46)));

    // The second column is a part of the way from its first to its last sample. A start in it is as if it were alone.
    CHECK(isSame(played(song, 10 * framesInStep, {1, 3}), movedByHand(song, {way}, 10, {}, {1, 3}, 26 + 3)));
}

TEST_CASE("in a loop, a way from an automation note in it comes again each time")
{
    Song song = oneRow();
    double firstStep = 2;
    SUBCASE("on a later step") {}
    SUBCASE("on the first step") { firstStep = 0; }
    song.patterns[0].automation[{0, static_cast<int>(firstStep)}].changes["instrument.1.cutoff"] = 500.0;
    song.patterns[0].automation[{2, 14}] = gliding("instrument.1.cutoff", 15000.0);
    song.patterns[0].at({3, 16}) = PatternBreak{};
    std::vector<Way> ways;
    for (const int start : {0, 16, 32})
        ways.push_back({"instrument.1.cutoff", 500, 15000, start + firstStep, start + 14.0});
    CHECK(isSame(played(song, 40 * framesInStep, {0, 0}, {.loopPattern = true}),
                 movedByHand(song, ways, 40, {.loopPattern = true})));
}

TEST_CASE("when a loop begins on the way, the way goes on from what is heard there, so nothing jumps")
{
    Song song = oneRow();
    song.patterns[0].at({3, 16}) = PatternBreak{};
    song.patterns[0].automation[{0, 7}] = gliding("instrument.1.width", 10.0);
    std::vector<Way> ways{{"instrument.1.width", 30, 10, 0, 7}};
    SUBCASE("it stays where it is when nothing changes it after the note with Glide") {}
    SUBCASE("it comes back from another note")
    {
        song.patterns[0].automation[{0, 12}].changes["instrument.1.width"] = 45.0;
        ways.insert(ways.end(), {{"instrument.1.width", 45, 45, 12, 13},
                                 {"instrument.1.width", 45, 10, 16, 23},
                                 {"instrument.1.width", 45, 45, 28, 29},
                                 {"instrument.1.width", 45, 10, 32, 39}});
    }
    CHECK(isSame(played(song, 42 * framesInStep, {0, 0}, {.loopPattern = true}),
                 movedByHand(song, ways, 42, {.loopPattern = true})));
}

TEST_CASE("a loop in the middle of a way begins its second round where the first one ended")
{
    Song song = oneRow();
    for (const int pattern : {2, 3})
        song.order.push_back(Column::with(patternWithNumber(pattern)));
    song.patterns[2].at({0, 0}) = Note{};
    song.patterns[2].at({0, 16}) = PatternBreak{};
    song.patterns[0].automation[{0, 16}].changes["track.1.volume"] = 96.0;
    song.patterns[3].automation[{0, 16}] = gliding("track.1.volume", 0.0);
    // The way takes 48 steps. The first round of the second column is steps 16 to 32 of it.
    const Way firstRound{"track.1.volume", 96, 0, -16, 32};
    constexpr double lastMove = 15 + static_cast<double>(framesInStep / framesPerMove * framesPerMove) / framesInStep;
    const auto heard = static_cast<float>(std::lerp(96.0, 0.0, (lastMove + 16) / 48));
    const Way secondRound{"track.1.volume", heard, 0, 16, 48};
    CHECK(isNear(played(song, 32 * framesInStep, {1, 0}, {.loopPattern = true}),
                 movedByHand(song, {firstRound, secondRound}, 32, {.loopPattern = true}, {1, 0}), song,
                 "track.1.volume"));
}

TEST_CASE("backwards, a way goes on over the start of a column, and what stood before it comes back")
{
    Song song = oneRow();
    song.patterns[1].at({0, 6}) = Note{};
    song.order.push_back(Column::with(patternWithNumber(1)));
    song.patterns[0].automation[{0, 28}].changes["instrument.1.cutoff"] = 500.0;
    song.patterns[1].automation[{0, 4}] = gliding("instrument.1.cutoff", 9000.0);
    const std::vector<Way> ways{{"instrument.1.cutoff", 500, 9000, 28, 36}};
    CHECK(isSame(played(song, 20 * framesInStep, {1, 8}, {}, PlayDirection::backwards),
        movedByHand(song, ways, 20, {}, {1, 8}, 40, PlayDirection::backwards)));
}

TEST_CASE("a slide goes back along its way when the song turns around on it")
{
    Song song = ringingSong();
    song.patterns[0].automation[{0, 2}].changes["instrument.1.cutoff"] = 500.0;
    song.patterns[0].automation[{0, 18}] = gliding("instrument.1.cutoff", 15000.0);
    HeardValues heard;
    Recorder recorder;
    recorder.player->showHeardOn(&heard);
    const auto same = playable(song);
    const auto cutoffAfter = [&](int frames) {
        recorder.record(*same, frames);
        return heard.at(automated::numberOf(ControlName::from("instrument.1.cutoff").value()).value()).value_or(0);
    };
    recorder.player->play({0, 0});
    const float atStep6 = cutoffAfter(6 * framesInStep + 1);
    const float atStep12 = cutoffAfter(6 * framesInStep);
    CHECK(atStep6 > 500);
    CHECK(atStep12 > atStep6);
    recorder.player->add(SetDirection{PlayDirection::backwards});
    CHECK(cutoffAfter(6 * framesInStep) == doctest::Approx(atStep6).epsilon(0.01));
    recorder.player->add(SetDirection{PlayDirection::forwards});
    CHECK(cutoffAfter(6 * framesInStep) == doctest::Approx(atStep12).epsilon(0.01));
}

TEST_CASE("a fader slides evenly, also near silence, and right after a jump")
{
    const std::vector<Way> ways{{"track.1.volume", 8, 2, 4, 28},
                                {"master.volume", 8, 2, 4, 28},
                                {"track.1.volume", 90, 10, 4, 11},
                                {"master.volume", 20, 95, 4, 11},
                                {"group.1.volume", 8, 2, 4, 28},
                                {"group.1.volume", 90, 10, 4, 11}};
    for (const Way& way : ways) {
        CAPTURE(way.name);
        CAPTURE(way.from);
        constexpr int lastStep = 30;
        Song still = makeNewSong();
        still.order[0] = Column::with(patternWithNumber(0));
        for (const int step : {0, lastStep})
            still.patterns[0].at({0, step}) = Note{.velocity = Velocity{40}};
        still = setByHand(still, {{way.name, 50.0}});
        Song sliding = still;
        sliding.patterns[0].automation[{0, 4}].changes[way.name] = way.from;
        sliding.patterns[0].automation[{0, static_cast<int>(way.endStep)}] = gliding(way.name, way.to);
        for (const PlayDirection direction : {PlayDirection::forwards, PlayDirection::backwards}) {
            const bool isBackwards = direction == PlayDirection::backwards;
            const PlayPosition from{0, isBackwards ? lastStep : 0};
            const std::vector<float> constant = played(still, 31 * framesInStep, from, {}, direction);
            const std::vector<float> sound = played(sliding, 31 * framesInStep, from, {}, direction);

            // Both play the same note. So their loudness tells where the fader stands.
            constexpr int partsOfStep = 4;
            constexpr std::ptrdiff_t samples = 2 * framesInStep / partsOfStep;
            const std::ptrdiff_t late = 2 * SongPlayer(sampleRate).delayFrames(); // All sound is.
            const auto loudness = [late](const std::vector<float>& of, int part) {
                const auto first = of.begin() + late + part * samples;
                return std::accumulate(first, first + samples, 0.0,
                    [](double sum, float sample) { return sum + std::abs(double{sample}); });
            };
            // Backwards, the fader leaves the way a moment before step 4 begins, for what the song itself has.
            const int firstPart = isBackwards ? 1 : 4 * partsOfStep;
            const int endPart = isBackwards ? 27 * partsOfStep - 1 : 30 * partsOfStep;
            for (int part = firstPart; part < endPart; ++part) {
                CAPTURE(part);
                REQUIRE(loudness(constant, part) > 0);
                const double played = (part + 0.5) / partsOfStep;
                const double step = isBackwards ? lastStep + 1 - played : played;
                const double share = std::clamp((step - 4) / (way.endStep - 4), 0.0, 1.0);
                const double heard = 50 * loudness(sound, part) / loudness(constant, part);
                CHECK(std::abs(heard - std::lerp(way.from, way.to, share)) < 0.01 * std::abs(way.to - way.from) + 0.05);
            }
        }
    }
}

TEST_CASE("when the whole song starts over, everything begins as the song says, so a fade-out at its end comes again")
{
    Song song = oneRow();
    song.order.push_back(Column::with(patternWithNumber(2)));
    song.patterns[2] = song.patterns[0];
    song.patterns[2].id = patternWithNumber(2);
    song.patterns[2].identity = Identity();
    song.patterns[2].automation[{0, 31}] = gliding("master.volume", 0.0);
    constexpr int frames = 2 * stepCount * framesInStep;
    const auto loudness = [&](const std::vector<float>& sound, int round, int step) {
        const auto first = sound.begin() + 2 * (round * frames + step * framesInStep);
        constexpr int untilMixerSetsOut = framesInStep - framesAhead; // For the next step.
        return std::sqrt(std::accumulate(first, first + 2 * untilMixerSetsOut, 0.0,
            [](double sum, float sample) { return sum + double{sample} * sample; }));
    };
    const std::vector<float> sound = played(song, 2 * frames);
    for (int step = 1; step < 2 * stepCount; ++step) { // The first step still has the end of the last note.
        CAPTURE(step);
        CHECK(loudness(sound, 1, step) == doctest::Approx(loudness(sound, 0, step)).epsilon(0.02));
    }
    CHECK(loudness(sound, 0, 63) < 0.02 * loudness(sound, 0, 33));

    // A loop over all of the song is a loop all the same. So it stays silent.
    Recorder looping({.loopPattern = true, .group = PlaceRange{0, 1}});
    looping.player->play({0, 0});
    looping.record(*playable(song), 2 * frames);
    CHECK(loudness(looping.sound, 1, 40) < 0.001 * loudness(sound, 1, 40));
}

TEST_CASE("a choice and a switch change on the step, also with Glide, and every other control of the note slides")
{
    Song song = ringingSong();
    AutomationNote note{.changes = {{"instrument.2.waveform", "pulse"}, {"track.1.mute", "on"}, {"group.2.mute", "on"}},
                        .glide = true};
    song.patterns[0].automation[{0, 14}] = note;
    Song jumping = song;
    jumping.patterns[0].automation[{0, 14}].glide = false;
    CHECK(isSame(played(song, 20 * framesInStep), played(jumping, 20 * framesInStep)));

    note.changes["track.2.volume"] = 5.0;
    song.patterns[0].automation[{0, 14}] = note;
    song.patterns[0].automation[{1, 14}] = {.changes = {{"instrument.1.cutoff", 500.0}}}; // This one jumps.
    Song together = jumping;
    together.patterns[0].automation[{1, 14}] = {.changes = {{"instrument.1.cutoff", 500.0}}};
    together.patterns[0].automation[{2, 14}] = gliding("track.2.volume", 5.0);
    CHECK(isSame(played(song, 20 * framesInStep), played(together, 20 * framesInStep)));
    CHECK((played(song, 20 * framesInStep) != played(jumping, 20 * framesInStep)));
}

TEST_CASE("a time between echoes would bend their pitch on its way, so it changes on the step")
{
    Song song = ringingSong();
    song.effects[0] = Delay{};
    song.effects[1] = Reverb{.gapSync = true};
    song.effects[2] = Reverb{};
    song.tracks[0].sends.fill(Volume{80});
    for (const auto& [control, value] : Settings{{"effect.1.delay.left", 5.0}, {"effect.1.delay.right", 1.0},
             {"effect.2.reverb.gap_steps", 0.4}, {"effect.3.reverb.gap_ms", 180.0}}) {
        CAPTURE(control);
        song.patterns[0].automation[{0, 14}] = gliding(control, value);
        const std::vector<float> sound = played(song, 20 * framesInStep);
        song.patterns[0].automation[{0, 14}].glide = false;
        CHECK(isSame(sound, played(song, 20 * framesInStep)));
        CHECK((sound != played(withoutAutomation(song), 20 * framesInStep)));
    }
}

TEST_CASE("Sub octave has nothing between its two values, so it changes on the step")
{
    Song song = ringingSong();
    song.patterns[0].automation[{0, 14}] = gliding("instrument.1.sub_octave", 2.0);
    const std::vector<float> sound = played(song, 20 * framesInStep);
    song.patterns[0].automation[{0, 14}].glide = false;
    CHECK(isSame(sound, played(song, 20 * framesInStep)));
    CHECK((sound != played(withoutAutomation(song), 20 * framesInStep)));
}

TEST_CASE("a pitch of the arpeggiator is a semitone of its own or Off, so it changes on the step")
{
    Song song = ringingSong();
    for (Instrument& instrument : song.instruments) {
        instrument.controls["arpeggio"] = std::string("on");
        instrument.controls["arpeggio_2"] = 4.0;
    }
    for (const ControlValue& pitch : {ControlValue(24.0), ControlValue("off")}) {
        song.patterns[0].automation[{2, 10}] = gliding("instrument.1.arpeggio_2", pitch);
        Song jumping = song;
        jumping.patterns[0].automation[{2, 10}].glide = false;
        CHECK(isSame(played(song, 15 * framesInStep), played(jumping, 15 * framesInStep)));
        CHECK(played(song, 15 * framesInStep) != played(withoutAutomation(song), 15 * framesInStep));
    }
}

namespace {
std::vector<Slide> slidesThatPlay(const Song& song, const std::vector<InstrumentSound>& sounds)
{
    const SongAutomation automation(song, sounds, {});
    return {automation.allSlides().begin(), automation.allSlides().end()};
}

std::string textOf(const Slide::NoteAt& note)
{
    return std::to_string(note.place) + "." + std::to_string(note.slot.track) + "." + std::to_string(note.slot.step);
}
} // namespace

TEST_CASE("a slide knows the notes that it goes between, and a picture gets the slides that play")
{
    Song song = ringingSong();
    song.order.push_back(song.order[0]);
    song.patterns[0].automation[{1, 3}].changes = {{"instrument.1.cutoff", 400.0}, {"track.2.volume", 30.0}};
    song.patterns[1].automation[{0, 10}] = gliding("instrument.1.cutoff", 9000.0); // The second row.
    song.patterns[1].automation[{2, 12}] = gliding("track.2.volume", 60.0);
    song.patterns[2].automation[{3, 20}] = gliding("instrument.2.tune", 5.0);
    const std::vector<InstrumentSound> sounds(song.instruments.begin(), song.instruments.end());
    const std::vector<Slide> slides = SongAutomation::slidesOf(song, sounds);
    const std::vector<Slide> playing = slidesThatPlay(song, sounds);
    REQUIRE(slides.size() == playing.size());
    for (std::size_t index = 0; index < slides.size(); ++index) {
        CAPTURE(index);
        CHECK(slides[index].control == playing[index].control);
        CHECK(slides[index].from == playing[index].from);
        CHECK(slides[index].to == playing[index].to);
        CHECK(slides[index].begins == playing[index].begins);
        CHECK(slides[index].ends == playing[index].ends);
    }

    std::vector<std::string> ways; // Column, track and step, counted from 0.
    for (const Slide& slide : slides)
        ways.push_back((slide.fromNote ? textOf(*slide.fromNote) : "song") + " to " + textOf(slide.toNote));
    CHECK(ways == std::vector<std::string>{"0.1.3 to 0.4.10", "0.1.3 to 0.6.12", "song to 0.11.20", "1.1.3 to 1.4.10",
                      "1.1.3 to 1.6.12", "0.11.20 to 1.11.20"});
}

TEST_CASE("nothing slides in an oscillator that is off, wherever the slide would begin")
{
    Song song = ringingSong();
    song.patterns[0].automation[{1, 3}].changes = {{"instrument.1.oscillator.3.tune", 2.0}};
    song.patterns[0].automation[{1, 9}] = gliding("instrument.1.oscillator.3.tune", 7.0);
    song.patterns[0].automation[{1, 12}] = gliding("instrument.1.oscillator.4.tune", 7.0);
    const auto slideCount = [&] {
        const std::vector<InstrumentSound> sounds(song.instruments.begin(), song.instruments.end());
        return SongAutomation::slidesOf(song, sounds).size();
    };
    CHECK(slideCount() == 0);
    song.instruments[0].otherOscillators[1]["oscillator"] = std::string("on");
    CHECK(slideCount() == 1);
}

TEST_CASE("of two notes on the same step, the one that counts also decides about Glide")
{
    Song song = ringingSong();
    song.patterns[0].automation[{0, 2}].changes["instrument.1.cutoff"] = 500.0;
    song.patterns[0].automation[{2, 14}].changes["instrument.1.cutoff"] = 12000.0;
    const std::vector<float> alone = played(song, 20 * framesInStep);
    song.patterns[0].automation[{1, 14}] = gliding("instrument.1.cutoff", 100.0);
    CHECK(isSame(played(song, 20 * framesInStep), alone));
}

TEST_CASE("of two notes on the same step, the one that counts gives the way, whatever the other one does")
{
    for (const bool otherGlides : {false, true}) {
        Song song = ringingSong();
        song.patterns[0].automation[{0, 2}].changes["instrument.1.cutoff"] = 500.0;
        song.patterns[0].automation[{2, 14}] = gliding("instrument.1.cutoff", 12000.0);
        const std::vector<float> alone = played(song, 20 * framesInStep);
        song.patterns[0].automation[{1, 14}] = {.changes = {{"instrument.1.cutoff", 100.0}}, .glide = otherGlides};
        CHECK(isSame(played(song, 20 * framesInStep), alone));
    }
}

TEST_CASE("a person who moves the control on its way keeps it until the automation note")
{
    Song song = ringingSong();
    song.patterns[0].automation[{0, 2}].changes["instrument.1.cutoff"] = 500.0;
    song.patterns[0].automation[{0, 18}] = gliding("instrument.1.cutoff", 15000.0);
    constexpr int moves = 9 * framesInStep + 640;
    Song moved = setByHand(song, {{"instrument.1.cutoff", 1000.0}});

    Recorder recorder;
    recorder.player->play({0, 0});
    recorder.record(*playable(song), moves);
    recorder.record(*playable(moved), 24 * framesInStep - moves);

    // The same with a jump instead of the way, because after the hand there is none.
    Song jumping = moved;
    jumping.patterns[0].automation[{0, 18}].glide = false;
    Recorder expected;
    expected.player->play({0, 0});
    expected.record(*playable(song), moves);
    expected.record(*playable(jumping), 24 * framesInStep - moves);
    CHECK(isSame(recorder.sound, expected.sound));
}

TEST_CASE("on its way too, a person can set the control to the value that is saved already")
{
    Song song = ringingSong();
    song.patterns[0].automation[{0, 2}].changes["instrument.1.cutoff"] = 500.0;
    song.patterns[0].automation[{0, 18}] = gliding("instrument.1.cutoff", 15000.0);
    constexpr int moves = 9 * framesInStep + 640;
    Song jumping = song;
    jumping.patterns[0].automation[{0, 18}].glide = false;

    const auto playedWith = [&](const Song& afterwards) {
        Recorder recorder;
        recorder.player->play({0, 0});
        recorder.record(*playable(song), moves);
        recorder.player->add(KeepByHand{*automated::numberOf(*ControlName::from("instrument.1.cutoff"))});
        recorder.record(*playable(afterwards), 24 * framesInStep - moves);
        return recorder.sound;
    };
    CHECK(isSame(playedWith(song), playedWith(jumping)));
}

TEST_CASE("in a loop too, a person who moves the control keeps it until the automation note")
{
    Song song = oneRow();
    song.patterns[0].at({3, 16}) = PatternBreak{};
    song.patterns[0].automation[{0, 7}] = gliding("track.1.volume", 90.0);
    constexpr int moves = 13 * framesInStep;
    const Song moved = setByHand(song, {{"track.1.volume", 20.0}});
    Recorder recorder({.loopPattern = true});
    recorder.player->play({0, 0});
    recorder.record(*playable(song), moves);
    recorder.record(*playable(moved), 30 * framesInStep - moves);

    Song jumping = moved;
    jumping.patterns[0].automation[{0, 7}].glide = false;
    Recorder expected({.loopPattern = true});
    expected.player->play({0, 0});
    expected.record(*playable(song), moves);
    expected.record(*playable(jumping), 30 * framesInStep - moves);
    CHECK(isSame(recorder.sound, expected.sound));
}

TEST_CASE("a setting of an effect on Master and on four tracks slides as in the rack")
{
    Song song = oneRow();
    for (int track = 1; track < tracksInPattern; ++track)
        song.patterns[0].slots[static_cast<std::size_t>(track)].fill(Empty{});
    song.tracks[0].volume = song.masterVolume = Volume{100};
    const auto soundWith = [&](const std::string& place, const std::string& setting, double from, double to,
                               bool glide) {
        song.patterns[0].automation[{0, 3}].changes = {{place + setting, from}};
        song.patterns[0].automation[{0, 11}] = {.changes = {{place + setting, to}}, .glide = glide};
        return played(song, 15 * framesInStep);
    };
    const auto check = [&](const Effect& effect, const std::string& setting, double from, double to) {
        CAPTURE(setting);
        song.effects[2] = effect;
        song.tracks[0].sends[2] = Volume{100};
        const std::vector<float> inRack = soundWith("effect.3.", setting, from, to, true);
        song.effects[2] = NoEffect{};
        song.tracks[0].sends[2] = Volume{0};
        for (const std::string rack : {"master.", "group.1."}) {
            CAPTURE(rack);
            Effect& place = rack == "master." ? song.masterEffects[1] : song.trackGroups[0].effects[1];
            place = effect;
            const std::vector<float> sound = soundWith(rack + "effect.2.", setting, from, to, true);
            CHECK_FALSE(loudestIn(sound) == 0);
            CHECK(isSame(sound, inRack));
            CHECK((sound != soundWith(rack + "effect.2.", setting, from, to, false)));
            place = NoEffect{};
        }
    };
    check(TrackFilter{}, "filter.cutoff", 200, 9000);
    check(TrackFilter{}, "filter.gain", 0, 24);
    check(Eq{}, "eq.band.3.gain", -18, 18);
    check(Pumper{}, "pumper.depth", 0, 100);
    check(Tremolo{}, "tremolo.depth", 0, 100);
}

TEST_CASE("Bass cut glides in octaves in automation notes, including from Off and back, and Auto Gain switches on step")
{
    Song song = oneRow();
    song.instruments[0].controls = {
        {"waveform", "sine"}, {"attack", 1.0}, {"sustain", 100.0}, {"release", 10.0}};
    song.patterns[0].at({0, 0}) = Note{.pitch = Pitch{40}}; // ~82 Hz low bass.
    song.effects[2] = Compressor{.threshold = CompressorThreshold{-30}, .ratio = CompressorRatio{20}};
    song.tracks[0].sends[2] = Volume{100};

    // Auto Gain switches on step even with Glide set.
    Song autoGliding = song;
    autoGliding.patterns[0].automation[{0, 10}] = gliding("effect.3.compressor.auto_gain", std::string("on"));
    Song autoJumping = autoGliding;
    autoJumping.patterns[0].automation[{0, 10}].glide = false;
    CHECK(isSame(played(autoGliding, 15 * framesInStep), played(autoJumping, 15 * framesInStep)));
    CHECK((played(autoGliding, 15 * framesInStep) != played(song, 15 * framesInStep)));

    // Bass cut glides smoothly from Off to 480 Hz (and 480 Hz back to Off), differing from a jump before the target step.
    for (const auto& [from, to] : std::vector<std::pair<double, double>>{{0.0, 480.0}, {480.0, 0.0}, {60.0, 480.0}}) {
        CAPTURE(from);
        CAPTURE(to);
        Song cutGliding = song;
        cutGliding.patterns[0].automation[{0, 2}].changes["effect.3.compressor.bass_cut"] = from;
        cutGliding.patterns[0].automation[{0, 12}] = gliding("effect.3.compressor.bass_cut", to);
        Song cutJumping = cutGliding;
        cutJumping.patterns[0].automation[{0, 12}].glide = false;
        const std::vector<float> sGlide = played(cutGliding, 15 * framesInStep);
        const std::vector<float> sJump = played(cutJumping, 15 * framesInStep);
        const auto part = (std::ranges::mismatch(sGlide, sJump).in1 - sGlide.begin()) / 2;
        CHECK(part >= 2 * framesInStep);
        CHECK(part < 12 * framesInStep);
        // Arbitrary block sizes match identically.
        Recorder small;
        const auto same = playable(cutGliding);
        small.player->play({0, 0});
        while (small.frames() < 15 * framesInStep)
            small.record(*same, std::min(73, 15 * framesInStep - small.frames()));
        CHECK(isSame(small.sound, sGlide));
    }
}

TEST_CASE("Tube drive Clean bass glides in octaves in automation notes and Mode switches on step across racks")
{
    Song song = oneRow();
    song.instruments[0].controls = {
        {"waveform", "saw"}, {"attack", 1.0}, {"sustain", 100.0}, {"release", 10.0}};
    song.patterns[0].at({0, 0}) = Note{.pitch = Pitch{36}}; // ~65 Hz bass note with rich harmonics.
    const TubeDrive hot{.drive = TubeDriveAmount{85}, .tone = TubeDriveTone{60}};

    for (const std::string rack : {"effect.3.", "group.1.effect.2.", "master.effect.2."}) {
        CAPTURE(rack);
        Song base = song;
        if (rack == "effect.3.") {
            base.effects[2] = hot;
            base.tracks[0].sends[2] = Volume{100};
        } else if (rack == "group.1.effect.2.") {
            base.trackGroups[0].effects[1] = hot;
        } else {
            base.masterEffects[1] = hot;
        }

        // Mode switches on step even when Glide is set.
        for (const std::string mode : {"tape", "transistor"}) {
            CAPTURE(mode);
            Song modeGlide = base;
            modeGlide.patterns[0].automation[{0, 10}] = gliding(rack + "tube_drive.mode", mode);
            Song modeJump = modeGlide;
            modeJump.patterns[0].automation[{0, 10}].glide = false;
            CHECK(isSame(played(modeGlide, 15 * framesInStep), played(modeJump, 15 * framesInStep)));
            CHECK((played(modeGlide, 15 * framesInStep) != played(base, 15 * framesInStep)));
        }

        // Clean bass glides in octaves from 60 to 480 Hz, Off to 480 Hz, and 480 Hz to Off.
        for (const auto& [from, to] : std::vector<std::pair<double, double>>{{0.0, 480.0}, {480.0, 0.0}, {60.0, 480.0}}) {
            CAPTURE(from);
            CAPTURE(to);
            Song bassGlide = base;
            bassGlide.patterns[0].automation[{0, 2}].changes[rack + "tube_drive.clean_bass"] = from;
            bassGlide.patterns[0].automation[{0, 12}] = gliding(rack + "tube_drive.clean_bass", to);
            Song bassJump = bassGlide;
            bassJump.patterns[0].automation[{0, 12}].glide = false;
            const std::vector<float> sGlide = played(bassGlide, 15 * framesInStep);
            const std::vector<float> sJump = played(bassJump, 15 * framesInStep);
            const auto part = (std::ranges::mismatch(sGlide, sJump).in1 - sGlide.begin()) / 2;
            CHECK(part >= 2 * framesInStep);
            CHECK(part < 12 * framesInStep);

            // Arbitrary block sizes match identically.
            Recorder small;
            const auto same = playable(bassGlide);
            small.player->play({0, 0});
            while (small.frames() < 15 * framesInStep)
                small.record(*same, std::min(73, 15 * framesInStep - small.frames()));
            CHECK(isSame(small.sound, sGlide));
        }
    }

    // Verify Clean bass slide follows octaves (geometric midpoint between 60 Hz and 240 Hz is 120 Hz).
    Song octaves = song;
    octaves.effects[2] = hot;
    octaves.tracks[0].sends[2] = Volume{100};
    octaves.patterns[0].automation[{0, 2}].changes["effect.3.tube_drive.clean_bass"] = 60.0;
    octaves.patterns[0].automation[{0, 10}] = gliding("effect.3.tube_drive.clean_bass", 240.0);
    const std::vector<InstrumentSound> sounds(octaves.instruments.begin(), octaves.instruments.end());
    const std::vector<Slide> slides = SongAutomation::slidesOf(octaves, sounds);
    REQUIRE(slides.size() == 1);
    const double midTick = 0.5 * static_cast<double>(slides[0].begins + slides[0].ends);
    CHECK(slides[0].valueAt(midTick) == doctest::Approx(120.0f).epsilon(0.001));
}

TEST_CASE("Amp Box and Mic switch on step in automation notes across FX, strip, and Master racks")
{
    Song song = oneRow();
    song.instruments[0].controls = {
        {"waveform", "saw"}, {"attack", 1.0}, {"sustain", 100.0}, {"release", 10.0}};
    song.patterns[0].at({0, 0}) = Note{.pitch = Pitch{40}};
    const Amp amp{.gain = AmpGain{70}, .model = Amp::Model::britishCrunch};

    for (const std::string rack : {"effect.3.", "group.1.effect.2.", "master.effect.2."}) {
        CAPTURE(rack);
        Song base = song;
        if (rack == "effect.3.") {
            base.effects[2] = amp;
            base.tracks[0].sends[2] = Volume{100};
        } else if (rack == "group.1.effect.2.") {
            base.trackGroups[0].effects[1] = amp;
        } else {
            base.masterEffects[1] = amp;
        }

        // Box switches on step even when Glide is set.
        for (const std::string box : {"small", "open", "wall", "direct"}) {
            CAPTURE(box);
            Song withGlide = base;
            withGlide.patterns[0].automation[{0, 8}] = gliding(rack + "amp.box", box);
            Song withJump = withGlide;
            withJump.patterns[0].automation[{0, 8}].glide = false;
            const std::vector<float> sGlide = played(withGlide, 14 * framesInStep);
            CHECK(isSame(sGlide, played(withJump, 14 * framesInStep)));
            CHECK((sGlide != played(base, 14 * framesInStep)));
        }

        // Mic switches on step even when Glide is set, and arbitrary block sizes match identically.
        for (const std::string mic : {"near_rim", "far_center", "far_rim"}) {
            CAPTURE(mic);
            Song withGlide = base;
            withGlide.patterns[0].automation[{0, 8}] = gliding(rack + "amp.mic", mic);
            Song withJump = withGlide;
            withJump.patterns[0].automation[{0, 8}].glide = false;
            const std::vector<float> sGlide = played(withGlide, 14 * framesInStep);
            CHECK(isSame(sGlide, played(withJump, 14 * framesInStep)));
            CHECK((sGlide != played(base, 14 * framesInStep)));

            Recorder small;
            const auto same = playable(withGlide);
            small.player->play({0, 0});
            while (small.frames() < 14 * framesInStep)
                small.record(*same, std::min(73, 14 * framesInStep - small.frames()));
            CHECK(isSame(small.sound, sGlide));
        }
    }
}

TEST_CASE("Fuzz Octave and Starve glide evenly in automation notes across racks and arbitrary block sizes")
{
    Song song = oneRow();
    song.instruments[0].controls = {
        {"waveform", "saw"}, {"attack", 1.0}, {"sustain", 100.0}, {"release", 10.0}};
    song.patterns[0].at({0, 0}) = Note{.pitch = Pitch{48}};
    const Fuzz fuzzy{.drive = FuzzDrive{75}, .tone = FuzzTone{60}};

    for (const std::string rack : {"effect.3.", "group.1.effect.2.", "master.effect.2."}) {
        CAPTURE(rack);
        Song base = song;
        if (rack == "effect.3.") {
            base.effects[2] = fuzzy;
            base.tracks[0].sends[2] = Volume{100};
        } else if (rack == "group.1.effect.2.") {
            base.trackGroups[0].effects[1] = fuzzy;
        } else {
            base.masterEffects[1] = fuzzy;
        }

        for (const std::string setting : {"octave", "starve"}) {
            CAPTURE(setting);
            Song glidingSong = base;
            glidingSong.patterns[0].automation[{0, 2}].changes[rack + "fuzz." + setting] = 0.0;
            glidingSong.patterns[0].automation[{0, 12}] = gliding(rack + "fuzz." + setting, 100.0);
            Song jumpingSong = glidingSong;
            jumpingSong.patterns[0].automation[{0, 12}].glide = false;
            const std::vector<float> sGlide = played(glidingSong, 15 * framesInStep);
            const std::vector<float> sJump = played(jumpingSong, 15 * framesInStep);
            const auto part = (std::ranges::mismatch(sGlide, sJump).in1 - sGlide.begin()) / 2;
            CHECK(part >= 2 * framesInStep);
            CHECK(part < 12 * framesInStep);
            CHECK((sGlide != played(base, 15 * framesInStep)));

            Recorder small;
            const auto same = playable(glidingSong);
            small.player->play({0, 0});
            while (small.frames() < 15 * framesInStep)
                small.record(*same, std::min(73, 15 * framesInStep - small.frames()));
            CHECK(isSame(small.sound, sGlide));
        }
    }

    // Verify linear (even) midpoint of Octave and Starve slides.
    Song linear = song;
    linear.effects[2] = fuzzy;
    linear.tracks[0].sends[2] = Volume{100};
    linear.patterns[0].automation[{0, 2}].changes = {{"effect.3.fuzz.octave", 20.0}, {"effect.3.fuzz.starve", 10.0}};
    linear.patterns[0].automation[{0, 10}] = {
        .changes = {{"effect.3.fuzz.octave", 80.0}, {"effect.3.fuzz.starve", 90.0}}, .glide = true};
    const std::vector<InstrumentSound> sounds(linear.instruments.begin(), linear.instruments.end());
    const std::vector<Slide> slides = SongAutomation::slidesOf(linear, sounds);
    REQUIRE(slides.size() == 2);
    for (const Slide& slide : slides) {
        const double midTick = 0.5 * static_cast<double>(slide.begins + slide.ends);
        CHECK(slide.valueAt(midTick) == doctest::Approx(50.0f).epsilon(0.001));
    }
}

TEST_CASE("with Glide and shuffle, blocks of any size give the same samples")
{
    Song song = ringingSong();
    song.shuffle = Shuffle{40};
    song.tempo = Tempo{133};
    song.patterns[0].automation[{0, 1}].changes = {{"instrument.1.cutoff", 500.0}, {"own_track.2.volume", 90.0}};
    song.patterns[0].automation[{0, 9}] = gliding("instrument.1.cutoff", 15000.0);
    song.patterns[1].automation[{3, 12}] = gliding("instrument.2.width", 10.0);
    song.patterns[0].automation[{2, 15}] = gliding("own_track.2.volume", 5.0);
    song.masterEffects = {TrackFilter{}, Maximizer{}, NoEffect{}, NoEffect{}};
    song.trackGroups[0].effects = {Maximizer{}, NoEffect{}, TrackFilter{}, NoEffect{}};
    song.trackGroups[1].effects = {TubeDrive{}, NoEffect{}, NoEffect{}, NoEffect{}};
    song.patterns[1].automation[{1, 14}] = gliding("master.effect.1.filter.cutoff", 900.0);
    song.patterns[1].automation[{2, 13}] = gliding("master.effect.2.maximizer.loudness", 20.0);
    song.patterns[1].automation[{0, 11}] = gliding("group.1.effect.3.filter.cutoff", 700.0);
    song.patterns[1].automation[{0, 10}] = gliding("own_group.effect.1.tube_drive.drive", 80.0);
    constexpr int frames = 100'000;
    const std::vector<float> whole = played(song, frames);
    CHECK((whole != played(withoutAutomation(song), frames)));
    for (const int block : {5, 64, 100, 4096}) {
        CAPTURE(block);
        Recorder recorder;
        const auto same = playable(song);
        recorder.player->play({0, 0});
        while (recorder.frames() < frames)
            recorder.record(*same, std::min(block, frames - recorder.frames()));
        CHECK(isSame(recorder.sound, whole));
    }
}
