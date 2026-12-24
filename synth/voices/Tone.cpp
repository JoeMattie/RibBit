#include "synth/voices/Tone.h"

#include <algorithm>
#include <cmath>
#include <span>

namespace iconsequence {

namespace {

constexpr double swapSeconds = 0.005; // To fade an old wave out, and again to fade the new one in.

const WaveTable* tableOf(const Wave& wave)
{
    return wave.table ? &*wave.table : nullptr;
}

double loopsOfSub(int octavesDown)
{
    return std::exp2(-octavesDown);
}

} // namespace

void Tone::prepare(double newSampleRate)
{
    sampleRate = newSampleRate;
    for (Oscillator& oscillator : oscillators)
        oscillator.prepare(sampleRate);
    sub.prepare(sampleRate);
    subTable = tableOf(waveOf(Waveform::square));
}

void Tone::start(const InstrumentSound& sound, double pitch, double subLevel, RandomStream noiseToUse)
{
    const std::span<const int> semitones = chordNotes(sound.choice<Chord>(Control::chord));
    noteCount = semitones.size();
    for (std::size_t note = 0; note < noteCount; ++note)
        ratios[note] = std::exp2(semitones[note] / 12.0);
    isRolling = sound.chosenAmount(Control::roll) > 0;
    roll.start();
    oscillatorCount = isRolling ? 1 : noteCount;

    wave.jumpTo(&sound.wave());
    for (std::size_t index = 0; index < oscillatorCount; ++index) {
        const double startCycle = static_cast<double>(index) / mostChordNotes; // So that they make no loud peak.
        oscillators[index].start(tableOf(sound.wave()), sound.wave().loopsPerCycle, pitch * ratioOf(index), startCycle);
    }
    subOctave.jumpTo(sound.choice<int>(Control::subOctave));
    sub.start(subTable, loopsOfSub(subOctave.now()), pitch, 0);

    noise = noiseToUse;
    notePitch.jumpTo(pitch);
    cyclesSoFar = 0;
    samplesSoFar = 0;

    const Gains gains = gainsFor(subLevel);
    waveGain.jumpTo(gains.wave);
    subGain.jumpTo(gains.sub);
}

void Tone::setSpeed(const InstrumentSound& sound, double framesPerStep)
{
    if (const double notesInStep = sound.chosenAmount(Control::roll); notesInStep > 0)
        roll.setSpeed(notesInStep / framesPerStep);
}

int Tone::framesUntilJump() const
{
    return isRolling ? roll.framesUntil(roll.passed() + 1) : longestTick;
}

void Tone::beginTick(const InstrumentSound& sound, double pitch, double subLevel, int frames)
{
    const double swapStep = frames / (swapSeconds * sampleRate);
    if (wave.follow(&sound.wave(), swapStep))
        for (std::size_t index = 0; index < oscillatorCount; ++index)
            oscillators[index].change(tableOf(sound.wave()), sound.wave().loopsPerCycle);
    if (subOctave.follow(sound.choice<int>(Control::subOctave), swapStep))
        sub.change(subTable, loopsOfSub(subOctave.now()));

    const double pitchNow = notePitch.now();
    for (std::size_t index = 0; index < oscillatorCount; ++index)
        oscillators[index].beginTick(pitchNow * ratioOf(index), pitch * ratioOf(index), frames);
    sub.beginTick(pitchNow, pitch, frames);
    notePitch.moveTo(pitch, frames);
    roll.move(frames);

    const Gains gains = gainsFor(subLevel);
    waveGain.moveTo(gains.wave, frames);
    subGain.moveTo(gains.sub, frames);
}

double Tone::ratioOf(std::size_t oscillator) const
{
    return isRolling ? ratios[static_cast<std::size_t>(roll.passed()) % noteCount] : ratios[oscillator];
}

Tone::Gains Tone::gainsFor(double subLevel) const
{
    // The sub and the chord notes add up to about the same loudness as the wave alone.
    const double both = 1 / std::sqrt(1 + subLevel * subLevel);
    const double each = tableOf(*wave.now()) ? 1 / std::sqrt(static_cast<double>(oscillatorCount)) : 1;
    return {both * each * wave.loudness(), both * subLevel * subOctave.loudness()};
}

float Tone::next()
{
    float waves = 0;
    for (std::size_t index = 0; index < oscillatorCount; ++index)
        waves += oscillators[index].next();
    if (!tableOf(*wave.now()))
        waves = nextNoise();
    cyclesSoFar += notePitch.next();
    ++samplesSoFar;
    return waves * static_cast<float>(waveGain.next()) + sub.next() * static_cast<float>(subGain.next());
}

float Tone::nextNoise()
{
    constexpr double usualPower = 0.5;
    const double hissGain = usualPower * std::sqrt(3.0);
    switch (wave.now()->kind) {
    case Wave::Kind::crunch: {
        constexpr double changesPerCycle = 16;
        const double place = std::floor(cyclesSoFar * changesPerCycle);
        return static_cast<float>(noise.at(static_cast<std::uint64_t>(place)) < 0 ? -usualPower : usualPower);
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
        break;
    }
    return 0;
}

} // namespace iconsequence
