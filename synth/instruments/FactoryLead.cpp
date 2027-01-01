#include "synth/instruments/Factory.h"

#include <utility>

namespace iconsequence::factory {

namespace {

Preset leadSound(std::string name, std::string_view purpose, ControlValues main, ControlValues layer = {})
{
    Instrument sound{.name = std::move(name), .controls = std::move(main)};
    if (!layer.empty()) {
        layer.emplace("oscillator", "on");
        sound.otherOscillators.front() = std::move(layer);
    }
    return {purpose, std::move(sound)};
}

} // namespace

std::vector<Preset> lead()
{
    return {
        leadSound("Copper Saw", "Bright attack with a warm held tone",
            {{"waveform", "saw"}, {"cutoff", 2700.0}, {"resonance", 22.0}, {"sweep_to_cutoff", 1.6},
                {"sweep_time", 165.0}, {"attack", 4.0}, {"sustain", 78.0}, {"release", 105.0}}),
        leadSound("Hollow Reed", "A mellow square wave with gentle vibrato",
            {{"waveform", "pulse"}, {"cutoff", 1750.0}, {"attack", 24.0}, {"release", 95.0},
                {"lfo_hz", 5.3}, {"lfo_amount", 11.0}, {"volume", 0.68}}),
        leadSound("Glass Pin", "A bright high ping over a clear held note",
            {{"waveform", "sine"}, {"decay", 185.0}, {"sustain", 58.0}, {"release", 140.0}},
            {{"waveform", "chime"}, {"tune", 19.0}, {"volume", 0.72}, {"decay", 145.0}, {"sustain", 27.0}}),
        leadSound("Arcade Pulse", "A crisp pulse with a quick pitch scoop",
            {{"waveform", "pulse"}, {"width", 25.0}, {"sweep_to_pitch", -2.0}, {"sweep_time", 34.0},
                {"decay", 85.0}, {"sustain", 72.0}, {"release", 28.0}, {"volume", 0.82}}),
        leadSound("Velvet Fifth", "A soft fifth above a rounded triangle",
            {{"waveform", "triangle"}, {"attack", 13.0}, {"release", 210.0}, {"sound_volume", 0.75}},
            {{"waveform", "sine"}, {"tune", 7.0}, {"volume", 0.52}, {"attack", 44.0}, {"release", 260.0}}),
        leadSound("Neon Brass", "A pair of saws that brighten together",
            {{"waveform", "saw"}, {"attack", 22.0}, {"cutoff", 4600.0}, {"sweep_to_cutoff", -3.0},
                {"sweep_time", 150.0}, {"release", 80.0}, {"volume", 0.76}},
            {{"waveform", "saw"}, {"fine_tune", -9.0}, {"attack", 45.0}, {"cutoff", 2400.0},
                {"release", 115.0}, {"volume", 0.6}}),
        leadSound("Rain Drop", "A falling pitch with a short round tail",
            {{"waveform", "bump"}, {"sweep_to_pitch", 12.0}, {"sweep_time", 48.0}, {"decay", 380.0},
                {"sustain", 26.0}, {"release", 240.0}}),
        leadSound("Thin Wire", "A narrow pulse that cuts through chords",
            {{"waveform", "pulse"}, {"width", 6.25}, {"filter_type", "high"}, {"cutoff", 550.0},
                {"attack", 6.0}, {"release", 65.0}, {"lfo_amount", 8.0}}),
        leadSound("Twin Peaks", "Two singing waves beating against each other",
            {{"waveform", "voice"}, {"fine_tune", -6.0}, {"attack", 8.0}, {"release", 160.0}, {"volume", 0.7}},
            {{"waveform", "voice"}, {"fine_tune", 6.0}, {"attack", 8.0}, {"release", 160.0}, {"volume", 0.7}}),
        leadSound("Paper Flute", "A soft breath at the start of each note",
            {{"waveform", "triangle"}, {"attack", 38.0}, {"release", 130.0}, {"lfo_hz", 4.8}, {"lfo_amount", 9.0}},
            {{"waveform", "hiss"}, {"filter_type", "band"}, {"cutoff", 3300.0}, {"volume", 0.18},
                {"attack", 8.0}, {"decay", 95.0}, {"sustain", 0.0}}),
        leadSound("Chrome Bell", "A metallic strike with a ringing tail",
            {{"waveform", "chime"}, {"decay", 880.0}, {"sustain", 22.0}, {"release", 640.0}},
            {{"waveform", "metal"}, {"volume", 0.3}, {"decay", 150.0}, {"sustain", 0.0}}),
        leadSound("Nasal Buzz", "A thin buzzing tone with a resonant bite",
            {{"waveform", "tear"}, {"filter_type", "band"}, {"cutoff", 1450.0}, {"resonance", 38.0},
                {"sweep_to_cutoff", 0.8}, {"sweep_time", 210.0}, {"release", 75.0}}),
        leadSound("Soft Beacon", "A rounded organ with a slow tremolo",
            {{"waveform", "organ"}, {"cutoff", 2100.0}, {"attack", 36.0}, {"release", 290.0},
                {"lfo_target", "volume"}, {"lfo_hz", 3.4}, {"lfo_amount", 45.0}}),
        leadSound("Electric Bow", "A rising bowed tone with vibrato",
            {{"waveform", "saw"}, {"attack", 95.0}, {"cutoff", 3200.0}, {"sweep_to_pitch", -0.7},
                {"sweep_time", 105.0}, {"lfo_hz", 5.7}, {"lfo_amount", 18.0}, {"release", 185.0}}),
        leadSound("Stair Crunch", "A stepped saw with a grainy attack",
            {{"waveform", "stair_saw"}, {"decay", 130.0}, {"sustain", 68.0}, {"release", 45.0}},
            {{"waveform", "crunch"}, {"volume", 0.36}, {"decay", 85.0}, {"sustain", 0.0}}),
        leadSound("Amber Pluck", "A bright snap that settles into a low hum",
            {{"waveform", "pulse"}, {"width", 38.0}, {"cutoff", 780.0}, {"resonance", 26.0},
                {"sweep_to_cutoff", 3.6}, {"sweep_time", 135.0}, {"decay", 420.0}, {"sustain", 34.0},
                {"release", 165.0}}),
        leadSound("Ghost Whistle", "A high whistle that lingers between notes",
            {{"waveform", "sine"}, {"tune", 12.0}, {"attack", 65.0}, {"sweep_to_pitch", 0.5},
                {"sweep_time", 195.0}, {"lfo_hz", 4.3}, {"lfo_amount", 13.0}, {"release", 480.0}}),
        leadSound("Split Octave", "A bright upper octave over a stepped triangle",
            {{"waveform", "stair_triangle"}, {"attack", 6.0}, {"release", 125.0}},
            {{"waveform", "pulse"}, {"width", 18.0}, {"tune", 12.0}, {"volume", 0.43},
                {"cutoff", 5200.0}, {"decay", 190.0}, {"sustain", 45.0}}),
        leadSound("Radar Sweep", "A resonant filter that opens and closes",
            {{"waveform", "pulse"}, {"width", 31.0}, {"cutoff", 1550.0}, {"resonance", 48.0},
                {"lfo_target", "cutoff"}, {"lfo_hz", 2.1}, {"lfo_amount", 42.0}, {"release", 100.0}}),
        leadSound("Burning Saw", "A bright saw with a rough upper edge",
            {{"waveform", "saw"}, {"sub_level", 22.0}, {"release", 65.0}, {"volume", 0.85}},
            {{"waveform", "tear"}, {"fine_tune", 13.0}, {"volume", 0.5}, {"release", 80.0}}),
    };
}

} // namespace iconsequence::factory
