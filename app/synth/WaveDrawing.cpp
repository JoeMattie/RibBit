#include "WaveDrawing.h"
#include "../shell/AppContext.h"
#include "ToText.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

WaveDrawing::WaveDrawing(AppContext& context, OpenInstrument& openInstrument)
    : editor(context.editor), workspace(context.workspace), instrument(openInstrument)
{
}

bool WaveDrawing::canBegin() const
{
    return instrument.canChange(controlInfo(Control::waveform));
}

void WaveDrawing::begin()
{
    if (!canBegin() || instrument.refusesDrawing())
        return;
    cancel();
    const auto place = *instrument.oscillatorHere();
    begun = Begun{place, *instrument.waveOf(place), instrument.keepStill(controlInfo(Control::waveform))};
    onBeginOrEnd();
}

bool WaveDrawing::isDrawing(const OpenInstrument::Setting& wave, const Begun& since)
{
    const auto* drawn = wave.drawnWave ? std::get_if<DrawnWave>(&*wave.drawnWave) : nullptr;
    return drawn != nullptr && drawn->name.empty() && wave.value == ControlValue{std::string{drawnWaveform}}
        && wave != since.before;
}

bool WaveDrawing::hasWave() const
{
    const auto wave = begun ? instrument.waveOf(begun->place) : std::nullopt;
    return wave && isDrawing(*wave, *begun);
}

bool WaveDrawing::add(const WaveStroke& stroke)
{
    auto points = stroke.wave();
    if (!begun || points.empty())
        return false;
    const auto stepBefore = editor.undoStepNumber();
    instrument.putWave(begun->place, {std::string{drawnWaveform}, DrawnWave{{}, std::move(points)}});
    const auto step = editor.undoStepNumber();
    if (step && step != stepBefore && !workspace.hasOpenTake()) // Or else recorded notes are in the same step.
        begun->strokes.push_back(*step);
    return true;
}

Status WaveDrawing::save(const juce::String& name, OwnPresetNumber toReplace)
{
    if (!hasWave())
        return Done{};
    auto setting = *instrument.waveOf(begun->place);
    auto& wave = std::get<DrawnWave>(*setting.drawnWave);
    wave.name = name.toStdString();
    if (auto kept = instrument.saveWave(wave, toReplace); !kept)
        return kept;
    const auto drawing = *std::exchange(begun, std::nullopt); // From here on, a change of the song ends nothing.
    takeBackStrokes(drawing);
    instrument.putWave(drawing.place, setting);
    onBeginOrEnd();
    return Done{};
}

void WaveDrawing::cancel()
{
    if (!begun)
        return;
    const bool isOutOfView = isWaiting() && hasWave();
    const auto drawing = *std::exchange(begun, std::nullopt);
    takeBackStrokes(drawing);
    // Something else was changed between two strokes, and that stays.
    if (const auto wave = instrument.waveOf(drawing.place); wave && isDrawing(*wave, drawing)) {
        const auto step = editor.undoStepNumber();
        instrument.restoreWave(drawing.place, drawing.before);
        if (step && workspace.isArmed())
            editor.foldCancellationInto(*step, drawing.strokes);
    }
    onBeginOrEnd();
    if (isOutOfView)
        workspace.say("The wave that you were drawing is gone, because it had no name yet.");
}

void WaveDrawing::takeBackStrokes(const Begun& drawing)
{
    if (workspace.hasOpenTake()) // Undo would end the recording.
        return;
    workspace.holdTogether(); // Or else Undo writes a note that waits for its chord, and takes that back.
    while (const auto step = editor.undoStepNumber()) {
        if (std::ranges::find(drawing.strokes, *step) == drawing.strokes.end())
            return;
        workspace.undo();
        if (editor.undoStepNumber() == step)
            return;
    }
}

void WaveDrawing::followSong()
{
    if (begun && (!instrument.isStillOn(std::optional{begun->place}) || !canBegin()))
        cancel();
    const auto isCoveredNow = begun && instrument.isInNote(controlInfo(Control::waveform));
    if (std::exchange(isCovered, isCoveredNow) != isCoveredNow && begun)
        onBeginOrEnd();
}

juce::String WaveDrawing::suggestName() const
{
    std::vector<std::string> taken;
    for (const auto& sound : editor.song().instruments)
        for (size_t oscillator = 0; oscillator <= sound.otherOscillators.size(); ++oscillator)
            if (const auto* drawn = drawnWaveIn(settingsOf(sound, oscillator)))
                taken.push_back(drawn->name);
    for (int number = 1;; ++number) {
        const auto name = "Mine " + juce::String(number);
        const auto isTaken = [&](const auto& other) { return isSameName(other, name.toStdString()); };
        const auto id = idOfOwnWave(name.toStdString());
        if (std::ranges::none_of(taken, isTaken) && !instrument.waves().problemWith(id) &&
            instrument.waves().ownNumber(id) == 0)
            return name;
    }
}

} // namespace iconsequence
