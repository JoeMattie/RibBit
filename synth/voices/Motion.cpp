#include "synth/voices/Motion.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

namespace iconsequence {

namespace {

constexpr double swapSeconds = 0.005; // To fade an old wave out, and again to fade the new one in.
constexpr double typeSeconds = 0.01;
constexpr double widthSeconds = 0.01;
constexpr double secondsForOnePitchMore = 0.00125;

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
    framesOfShares = 0;
}

void Motion::start(const Note& note, const OscillatorSound& sound, RandomStream forLfo)
{
    controls.jumpTo(sound);
    glide.jumpTo(note);
    sweep.start();
    moveSweep(0);
    lfo.start(controls, forLfo);

    nextWave = &sound.wave();
    waveChoice.jumpTo(nextWave);
    nextSource = sound.source();
    sources.jumpTo(nextSource);
    subOctave.jumpTo(controls.choice<int>(Control::subOctave));
    for (std::size_t type = 0; type < filterTypes; ++type)
        typeShares[type] = isChosen(type) ? 1 : 0;

    chord = chordNotes(controls.choice<Chord>(Control::chord));
    rollNotesPerStep = sound.chosenAmount(Control::roll);
    roll.start();
    arpeggio.start(note, controls);
    countForGain = static_cast<double>(pitchesWanted());
    movePitches(true, true, [](MovingPitch&, const MovingPitch::Wanted&) {});
    workOutGains();
}

void Motion::glideTo(const Note& note)
{
    glide.slideTo(note);
    arpeggio.slideTo(note);
}

void Motion::aimAt(const OscillatorSound& sound, double framesPerStep)
{
    controls.aimAt(sound);
    nextWave = &sound.wave();
    nextSource = sound.source();
    lfo.aimAt(controls, framesPerStep);
    glide.setSpeed(1 / (controls[Control::glideTime] * framesPerStep));
    sweep.setSpeed(1000 / (controls[Control::sweepTime] * sampleRate));
    roll.setSpeed(rollNotesPerStep / framesPerStep);
    arpeggio.aimAt(controls, framesPerStep);
}

int Motion::framesInNextTick() const
{
    const double swapStep = 1 / (swapSeconds * sampleRate);
    int frames = std::min({
        glide.framesUntilEnd(),
        lfo.framesUntilJump(),
        waveChoice.framesUntilTurn(nextWave, swapStep),
        sources.framesUntilEnd(wantedSource(), 1 / (widthSeconds * sampleRate)),
        subOctave.framesUntilTurn(controls.choice<int>(Control::subOctave), swapStep),
        subPitch.framesUntilFaded(sampleRate),
        arpeggio.framesUntilNext(),
        framesUntilEnd(std::abs(static_cast<double>(pitchesWanted()) - countForGain),
            1 / (secondsForOnePitchMore * sampleRate)),
    });
    if (rollNotesPerStep > 0)
        frames = std::min(frames, roll.framesUntil(roll.passed() + 1));
    for (const MovingPitch& pitch : pitches)
        frames = std::min(frames, pitch.framesUntilFaded(sampleRate));
    const double chosenShare = typeShares[controls.choice<std::size_t>(Control::filterType)];
    return std::min(frames, framesUntilEnd(1 - chosenShare, 1 / (typeSeconds * sampleRate)));
}

void Motion::moveOn(int frames)
{
    controls.moveOn(frames);
    glide.move(frames);
    arpeggio.setSlid(glide.progress());
    moveSweep(frames);
    lfo.moveOn(frames);

    const double swapStep = frames / (swapSeconds * sampleRate);
    const bool waveComesIn = waveChoice.follow(nextWave, swapStep);
    if (waveComesIn)
        sources.jumpTo(nextSource);
    else
        sources.follow(wantedSource(), frames / (widthSeconds * sampleRate));
    const bool subComesIn = subOctave.follow(controls.choice<int>(Control::subOctave), swapStep);
    for (std::size_t type = 0; type < filterTypes; ++type)
        typeShares[type] = stepped(typeShares[type], isChosen(type) ? 1 : 0, frames / (typeSeconds * sampleRate));

    countForGain =
        stepped(countForGain, static_cast<double>(pitchesWanted()), frames / (secondsForOnePitchMore * sampleRate));
    if (std::exchange(framesOfShares, frames) != frames)
        sharesOfTick = MovingPitch::sharesIn(frames, sampleRate);
    movePitches(waveComesIn, subComesIn,
        [&](MovingPitch& pitch, const MovingPitch::Wanted& wanted) { pitch.follow(wanted, sharesOfTick); });
    roll.move(frames);
    arpeggio.moveOn(frames);
    workOutGains();
}

/// Those that come in jump to their pitch, because they are silent at that moment. The others move.
template <typename Move>
void Motion::movePitches(bool waveComesIn, bool subComesIn, Move move)
{
    constexpr double noLimit = std::numeric_limits<double>::infinity();
    const double tune = controls[Control::tune] + controls[Control::fineTune] / 100;
    const double typed = glide.hertz() / sampleRate
        * ratioOfNote.of(tune + controls[Control::sweepToPitch] * sweepLevel + lfo.semitones(), ratioOf);
    subLoops = loopsInOctave.of(subOctave.now(), [](double octave) { return std::exp2(-octave); });
    const auto change = [&](MovingPitch& pitch, bool comesIn, const MovingPitch::Wanted& wanted) {
        if (comesIn)
            pitch.jumpTo(wanted);
        else
            move(pitch, wanted);
    };

    moveOscillators(typed, tune, waveComesIn, change);
    const double moved = arpeggio.semitones();
    const double root = typed * ratioOfTurn.of(moved, ratioOf);
    change(subPitch, subComesIn, {root, tune, moved, WaveTable::highestPitch / subLoops});
    change(typedPitch, waveComesIn, {root, tune, moved, noLimit});
}

/// One that is not wanted any more is treated like one that is too high. So it fades out, and it can come back.
template <typename Change>
void Motion::moveOscillators(double typed, double tune, bool waveComesIn, Change change)
{
    const double highest = wave().table ? WaveTable::highestPitch / wave().loopsPerCycle
                                        : std::numeric_limits<double>::infinity();
    const std::size_t wanted = pitchesWanted();
    oscillatorCount = wanted;
    for (std::size_t index = 0; index < pitches.size(); ++index) {
        const bool isWanted = index < wanted;
        if (!isWanted && !waveComesIn && pitches[index].loudness() == 0)
            continue;
        if (!isWanted && !waveComesIn)
            oscillatorCount = index + 1; // Until the end of this tick.
        const double semitones = isWanted ? semitonesOf(index) : 0;
        change(pitches[index], waveComesIn, {typed * ratiosOfPitches[index].of(semitones, ratioOf), tune, semitones,
                                                isWanted ? highest : 0});
    }
}

std::size_t Motion::pitchesWanted() const
{
    if (arpeggio.together() > 1)
        return arpeggio.together();
    return rollNotesPerStep > 0 ? 1 : chord.size();
}

double Motion::semitonesOf(std::size_t oscillator) const
{
    if (arpeggio.together() > 1)
        return arpeggio.semitones(oscillator);
    const std::size_t place =
        rollNotesPerStep > 0 ? static_cast<std::size_t>(roll.passed()) % chord.size() : oscillator;
    return chord[place] + arpeggio.semitones();
}

double Motion::startCycle(std::size_t oscillator) const
{
    const std::size_t places = arpeggio.together() > 1 ? Arpeggio::mostPitches : mostChordNotes;
    return controls[Control::waveStart] / 100 + static_cast<double>(oscillator) / static_cast<double>(places);
}

bool Motion::isChosen(std::size_t filterType) const
{
    return filterType == controls.choice<std::size_t>(Control::filterType);
}

void Motion::moveSweep(int frames)
{
    sweep.move(frames);
    const bool isHeard = controls[Control::sweepToPitch] != 0 || controls[Control::sweepToCutoff] != 0;
    sweepLevel = isHeard ? std::pow(0.001, sweep.now()) : 0;
}

double Motion::cutoff() const
{
    const ControlInfo& knob = controlInfo(Control::cutoff);
    const double highest = std::min(knob.highest, WaveTable::highestPitch * sampleRate);
    const double octaves = controls[Control::sweepToCutoff] * sweepLevel + lfo.octaves();
    return std::clamp(controls[Control::cutoff] * std::exp2(octaves), knob.lowest, highest);
}

void Motion::workOutGains()
{
    using std::numbers::pi;
    // The sub and the chord notes add up to about the same loudness as the wave alone.
    const double withSub = gainWithSub.of(controls[Control::subLevel], [](double percent) {
        const double subLevel = percent / 100;
        return 1 / std::sqrt(1 + subLevel * subLevel);
    });
    const double each = wave().table ? gainOfEach.of(countForGain, [](double count) { return 1 / std::sqrt(count); }) : 1;
    gainOfWave = withSub * each * waveChoice.loudness();
    gainOfSub = withSub * controls[Control::subLevel] / 100 * subOctave.loudness();

    // Equal power, so a sound is as loud at the sides as in the middle. In the middle both gains are 1.
    const auto angleOf = [](double place) { return (place + 1) * pi / 4; };
    const double side = std::clamp(controls[Control::pan] / 100 + lfo.pan(), -1.0, 1.0);
    const double atSides = std::numbers::sqrt2 * glide.loudness() * controls[Control::volume] * lfo.loudness()
        * controls[Control::soundVolume];
    gainsOfSides = {atSides * leftShare.of(side, [&](double to) { return std::cos(angleOf(to)); }),
                    atSides * rightShare.of(side, [&](double to) { return std::cos(pi / 2 - angleOf(to)); })};
}

} // namespace iconsequence
