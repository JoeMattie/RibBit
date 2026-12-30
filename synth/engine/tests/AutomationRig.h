#pragma once

#include "synth/engine/SongPlayer.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace iconsequence::test {

inline constexpr double sampleRate = 48000;
inline constexpr int framesInStep = 6000; // At 120 beats per minute.

/// So long before the step of an automation note, the effects set out for what it changes: 22 ms. What lets sound into
/// a delay or a reverb sets out 5 ms before, like the faders.
inline constexpr int framesAhead = 1056;
inline constexpr int shortlyAhead = 240;

using Settings = std::map<std::string, ControlValue>;

/// Faders, sends and effects. All other settings belong to a sound, and change on the step.
inline bool isOfMixer(const std::string& control)
{
    return control.find("instrument.") == std::string::npos;
}

/// A volume, MUTE or SOLO.
inline bool isFader(const std::string& control)
{
    const auto has = [&control](const char* part) { return control.find(part) != std::string::npos; };
    return isOfMixer(control) && !has("effect.") && !has("send_");
}

/// When a person has to change this control to sound like automation, counted back from the step. For a fader, and for
/// a send to a delay or a reverb, a person takes longer.
inline int framesBeforeStep(const std::string& control)
{
    if (!isOfMixer(control))
        return 0;
    if (control.ends_with("vinyl.stop") || control.find(".stutter.") != std::string::npos)
        return 0;
    for (const char* wayIn : {"delay.on", "reverb.on", "reverb.freeze"})
        if (control.ends_with(wayIn))
            return shortlyAhead;
    return framesAhead;
}

inline Settings fadersIn(Settings settings)
{
    std::erase_if(settings, [](const auto& setting) { return !isFader(setting.first); });
    return settings;
}

/// What a person has set in the last moment before a step, to sound like automation.
inline Settings justBefore(const Settings& before, const Settings& onStep)
{
    Settings settings;
    for (const Settings* from : {&before, &onStep})
        for (const auto& [name, value] : *from)
            if (isOfMixer(name) == (from == &onStep))
                settings[name] = value;
    return settings;
}

inline std::shared_ptr<const PlayableSong> playable(const Song& song)
{
    REQUIRE(findProblem(song) == std::nullopt);
    return std::make_shared<const PlayableSong>(std::make_shared<const Song>(song));
}

inline Song withoutAutomation(Song song)
{
    for (Pattern& pattern : song.patterns)
        pattern.automation.clear();
    return song;
}

/// The song as a person makes it who sets these controls by hand. It is written without anything from the engine.
inline Song setByHand(Song song, const Settings& settings)
{
    for (const auto& [whole, value] : settings) {
        const std::size_t ofPlaceBegins = whole.find("effect."); // After "master." or "group.2.", or at once.
        const std::string rack = ofPlaceBegins == std::string::npos ? "" : whole.substr(0, ofPlaceBegins);
        const std::string name = whole.substr(rack.size());
        const std::size_t dot = name.find_last_of('.');
        const std::string setting = name.substr(dot + 1);
        const std::string owner = name.substr(0, dot);
        if (owner == "master") {
            song.masterVolume = Volume(static_cast<int>(std::get<double>(value)));
            continue;
        }
        const auto number = static_cast<std::size_t>(std::stoi(owner.substr(owner.find('.') + 1))) - 1;
        const auto setOnStrip = [&](auto& strip) { // A track, or four of them together.
            if (setting == "volume")
                strip.volume = Volume(static_cast<int>(std::get<double>(value)));
            else
                (setting == "mute" ? strip.mute : strip.solo) = value == ControlValue("on");
        };
        if (owner.starts_with("effect.")) {
            const std::string ofPlace = owner.substr(owner.find('.', owner.find('.') + 1) + 1) + "." + setting;
            const std::size_t kindEnd = ofPlace.find('.');
            const auto found = findEffectControl(ofPlace.substr(0, kindEnd), ofPlace.substr(kindEnd + 1));
            const EffectControl& control = effectControls()[found.value()];
            Effect& effect = rack.empty() ? song.effects.at(number)
                : rack == "master."       ? song.masterEffects.at(number)
                                          : song.trackGroups.at(std::stoul(rack.substr(6)) - 1).effects.at(number);
            control.write(effect, control.from(value).value());
            continue;
        }
        if (owner.starts_with("instrument")) {
            Instrument& instrument = song.instruments.at(number);
            const std::string between = ".oscillator.";
            const std::size_t other = owner.find(between);
            if (other == std::string::npos)
                instrument.controls[setting] = value;
            else if (auto& own = instrument.otherOscillators.at(std::stoul(owner.substr(other + between.size())) - 2);
                     !own.empty())
                own[setting] = value;
        }
        else if (setting.starts_with("send_"))
            song.tracks.at(number).sends.at(std::stoul(setting.substr(5)) - 1) =
                Volume(static_cast<int>(std::get<double>(value)));
        else if (owner.starts_with("group"))
            setOnStrip(song.trackGroups.at(number));
        else
            setOnStrip(song.tracks.at(number));
    }
    return song;
}

/// Plays and keeps the left side and the right side, one after the other for each sample. Nothing may allocate.
class Recorder {
public:
    explicit Recorder(PlayOptions options = {}, Limiting limiting = Limiting::byMixer)
        : player(std::make_unique<SongPlayer>(sampleRate, options, limiting))
    {
        times.prepare(sampleRate);
    }

    void record(const PlayableSong& song, int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames));
        std::vector<float> right(left.size());
        player->makeRoomFor(song.song()); // As the thread does that sends the song.
        const std::size_t before = allocationsOnThisThread();
        const std::size_t freedBefore = releasesOnThisThread();
        levels = player->render(song, {left, right}, &times);
        CHECK(allocationsOnThisThread() == before);
        CHECK(releasesOnThisThread() == freedBefore);
        for (std::size_t frame = 0; frame < left.size(); ++frame) {
            sound.push_back(left[frame]);
            sound.push_back(right[frame]);
        }
    }

    int frames() const { return static_cast<int>(sound.size() / 2); }

    std::unique_ptr<SongPlayer> player;
    StepTimes times;
    Levels levels; ///< The loudest of what was recorded last.
    std::vector<float> sound;
};

inline bool isSame(const std::vector<float>& one, const std::vector<float>& other)
{
    const auto [first, second] = std::ranges::mismatch(one, other);
    if (first != one.end() || second != other.end())
        MESSAGE("they part at frame " << (first - one.begin()) / 2 << " of " << one.size() / 2);
    return first == one.end() && second == other.end();
}

/// Automation takes 5 ms for a fader, and a hand 20 ms. Both are there on the step, so this leaves out the last moment
/// before each of these. All sound comes out `late` frames late.
inline bool isSameButBefore(std::vector<float> one, std::vector<float> other, const std::vector<int>& steps, int late)
{
    for (const int step : steps)
        for (int sample = 2 * (step + late - framesAhead); sample < 2 * (step + late); ++sample)
            if (const auto index = static_cast<std::size_t>(sample); index < std::min(one.size(), other.size()))
                one[index] = other[index] = 0;
    return isSame(one, other);
}

inline bool isSilence(const std::vector<float>& sound)
{
    return std::ranges::all_of(sound, [](float sample) { return sample == 0.0f; });
}

inline std::vector<float> played(const Song& song, int frames, const PlayPosition& from = {0, 0},
                                 PlayOptions options = {}, PlayDirection direction = PlayDirection::forwards)
{
    Recorder recorder(options);
    recorder.player->add(SetDirection{direction});
    recorder.player->play(from);
    recorder.record(*playable(song), frames);
    return recorder.sound;
}

/// Notes on tracks 1, 2 and 6 that ring over step 17, with instruments 1 to 3.
inline Song ringingSong()
{
    Song song = songWithFourPatterns();
    song.instruments.resize(3, song.instruments.front());
    for (Instrument& instrument : song.instruments) {
        instrument.sound = Identity();
        instrument.controls = {{"waveform", "saw"}, {"cutoff", 3000.0}, {"resonance", 30.0}, {"lfo_amount", 40.0},
                               {"lfo_target", "cutoff"}, {"release", 200.0}, {"width", 30.0}, {"sub_level", 20.0}};
    }
    int instrument = 1;
    for (const auto& [row, track] : {std::pair(0, 0), {0, 1}, {1, 1}}) {
        Pattern& pattern = song.patterns[static_cast<std::size_t>(row)];
        for (const int step : {0, 12, 16, 20, 24})
            pattern.at({track, step}) =
                Note{.pitch = Pitch{45 + 7 * instrument + step % 5}, .instrument = InstrumentNumber{instrument}};
        ++instrument;
    }
    return song;
}

/// All of these at once would hide a mistake, so each one is a song of its own. Gives back how many can be heard.
inline int heardWhenChanged(const Song& song, const std::vector<std::pair<std::string, ControlValue>>& all)
{
    constexpr int until = 16 * framesInStep;
    constexpr int after = 10 * framesInStep;
    const auto unchanged = playable(song);
    const std::vector<float> asBefore = played(song, until + after);
    int heard = 0;
    for (const auto& [name, value] : all) {
        CAPTURE(name);
        Song automated = song;
        automated.patterns[0].automation[{3, 16}].changes = {{name, value}};

        const int moved = until - framesBeforeStep(name);
        Recorder byHand;
        byHand.player->play({0, 0});
        byHand.record(*unchanged, moved);
        byHand.record(*playable(setByHand(song, {{name, value}})), until + after - moved);
        const std::vector<float> sound = played(automated, until + after);
        const std::vector<int> stepsOfFaders(isFader(name) ? 1 : 0, until);
        CHECK(isSameButBefore(sound, byHand.sound, stepsOfFaders, byHand.player->delayFrames()));
        heard += sound == asBefore ? 0 : 1;
    }
    MESSAGE(heard << " of " << all.size() << " are heard");
    return heard;
}

/// Its second sound has the oscillators 1, 2 and 4.
inline Song songWithOscillators()
{
    Song song = ringingSong();
    Instrument& instrument = song.instruments[1];
    ControlValues other = instrument.controls;
    other["tune"] = 7.0;
    other["pan"] = -40.0;
    instrument.otherOscillators[0] = other;
    other["waveform"] = std::string("pulse");
    other["decay"] = 90.0;
    instrument.otherOscillators[2] = other;
    return song;
}

} // namespace iconsequence::test
