#include "synth/mix/TinySpeakerEffect.h"

#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

struct Voicing {
    float lowCut, resonance, highCut, q, presence, gain;
};

constexpr std::array<Voicing, speakerNames.size()> voicings{{
    {420, 1650, 3200, 2.1f, 0.52f, 0.92f}, // Phone
    {240, 950, 5200, 1.6f, 0.52f, 0.84f},  // Pocket radio
    {740, 3400, 6200, 3.8f, 0.54f, 0.84f}, // Toy
    {135, 480, 7600, 1.3f, 0.60f, 0.76f},  // Old TV
    {510, 2200, 4100, 2.8f, 0.76f, 0.76f}, // Megaphone
}};

float hiss(std::uint32_t frame)
{
    std::uint32_t bits = frame * 0x9e3779b9u;
    bits = (bits ^ (bits >> 16)) * 0x85ebca6bu;
    return static_cast<float>(bits >> 8) / 8388608 - 1;
}

} // namespace

TinySpeakerEffect::Rates::Rates(double rate)
    : sampleRate(static_cast<float>(rate))
    , attack(1000 / sampleRate)
    , release(80 / sampleRate)
    , sag(40 / sampleRate)
    , fade(500 / sampleRate)
    , tail(static_cast<int>(0.10 * rate))
{
}

TinySpeakerEffect::Filter::Output TinySpeakerEffect::Filter::run(State& state, float input) const
{
    const float high = (input - (g + damping) * state.band - state.low) * scale;
    const float band = state.band + g * high;
    const float low = state.low + g * band;
    state.band = band + g * high;
    state.low = low + g * band;
    return {high, band, low};
}

float TinySpeakerEffect::Box::run(State& state, float input) const
{
    const float body = bass.run(state.bass, input).high;
    const float peak = formant.run(state.formant, body).band;
    return gain * treble.run(state.treble, body + presence * peak).low;
}

void TinySpeakerEffect::follow(const HeardTinySpeaker& wanted, const TracksInLanes<Row>::Amounts& amounts)
{
    const int frames = way.framesOfMove();
    for (std::size_t i = 0; i < count; ++i)
        weights[i].moveTo(i == static_cast<std::size_t>(wanted.speaker) ? 1.0f : 0.0f, frames);
    size.follow(shareOf(wanted.size), frames);
    dirt.follow(shareOf(wanted.dirt), frames);
    battery.follow(shareOf(wanted.battery), frames);
    noise.follow(shareOf(wanted.noise), frames);
    volume.follow(wanted.volume, frames);
    if (!isAnyUsed())
        arrive();
    way.follow(amounts);
}

void TinySpeakerEffect::arrive()
{
    way.arrive();
    for (auto& weight : weights)
        weight.arrive();
    for (auto* knob : {&size, &dirt, &battery, &noise, &volume})
        knob->arrive();
}

TinySpeakerEffect::Knobs TinySpeakerEffect::next()
{
    const float now = size.next();
    if (lastSize != now) {
        lastSize = now;
        const float ratio = std::exp2(1 - 2 * now) / way.rates().sampleRate;
        const auto filter = [ratio](float hz, float q) {
            const float g = std::tan(std::numbers::pi_v<float> * std::min(0.42f, hz * ratio));
            return Filter{g, 1 / q, 1 / (1 + g * (g + 1 / q))};
        };
        for (std::size_t i = 0; i < count; ++i) {
            const auto& v = voicings[i];
            boxes[i] = {filter(v.lowCut, 0.87f), filter(v.resonance, v.q), filter(v.highCut, 0.75f), v.gain, v.presence};
        }
    }
    Knobs knobs{.boxes = boxes};
    for (std::size_t i = 0; i < count; ++i)
        knobs.weights[i] = weights[i].next();
    knobs.drive = dirt.next();
    knobs.starve = 1 - battery.next();
    knobs.noise = noise.next();
    knobs.gain = std::pow(10.0f, volume.next() / 20);
    return knobs;
}

float TinySpeakerEffect::amplifier(Channel& c, float input, const Knobs& k, const Rates& rates, float time)
{
    const float level = std::abs(input);
    c.envelope += (level > c.envelope ? rates.attack : rates.release) * (level - c.envelope);
    c.load += rates.sag * (c.envelope - c.load);
    const float weak = k.starve * k.starve;
    const float rail = (1 - 0.75f * weak) / (1 + 6 * weak * c.load);
    const float threshold = weak > 0
        ? weak * (0.05f + 0.045f * std::sin(2 * std::numbers::pi_v<float> * 17 * time))
        : 0;
    c.gate += rates.fade * ((c.envelope >= threshold ? 1.0f : 0.0f) - c.gate);

    // Average the asymmetric soft clip over the interval between samples.
    const float drive = 1 + 14 * k.drive * k.drive;
    const float x = input * drive / rail;
    const float biased = x * (x < 0 ? 1 + weak : 1);
    const float root = std::sqrt(1 + biased * biased);
    const float clipped = rail * (biased + c.previous) / (root + c.root);
    c.previous = biased;
    c.root = root;
    const float blend = std::min(1.0f, 3 * k.drive + 2 * k.starve);
    return c.gate * (input + blend * (clipped - input));
}

float TinySpeakerEffect::process(Channel& c, float input, const Knobs& k, const Rates& rates)
{
    if (std::abs(input) > 1e-7f)
        c.remaining = rates.tail;
    else if (c.remaining == 0)
        return 0;
    else if (--c.remaining == 0) {
        c = {};
        return 0;
    }

    ++c.frame;
    const auto withinSecond = c.frame % static_cast<std::uint32_t>(rates.sampleRate);
    const float time = static_cast<float>(withinSecond) / rates.sampleRate;
    float signal = amplifier(c, input, k, rates, time);
    c.noiseGain += rates.fade * ((c.remaining > rates.tail * 3 / 4 ? 1.0f : 0.0f) - c.noiseGain);
    if (k.noise > 0) {
        const float hum = std::sin(2 * std::numbers::pi_v<float> * 60 * time);
        signal += k.noise * c.noiseGain * (0.04f * hiss(c.frame) + 0.015f * hum);
    }
    float output = 0;
    for (std::size_t i = 0; i < count; ++i) {
        if (k.weights[i] > 0)
            output += k.weights[i] * k.boxes[i].run(c.filters[i], signal);
        else
            c.filters[i] = {};
    }
    return k.gain * output;
}

void TinySpeakerEffect::Row::letThrough(Stretch& stretch, std::span<const Knobs> knobs, const Rates& rates)
{
    for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
        for (std::size_t lane = 0; lane < laneCount; ++lane) {
            auto& sample = stretch.sounds[frame][lane];
            const float amount = stretch.amounts[frame][lane];
            const float wet = process(channels[lane], amount > 0 ? sample : 0, knobs[frame], rates);
            if (stretch.loudest != nullptr) {
                auto& peak = (*stretch.loudest)[lane];
                peak = std::max(peak, amount * std::abs(wet));
            }
            sample += amount * (wet - sample);
        }
    }
}

bool TinySpeakerEffect::Row::isSilent(const Rates&) const
{
    return std::ranges::all_of(channels, [](const Channel& c) { return c.remaining == 0; });
}

void TinySpeakerEffect::letThrough(const TrackBlocks& tracks, float* loudest)
{
    way.letThrough(tracks, [this] { return next(); }, loudest);
}

} // namespace iconsequence
