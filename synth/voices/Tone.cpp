#include "synth/voices/Tone.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {
constexpr double usualPower = 0.5;
}

void Tone::prepare(double newSampleRate)
{
    sampleRate = newSampleRate;
    subTable = pulseOf(50).table;
}

void Tone::start(const Motion& motion, RandomStream noiseToUse)
{
    kind = motion.wave().kind;
    oscillatorCount = motion.oscillators().size();
    for (std::size_t index = 0; index < oscillatorCount; ++index) {
        const MovingPitch& pitch = motion.oscillators()[index];
        oscillators[index].start(motion.source(), pitch.pitch(), pitch.loudness(), motion.startCycle(index));
    }
    sub.start(subSource(motion), motion.subOscillator().pitch(), motion.subOscillator().loudness(), 0);
    shareOfOldSource.jumpTo(0);
    waveGain.jumpTo(motion.waveGain());
    subGain.jumpTo(motion.subGain());

    noise = noiseToUse;
    notePitch.jumpTo(motion.notePitch());
    crunchWidth = crunchWidthBefore = motion.source().crunchWidth;
    cyclesSoFar = 0;
    samplesSoFar = 0;
}

void Tone::beginTick(const Motion& motion, int frames)
{
    kind = motion.wave().kind;
    const WaveSource& source = motion.source();
    const WaveSource& before = motion.sourceBefore();
    const bool isFading = source != before;
    if (!isFading)
        shareOfOldSource.jumpTo(0);
    else if (shareOfOldSource.now() < motion.shareOfSourceBefore()) // Another fade begins.
        shareOfOldSource.jumpTo(1);
    shareOfOldSource.moveTo(motion.shareOfSourceBefore(), frames);
    for (std::size_t index = oscillatorCount; index < motion.oscillators().size(); ++index) // From silence.
        oscillators[index].start(source, motion.oscillators()[index].pitch(), 0, motion.startCycle(index));
    oscillatorCount = motion.oscillators().size();
    for (std::size_t index = 0; index < oscillatorCount; ++index) {
        const MovingPitch& pitch = motion.oscillators()[index];
        if (isFading)
            oscillators[index].beginTick(source, before, pitch.pitch(), pitch.loudness(), frames);
        else
            oscillators[index].beginTick(source, pitch.pitch(), pitch.loudness(), frames);
    }
    sub.beginTick(subSource(motion), motion.subOscillator().pitch(), motion.subOscillator().loudness(), frames);
    waveGain.moveTo(motion.waveGain(), frames);
    subGain.moveTo(motion.subGain(), frames);
    notePitch.moveTo(motion.notePitch(), frames);
    crunchWidth = source.crunchWidth;
    crunchWidthBefore = before.crunchWidth;
}

void Tone::fill(std::span<float> out)
{
    const std::size_t count = out.size();
    std::array<float, longestTick> shares, subs;
    bool isFading = false;
    for (std::size_t frame = 0; frame < count; ++frame) {
        shares[frame] = static_cast<float>(shareOfOldSource.next());
        isFading = isFading || shares[frame] != 0;
    }
    const std::span<const float> sharesOfOld = std::span(shares).first(isFading ? count : 0);

    std::ranges::fill(out, 0.0f);
    for (std::size_t index = 0; index < oscillatorCount; ++index)
        oscillators[index].addTo(out, sharesOfOld);
    const bool isNoise = kind != Wave::Kind::table && kind != Wave::Kind::pulse;
    for (std::size_t frame = 0; frame < count; ++frame) {
        if (isNoise)
            out[frame] = nextNoise(shares[frame]);
        cyclesSoFar += notePitch.next();
        ++samplesSoFar;
    }

    const std::span<float> subWave = std::span(subs).first(count);
    std::ranges::fill(subWave, 0.0f);
    sub.addTo(subWave);
    for (std::size_t frame = 0; frame < count; ++frame)
        out[frame] = out[frame] * static_cast<float>(waveGain.next()) + subs[frame] * static_cast<float>(subGain.next());
}

float Tone::crunchAt(double width) const
{
    constexpr double changesPerCycle = 16;
    const double cycle = std::floor(cyclesSoFar);
    const double place = std::floor((cycle + bent(cyclesSoFar - cycle, width)) * changesPerCycle);
    return static_cast<float>(noise.at(static_cast<std::uint64_t>(place)) < 0 ? -usualPower : usualPower);
}

float Tone::nextNoise(float shareOfOld)
{
    const double hissGain = usualPower * std::sqrt(3.0);
    switch (kind) {
    case Wave::Kind::crunch: {
        const float value = crunchAt(crunchWidth);
        return shareOfOld == 0 ? value : std::lerp(value, crunchAt(crunchWidthBefore), shareOfOld);
    }
    case Wave::Kind::hiss:
        return static_cast<float>(hissGain * noise.at(samplesSoFar));
    case Wave::Kind::clap: {
        // Quick bursts that get weaker, as when several hands clap almost together.
        constexpr double burstSeconds = 0.011;
        constexpr double burstsLastSeconds = 0.055;
        const double seconds = static_cast<double>(samplesSoFar) / sampleRate;
        const double ramp = seconds / burstSeconds - std::floor(seconds / burstSeconds);
        const double fade = std::max(0.0, 1 - seconds / burstsLastSeconds);
        return static_cast<float>(hissGain * noise.at(samplesSoFar) * (1 - fade * ramp));
    }
    case Wave::Kind::table:
    case Wave::Kind::pulse:
        break;
    }
    return 0;
}

} // namespace iconsequence
