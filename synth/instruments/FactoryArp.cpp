#include "synth/instruments/Factory.h"

#include <initializer_list>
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

Preset sequence(std::string name, std::string_view purpose, std::initializer_list<double> pitches,
    std::string speed, ControlValues controls)
{
    controls.emplace("arpeggio", "on");
    int pitch = 2;
    for (double interval : pitches)
        controls.emplace("arpeggio_" + std::to_string(pitch++), interval);
    controls.emplace("arpeggio_speed", std::move(speed));
    return {purpose, {.name = std::move(name), .controls = std::move(controls)}};
}

} // namespace

std::vector<Preset> arp()
{
    return {
        sequence("Stepped Arp", "Bass", {12}, "1_per_step",
            {{"tune", -12.0}, {"waveform", "saw"}, {"cutoff", 940.0}, {"resonance", 28.0},
                {"sweep_to_cutoff", 2.0}, {"sweep_time", 90.0}, {"decay", 240.0}, {"sustain", 42.0},
                {"release", 60.0}, {"volume", 0.78}}),
        sequence("Octave Runner", "Bass", {12}, "1_per_step",
            {{"tune", -12.0}, {"waveform", "triangle"}, {"cutoff", 4100.0}, {"decay", 115.0}, {"sustain", 74.0},
                {"release", 20.0}}),
        sequence("Pixel Arp", "Shimmering major-triad arcade arpeggio", {4, 7}, "3_per_step",
            {{"waveform", "pulse"}, {"width", 25.0}, {"cutoff", 8200.0}, {"decay", 140.0}, {"sustain", 54.0},
                {"release", 45.0}, {"volume", 0.72}}),
        sequence("Minor Arp", "Moody minor-triad sawtooth arpeggio", {3, 7}, "2_per_step",
            {{"waveform", "saw"}, {"cutoff", 2400.0}, {"resonance", 26.0}, {"sweep_to_cutoff", 1.8},
                {"sweep_time", 120.0}, {"decay", 200.0}, {"sustain", 48.0}, {"release", 75.0}, {"volume", 0.76}}),
        sequence("Octave Arp", "Energetic octave-jumping synth arpeggio", {12}, "2_per_step",
            {{"waveform", "pulse"}, {"width", 32.0}, {"cutoff", 4200.0}, {"resonance", 22.0}, {"decay", 160.0},
                {"sustain", 52.0}, {"release", 60.0}, {"volume", 0.74}}),
        sequence("Signal Flag", "A pulse that alternates octaves", {12}, "2_per_step",
            {{"waveform", "pulse"}, {"width", 25.0}, {"cutoff", 4700.0}, {"decay", 100.0}, {"sustain", 80.0},
                {"release", 20.0}}),

        sequence("Chip Major", "A square major chord", {4, 7}, "all_at_once",
            layer("pulse", 0.38, 65, 340, {{"width", 50.0}, {"cutoff", 2300.0}})),
        sequence("Chip Minor", "A mellow triangle minor chord", {3, 7}, "all_at_once",
            layer("triangle", 0.38, 95, 540, {{"cutoff", 3600.0}})),
        sequence("Wide Fifth", "A pulse fifth doubled at the octave", {7, 12}, "all_at_once",
            layer("pulse", 0.38, 48, 310, {{"width", 25.0}, {"cutoff", 2900.0}})),
        sequence("Floating Fourth", "A suspended fourth on soft square waves", {5, 7}, "all_at_once",
            layer("pulse", 0.38, 170, 690, {{"width", 50.0}, {"cutoff", 1200.0}})),
        sequence("Clear Second", "A triangle chord with a suspended second", {2, 7}, "all_at_once",
            layer("triangle", 0.38, 80, 370, {{"cutoff", 6700.0}})),
        sequence("Moon Sixth", "A minor third and a sixth above the root", {3, 9}, "all_at_once",
            layer("pulse", 0.38, 150, 710, {{"width", 25.0}, {"cutoff", 1450.0}})),
        sequence("Sunny Sixth", "A major third and a sixth on narrow pulses", {4, 9}, "all_at_once",
            layer("pulse", 0.38, 74, 430, {{"width", 12.5}, {"cutoff", 3600.0}})),
        sequence("Quiet Seventh", "A triangle fifth with a major seventh", {7, 11}, "all_at_once",
            layer("triangle", 0.38, 210, 830, {{"cutoff", 2900.0}})),
        sequence("Blue Seventh", "A square seventh chord without the fifth", {4, 10}, "all_at_once",
            layer("pulse", 0.38, 57, 270, {{"width", 50.0}, {"cutoff", 1850.0}})),
        sequence("Dusk Seventh", "A soft minor seventh without the fifth", {3, 10}, "all_at_once",
            layer("triangle", 0.38, 135, 620, {{"cutoff", 4200.0}})),
        sequence("Chip Ninth", "A wide pulse chord with a ninth", {7, 14}, "all_at_once",
            layer("pulse", 0.38, 120, 570, {{"width", 37.0}, {"cutoff", 2400.0}})),
        sequence("High Meadow", "A fifth and a high major third", {7, 16}, "all_at_once",
            layer("triangle", 0.38, 115, 480, {{"cutoff", 5100.0}})),
        sequence("Low Clouds", "A low fifth beneath a minor third", {-5, 3}, "all_at_once",
            layer("pulse", 0.38, 180, 780, {{"width", 25.0}, {"cutoff", 1100.0}})),
        sequence("Open Sky", "A high fifth above two octaves of the root", {12, 19}, "all_at_once",
            layer("triangle", 0.38, 230, 890, {{"cutoff", 3900.0}})),
        sequence("Bright Inversion", "A major chord with the third in the bass", {3, 8}, "all_at_once",
            layer("pulse", 0.38, 35, 220, {{"width", 19.0}, {"cutoff", 4100.0}})),
        sequence("Shade Inversion", "A minor chord with the third in the bass", {4, 9}, "all_at_once",
            layer("pulse", 0.38, 88, 495, {{"width", 50.0}, {"cutoff", 1350.0}})),
        sequence("Small Chorus", "A low octave under a pulse fifth", {-12, 7}, "all_at_once",
            layer("pulse", 0.38, 68, 425, {{"width", 32.0}, {"cutoff", 2200.0}})),
        sequence("Glass Steps", "A diminished triangle chord", {3, 6}, "all_at_once",
            layer("triangle", 0.38, 56, 380, {{"cutoff", 6300.0}})),
        sequence("Tilted Tiles", "A bright augmented chord", {4, 8}, "all_at_once",
            layer("pulse", 0.38, 42, 290, {{"width", 25.0}, {"cutoff", 4700.0}})),
        sequence("Round Choir", "A sine chord with a low fourth and a high fifth", {-5, 7}, "all_at_once",
            layer("sine", 0.38, 195, 740, {{"cutoff", 5400.0}})),
        sequence("Major Spin", "A fast square major arpeggio", {4, 7}, "4_per_step",
            layer("pulse", 0.68, 3, 13, {{"width", 50.0}, {"cutoff", 4900.0}})),
        sequence("Minor Spin", "A fast narrow minor arpeggio", {3, 7}, "4_per_step",
            layer("pulse", 0.68, 3, 12, {{"width", 25.0}, {"cutoff", 6200.0}})),
        sequence("Triangle Roll", "A rolling triangle fifth and octave", {7, 12}, "2_per_step",
            layer("triangle", 0.68, 5, 45, {{"cutoff", 7800.0}})),
        sequence("Pulse Cascade", "A descending major arpeggio", {7, 4}, "2_per_step",
            layer("pulse", 0.68, 5, 30, {{"width", 12.5}, {"cutoff", 4400.0}})),
        sequence("Night Cascade", "A descending minor arpeggio", {7, 3}, "2_per_step",
            layer("pulse", 0.68, 8, 36, {{"width", 50.0}, {"cutoff", 1800.0}})),
        sequence("Clock Tower", "A slow rising fourth and octave", {5, 12}, "1_per_2_steps",
            layer("triangle", 0.68, 48, 190, {{"cutoff", 3900.0}})),
        sequence("Sky Ladder", "A rising octave and high fifth", {12, 19}, "1_per_step",
            layer("pulse", 0.68, 12, 90, {{"width", 25.0}, {"cutoff", 3100.0}})),
        sequence("Tiny Orbit", "A quick suspended second arpeggio", {2, 7}, "3_per_step",
            layer("pulse", 0.68, 3, 17, {{"width", 50.0}, {"cutoff", 3400.0}})),
        sequence("Falling Stars Arp", "A high ninth falls to the fifth", {14, 7}, "1_per_step",
            layer("sine", 0.68, 22, 160, {{"cutoff", 7900.0}})),
        sequence("Water Wheel", "A smooth minor seventh arpeggio", {3, 10}, "1_per_step",
            layer("triangle", 0.68, 16, 150, {{"cutoff", 3200.0}})),
        sequence("Wide Ripple", "A fifth followed by a ninth", {7, 14}, "2_per_step",
            layer("pulse", 0.68, 7, 62, {{"width", 37.0}, {"cutoff", 2800.0}})),
        sequence("Silver Run", "A bright major seventh without the fifth", {4, 11}, "3_per_step",
            layer("pulse", 0.68, 4, 23, {{"width", 25.0}, {"cutoff", 5700.0}})),
        sequence("Quick Turn", "A major third drops to the octave below", {4, -12}, "2_per_step",
            layer("pulse", 0.68, 6, 39, {{"width", 50.0}, {"cutoff", 2600.0}})),
        sequence("Warm Relay", "A minor third answered by a low fifth", {3, -5}, "1_per_step",
            layer("triangle", 0.68, 15, 110, {{"cutoff", 2700.0}})),
        sequence("Crystal Thirds", "A rapid augmented arpeggio", {4, 8}, "4_per_step",
            layer("pulse", 0.68, 2, 14, {{"width", 12.5}, {"cutoff", 7400.0}})),
        sequence("Shadow Steps", "A diminished square arpeggio", {3, 6}, "2_per_step",
            layer("pulse", 0.68, 9, 48, {{"width", 50.0}, {"cutoff", 1350.0}})),
        sequence("Sunlit Path", "A slow major sixth arpeggio", {4, 9}, "1_per_2_steps",
            layer("pulse", 0.68, 62, 250, {{"width", 25.0}, {"cutoff", 2100.0}})),
        sequence("Chip Waltz", "A triangle minor triad in triplets", {3, 7}, "3_per_step",
            layer("triangle", 0.68, 4, 32, {{"cutoff", 5400.0}})),
        sequence("High Hurdle", "An octave jump back to a fourth", {12, 5}, "2_per_step",
            layer("pulse", 0.68, 4, 24, {{"width", 19.0}, {"cutoff", 5300.0}})),
        sequence("Slow Lantern", "A low octave rising to a fifth", {-12, 7}, "1_per_2_steps",
            layer("pulse", 0.68, 74, 270, {{"width", 50.0}, {"cutoff", 1550.0}})),

        sequence("Meadow Dash", "A quick major triad on a narrow pulse", {4, 7}, "6_per_step",
            {{"waveform", "pulse"}, {"width", 19.0}, {"cutoff", 6700.0}, {"decay", 135.0}, {"sustain", 62.0}}),
        sequence("Secret Stair", "A minor triad tumbles down a stepped triangle", {7, 3}, "8_per_step",
            {{"waveform", "stair_triangle"}, {"cutoff", 3100.0}, {"attack", 8.0}, {"release", 85.0}}),
        sequence("Overworld", "A square major seventh with a springy attack", {4, 7, 11}, "4_per_step",
            {{"waveform", "pulse"}, {"width", 50.0}, {"cutoff", 1950.0}, {"sweep_to_cutoff", 2.0}, {"sweep_time", 96.0}}),
        sequence("Dungeon Key", "A low minor seventh with a hollow echoing tail", {3, 7, 10}, "3_per_step",
            {{"waveform", "triangle"}, {"tune", -12.0}, {"sub_level", 22.0}, {"release", 310.0}}),
        sequence("Moonlit Wharf", "A mellow minor ninth over a rounded pulse", {3, 7, 10, 14}, "5_per_step",
            {{"waveform", "pulse"}, {"width", 37.0}, {"cutoff", 1650.0}, {"attack", 23.0}, {"release", 190.0}}),
        sequence("Prism Sparkle", "A high glassy major ninth", {4, 7, 11, 14}, "8_per_step",
            {{"waveform", "sine"}, {"tune", 12.0}, {"decay", 210.0}, {"sustain", 26.0}, {"release", 145.0}}),
        sequence("Rope Bridge", "A suspended fourth bouncing off the octave", {5, 7, 12, 7}, "4_per_step",
            {{"waveform", "stair_saw"}, {"cutoff", 2350.0}, {"decay", 180.0}, {"sustain", 50.0}}),
        sequence("Bubble Lift", "A suspended second on a soft rising triangle", {2, 7, 12}, "3_per_step",
            {{"waveform", "triangle"}, {"attack", 45.0}, {"lfo_amount", 8.0}, {"release", 120.0}}),
        sequence("Warp Gate", "A rapid two octave square wave jump", {12, 24, 12}, "6_per_step",
            {{"waveform", "pulse"}, {"width", 50.0}, {"cutoff", 8100.0}, {"decay", 90.0}, {"sustain", 42.0}}),
        sequence("Iron Boss", "A low power chord with a biting filter sweep", {7, 12, 19}, "4_per_step",
            {{"waveform", "saw"}, {"tune", -12.0}, {"cutoff", 790.0}, {"resonance", 36.0},
                {"sweep_to_cutoff", 3.0}, {"sweep_time", 140.0}, {"sub_level", 30.0}}),
        sequence("Final Tower", "A diminished seventh on a thin square edge", {3, 6, 9}, "6_per_step",
            {{"waveform", "pulse"}, {"width", 12.5}, {"cutoff", 5100.0}, {"release", 25.0}}),
        sequence("Victory Lap", "A bright major triad racing up to the octave", {4, 7, 12}, "8_per_step",
            {{"waveform", "stair_triangle"}, {"tune", 12.0}, {"decay", 325.0}, {"sustain", 38.0}, {"release", 65.0}}),
        sequence("Lava Ferry", "A gritty fifth alternates with the octave below", {7, -12}, "3_per_step",
            {{"waveform", "stair_saw"}, {"cutoff", 1200.0}, {"resonance", 25.0}, {"sub_level", 18.0}}),
        sequence("Coin Shower", "A falling dominant seventh with a short tail", {10, 7, 4}, "5_per_step",
            {{"waveform", "pulse"}, {"width", 25.0}, {"tune", 12.0}, {"cutoff", 6900.0}, {"release", 32.0}}),
        sequence("Ice Cavern", "A suspended fourth with a high ninth and a long fade", {5, 7, 14}, "2_per_step",
            {{"waveform", "sine"}, {"attack", 16.0}, {"decay", 570.0}, {"sustain", 18.0}, {"release", 520.0}}),
        sequence("Gate Guard", "A heavy square power chord in reverse", {12, 7}, "6_per_step",
            {{"waveform", "pulse"}, {"width", 32.0}, {"tune", -12.0}, {"sub_level", 32.0}, {"cutoff", 2900.0}}),
    };
}

} // namespace iconsequence::factory
