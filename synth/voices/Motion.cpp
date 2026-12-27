#include "synth/voices/Motion.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace iconsequence {

namespace {

constexpr double swapSeconds = 0.005; // To fade an old wave out, and again to fade the new one in.
constexpr double typeSeconds = 0.01;
constexpr double widthSeconds = 0.01;

double ratioOf(double semitones)
{
    return std::exp2(semitones / 12);
}

} // namespace

void Motion::prepare(double newSampleRate)
{
    sampleRate = newSampleRate;
    controls.prepare(sampleRate);
    lfo.prepare(sampleRate);
}

void Motion::start(const Note& note, const InstrumentSound& sound, RandomStream forLfo)
{
    controls.jumpTo(sound);
    glide.jumpTo(note);
    sweep.start();
    lfo.start(controls, forLfo);

    nextWave = &sound.wave();
    waveChoice.jumpTo(nextWave);
    nextPulse = sound.pulse();
    pulse.jumpTo(nextPulse);
    subOctave.jumpTo(controls.choice<int>(Control::subOctave));
    for (std::size_t type = 0; type < filterTypes; ++type)
        typeShares[type] = isChosen(type) ? 1 : 0;

    chord = chordNotes(controls.choice<Chord>(Control::chord));
    rollNotesPerStep = sound.chosenAmount(Control::roll);
    roll.start();
    oscillatorCount = rollNotesPerStep > 0 ? 1 : chord.size();
    movePitches(true, true, [](MovingPitch&, const MovingPitch::Wanted&) {});
}

void Motion::aimAt(const InstrumentSound& sound, double framesPerStep)
{
    controls.aimAt(sound);
    nextWave = &sound.wave();
    if (nextWave->kind == Wave::Kind::pulse) // Otherwise a pulse that fades out keeps its width.
        nextPulse = sound.pulse();
    lfo.aimAt(controls, framesPerStep);
    glide.setSpeed(1 / (controls[Control::glideTime] * framesPerStep));
    sweep.setSpeed(1000 / (controls[Control::sweepTime] * sampleRate));
    roll.setSpeed(rollNotesPerStep / framesPerStep);
}

int Motion::framesInNextTick() const
{
    const double swapStep = 1 / (swapSeconds * sampleRate);
    int frames = std::min({
        glide.framesUntilEnd(),
        lfo.framesUntilJump(),
        waveChoice.framesUntilTurn(nextWave, swapStep),
        pulse.framesUntilEnd(nextPulse, 1 / (widthSeconds * sampleRate)),
        subOctave.framesUntilTurn(controls.choice<int>(Control::subOctave), swapStep),
        subPitch.framesUntilFaded(sampleRate),
    });
    if (rollNotesPerStep > 0)
        frames = std::min(frames, roll.framesUntil(roll.passed() + 1));
    for (const MovingPitch& pitch : oscillators())
        frames = std::min(frames, pitch.framesUntilFaded(sampleRate));
    const double chosenShare = typeShares[controls.choice<std::size_t>(Control::filterType)];
    return std::min(frames, framesUntilEnd(1 - chosenShare, 1 / (typeSeconds * sampleRate)));
}

void Motion::moveOn(int frames)
{
    controls.moveOn(frames);
    glide.move(frames);
    sweep.move(frames);
    lfo.moveOn(frames);

    const double swapStep = frames / (swapSeconds * sampleRate);
    const bool waveComesIn = waveChoice.follow(nextWave, swapStep);
    if (waveComesIn)
        pulse.jumpTo(nextPulse);
    else if (wave().kind == Wave::Kind::pulse)
        pulse.follow(nextPulse, frames / (widthSeconds * sampleRate));
    const bool subComesIn = subOctave.follow(controls.choice<int>(Control::subOctave), swapStep);
    for (std::size_t type = 0; type < filterTypes; ++type)
        typeShares[type] = stepped(typeShares[type], isChosen(type) ? 1 : 0, frames / (typeSeconds * sampleRate));

    const MovingPitch::Shares shares = MovingPitch::sharesIn(frames, sampleRate);
    movePitches(waveComesIn, subComesIn,
        [&](MovingPitch& pitch, const MovingPitch::Wanted& wanted) { pitch.follow(wanted, shares); });
    roll.move(frames);
}

/// Those that come in jump to their pitch, because they are silent at that moment. The others move.
template <typename Move>
void Motion::movePitches(bool waveComesIn, bool subComesIn, Move move)
{
    constexpr double noLimit = std::numeric_limits<double>::infinity();
    const double tune = controls[Control::tune] + controls[Control::fineTune] / 100;
    const double typed = glide.hertz() / sampleRate
        * ratioOf(tune + controls[Control::sweepToPitch] * sweepLevel() + lfo.semitones());
    const auto change = [&](MovingPitch& pitch, bool comesIn, const MovingPitch::Wanted& wanted) {
        if (comesIn)
            pitch.jumpTo(wanted);
        else
            move(pitch, wanted);
    };

    const double highest = wave().table ? WaveTable::highestPitch / wave().loopsPerCycle : noLimit;
    for (std::size_t index = 0; index < oscillatorCount; ++index) {
        const bool isRolling = rollNotesPerStep > 0;
        const std::size_t place = isRolling ? static_cast<std::size_t>(roll.passed()) % chord.size() : index;
        const double rollNote = isRolling ? chord[place] : 0;
        change(chordPitches[index], waveComesIn, {typed * ratioOf(chord[place]), tune, rollNote, highest});
    }
    change(subPitch, subComesIn, {typed, tune, 0, WaveTable::highestPitch / loopsOfSub()});
    change(typedPitch, waveComesIn, {typed, tune, 0, noLimit});
}

bool Motion::isChosen(std::size_t filterType) const
{
    return filterType == controls.choice<std::size_t>(Control::filterType);
}

WaveSource Motion::sourceFor(const WaveSource& ofPulse) const
{
    if (wave().kind == Wave::Kind::pulse)
        return ofPulse;
    return {wave().table ? &*wave().table : nullptr, wave().loopsPerCycle};
}

double Motion::loopsOfSub() const
{
    return std::exp2(-subOctave.now());
}

double Motion::sweepLevel() const
{
    return std::pow(0.001, sweep.now());
}

double Motion::levelWithSub() const
{
    // The sub and the chord notes add up to about the same loudness as the wave alone.
    const double subLevel = controls[Control::subLevel] / 100;
    return 1 / std::sqrt(1 + subLevel * subLevel);
}

double Motion::waveGain() const
{
    const double each = wave().table ? 1 / std::sqrt(static_cast<double>(oscillatorCount)) : 1;
    return levelWithSub() * each * waveChoice.loudness();
}

double Motion::subGain() const
{
    return levelWithSub() * controls[Control::subLevel] / 100 * subOctave.loudness();
}

double Motion::cutoff() const
{
    const ControlInfo& knob = controlInfo(Control::cutoff);
    const double highest = std::min(knob.highest, WaveTable::highestPitch * sampleRate);
    const double octaves = controls[Control::sweepToCutoff] * sweepLevel() + lfo.octaves();
    return std::clamp(controls[Control::cutoff] * std::exp2(octaves), knob.lowest, highest);
}

Motion::Gains Motion::sideGains() const
{
    using std::numbers::pi;
    // Equal power, so a sound is as loud at the sides as in the middle. In the middle both gains are 1.
    const double side = std::clamp(controls[Control::pan] / 100 + lfo.pan(), -1.0, 1.0);
    const double angle = (side + 1) * pi / 4;
    const double atSides = std::numbers::sqrt2 * glide.loudness() * controls[Control::volume] * lfo.loudness();
    return {atSides * std::cos(angle), atSides * std::cos(pi / 2 - angle)};
}

} // namespace iconsequence
