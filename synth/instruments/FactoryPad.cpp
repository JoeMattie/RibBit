#include "synth/instruments/Factory.h"

#include <utility>

namespace iconsequence::factory {

namespace {

ControlValues layer(std::string wave, double volume, double attack, double release, ControlValues settings)
{
    settings.emplace("waveform", std::move(wave));
    settings.emplace("volume", volume);
    settings.emplace("attack", attack);
    settings.emplace("release", release);
    return settings;
}

Preset pairOf(std::string name, std::string_view purpose, ControlValues first, ControlValues second)
{
    second.emplace(oscillatorSwitch, std::string(oscillatorIsOn));
    return {purpose, {.name = std::move(name), .controls = std::move(first), .otherOscillators = {std::move(second)}}};
}

} // namespace

std::vector<Preset> pad()
{
    return {
        pairOf("Velvet Strings", "Detuned saws with a slow stereo swell",
            layer("saw", 0.61, 180, 1150, {{"fine_tune", -5.0}, {"pan", -36.0}, {"cutoff", 1450.0}}),
            layer("saw", 0.54, 430, 1550, {{"fine_tune", 6.0}, {"pan", 36.0}, {"cutoff", 2900.0},
                {"sweep_to_cutoff", -2.0}, {"sweep_time", 1350.0}})),
        pairOf("Glass Choir", "A high chime shines above a voice",
            layer("voice", 0.75, 280, 1600, {{"cutoff", 3200.0}}),
            layer("chime", 0.27, 650, 2100, {{"tune", 12.0}, {"fine_tune", 4.0}})),
        pairOf("Low Lantern", "A warm low octave with a flickering upper tone",
            layer("triangle", 0.81, 130, 920, {{"tune", -12.0}}),
            layer("bump", 0.32, 310, 680, {{"lfo_target", "volume"}, {"lfo_hz", 3.7}, {"lfo_amount", 58.0}})),
        pairOf("Reed Swell", "A narrow pulse opens over a steady drone",
            layer("pulse", 0.53, 350, 780, {{"width", 19.0}, {"cutoff", 3200.0}, {"resonance", 22.0},
                {"sweep_to_cutoff", -3.0}, {"sweep_time", 1250.0}}),
            layer("triangle", 0.51, 90, 1050, {{"fine_tune", -4.0}})),
        pairOf("Silver Fifth", "A bright fifth over a rounded root",
            layer("tear", 0.67, 240, 1350, {{"cutoff", 2400.0}}),
            layer("chime", 0.42, 340, 1820, {{"tune", 7.0}, {"pan", 23.0}})),
        pairOf("Soft Organ", "Mellow pipes with a quiet high register",
            layer("organ", 0.68, 75, 590, {{"cutoff", 1750.0}}),
            layer("sine", 0.28, 145, 720, {{"tune", 19.0}})),
        pairOf("Breathing Brass", "Brassy waves brighten and dim together",
            layer("saw", 0.62, 115, 620, {{"cutoff", 1200.0}, {"lfo_target", "cutoff"},
                {"lfo_hz", 0.47}, {"lfo_amount", 23.0}}),
            layer("pulse", 0.41, 210, 810, {{"width", 32.0}, {"fine_tune", 8.0}, {"cutoff", 980.0},
                {"lfo_target", "cutoff"}, {"lfo_hz", 0.47}, {"lfo_amount", 20.0}})),
        pairOf("Distant Bells", "A soft strike lingers above a rising hum",
            layer("chime", 0.64, 28, 2200, {{"decay", 1100.0}, {"sustain", 29.0}}),
            layer("sine", 0.42, 540, 1750, {{"tune", -12.0}})),
        pairOf("Hollow Flutes", "A pure tone with a thin twelfth",
            layer("sine", 0.72, 165, 850, {{"sub_level", 17.0}}),
            layer("triangle", 0.21, 390, 670, {{"tune", 19.0}, {"fine_tune", 3.0}})),
        pairOf("Trembling Silk", "A fast tremolo against a soft triangle",
            layer("saw", 0.64, 280, 1430, {{"lfo_target", "volume"}, {"lfo_amount", 82.0},
                {"lfo_hz", 6.2}, {"cutoff", 2100.0}}),
            layer("triangle", 0.42, 160, 960, {{"fine_tune", -9.0}})),
        pairOf("Frosted Pulse", "A thin square edge above a smooth pulse",
            layer("pulse", 0.45, 260, 1110, {{"cutoff", 1080.0}}),
            layer("pulse", 0.27, 440, 1600, {{"filter_type", "high"}, {"cutoff", 1950.0},
                {"width", 12.5}, {"fine_tune", 12.0}})),
        pairOf("Wind Pipes", "A breath of noise before the pipes fill out",
            layer("organ", 0.76, 395, 1250, {{"sub_level", 23.0}}),
            layer("hiss", 0.23, 85, 860, {{"filter_type", "band"}, {"cutoff", 2600.0},
                {"decay", 700.0}, {"sustain", 34.0}})),
        pairOf("Tape Choir", "Two voices drift in and out of tune",
            layer("voice", 0.52, 220, 1420, {{"pan", -47.0}, {"lfo_hz", 0.68}, {"lfo_amount", 18.0}}),
            layer("voice", 0.52, 355, 1630, {{"pan", 47.0}, {"lfo_hz", 0.92}, {"lfo_amount", -15.0}})),
        pairOf("Deep Current", "A deep saw rolls under a steady fifth",
            layer("saw", 0.68, 480, 1950, {{"tune", -12.0}, {"cutoff", 550.0}, {"resonance", 30.0},
                {"lfo_target", "cutoff"}, {"lfo_amount", 26.0}, {"lfo_hz", 0.32}}),
            layer("sine", 0.42, 210, 1300, {{"tune", -5.0}})),
        pairOf("Spinning Glass", "Chimes move across a still centre",
            layer("chime", 0.63, 235, 1720, {{"lfo_target", "pan"}, {"lfo_hz", 0.83}, {"lfo_amount", 91.0}}),
            layer("bump", 0.41, 120, 940, {{"fine_tune", 7.0}})),
        pairOf("Bit Veil", "Stepped waves soften as they fade in",
            layer("stair_triangle", 0.66, 110, 890, {{"pan", -27.0}}),
            layer("stair_saw", 0.45, 320, 1230, {{"pan", 27.0}, {"tune", 12.0}, {"cutoff", 980.0},
                {"sweep_to_cutoff", 3.0}, {"sweep_time", 1480.0}})),
        pairOf("Muted Horns", "A short nasal swell over a dark octave",
            layer("saw", 0.59, 150, 560, {{"filter_type", "band"}, {"cutoff", 830.0}, {"resonance", 31.0}}),
            layer("pulse", 0.4, 240, 760, {{"tune", -12.0}, {"width", 38.0}, {"cutoff", 650.0}})),
        pairOf("Cathedral Air", "Low pipes with a long floating voice",
            layer("organ", 0.61, 330, 1830, {{"tune", -12.0}, {"pan", -21.0}}),
            layer("voice", 0.46, 810, 2380, {{"tune", 7.0}, {"pan", 32.0}})),
        pairOf("Copper Halo", "A metallic ring grows around a low hum",
            layer("triangle", 0.72, 200, 1110, {{"sub_level", 35.0}}),
            layer("metal", 0.32, 710, 1900, {{"cutoff", 4700.0}, {"fine_tune", -7.0}})),
        pairOf("Fading Stars", "High bells dissolve into a quiet octave",
            layer("chime", 0.42, 135, 1460, {{"tune", 24.0}, {"decay", 1350.0}, {"sustain", 12.0}}),
            layer("sine", 0.58, 455, 2280, {{"tune", 12.0}, {"lfo_target", "volume"},
                {"lfo_amount", 39.0}, {"lfo_hz", 1.4}})),
    };
}

} // namespace iconsequence::factory
