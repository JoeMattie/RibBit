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
    cancel();
    if (!canBegin() || workspace.refusesWhileArmed()) // An automation note has no room for a drawing.
        return;
    const auto place = *instrument.oscillatorHere();
    begun = Begun{place, *instrument.wavesOf(place)};
    onBeginOrEnd();
}

bool WaveDrawing::isDrawing(const OpenInstrument::Waves& waves, const Begun& since)
{
    const auto* drawn = waves.drawn ? std::get_if<DrawnWave>(&*waves.drawn) : nullptr;
    return drawn != nullptr && drawn->name.empty() && waves.chosen == ControlValue{std::string{drawnWaveform}}
        && waves != since.before;
}

bool WaveDrawing::hasWave() const
{
    const auto waves = begun ? instrument.wavesOf(begun->place) : std::nullopt;
    return waves && isDrawing(*waves, *begun);
}

bool WaveDrawing::add(const WaveStroke& stroke)
{
    auto points = stroke.wave();
    if (!begun || points.empty())
        return false;
    const auto stepBefore = editor.undoStepNumber();
    instrument.putWaves(begun->place, {std::string{drawnWaveform}, DrawnWave{{}, std::move(points)}});
    const auto step = editor.undoStepNumber();
    if (step && step != stepBefore && !workspace.hasOpenTake()) // Or else recorded notes are in the same step.
        begun->strokes.push_back(*step);
    return true;
}

void WaveDrawing::save(const juce::String& name)
{
    if (!hasWave())
        return;
    const auto drawing = *std::exchange(begun, std::nullopt); // From here on, a change of the song ends nothing.
    auto waves = *instrument.wavesOf(drawing.place);
    std::get<DrawnWave>(*waves.drawn).name = name.toStdString();
    takeBackStrokes(drawing);
    instrument.putWaves(drawing.place, waves);
    onBeginOrEnd();
}

void WaveDrawing::cancel()
{
    if (!begun)
        return;
    const auto drawing = *std::exchange(begun, std::nullopt);
    takeBackStrokes(drawing);
    // Something else was changed between two strokes, and that stays.
    if (const auto waves = instrument.wavesOf(drawing.place); waves && isDrawing(*waves, drawing))
        instrument.putWaves(drawing.place, drawing.before);
    onBeginOrEnd();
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
        if (std::ranges::none_of(taken, [&](const auto& other) { return isSameName(other, name.toStdString()); }))
            return name;
    }
}

} // namespace iconsequence
