#include "synth/instruments/Factory.h"

#include <string>
#include <utility>

namespace iconsequence::factory {
namespace {

ControlValues layer(std::string wave, double tune, double drop, double sweepMs, double decayMs, double cutoff, double gain)
{
    return {{"waveform", std::move(wave)}, {"tune", tune}, {"sweep_to_pitch", drop}, {"sweep_time", sweepMs},
        {"decay", decayMs}, {"sustain", 0.0}, {"release", decayMs}, {"cutoff", cutoff}, {"volume", gain}};
}

Preset hit(std::string name, ControlValues body, ControlValues beater = {})
{
    Instrument drum{.name = std::move(name), .isDrum = true, .controls = std::move(body)};
    if (!beater.empty()) {
        beater.emplace("oscillator", "on");
        drum.otherOscillators.front() = std::move(beater);
    }
    return {"Drum", std::move(drum)};
}

} // namespace

std::vector<Preset> kick()
{
    return {
        hit("Iron Heel", layer("triangle", -29, 35, 42, 410, 1400, 1.55),
            layer("pulse", -8, 30, 13, 32, 3200, 0.42)),
        hit("Brick Punch", layer("sine", -27, 27, 36, 320, 1800, 1.6),
            layer("saw", -16, 22, 22, 65, 1900, 0.65)),
        hit("Snap Hammer", layer("triangle", -28, 41, 26, 280, 2200, 1.6),
            layer("hiss", 5, 12, 10, 24, 9200, 0.68)),
        hit("Oak Beater", layer("sine", -26, 20, 50, 370, 850, 1.55),
            layer("bump", -9, 13, 28, 90, 1300, 0.72)),
        hit("Steel Toe", layer("stair_triangle", -30, 36, 43, 490, 950, 1.55),
            layer("metal", -4, 19, 15, 45, 6400, 0.45)),

        hit("Short Knock", layer("triangle", -25, 25, 32, 155, 1600, 1.8)),
        hit("Dry Tap", layer("pulse", -24, 18, 20, 115, 650, 1.25)),
        hit("Hollow Box", layer("sine", -27, 14, 34, 260, 800, 1.4),
            layer("triangle", -8, 4, 24, 155, 850, 0.6)),
        hit("Felt Thud", layer("triangle", -28, 16, 47, 350, 310, 1.7)),
        hit("Soft Pillow", layer("sine", -30, 10, 66, 540, 155, 1.35)),

        hit("Round Boom", layer("sine", -28, 24, 60, 740, 1200, 1.55)),
        hit("Deep Drop", layer("triangle", -33, 32, 105, 860, 510, 1.7)),
        hit("Long Sub", layer("sine", -31, 29, 39, 1540, 650, 1.5)),
        hit("Rubber Bounce", layer("bump", -26, 21, 115, 480, 980, 1.45)),
        hit("Laser Stomp", layer("sine", -29, 48, 95, 550, 4000, 1.5)),

        hit("Dusty Boot", layer("triangle", -27, 22, 58, 450, 600, 1.6),
            layer("hiss", -12, 8, 30, 135, 2400, 0.65)),
        hit("Fuzz Floor", layer("pulse", -30, 23, 47, 570, 1350, 1.15)),
        hit("Bit Crunch", layer("stair_saw", -28, 31, 29, 340, 4600, 1.55)),
        hit("Tin Thump", layer("sine", -25, 27, 42, 380, 1200, 1.5),
            layer("chime", -15, 7, 24, 240, 3400, 0.48)),
        hit("Thunder Roll", layer("triangle", -32, 26, 86, 1200, 440, 1.6),
            layer("crunch", -26, 17, 90, 570, 760, 0.7)),

        hit("Club Thump", layer("sine", -28, 30, 34, 340, 1100, 1.55),
            layer("triangle", -6, 28, 12, 28, 3800, 0.52)),
        hit("Vinyl Kick", layer("triangle", -27, 21, 48, 390, 520, 1.5),
            layer("crunch", -10, 11, 22, 68, 1650, 0.48)),
        hit("Sub Cannon", layer("sine", -32, 34, 52, 1150, 780, 1.5),
            layer("pulse", -9, 26, 11, 26, 2900, 0.38)),
        hit("Punch Box", layer("bump", -24, 24, 28, 220, 1250, 1.55),
            layer("saw", -12, 18, 16, 46, 2100, 0.55)),
        hit("Wood Mallet", layer("sine", -26, 17, 44, 360, 740, 1.55),
            layer("organ", -14, 9, 26, 82, 1150, 0.48)),
        hit("Acid Kick", layer("saw", -29, 38, 62, 470, 920, 1.25),
            layer("sine", -28, 28, 36, 310, 1400, 0.85)),
        hit("Garage Bump", layer("triangle", -25, 22, 24, 185, 1300, 1.6),
            layer("sine", -5, 20, 10, 22, 4200, 0.45)),
        hit("Rumble Foot", layer("stair_triangle", -31, 30, 68, 680, 620, 1.5),
            layer("tear", -16, 22, 24, 75, 2200, 0.46)),
        hit("Tight Electro", layer("sine", -27, 33, 30, 290, 1500, 1.55),
            layer("pulse", -4, 32, 10, 24, 4800, 0.42)),
        hit("Warm Tape", layer("sine", -28, 15, 54, 420, 460, 1.5),
            layer("triangle", -16, 10, 32, 95, 720, 0.5)),
        hit("Hard Gabber", layer("tear", -29, 42, 45, 520, 2400, 1.15),
            layer("saw", -11, 28, 18, 55, 3600, 0.5)),
        hit("Acoustic Boom", layer("sine", -27, 19, 40, 440, 960, 1.5),
            layer("hiss", 0, 10, 14, 36, 5200, 0.52)),
    };
}

} // namespace iconsequence::factory
