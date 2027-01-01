#include "synth/instruments/Factory.h"

#include <string>
#include <utility>

namespace iconsequence::factory {

namespace {

Preset low(std::string name, ControlValues controls)
{
    controls.emplace("tune", -12.0);
    return {"Bass", {.name = std::move(name), .controls = std::move(controls)}};
}

} // namespace

std::vector<Preset> bass()
{
    return {
        low("Velvet Bass",
            {{"waveform", "triangle"}, {"sub_level", 24.0}, {"cutoff", 680.0}, {"attack", 6.0},
                {"decay", 360.0}, {"sustain", 78.0}, {"release", 90.0}}),
        low("Pure Sub",
            {{"waveform", "sine"}, {"attack", 12.0}, {"release", 140.0}}),
        low("Hollow Square",
            {{"waveform", "pulse"}, {"cutoff", 1400.0}, {"decay", 180.0}, {"sustain", 68.0}, {"volume", 0.72}}),
        low("Muted Thumb",
            {{"waveform", "bump"}, {"cutoff", 260.0}, {"sweep_to_cutoff", 2.0}, {"sweep_time", 45.0},
                {"decay", 190.0}, {"sustain", 0.0}, {"release", 80.0}}),
        low("Rubber Pluck",
            {{"waveform", "pulse"}, {"width", 32.0}, {"cutoff", 230.0}, {"resonance", 48.0},
                {"sweep_to_cutoff", 3.0}, {"sweep_to_pitch", -3.0}, {"sweep_time", 115.0},
                {"decay", 390.0}, {"sustain", 12.0}, {"release", 110.0}}),
        low("Glass String",
            {{"waveform", "chime"}, {"sub_level", 18.0}, {"cutoff", 320.0}, {"sweep_to_cutoff", 4.0},
                {"sweep_time", 420.0}, {"decay", 880.0}, {"sustain", 22.0}, {"release", 230.0}}),
        low("Picked Saw",
            {{"waveform", "saw"}, {"cutoff", 480.0}, {"sweep_to_cutoff", 4.5}, {"sweep_time", 65.0},
                {"decay", 530.0}, {"sustain", 38.0}}),
        low("Pinched Pulse",
            {{"waveform", "pulse"}, {"width", 12.5}, {"sub_level", 38.0}, {"cutoff", 3200.0},
                {"decay", 130.0}, {"sustain", 55.0}, {"release", 25.0}}),
        low("Brass Steps",
            {{"waveform", "stair_saw"}, {"cutoff", 1900.0}, {"sweep_to_cutoff", -2.5}, {"sweep_time", 95.0},
                {"attack", 36.0}, {"decay", 280.0}, {"sustain", 74.0}, {"release", 130.0}}),
        low("Reed Growl",
            {{"waveform", "pulse"}, {"width", 22.0}, {"cutoff", 740.0}, {"resonance", 52.0},
                {"lfo_target", "cutoff"}, {"lfo_hz", 14.0}, {"lfo_amount", 19.0}, {"attack", 16.0}}),
        low("Organ Pedal",
            {{"waveform", "organ"}, {"sub_level", 30.0}, {"attack", 8.0}, {"release", 175.0}}),
        low("Choir Bloom",
            {{"waveform", "voice"}, {"sub_level", 38.0}, {"cutoff", 2100.0}, {"sweep_to_cutoff", -3.5},
                {"sweep_time", 600.0}, {"attack", 90.0}, {"release", 340.0}}),
        low("Ripped Cone",
            {{"waveform", "tear"}, {"sub_level", 52.0}, {"cutoff", 2650.0}, {"decay", 260.0}, {"sustain", 62.0}}),
        low("Acid Snap",
            {{"waveform", "saw"}, {"cutoff", 175.0}, {"resonance", 72.0}, {"sweep_to_cutoff", 4.5},
                {"sweep_time", 215.0}, {"decay", 320.0}, {"sustain", 32.0}, {"release", 35.0}}),
        low("Rising Wah",
            {{"waveform", "stair_saw"}, {"sub_level", 25.0}, {"cutoff", 1550.0}, {"resonance", 61.0},
                {"sweep_to_cutoff", -4.0}, {"sweep_time", 460.0}, {"release", 115.0}}),
        low("Slow Swell",
            {{"waveform", "stair_triangle"}, {"cutoff", 1200.0}, {"attack", 320.0}, {"release", 420.0}}),
        low("Tremolo Throb",
            {{"waveform", "bump"}, {"sub_level", 28.0}, {"lfo_target", "volume"}, {"lfo_hz", 5.5},
                {"lfo_amount", 77.0}, {"release", 160.0}}),
        low("Rolling Filter",
            {{"waveform", "saw"}, {"cutoff", 510.0}, {"resonance", 48.0}, {"lfo_target", "cutoff"},
                {"lfo_sync", "on"}, {"lfo_steps", "4_steps"}, {"lfo_amount", 64.0}, {"release", 100.0}}),
        low("Detuned Drift",
            {{"waveform", "pulse"}, {"width", 37.0}, {"cutoff", 880.0}, {"attack", 48.0},
                {"lfo_hz", 0.85}, {"lfo_amount", 23.0}, {"release", 240.0}}),
        low("Falling Sub",
            {{"waveform", "sine"}, {"sweep_to_pitch", 12.0}, {"sweep_time", 185.0},
                {"decay", 1250.0}, {"sustain", 0.0}, {"release", 380.0}}),
    };
}

} // namespace iconsequence::factory
