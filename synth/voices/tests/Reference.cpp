#include "synth/voices/tests/Reference.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

namespace iconsequence::measure {

namespace {

constexpr double topPitch = 0.45; ///< In cycles per sample.

double velocityOf(const Note& note)
{
    return note.velocity.value() / 127.0;
}

} // namespace

Values::Values()
{
    for (const ControlInfo& info : controlTable())
        (*this)[info.control] = info.defaultValue;
}

Settings Values::settings() const
{
    Settings settings;
    for (const ControlInfo& info : controlTable())
        settings[std::string(info.id)].value = toStore(info, (*this)[info.control]);
    return settings;
}

/// The share of the way that something with this time constant goes in one sample.
double Reference::shareIn(double ms) const
{
    return 1 - std::exp(-1 / (ms * framesPerMs));
}

double Reference::wantedTune() const
{
    return wanted[Control::tune] + 0.01 * wanted[Control::fineTune];
}

void Reference::moveStraight(double& value, double target, double ms) const
{
    const double step = 1 / (ms * framesPerMs);
    value = std::clamp(target, value - step, value + step);
    if (std::abs(target - value) < 1e-9)
        value = target;
}

Reference::Reference(const Values& settings, const Note& firstNote, std::uint64_t seed, double rateToUse)
    : rate(rateToUse)
    , framesPerMs(rate / 1000)
    , note(firstNote)
    , firstSeed(seed)
    , newest(settings)
    , wanted(settings)
    , played(settings)
    , hertzFrom(hertzOf(note.pitch))
    , hertzTo(hertzFrom)
    , velocityFrom(velocityOf(note))
    , velocityTo(velocityFrom)
    , lfoNoise(2 * seed + 1)
    , wave(static_cast<int>(settings[Control::waveform]))
    , width(hasWidth(static_cast<Waveform>(wave)) ? settings[Control::width] : 50)
    , widthBefore(width)
    , nextWidth(width)
    , subOctave(static_cast<int>(settings[Control::subOctave]))
    , chord(chordNotes(static_cast<Chord>(static_cast<int>(settings[Control::chord]))))
    , ownPitches(note.arp)
    , noise(2 * seed)
{
    lfoForPitch = lfoForOthers = shape(0, 0);
    amounts[static_cast<std::size_t>(wanted[Control::lfoTarget])] = wanted[Control::lfoAmount] / 100;
    typeShares[static_cast<std::size_t>(wanted[Control::filterType])] = 1;
    waveComesIn = subComesIn = true;
    countForLoudness = static_cast<double>(wavesWanted(arpeggioPitches()));
}

void Reference::set(const Values& settings)
{
    newest = settings;
    takeSettings();
    for (Reference& pitch : ringing)
        pitch.set(settings);
}

/// In a run, each pitch keeps the envelope and the Length with which it began. When its turn is over, it also stays
/// where it is.
void Reference::takeSettings()
{
    const Values before = std::exchange(wanted, newest);
    const auto keep = [&](std::initializer_list<Control> controls) {
        for (const Control control : controls)
            wanted[control] = before[control];
    };
    if (stays)
        keep({Control::arpeggio, Control::arpeggio2, Control::arpeggio3, Control::arpeggio4, Control::arpeggio5,
            Control::arpeggioSpeed});
    if (takesTurns())
        keep({Control::attack, Control::decay, Control::sustain, Control::release, Control::lengthSync,
            Control::lengthMs, Control::lengthSteps});
}

bool Reference::takesTurns() const
{
    return pitchesPerStep() > 0 && arpeggioPitches().size() > 1;
}

void Reference::release()
{
    isReleased = isLetGo = true;
    stays = takesTurns();
}

/// Everything starts again as with a new note, but a glide and the run go on. The pitch before rings out.
void Reference::beginNextPitch()
{
    std::vector<Reference> before = std::exchange(ringing, {});
    before.push_back(*this);
    before.back().release();

    constexpr std::uint64_t slots = trackCount * stepCount;
    const std::uint64_t nextTurn = turn + 1;
    Reference next(newest, note, firstSeed + nextTurn * slots, rate);
    next.firstSeed = firstSeed;
    next.hertzFrom = hertzFrom;
    next.velocityFrom = velocityFrom;
    next.slid = slid;
    next.slideFrom = slideFrom;
    next.arpeggiated = arpeggiated;
    next.turn = nextTurn;
    next.ringing = std::move(before);
    *this = std::move(next);
}

void Reference::glideTo(const Note& next)
{
    note = next;
    hertzFrom = std::lerp(hertzFrom, hertzTo, slid);
    velocityFrom = std::lerp(velocityFrom, velocityTo, slid);
    slideFrom = arpeggioPitches();
    ownPitches = note.arp;
    hertzTo = hertzOf(note.pitch);
    velocityTo = velocityOf(note);
    slid = 0;
    heldFrames = heldSteps = 0;
    takeSettings();
}

Reference::Sample Reference::next(double framesPerStep)
{
    constexpr double roundingError = 1e-6;
    if (!takesTurns()) {
        arpeggiated = 0;
        turn = 0;
    } else if (!isLetGo) {
        if (arpeggiated + roundingError >= static_cast<double>(turn + 1))
            beginNextPitch();
        arpeggiated += pitchesPerStep() / framesPerStep;
    }
    Sample together = nextOfPitch(framesPerStep);
    for (Reference& pitch : ringing) {
        const auto [left, right] = pitch.nextOfPitch(framesPerStep);
        together.left += left;
        together.right += right;
    }
    return together;
}

Reference::Sample Reference::nextOfPitch(double framesPerStep)
{
    letGoWhenTimeIsOver(framesPerStep);
    moveControls();
    slid = std::min(1.0, slid + 1 / (played[Control::glideTime] * framesPerStep));
    swept += 1 / (played[Control::sweepTime] * framesPerMs);
    moveLfo(framesPerStep);

    const double tone = filtered(nextTone());
    const double volumeAmount = amounts[static_cast<std::size_t>(LfoTarget::volume)];
    const double sign = volumeAmount < 0 ? -1 : 1;
    const double tremolo = 1 - std::abs(volumeAmount) * (1 - sign * lfoForOthers) / 2;
    const double gain =
        tone * nextLevel() * std::lerp(velocityFrom, velocityTo, slid) * played[Control::volume] * tremolo
        * played[Control::soundVolume];
    const double panAmount = amounts[static_cast<std::size_t>(LfoTarget::pan)];
    const double side = std::clamp(played[Control::pan] / 100 + panAmount * lfoForOthers, -1.0, 1.0);
    const double angle = (side + 1) * std::numbers::pi / 4;
    return {std::numbers::sqrt2 * gain * std::cos(angle), std::numbers::sqrt2 * gain * std::sin(angle)};
}

void Reference::moveControls()
{
    const double share = shareIn(5);
    for (const ControlInfo& info : controlTable()) {
        double& value = played[info.control];
        const double target = wanted[info.control];
        switch (info.control) {
        case Control::subLevel:
        case Control::resonance:
        case Control::sustain:
        case Control::sweepToPitch:
        case Control::sweepToCutoff:
        case Control::volume:
        case Control::pan:
        case Control::soundVolume:
            value += share * (target - value);
            break;
        case Control::cutoff: // In octaves.
            value *= std::pow(target / value, share);
            break;
        default: // Speeds and choices. Tune, Fine, the wave, the sub, the type and the amount are smoothed where they act.
            value = target;
        }
    }
    for (std::size_t type = 0; type < typeShares.size(); ++type)
        moveStraight(typeShares[type], type == static_cast<std::size_t>(wanted[Control::filterType]) ? 1 : 0, 10);
}

void Reference::moveLfo(double framesPerStep)
{
    const std::size_t length = static_cast<std::size_t>(played[Control::lfoSteps]);
    const double speed = played[Control::lfoSync] > 0
        ? 1 / (controlInfo(Control::lfoSteps).choices[length].amount * framesPerStep)
        : played[Control::lfoHz] / rate;
    const double value = shape(lfoCycles, lfoCycles + speed / 2);
    lfoCycles += speed;

    const double quick = shareIn(1);
    const double slow = shareIn(5);
    lfoForPitch += quick * (value - lfoForPitch);
    lfoForOthers += slow * (value - lfoForOthers);
    for (std::size_t target = 0; target < amounts.size(); ++target) {
        const bool isChosen = target == static_cast<std::size_t>(wanted[Control::lfoTarget]);
        amounts[target] += slow * ((isChosen ? wanted[Control::lfoAmount] / 100 : 0) - amounts[target]);
    }
}

/// Jumps are on the first sample that begins at or after them.
double Reference::shape(double cycle, double middle) const
{
    constexpr double roundingError = 1e-6;
    const double whole = std::floor(cycle + roundingError);
    switch (static_cast<LfoShape>(static_cast<int>(wanted[Control::lfoShape]))) {
    case LfoShape::sine:
        return std::sin(2 * std::numbers::pi * middle);
    case LfoShape::ramp:
        return 1 - 2 * (middle - whole);
    case LfoShape::square:
        return cycle + roundingError - whole < 0.5 ? 1 : -1;
    case LfoShape::random:
        return lfoNoise.at(static_cast<std::uint64_t>(whole));
    case LfoShape::count:
        break;
    }
    return 0;
}

void Reference::moveWave()
{
    const auto follow = [this](int& playing, double& share, bool& comesIn, double wish) {
        const int next = static_cast<int>(wish);
        if (share == 0 && playing != next) {
            playing = next;
            comesIn = true;
        }
        moveStraight(share, playing == next ? 1 : 0, 5);
    };
    follow(wave, waveShare, waveComesIn, wanted[Control::waveform]);
    follow(subOctave, subShare, subComesIn, wanted[Control::subOctave]);
}

/// A wave fades from one width to the next in 10 ms, and does not take another one before the end. While it goes out for
/// another wave, it keeps its width.
void Reference::moveWidth()
{
    if (wanted[Control::waveform] == wave)
        nextWidth = hasWidth(static_cast<Waveform>(wave)) ? wanted[Control::width] : 50;
    if (waveComesIn) {
        width = widthBefore = nextWidth;
        shareOfWidthBefore = 0;
    } else if (shareOfWidthBefore == 0) {
        widthBefore = width;
        shareOfWidthBefore = width == nextWidth ? 0 : 1;
        width = nextWidth;
    }
    moveStraight(shareOfWidthBefore, 0, 10);
}

/// A pitch is in cycles of the note per sample, with Tune, Fine and the arpeggio where they are going.
void Reference::moveOscillator(
    Oscillator& oscillator, double pitch, double arpeggio, double highest, bool comesIn)
{
    const double tuneShare = shareIn(5);
    const double arpeggioShare = shareIn(1);
    const double tune = wantedTune();
    const bool isTooHigh = pitch > highest;
    if (comesIn) {
        oscillator.loudness = isTooHigh ? 0 : 1;
        oscillator.isAway = isTooHigh;
        oscillator.pitch = pitch;
        oscillator.tune = tune;
        oscillator.arpeggio = arpeggio;
    }
    const bool isSilent = oscillator.loudness == 0;
    if (isTooHigh) {
        if (isSilent)
            oscillator.pitch = pitch;
        moveStraight(oscillator.loudness, 0, 5);
        oscillator.isAway = true;
    } else {
        if (isSilent || oscillator.isAway) {
            oscillator.tune = tune + (isSilent ? 0 : 12 * std::log2(oscillator.pitch / pitch));
            oscillator.arpeggio = arpeggio;
        }
        oscillator.isAway = false;
        oscillator.tune += tuneShare * (tune - oscillator.tune);
        oscillator.arpeggio += arpeggioShare * (arpeggio - oscillator.arpeggio);
        const double behind = oscillator.tune - tune + oscillator.arpeggio - arpeggio;
        oscillator.pitch = std::min(highest, pitch * std::exp2(behind / 12));
        moveStraight(oscillator.loudness, 1, 5);
    }
    oscillator.cycles += oscillator.pitch;
}

/// The settings of now count. In a glide, the first pitch slides to the first one, the second to the second, and so on.
std::vector<double> Reference::arpeggioPitches() const
{
    std::vector<double> pitches;
    if (!ownPitches && wanted[Control::arpeggio] == 0)
        return pitches;
    const auto add = [&](double pitch) {
        const std::size_t place = pitches.size();
        pitches.push_back(place < slideFrom.size() ? std::lerp(slideFrom[place], pitch, slid) : pitch);
    };
    for (std::size_t place = 0; place < ArpPitches::count; ++place) {
        const double set = place == 0 ? 0 : wanted[*findControl("arpeggio_" + std::to_string(place + 1))];
        if (ownPitches && ownPitches->at(place))
            add(*ownPitches->at(place));
        else if (!ownPitches && set >= -24)
            add(set);
    }
    return pitches;
}

double Reference::pitchesPerStep() const
{
    return controlInfo(Control::arpeggioSpeed).choices[static_cast<std::size_t>(wanted[Control::arpeggioSpeed])].amount;
}

/// "All at once" plays the pitches of the arpeggiator in place of the chord, and one alone is no chord.
bool Reference::isAllAtOnce(const std::vector<double>& pitches) const
{
    return pitchesPerStep() == 0 && pitches.size() > 1;
}

std::size_t Reference::wavesWanted(const std::vector<double>& pitches) const
{
    return isAllAtOnce(pitches) ? pitches.size() : chord.size();
}

double Reference::playOscillator(const Oscillator& oscillator, const WaveSource& source, double loops)
{
    const double place = oscillator.cycles * loops;
    const WaveLayer& layer = source.table->layerFor(oscillator.pitch * loops);
    return oscillator.loudness * static_cast<double>(source.at(layer, place - std::floor(place)));
}

double Reference::playWave(const Oscillator& oscillator) const
{
    const auto waveform = static_cast<Waveform>(wave);
    const double loops = waveOf(waveform).loopsPerCycle;
    const double now = playOscillator(oscillator, sourceOf(waveform, width).source, loops);
    if (shareOfWidthBefore == 0)
        return now;
    const double before = playOscillator(oscillator, sourceOf(waveform, widthBefore).source, loops);
    return std::lerp(now, before, shareOfWidthBefore);
}

/// The waves that sound together. One that is not wanted any more fades out like one that is too high.
double Reference::nextWaves(double typed, const std::vector<double>& pitches, double moved)
{
    const Wave& source = waveOf(static_cast<Waveform>(wave));
    const double highest =
        source.table ? topPitch / source.loopsPerCycle : std::numeric_limits<double>::infinity();
    const std::size_t count = wavesWanted(pitches);
    moveStraight(countForLoudness, static_cast<double>(count), 1.25);
    double waves = 0;
    for (std::size_t index = 0; index < oscillators.size(); ++index) {
        Oscillator& oscillator = oscillators[index];
        const bool isWanted = index < count;
        if (isWanted && !oscillator.isPlaying)
            oscillator.cycles = static_cast<double>(index) / (isAllAtOnce(pitches) ? 5 : 4)
                + wanted[Control::waveStart] / 100;
        oscillator.isPlaying = isWanted || (oscillator.isPlaying && oscillator.loudness > 0);
        if (!oscillator.isPlaying)
            continue;
        const double semitones = isAllAtOnce(pitches) && isWanted ? pitches[index]
            : isWanted                                            ? chord[index] + moved
                                                                  : 0;
        moveOscillator(
            oscillator, typed * std::exp2(semitones / 12), semitones, isWanted ? highest : 0, waveComesIn);
        if (source.table)
            waves += playWave(oscillator) / std::sqrt(countForLoudness);
    }
    return source.table ? waves : nextNoise(source);
}

double Reference::nextTone()
{
    moveWave();
    moveWidth();
    const double pitchAmount = amounts[static_cast<std::size_t>(LfoTarget::pitch)];
    const double semitones = wantedTune() + played[Control::sweepToPitch] * std::pow(0.001, swept)
        + 12 * std::pow(pitchAmount, 3) * lfoForPitch;
    const double typed = std::lerp(hertzFrom, hertzTo, slid) * std::exp2(semitones / 12) / rate;

    const std::vector<double> pitches = arpeggioPitches();
    const double moved = pitches.empty() ? 0 : pitches[static_cast<std::size_t>(turn % pitches.size())];
    const double waves = nextWaves(typed, pitches, moved);
    ++samples;
    const double root = typed * std::exp2(moved / 12);
    moveOscillator(typedNote, root, moved, std::numeric_limits<double>::infinity(), waveComesIn);

    const double subLoops = std::exp2(-subOctave);
    moveOscillator(sub, root, moved, topPitch / subLoops, subComesIn);
    waveComesIn = subComesIn = false;
    const double level = played[Control::subLevel] / 100;
    const double low = playOscillator(sub, pulseOf(50), subLoops);
    return (waves * waveShare + level * low * subShare) / std::sqrt(1 + level * level);
}

double Reference::nextNoise(const Wave& source)
{
    const double hiss = 0.5 * std::sqrt(3.0) * noise.at(samples);
    if (source.kind == Wave::Kind::hiss)
        return hiss;
    if (source.kind == Wave::Kind::crunch) {
        const auto crunchAt = [&](double percent) {
            const double cycle = std::floor(typedNote.cycles);
            const double place = cycle + bent(typedNote.cycles - cycle, percent / 100);
            return noise.at(static_cast<std::uint64_t>(place * 16)) < 0 ? -0.5 : 0.5;
        };
        return std::lerp(crunchAt(width), crunchAt(widthBefore), shareOfWidthBefore);
    }
    const double ms = static_cast<double>(samples) / framesPerMs;
    const double ramp = ms / 11 - std::floor(ms / 11);
    return hiss * (1 - std::max(0.0, 1 - ms / 55) * ramp);
}

double Reference::filtered(double in)
{
    const double octaves = played[Control::sweepToCutoff] * std::pow(0.001, swept)
        + 4 * amounts[static_cast<std::size_t>(LfoTarget::cutoff)] * lfoForOthers;
    const double cutoff =
        std::clamp(played[Control::cutoff] * std::exp2(octaves), 20.0, std::min(18000.0, topPitch * rate));
    const double q = 0.7071 * std::pow(28.28, played[Control::resonance] / 100);
    const double driven = in * std::sqrt(0.7071 / q);

    // The trapezoidal state variable filter.
    const double g = std::tan(std::numbers::pi * cutoff / rate);
    const double band = (first + g * (driven - second)) / (1 + g * (g + 1 / q));
    const double low = second + g * band;
    first = 2 * band - first;
    second = 2 * low - second;
    const double high = driven - band / q - low;
    return low * typeShares[0] + band * typeShares[1] + high * typeShares[2];
}

void Reference::letGoWhenTimeIsOver(double framesPerStep)
{
    constexpr double roundingError = 1e-6; ///< In samples.
    constexpr double nearest = 0.5 - roundingError;
    const ControlInfo& inMs = controlInfo(Control::lengthMs);
    const double steps =
        controlInfo(Control::lengthSteps).choices[static_cast<std::size_t>(wanted[Control::lengthSteps])].amount;
    const bool isOver = wanted[Control::lengthSync] > 0
        ? steps > 0 && (steps - heldSteps) * framesPerStep < nearest
        : !isOff(inMs, wanted[inMs.control]) && wanted[inMs.control] * framesPerMs - heldFrames < roundingError;
    isReleased = isReleased || isOver;
    heldFrames += 1;
    heldSteps += 1 / framesPerStep;
}

double Reference::nextLevel()
{
    const auto factor = [&](Control time) { return std::pow(0.001, 1 / (played[time] * framesPerMs)); };
    if (isReleased)
        fade *= factor(Control::release);
    else if (rise < 1)
        rise = std::min(1.0, rise + 1 / (played[Control::attack] * framesPerMs));
    else
        fall *= factor(Control::decay);
    return rise * std::lerp(fall, 1.0, played[Control::sustain] / 100) * fade;
}

} // namespace iconsequence::measure
