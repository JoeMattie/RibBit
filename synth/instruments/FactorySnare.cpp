#include "synth/instruments/Factory.h"

#include <string>
#include <utility>

namespace iconsequence::factory {
namespace {

ControlValues layer(std::string wave, double gain, double decay, ControlValues settings)
{
    settings.insert({{"waveform", std::move(wave)}, {"volume", gain}, {"decay", decay},
        {"sustain", 0.0}, {"release", decay}});
    return settings;
}

Preset hit(std::string name, ControlValues wires, ControlValues skin, ControlValues rim = {})
{
    return {"Snare", {.name = std::move(name), .isDrum = true, .controls = std::move(wires),
        .otherOscillators = {std::move(skin), std::move(rim)}}};
}

} // namespace

std::vector<Preset> snare()
{
    return {
        hit("Copper Crack",
            layer("hiss", 1.2, 235, {{"filter_type", "high"}, {"cutoff", 1350.0}}),
            layer("sine", 0.92, 155, {{"tune", -5.0}, {"sweep_to_pitch", 15.0}, {"sweep_time", 22.0}}),
            layer("triangle", 0.42, 48, {{"tune", 4.0}, {"sweep_to_pitch", 21.0}, {"sweep_time", 11.0}})),
        hit("Maple Thump",
            layer("hiss", 1.5, 180, {{"cutoff", 3700.0}, {"sweep_to_cutoff", 1.6}, {"sweep_time", 32.0}}),
            layer("triangle", 1.12, 210, {{"tune", -8.0}, {"sweep_to_pitch", 11.0}, {"sweep_time", 38.0}})),
        hit("Steel Pop",
            layer("hiss", 1.1, 145, {{"filter_type", "high"}, {"cutoff", 2800.0}}),
            layer("sine", 1.0, 125, {{"tune", 1.0}, {"sweep_to_pitch", 19.0}, {"sweep_time", 16.0}}),
            layer("metal", 0.38, 85, {{"tune", 6.0}, {"cutoff", 6500.0}})),
        hit("Brick Wall",
            layer("clap", 1.7, 260, {{"cutoff", 7200.0}}),
            layer("stair_triangle", 1.0, 165, {{"tune", -6.0}, {"sweep_to_pitch", 17.0}, {"sweep_time", 29.0}}),
            layer("pulse", 0.36, 38, {{"tune", 3.0}, {"width", 25.0}, {"cutoff", 3700.0}})),
        hit("Velvet Tap",
            layer("hiss", 1.15, 175, {{"attack", 6.0}, {"cutoff", 2700.0}}),
            layer("sine", 0.68, 130, {{"tune", -4.0}, {"attack", 4.0}, {"sweep_to_pitch", 5.0}, {"sweep_time", 24.0}})),
        hit("Paper Flick",
            layer("hiss", 1.65, 98, {{"filter_type", "band"}, {"cutoff", 4700.0}, {"resonance", 20.0}}),
            layer("triangle", 0.55, 65, {{"tune", 4.0}, {"sweep_to_pitch", 10.0}, {"sweep_time", 12.0}})),
        hit("Brush Sweep",
            layer("hiss", 1.6, 550, {{"attack", 35.0}, {"filter_type", "band"}, {"cutoff", 2200.0},
                {"sweep_to_cutoff", 1.8}, {"sweep_time", 360.0}}),
            layer("sine", 0.33, 155, {{"tune", -7.0}, {"attack", 9.0}})),
        hit("Wire Hiss",
            layer("hiss", 1.3, 415, {{"filter_type", "high"}, {"cutoff", 3900.0}, {"resonance", 12.0}}),
            layer("stair_triangle", 0.52, 95, {{"tune", -1.0}, {"sweep_to_pitch", 9.0}, {"sweep_time", 18.0}})),
        hit("Tight Collar",
            layer("hiss", 1.15, 115, {{"filter_type", "high"}, {"cutoff", 850.0}}),
            layer("sine", 1.05, 93, {{"tune", 3.0}, {"sweep_to_pitch", 7.0}, {"sweep_time", 14.0}})),
        hit("Deep Pocket",
            layer("hiss", 1.35, 325, {{"cutoff", 5200.0}, {"attack", 3.0}}),
            layer("sine", 1.12, 275, {{"tune", -10.0}, {"sweep_to_pitch", 9.0}, {"sweep_time", 43.0}})),
        hit("Tin Roof",
            layer("clap", 1.6, 295, {{"filter_type", "high"}, {"cutoff", 1250.0}}),
            layer("triangle", 0.72, 120, {{"tune", -3.0}, {"sweep_to_pitch", 14.0}, {"sweep_time", 26.0}}),
            layer("metal", 0.32, 315, {{"tune", -5.0}, {"filter_type", "band"}, {"cutoff", 2100.0}})),
        hit("Neon Snap",
            layer("hiss", 1.75, 190, {{"filter_type", "band"}, {"cutoff", 1600.0}, {"resonance", 35.0},
                {"sweep_to_cutoff", 2.5}, {"sweep_time", 105.0}}),
            layer("pulse", 0.59, 105, {{"tune", -2.0}, {"cutoff", 2000.0}, {"sweep_to_pitch", 22.0}, {"sweep_time", 18.0}})),
        hit("Glass Rim",
            layer("hiss", 0.9, 160, {{"filter_type", "high"}, {"cutoff", 4500.0}}),
            layer("sine", 0.84, 110, {{"tune", 2.0}, {"sweep_to_pitch", 12.0}, {"sweep_time", 15.0}}),
            layer("chime", 0.48, 240, {{"tune", 16.0}})),
        hit("Hollow Shell",
            layer("hiss", 1.4, 160, {{"filter_type", "band"}, {"cutoff", 3100.0}}),
            layer("sine", 0.8, 315, {{"tune", -6.0}, {"sweep_to_pitch", 4.0}, {"sweep_time", 25.0}}),
            layer("sine", 0.49, 190, {{"tune", 3.0}})),
        hit("Loose Lugs",
            layer("clap", 1.7, 370, {{"cutoff", 4600.0}}),
            layer("triangle", 0.77, 265, {{"tune", -9.0}, {"sweep_to_pitch", 13.0}, {"sweep_time", 78.0}}),
            layer("sine", 0.44, 205, {{"tune", -7.0}, {"sweep_to_pitch", 5.0}, {"sweep_time", 46.0}})),
        hit("Dust Cloud",
            layer("hiss", 1.8, 490, {{"cutoff", 1500.0}, {"sweep_to_cutoff", 2.0}, {"sweep_time", 185.0}}),
            layer("stair_triangle", 0.61, 170, {{"tune", -5.0}, {"cutoff", 1250.0}})),
        hit("Short Fuse",
            layer("hiss", 1.36, 76, {{"filter_type", "high"}, {"cutoff", 1900.0}}),
            layer("saw", 0.78, 58, {{"tune", -3.0}, {"cutoff", 1700.0}, {"sweep_to_pitch", 24.0}, {"sweep_time", 10.0}})),
        hit("Thunder Drum",
            layer("hiss", 1.25, 530, {{"cutoff", 6800.0}}),
            layer("sine", 0.98, 365, {{"tune", -12.0}, {"sweep_to_pitch", 16.0}, {"sweep_time", 54.0}}),
            layer("triangle", 0.46, 195, {{"tune", -2.0}, {"sweep_to_pitch", 12.0}, {"sweep_time", 35.0}})),
        hit("Arcade Zip",
            layer("hiss", 1.2, 212, {{"filter_type", "high"}, {"cutoff", 2300.0}}),
            layer("stair_triangle", 0.85, 185, {{"tune", -8.0}, {"sweep_to_pitch", 30.0}, {"sweep_time", 99.0}})),
        hit("Frozen Lake",
            layer("hiss", 1.6, 580, {{"filter_type", "band"}, {"cutoff", 6800.0},
                {"sweep_to_cutoff", -1.6}, {"sweep_time", 280.0}}),
            layer("sine", 0.72, 135, {{"tune", -3.0}, {"sweep_to_pitch", 8.0}, {"sweep_time", 21.0}}),
            layer("chime", 0.3, 460, {{"tune", 9.0}, {"attack", 12.0}})),
    };
}

} // namespace iconsequence::factory
