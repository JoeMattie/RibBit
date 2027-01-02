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

        hit("Canvas Heel", layer("triangle", -27, 14, 76, 395, 410, 1.42),
            layer("hiss", 0, 0, 10, 64, 1740, 0.56)),
        hit("Basement Drop", layer("sine", -34, 39, 135, 1240, 1300, 1.4)),
        hit("Short Fuse Kick", layer("bump", -24, 34, 21, 175, 2100, 1.28),
            layer("saw", -7, 13, 14, 34, 3700, 0.32)),
        hit("Rubber Sole", layer("sine", -29, 17, 104, 380, 750, 1.35),
            layer("bump", -17, 8, 46, 154, 680, 0.59)),
        hit("Brass Ram", layer("stair_triangle", -28, 31, 53, 465, 1720, 1.24),
            layer("metal", 8, 22, 26, 78, 3900, 0.37)),
        hit("Drum Loft", layer("triangle", -24, 11, 43, 630, 530, 1.38),
            layer("sine", -14, 6, 23, 325, 940, 0.52)),
        hit("Freight Car", layer("tear", -30, 25, 88, 740, 620, 1.02),
            layer("sine", -30, 32, 47, 540, 810, 0.76)),
        hit("Needle Punch", layer("sine", -26, 45, 19, 215, 3800, 1.43),
            layer("pulse", 9, 21, 11, 28, 8100, 0.31)),
        hit("Barrel Roll", layer("organ", -29, 16, 67, 520, 480, 1.3),
            layer("triangle", -18, 19, 32, 165, 760, 0.55)),
        hit("Cinder Block", layer("stair_saw", -27, 33, 48, 365, 860, 1.1),
            layer("sine", -27, 22, 37, 280, 1100, 0.68)),
        hit("Padded Floor", layer("bump", -31, 12, 54, 850, 240, 1.52)),
        hit("Dust Bowl", layer("sine", -25, 22, 62, 315, 620, 1.33),
            layer("hiss", 0, 0, 10, 185, 1290, 0.73)),
        hit("Fast Return", layer("triangle", -23, 19, 18, 138, 2450, 1.42)),
        hit("Stairwell", layer("stair_triangle", -32, 41, 82, 1050, 1120, 1.3),
            layer("hiss", 0, 0, 10, 95, 3400, 0.49)),
        hit("Kick Drum Choir", layer("sine", -28, 23, 52, 700, 790, 1.36),
            layer("voice", -20, 15, 59, 360, 1400, 0.51)),
        hit("Jack Spring", layer("pulse", -30, 26, 138, 410, 480, 0.88),
            layer("triangle", -29, 28, 64, 260, 630, 0.64)),
        hit("Mallet Drive", layer("triangle", -26, 28, 34, 325, 780, 1.27),
            layer("organ", -3, 6, 19, 77, 1850, 0.48)),
        hit("Tail Light", layer("sine", -32, 36, 24, 1370, 1800, 1.42),
            layer("chime", 1, 12, 18, 49, 5100, 0.36)),
        hit("Wire Foot", layer("bump", -27, 24, 57, 485, 1550, 1.31),
            layer("crunch", 6, 7, 19, 117, 6800, 0.45)),
        hit("Boot Print", layer("saw", -28, 21, 39, 295, 410, 1.25)),
        hit("Dark Orbit", layer("sine", -33, 18, 210, 960, 470, 1.43),
            layer("triangle", -21, 5, 98, 440, 580, 0.39)),
        hit("Steam Press", layer("tear", -26, 29, 35, 278, 1520, 1.14),
            layer("hiss", 0, 0, 10, 65, 4500, 0.57)),
        hit("Cave Knock", layer("triangle", -30, 12, 27, 820, 920, 1.35),
            layer("pulse", -12, 4, 34, 132, 760, 0.35)),
        hit("Sling Kick", layer("sine", -25, 42, 158, 510, 2900, 1.32)),
        hit("Punch Card", layer("stair_saw", -25, 19, 23, 188, 1740, 1.09),
            layer("bump", -11, 27, 14, 58, 2950, 0.49)),
        hit("Moving Van", layer("sine", -31, 30, 73, 675, 490, 1.28),
            layer("tear", -22, 9, 71, 320, 745, 0.54)),
        hit("Springboard", layer("bump", -29, 37, 94, 585, 2350, 1.35),
            layer("sine", -16, 24, 37, 113, 1750, 0.44)),
        hit("Bare Foot", layer("triangle", -26, 9, 56, 243, 260, 1.55)),
        hit("Rivet Driver", layer("pulse", -27, 35, 27, 368, 1150, 0.9),
            layer("metal", -3, 17, 13, 52, 5200, 0.47)),
        hit("Gravel Pit", layer("stair_triangle", -29, 24, 110, 715, 850, 1.34),
            layer("crunch", -11, 20, 51, 185, 1640, 0.42)),
        hit("Kick Bell", layer("sine", -28, 31, 65, 560, 1220, 1.4),
            layer("chime", -8, 10, 31, 195, 2140, 0.48)),
    };
}

} // namespace iconsequence::factory
