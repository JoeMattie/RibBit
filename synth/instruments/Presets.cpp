#include "synth/instruments/Presets.h"

#include "synth/instruments/OldChords.h"

#include <map>
#include <string>
#include <utility>

namespace iconsequence {

namespace {

using Settings = std::map<std::string, ControlValue>;

/// Settings that are not listed have their defaults.
Preset tone(std::string name, std::string_view purpose, Settings settings)
{
    return {purpose, {.name = std::move(name), .isDrum = false, .controls = std::move(settings)}};
}

Preset drum(std::string name, Settings settings)
{
    return {"Drum", {.name = std::move(name), .isDrum = true, .controls = std::move(settings)}};
}

Preset pad(std::string name, std::string_view purpose, std::string chord)
{
    Preset preset = tone(std::move(name), purpose,
        {{"waveform", "saw"}, {"chord", std::move(chord)}, {"cutoff", 2500.0}, {"sweep_to_cutoff", -2.0},
            {"sweep_time", 3000.0}, {"attack", 300.0}, {"decay", 1000.0}, {"sustain", 80.0}, {"release", 1500.0}});
    preset.sound = withOscillatorsForChord(std::move(preset.sound));
    return preset;
}

Preset arcade(std::string name, std::string_view purpose, double third)
{
    return tone(std::move(name), purpose,
        {{"arpeggio", "on"}, {"arpeggio_2", third}, {"arpeggio_3", 7.0}, {"arpeggio_speed", "4_per_step"},
            {"cutoff", 9000.0}, {"decay", 800.0}, {"sustain", 40.0}});
}

std::vector<Preset> makePresets()
{
    return {
        tone("New Sound", "A plain start", {}),
        tone("Square Lead", "The classic game melody", {{"cutoff", 9000.0}, {"sustain", 80.0}, {"release", 60.0}}),
        tone("Thin Lead", "A second melody that stays out of the way",
            {{"waveform", "pulse"}, {"width", 12.5}, {"cutoff", 12000.0}, {"attack", 5.0}, {"sustain", 80.0},
                {"release", 120.0}}),
        tone("Slide Lead", "Shows off glide, with vibrato",
            {{"waveform", "saw"}, {"cutoff", 2500.0}, {"resonance", 35.0}, {"sweep_to_cutoff", 1.5},
                {"sweep_time", 250.0}, {"sustain", 80.0}, {"release", 80.0}, {"lfo_amount", 22.0}, {"glide_time", 2.0}}),
        tone("Round Bass", "Soft, steady low notes",
            {{"waveform", "stair_triangle"}, {"tune", -12.0}, {"sub_level", 40.0}, {"cutoff", 4000.0},
                {"decay", 400.0}, {"sustain", 70.0}, {"release", 60.0}}),
        tone("Buzz Bass", "Low notes with bite",
            {{"waveform", "saw"}, {"tune", -12.0}, {"sub_level", 50.0}, {"cutoff", 300.0}, {"resonance", 45.0},
                {"sweep_to_cutoff", 3.0}, {"sweep_time", 300.0}, {"decay", 500.0}, {"sustain", 60.0}, {"release", 60.0}}),
        tone("Wobble Bass", "Shows the LFO in time with the song",
            {{"waveform", "stair_saw"}, {"tune", -12.0}, {"sub_level", 50.0}, {"cutoff", 500.0},
                {"resonance", 40.0}, {"release", 60.0}, {"lfo_target", "cutoff"}, {"lfo_sync", "on"},
                {"lfo_steps", "2_steps"}, {"lfo_amount", 50.0}}),
        tone("Pluck", "Fast patterns",
            {{"waveform", "pulse"}, {"width", 25.0}, {"cutoff", 900.0}, {"resonance", 20.0}, {"sweep_to_cutoff", 3.5},
                {"sweep_time", 250.0}, {"decay", 600.0}, {"sustain", 0.0}, {"release", 300.0}}),
        tone("Toy Bell", "High sparkle",
            {{"waveform", "chime"}, {"tune", 12.0}, {"decay", 1500.0}, {"sustain", 0.0}, {"release", 1200.0}}),
        tone("Small Organ", "Held notes",
            {{"waveform", "organ"}, {"sub_level", 20.0}, {"attack", 5.0}, {"release", 60.0}}),
        tone("Slow Choir", "Slow background",
            {{"waveform", "voice"}, {"cutoff", 5000.0}, {"attack", 400.0}, {"decay", 800.0}, {"sustain", 80.0},
                {"release", 900.0}, {"lfo_hz", 4.0}, {"lfo_amount", 22.0}}),
        pad("Major Pad", "A full major chord that slowly opens", "major"),
        pad("Minor Pad", "The same in minor", "minor"),
        arcade("Arcade Major", "A chord, one note after the other, like old games", 4),
        arcade("Arcade Minor", "The same in minor", 3),
        tone("Laser", "An effect",
            {{"waveform", "pulse"}, {"width", 25.0}, {"sweep_to_pitch", 36.0}, {"sweep_time", 500.0}, {"decay", 600.0},
                {"sustain", 0.0}, {"release", 200.0}}),
        drum("Kick",
            {{"waveform", "triangle"}, {"tune", -29.0}, {"sweep_to_pitch", 30.0}, {"sweep_time", 60.0},
                {"decay", 450.0}, {"sustain", 0.0}, {"release", 450.0}, {"volume", 1.78}}),
        drum("Snare",
            {{"waveform", "hiss"}, {"tune", 6.0}, {"sub_level", 45.0},
                {"filter_type", "high"}, {"cutoff", 200.0}, {"sweep_to_pitch", 12.0}, {"sweep_time", 40.0},
                {"decay", 250.0}, {"sustain", 0.0}, {"release", 250.0}, {"volume", 1.72}}),
        drum("Hat",
            {{"waveform", "hiss"}, {"filter_type", "high"}, {"cutoff", 8000.0},
                {"resonance", 15.0}, {"decay", 80.0}, {"sustain", 0.0}, {"release", 80.0}}),
        drum("Clap",
            {{"waveform", "clap"}, {"cutoff", 5000.0}, {"resonance", 20.0}, {"sweep_to_cutoff", 2.0},
                {"sweep_time", 200.0}, {"decay", 600.0}, {"sustain", 0.0}, {"release", 600.0}, {"volume", 2.0}}),
        drum("Cymbal",
            {{"waveform", "hiss"}, {"filter_type", "high"}, {"cutoff", 5000.0},
                {"resonance", 10.0}, {"sweep_to_cutoff", 1.0}, {"sweep_time", 400.0}, {"decay", 2500.0}, {"sustain", 0.0},
                {"release", 1500.0}}),
    };
}

} // namespace

const std::vector<Preset>& builtInPresets()
{
    static const std::vector<Preset> presets = makePresets();
    return presets;
}

} // namespace iconsequence
