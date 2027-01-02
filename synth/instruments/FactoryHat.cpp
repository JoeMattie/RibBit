#include "synth/instruments/Factory.h"

#include <string>
#include <utility>

namespace iconsequence::factory {

namespace {

ControlValues noise(const char* filter, double cutoff, double resonance, double decay, double volume,
    ControlValues settings = {})
{
    settings.insert({{"waveform", "hiss"}, {"filter_type", filter}, {"cutoff", cutoff},
        {"resonance", resonance}, {"decay", decay}, {"sustain", 0.0}, {"release", decay}, {"volume", volume}});
    return settings;
}

Preset drum(std::string name, ControlValues body, ControlValues accent = {})
{
    return {"Hat", {.name = std::move(name), .isDrum = true, .controls = std::move(body),
        .otherOscillators = {std::move(accent)}}};
}

} // namespace

std::vector<Preset> hat()
{
    return {
        drum("Crisp Closed", noise("high", 8300, 20, 95, 1.1)),
        drum("Pin Tick", noise("band", 11600, 72, 42, 1.5)),
        drum("Dust Puff", noise("band", 4800, 8, 130, 1.1, {{"attack", 6.0}})),
        drum("Paper Cut", noise("high", 11000, 5, 68, 1.2, {{"sweep_to_cutoff", -1.5}, {"sweep_time", 22.0}})),
        drum("Velvet Pedal", noise("band", 6500, 28, 210, 1.2, {{"attack", 12.0}})),
        drum("Dry Sand", noise("high", 4900, 0, 115, 0.85)),
        drum("Steel Snap", noise("high", 9200, 25, 125, 1.0),
            noise("band", 3400, 65, 36, 1.3, {{"sweep_to_cutoff", 1.0}, {"sweep_time", 15.0}})),
        drum("Brass Knock", noise("high", 6100, 32, 190, 0.9), noise("band", 2150, 78, 60, 1.45)),
        drum("Chrome Bite", noise("high", 12000, 40, 155, 1.15), noise("band", 7300, 58, 48, 1.35)),
        drum("Tin Clack", noise("band", 5400, 80, 105, 1.2),
            noise("high", 3700, 10, 32, 1.0, {{"sweep_to_cutoff", 1.3}, {"sweep_time", 20.0}})),
        drum("Glass Chip", noise("band", 9700, 88, 180, 1.1), noise("band", 6300, 85, 92, 0.85)),
        drum("Wire Rattle", noise("band", 7200, 64, 360, 1.4,
            {{"lfo_target", "cutoff"}, {"lfo_hz", 19.0}, {"lfo_amount", 22.0}})),
        drum("Hollow Tick", noise("band", 3100, 62, 85, 1.6)),
        drum("Bright Sizzle", noise("high", 10900, 16, 470, 1.0)),
        drum("Loose Chain", noise("high", 5900, 43, 650, 1.0,
            {{"lfo_target", "volume"}, {"lfo_hz", 17.0}, {"lfo_amount", 80.0}, {"lfo_shape", "square"}})),
        drum("Half Open", noise("high", 7300, 12, 310, 0.95), noise("band", 4200, 36, 66, 0.65)),
        drum("Air Brush", noise("high", 9500, 4, 540, 0.85, {{"attack", 34.0}})),
        drum("Dark Wash", noise("band", 3900, 22, 820, 1.05,
            {{"sweep_to_cutoff", 0.8}, {"sweep_time", 420.0}})),
        drum("Open Brass", noise("high", 5700, 20, 880, 0.8), noise("band", 3600, 61, 300, 0.72)),
        drum("Long Shimmer", noise("high", 8200, 27, 1450, 0.88),
            noise("band", 11500, 72, 980, 0.55, {{"attack", 24.0}})),

        drum("Tight Tick", noise("high", 10400, 34, 38, 1.15), noise("band", 7800, 68, 28, 0.85)),
        drum("Silky Closed", noise("high", 9500, 14, 112, 0.96, {{"attack", 5.0}})),
        drum("Dirty Closed", noise("band", 5600, 38, 118, 0.95),
            {{"waveform", "clap"}, {"filter_type", "high"}, {"cutoff", 4800.0}, {"resonance", 18.0},
                {"decay", 72.0}, {"sustain", 0.0}, {"release", 72.0}, {"volume", 0.62}}),
        drum("Warm Pedal", noise("band", 5200, 24, 165, 1.05,
            {{"attack", 10.0}, {"sweep_to_cutoff", 1.1}, {"sweep_time", 95.0}})),
        drum("Crisp Open", noise("high", 8800, 18, 580, 0.86),
            noise("band", 6400, 42, 64, 0.72)),
        drum("Trashy Open", noise("band", 6700, 56, 690, 0.92,
            {{"lfo_target", "cutoff"}, {"lfo_hz", 15.0}, {"lfo_amount", 26.0}}),
            noise("band", 4400, 62, 410, 0.68)),
        drum("House Open", noise("high", 6800, 22, 390, 0.9),
            noise("band", 4400, 34, 120, 0.68)),
        drum("Choked Hat", noise("high", 7600, 30, 145, 0.98,
            {{"sweep_to_cutoff", -1.4}, {"sweep_time", 55.0}})),
        drum("Soft Brush", noise("band", 7500, 12, 340, 0.92, {{"attack", 26.0}})),
        drum("Sharp Chik",
            {{"waveform", "clap"}, {"filter_type", "high"}, {"cutoff", 6200.0}, {"resonance", 22.0},
                {"decay", 92.0}, {"sustain", 0.0}, {"release", 92.0}, {"volume", 0.88}},
            noise("band", 8800, 58, 54, 0.78)),
        drum("Airy Swish", noise("high", 8400, 16, 760, 0.82,
            {{"attack", 18.0}, {"lfo_target", "pan"}, {"lfo_hz", 2.8}, {"lfo_amount", 65.0}})),
        drum("Dark Closed", noise("band", 3800, 28, 96, 1.1)),

        drum("Petal Lift", noise("band", 9400, 34, 780, 1.05,
            {{"sweep_to_cutoff", -1.3}, {"sweep_time", 260.0}})),
        drum("Slow Scissors", noise("band", 3500, 51, 620, 1.1,
            {{"sweep_to_cutoff", 1.55}, {"sweep_time", 470.0}})),
        drum("Rain Curtain", noise("high", 6600, 16, 1280, 0.84, {{"attack", 54.0}}),
            noise("band", 10200, 58, 570, 0.58)),
        drum("Latch Pedal", noise("high", 11200, 28, 460, 0.95,
            {{"sweep_to_cutoff", -1.1}, {"sweep_time", 370.0}}),
            noise("band", 4700, 61, 315, 0.52)),
        drum("Rivet Sizzle", noise("band", 7900, 69, 910, 1.1,
            {{"lfo_target", "volume"}, {"lfo_hz", 18.5}, {"lfo_amount", 62.0}}),
            noise("high", 9300, 8, 670, 0.6)),
        drum("Copper Swish", noise("band", 5700, 26, 850, 1.18,
            {{"attack", 72.0}, {"sweep_to_cutoff", 0.85}, {"sweep_time", 520.0}})),
        drum("Sea Foam", noise("high", 7600, 8, 1600, 0.94,
            {{"attack", 22.0}, {"lfo_target", "pan"}, {"lfo_hz", 1.3}, {"lfo_amount", 52.0}})),
        drum("Bent Shimmer", noise("band", 8900, 73, 1050, 1.0,
            {{"lfo_target", "cutoff"}, {"lfo_hz", 6.4}, {"lfo_amount", 14.0}}),
            noise("band", 5300, 48, 740, 0.69)),
        drum("Bronze Flutter", noise("high", 5100, 39, 720, 0.85,
            {{"lfo_target", "volume"}, {"lfo_hz", 11.0}, {"lfo_amount", 58.0}})),
        drum("Satin Open", noise("high", 10600, 6, 940, 1.06, {{"attack", 13.0}}),
            noise("band", 6800, 29, 490, 0.47)),
        drum("Pedal Bloom", noise("band", 8100, 43, 920, 1.12,
            {{"attack", 38.0}, {"sweep_to_cutoff", -1.8}, {"sweep_time", 430.0}}),
            noise("high", 7200, 14, 350, 0.58)),
        drum("Brass Half Lift", noise("high", 6700, 45, 440, 0.82),
            noise("band", 3100, 72, 380, 0.75, {{"sweep_to_cutoff", 0.7}, {"sweep_time", 145.0}})),
        drum("Ripple Wash", noise("band", 6200, 36, 1330, 1.22,
            {{"lfo_target", "cutoff"}, {"lfo_hz", 3.7}, {"lfo_amount", 28.0}})),
        drum("Needle Spray", noise("high", 9900, 44, 690, 0.92),
            noise("band", 11300, 67, 590, 0.63, {{"lfo_target", "volume"}, {"lfo_hz", 19.0}, {"lfo_amount", 72.0}})),
        drum("Scuffed Open", noise("band", 4100, 51, 570, 1.1),
            noise("high", 6400, 32, 840, 0.64, {{"attack", 31.0}})),
        drum("Wind Tunnel", noise("high", 4300, 23, 1160, 0.8,
            {{"attack", 63.0}, {"sweep_to_cutoff", 1.45}, {"sweep_time", 740.0}})),
        drum("Chain Swell", noise("band", 9200, 57, 970, 1.05,
            {{"attack", 88.0}, {"lfo_target", "volume"}, {"lfo_hz", 14.5}, {"lfo_amount", 67.0}}),
            noise("band", 5600, 24, 630, 0.71)),
        drum("Silver Fans", noise("band", 7300, 31, 1180, 1.05,
            {{"lfo_target", "pan"}, {"lfo_hz", 4.1}, {"lfo_amount", 72.0}}),
            noise("high", 11400, 21, 830, 0.65)),
        drum("Heel Choke", noise("band", 2800, 27, 480, 1.24,
            {{"sweep_to_cutoff", 1.85}, {"sweep_time", 340.0}})),
        drum("Opal Haze", noise("high", 8700, 21, 1370, 0.78),
            noise("band", 4850, 80, 1080, 0.54, {{"attack", 54.0}})),
        drum("Split Plates", noise("band", 4600, 68, 710, 1.14,
            {{"sweep_to_cutoff", 0.6}, {"sweep_time", 310.0}}),
            noise("band", 10300, 55, 820, 0.8, {{"sweep_to_cutoff", -0.8}, {"sweep_time", 380.0}})),
        drum("Loose Clutch", noise("high", 7500, 37, 650, 0.92,
            {{"lfo_target", "cutoff"}, {"lfo_hz", 12.0}, {"lfo_amount", 23.0}})),
        drum("Linen Swish", noise("band", 4900, 12, 760, 1.17, {{"attack", 95.0}}),
            noise("high", 8200, 4, 620, 0.56, {{"attack", 35.0}})),
        drum("Hot Filings", noise("band", 11000, 76, 620, 1.22,
            {{"sweep_to_cutoff", -0.85}, {"sweep_time", 190.0}}),
            noise("high", 6100, 17, 460, 0.69)),
        drum("Fog Wash", noise("band", 3600, 13, 1490, 1.25,
            {{"attack", 42.0}, {"lfo_target", "pan"}, {"lfo_hz", 0.8}, {"lfo_amount", 45.0}})),
        drum("Half Mast", noise("high", 8100, 11, 510, 0.94,
            {{"sweep_to_cutoff", -0.65}, {"sweep_time", 240.0}})),
        drum("Foil Tremor", noise("band", 5900, 75, 860, 1.19,
            {{"lfo_target", "cutoff"}, {"lfo_hz", 18.0}, {"lfo_amount", 9.0}}),
            noise("high", 10500, 24, 720, 0.72)),
        drum("Hanging Silk", noise("high", 9200, 10, 1750, 0.9,
            {{"attack", 48.0}, {"lfo_target", "volume"}, {"lfo_hz", 2.4}, {"lfo_amount", 46.0}})),
        drum("Rusty Hinge", noise("band", 3700, 59, 680, 1.21,
            {{"lfo_target", "volume"}, {"lfo_shape", "square"}, {"lfo_hz", 13.0}, {"lfo_amount", 52.0}}),
            noise("band", 7600, 37, 530, 0.68)),
        drum("Spring Return", noise("high", 11900, 32, 580, 1.0,
            {{"sweep_to_cutoff", -1.5}, {"sweep_time", 450.0}})),
        drum("Orbit Sizzle", noise("high", 5800, 26, 1120, 0.75,
            {{"lfo_target", "pan"}, {"lfo_hz", 6.2}, {"lfo_amount", 61.0}}),
            noise("band", 9800, 62, 1270, 0.66, {{"lfo_target", "volume"}, {"lfo_hz", 16.0}, {"lfo_amount", 64.0}})),
    };
}

} // namespace iconsequence::factory
