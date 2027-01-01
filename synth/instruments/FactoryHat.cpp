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
    };
}

} // namespace iconsequence::factory
