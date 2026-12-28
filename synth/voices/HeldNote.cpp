#include "synth/voices/HeldNote.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace iconsequence {

void HeldNote::start(const NoteStart& start, const InstrumentSound& ofSlot, std::uint64_t firstSeed)
{
    sound = ofSlot;
    number = start.note.instrument;
    seed = firstSeed;
    stepsLate = start.stepsLate;
    fader.reset();
    note = PlayedNote(start.note, ofSlot);
    turns = 0;
    framesSinceChange = 0;
    stepLength = start.framesPerStep;
    isAimed = false;
    takeInChanges();
}

void HeldNote::glideTo(const Note& next)
{
    beginChange();
    note.glideTo(next);
}

void HeldNote::changeChord(const ArpPitches& chord)
{
    beginChange();
    note.changeChord(chord);
}

void HeldNote::follow(const InstrumentSound* inSlot, double framesPerStep)
{
    if (!sound || hasLeftSong())
        return;
    if (!inSlot)
        return end();
    const bool settingsChange = inSlot->identity() == sound->identity() && *inSlot != *sound;
    if (!settingsChange && stepLength == framesPerStep)
        return;
    beginChange();
    if (settingsChange)
        sound = *inSlot;
    stepLength = framesPerStep;
}

void HeldNote::leaveSong(float faderOfTrack)
{
    if (sound && !fader)
        fader = faderOfTrack;
}

void HeldNote::beginChange()
{
    turns = turnsNow();
    note = noteNow();
    framesSinceChange = 0;
    isAimed = false;
}

void HeldNote::takeInChanges()
{
    if (!sound || isAimed)
        return;
    isAimed = true;
    note.aimAt(*sound, stepLength);
    pitchesPerStep = sound->chosenAmount(Control::arpeggioSpeed);
    if (!takesTurns())
        turns = 0;
}

double HeldNote::turnsNow() const
{
    return takesTurns() ? turns + static_cast<double>(framesSinceChange) * pitchesPerStep / stepLength : 0;
}

PlayedNote HeldNote::noteNow() const
{
    PlayedNote now = note;
    now.moveOn(static_cast<int>(std::min<std::int64_t>(framesSinceChange, std::numeric_limits<int>::max())));
    return now;
}

std::int64_t HeldNote::framesUntilNextPitch() const
{
    constexpr double roundingError = 1e-6; // In samples.
    const double turnsToGo = static_cast<double>(note.arpeggio().turnsBefore() + 1) - turns;
    const double exact = turnsToGo * stepLength / pitchesPerStep;
    return std::max<std::int64_t>(0, static_cast<std::int64_t>(std::ceil(exact - roundingError)) - framesSinceChange);
}

void HeldNote::startOn(Voice& voice) const
{
    constexpr std::uint64_t seedsOfFirstPitches = trackCount * stepCount;
    const std::uint64_t turn = note.arpeggio().turnsBefore();
    const double lateInRun = takesTurns() ? (turnsNow() - static_cast<double>(turn)) / pitchesPerStep : 0;
    voice.start(noteNow(), number, *sound, seed + turn * seedsOfFirstPitches, stepsLate + lateInRun);
    voice.follow(&*sound, stepLength);
    if (fader)
        voice.leaveSong(*fader);
}

} // namespace iconsequence
