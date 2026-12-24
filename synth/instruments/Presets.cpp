#include "synth/instruments/Presets.h"

#include "synth/instruments/Choices.h"
#include "synth/instruments/Chords.h"
#include "synth/instruments/Waveforms.h"

#include <map>
#include <string>
#include <utility>

namespace iconsequence {

namespace {

using Settings = std::map<std::string, double>;

template <typename Choice>
double pick(Choice choice)
{
    return static_cast<double>(static_cast<int>(choice));
}

// Places in the lists of lfo_steps and roll.
constexpr double twoSteps = 8;
constexpr double fourPerStep = 4;
constexpr double on = 1;

/// Settings that are not listed have their defaults.
Preset tone(std::string name, std::string_view purpose, Settings settings)
{
    return {purpose, {.name = std::move(name), .isDrum = false, .controls = std::move(settings)}};
}

Preset drum(std::string name, Settings settings)
{
    return {"Drum", {.name = std::move(name), .isDrum = true, .controls = std::move(settings)}};
}

Preset pad(std::string name, std::string_view purpose, Chord chord)
{
    return tone(std::move(name), purpose,
        {{"waveform", pick(Waveform::saw)}, {"chord", pick(chord)}, {"cutoff", 2500}, {"sweep_to_cutoff", -2},
            {"sweep_time", 3000}, {"attack", 300}, {"decay", 1000}, {"sustain", 80}, {"release", 1500}});
}

Preset arcade(std::string name, std::string_view purpose, Chord chord)
{
    return tone(std::move(name), purpose,
        {{"chord", pick(chord)}, {"roll", fourPerStep}, {"cutoff", 9000}, {"decay", 800}, {"sustain", 40}});
}

std::vector<Preset> makePresets()
{
    return {
        tone("New Sound", "A plain start", {}),
        tone("Square Lead", "The classic game melody", {{"cutoff", 9000}, {"sustain", 80}, {"release", 60}}),
        tone("Thin Lead", "A second melody that stays out of the way",
            {{"waveform", pick(Waveform::pulse12)}, {"cutoff", 12000}, {"attack", 5}, {"sustain", 80},
                {"release", 120}}),
        tone("Slide Lead", "Shows off glide, with vibrato",
            {{"waveform", pick(Waveform::saw)}, {"cutoff", 2500}, {"resonance", 35}, {"sweep_to_cutoff", 1.5},
                {"sweep_time", 250}, {"sustain", 80}, {"release", 80}, {"lfo_amount", 22}, {"glide_time", 2}}),
        tone("Round Bass", "Soft, steady low notes",
            {{"waveform", pick(Waveform::stairTriangle)}, {"tune", -12}, {"sub_level", 40}, {"cutoff", 4000},
                {"decay", 400}, {"sustain", 70}, {"release", 60}}),
        tone("Buzz Bass", "Low notes with bite",
            {{"waveform", pick(Waveform::saw)}, {"tune", -12}, {"sub_level", 50}, {"cutoff", 300}, {"resonance", 45},
                {"sweep_to_cutoff", 3}, {"sweep_time", 300}, {"decay", 500}, {"sustain", 60}, {"release", 60}}),
        tone("Wobble Bass", "Shows the LFO in time with the song",
            {{"waveform", pick(Waveform::stairSaw)}, {"tune", -12}, {"sub_level", 50}, {"cutoff", 500},
                {"resonance", 40}, {"release", 60}, {"lfo_target", pick(LfoTarget::cutoff)}, {"lfo_sync", on},
                {"lfo_steps", twoSteps}, {"lfo_amount", 50}}),
        tone("Pluck", "Fast patterns",
            {{"waveform", pick(Waveform::pulse25)}, {"cutoff", 900}, {"resonance", 20}, {"sweep_to_cutoff", 3.5},
                {"sweep_time", 250}, {"decay", 600}, {"sustain", 0}, {"release", 300}}),
        tone("Toy Bell", "High sparkle",
            {{"waveform", pick(Waveform::chime)}, {"tune", 12}, {"decay", 1500}, {"sustain", 0}, {"release", 1200}}),
        tone("Small Organ", "Held notes",
            {{"waveform", pick(Waveform::organ)}, {"sub_level", 20}, {"attack", 5}, {"release", 60}}),
        tone("Slow Choir", "Slow background",
            {{"waveform", pick(Waveform::voice)}, {"cutoff", 5000}, {"attack", 400}, {"decay", 800}, {"sustain", 80},
                {"release", 900}, {"lfo_hz", 4}, {"lfo_amount", 22}}),
        pad("Major Pad", "A full major chord that slowly opens", Chord::major),
        pad("Minor Pad", "The same in minor", Chord::minor),
        arcade("Arcade Major", "A rolled chord, like old games", Chord::major),
        arcade("Arcade Minor", "The same in minor", Chord::minor),
        tone("Laser", "An effect",
            {{"waveform", pick(Waveform::pulse25)}, {"sweep_to_pitch", 36}, {"sweep_time", 500}, {"decay", 600},
                {"sustain", 0}, {"release", 200}}),
        drum("Kick",
            {{"waveform", pick(Waveform::triangle)}, {"tune", -29}, {"sweep_to_pitch", 30}, {"sweep_time", 60},
                {"decay", 450}, {"sustain", 0}, {"release", 450}, {"volume", 1.78}}),
        drum("Snare",
            {{"waveform", pick(Waveform::hiss)}, {"tune", 6}, {"sub_level", 60},
                {"filter_type", pick(FilterType::high)}, {"cutoff", 200}, {"sweep_to_pitch", 12}, {"sweep_time", 40},
                {"decay", 250}, {"sustain", 0}, {"release", 250}, {"volume", 1.58}}),
        drum("Hat",
            {{"waveform", pick(Waveform::hiss)}, {"filter_type", pick(FilterType::high)}, {"cutoff", 8000},
                {"resonance", 15}, {"decay", 80}, {"sustain", 0}, {"release", 80}}),
        drum("Clap",
            {{"waveform", pick(Waveform::clap)}, {"filter_type", pick(FilterType::band)}, {"cutoff", 2000},
                {"decay", 400}, {"sustain", 0}, {"release", 400}, {"volume", 2}}),
        drum("Cymbal",
            {{"waveform", pick(Waveform::hiss)}, {"filter_type", pick(FilterType::high)}, {"cutoff", 5000},
                {"resonance", 10}, {"sweep_to_cutoff", 1}, {"sweep_time", 400}, {"decay", 2500}, {"sustain", 0},
                {"release", 1500}}),
    };
}

} // namespace

const std::vector<Preset>& builtInPresets()
{
    static const std::vector<Preset> presets = makePresets();
    return presets;
}

} // namespace iconsequence
