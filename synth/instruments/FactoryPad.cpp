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

Preset pairOf(std::string name, std::string_view purpose, ControlValues first, ControlValues second,
    ControlValues third = {})
{
    second.emplace(oscillatorSwitch, std::string(oscillatorIsOn));
    if (!third.empty())
        third.emplace(oscillatorSwitch, std::string(oscillatorIsOn));
    return {purpose, {.name = std::move(name), .controls = std::move(first),
        .otherOscillators = {std::move(second), std::move(third)}}};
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

        pairOf("Analog Horizon", "Wide three-oscillator saw bed with warm bloom",
            layer("saw", 0.46, 260, 1450, {{"fine_tune", -8.0}, {"pan", -48.0}, {"cutoff", 1650.0}}),
            layer("saw", 0.46, 320, 1550, {{"fine_tune", 8.0}, {"pan", 48.0}, {"cutoff", 1950.0}}),
            layer("triangle", 0.4, 190, 1200, {{"tune", -12.0}, {"cutoff", 900.0}})),
        pairOf("Lush Major", "A full major triad swelling gently in stereo",
            layer("saw", 0.44, 240, 1350, {{"cutoff", 1750.0}, {"sweep_to_cutoff", -1.6},
                {"sweep_time", 1200.0}}),
            layer("saw", 0.38, 310, 1450, {{"tune", 4.0}, {"pan", -38.0}, {"cutoff", 1600.0}}),
            layer("saw", 0.38, 360, 1550, {{"tune", 7.0}, {"pan", 38.0}, {"cutoff", 1800.0}})),
        pairOf("Velvet Minor", "A moody minor triad with a creamy filter",
            layer("triangle", 0.52, 220, 1300, {{"cutoff", 1450.0}}),
            layer("saw", 0.38, 320, 1500, {{"tune", 3.0}, {"pan", -42.0}, {"cutoff", 1250.0}}),
            layer("saw", 0.38, 380, 1600, {{"tune", 7.0}, {"pan", 42.0}, {"cutoff", 1350.0}})),
        pairOf("Suspended Mist", "Floating suspended chord with gentle stereo drift",
            layer("sine", 0.54, 280, 1650, {{"sub_level", 18.0}}),
            layer("triangle", 0.38, 410, 1800, {{"tune", 2.0}, {"pan", -34.0}, {"lfo_target", "pan"},
                {"lfo_hz", 0.42}, {"lfo_amount", 48.0}}),
            layer("chime", 0.24, 520, 2100, {{"tune", 7.0}, {"pan", 34.0}, {"cutoff", 3600.0}})),
        pairOf("Celestial Choir", "Wide vocal halo crowned by an octave sheen",
            layer("voice", 0.5, 340, 1750, {{"fine_tune", -5.0}, {"pan", -38.0}, {"cutoff", 3400.0}}),
            layer("voice", 0.5, 420, 1850, {{"fine_tune", 5.0}, {"pan", 38.0}, {"cutoff", 3600.0}}),
            layer("sine", 0.28, 560, 2200, {{"tune", 12.0}})),
        pairOf("Midnight Tape", "Warm drifting lo-fi pad with soft air",
            layer("triangle", 0.62, 190, 1150, {{"cutoff", 1250.0}, {"lfo_hz", 0.78}, {"lfo_amount", 14.0}}),
            layer("saw", 0.36, 310, 1300, {{"fine_tune", 7.0}, {"cutoff", 880.0}, {"lfo_hz", 0.62},
                {"lfo_amount", -12.0}}),
            layer("hiss", 0.14, 240, 1100, {{"filter_type", "band"}, {"cutoff", 2200.0},
                {"resonance", 14.0}})),
        pairOf("Ocean Swell", "Deep rolling pad with slow airy wash",
            layer("saw", 0.56, 460, 2000, {{"tune", -12.0}, {"cutoff", 720.0}, {"resonance", 24.0},
                {"lfo_target", "cutoff"}, {"lfo_hz", 0.28}, {"lfo_amount", 30.0}}),
            layer("hiss", 0.22, 520, 1850, {{"filter_type", "band"}, {"cutoff", 1600.0},
                {"resonance", 28.0}, {"lfo_target", "cutoff"}, {"lfo_hz", 0.22}, {"lfo_amount", 36.0}})),
        pairOf("Crystal Shimmer", "Sparkling upper chime over a smooth fifth bed",
            layer("sine", 0.56, 210, 1500, {{"fine_tune", -4.0}}),
            layer("chime", 0.34, 340, 2100, {{"tune", 12.0}, {"pan", -36.0}, {"cutoff", 5600.0}}),
            layer("triangle", 0.3, 440, 1850, {{"tune", 7.0}, {"pan", 36.0}})),
        pairOf("Dark Nebula", "Brooding sci-fi pad with slow resonant motion",
            layer("tear", 0.48, 380, 1800, {{"tune", -12.0}, {"cutoff", 620.0}, {"resonance", 38.0},
                {"lfo_target", "cutoff"}, {"lfo_hz", 0.38}, {"lfo_amount", 32.0}}),
            layer("sine", 0.52, 260, 1550, {{"tune", -12.0}, {"fine_tune", 6.0}})),
        pairOf("Pulse Cloud", "Stereo drifting pulse waves with opposite sweeps",
            layer("pulse", 0.44, 290, 1400, {{"width", 18.0}, {"pan", -44.0}, {"cutoff", 1500.0},
                {"resonance", 22.0}, {"lfo_target", "cutoff"}, {"lfo_hz", 0.52}, {"lfo_amount", 28.0}}),
            layer("pulse", 0.44, 350, 1500, {{"width", 36.0}, {"pan", 44.0}, {"cutoff", 1300.0},
                {"resonance", 22.0}, {"lfo_target", "cutoff"}, {"lfo_hz", 0.52}, {"lfo_amount", -28.0}})),
        pairOf("Golden Fifth", "Warm orchestral fifth backed by soft voices",
            layer("saw", 0.52, 250, 1400, {{"cutoff", 1850.0}, {"pan", -24.0}}),
            layer("voice", 0.42, 420, 1750, {{"tune", 7.0}, {"pan", 28.0}, {"cutoff", 2600.0}}),
            layer("sine", 0.28, 320, 1600, {{"tune", 12.0}})),
        pairOf("Dawn Horizon", "Slow sunrise swell opening from dark to bright",
            layer("saw", 0.5, 620, 2100, {{"cutoff", 2800.0}, {"sweep_to_cutoff", -3.2},
                {"sweep_time", 1600.0}, {"pan", -26.0}}),
            layer("organ", 0.42, 540, 1900, {{"cutoff", 2100.0}, {"sweep_to_cutoff", -2.4},
                {"sweep_time", 1400.0}, {"pan", 26.0}})),
    };
}

} // namespace iconsequence::factory
