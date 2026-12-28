#include "WaveListButtons.h"

#include <utility>

namespace iconsequence {

namespace {
constexpr int marginOfNew = 3;
constexpr float sizeOfPlus = 13.0f;
constexpr float thicknessOfPlus = 2.0f;
constexpr int secondsToConfirmWave = 4;
} // namespace

NewWaveButton::NewWaveButton() : Button("Draw new")
{
    setTooltip("Draws a wave of your own in the display");
    setVisible(true); // The one to delete a wave is there only for some of them.
    setMouseClickGrabsKeyboardFocus(false);
}

void NewWaveButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    getLookAndFeel().drawButtonBackground(g, *this, look::colour::control, isHovered, isPressed);
    g.setColour(look::colour::text.withMultipliedAlpha(isEnabled() ? 1.0f : 0.6f));
    g.setFont(look::font::label());
    auto area = getLocalBounds().reduced(marginOfNew);
    g.drawFittedText(getButtonText(), area.removeFromBottom(juce::roundToInt(look::font::label().getHeight())),
                     juce::Justification::centred, 1);
    const auto middle = area.toFloat().getCentre();
    g.fillRect(juce::Rectangle{sizeOfPlus, thicknessOfPlus}.withCentre(middle));
    g.fillRect(juce::Rectangle{thicknessOfPlus, sizeOfPlus}.withCentre(middle));
}

DeleteWaveButton::DeleteWaveButton(OpenInstrument& openInstrument) : instrument(openInstrument)
{
    look::setSmallWords(*this);
    onClick = [this] {
        const auto wasMeant = deleting.wasMeant();
        const auto wave = instrument.ownWaveHere();
        if (!waveToDelete)
            return askAbout(wave);
        if (!wasMeant)
            return;
        const auto agreedTo = *waveToDelete;
        askAbout(std::nullopt);
        if (wave == agreedTo)
            juce::ignoreUnused(instrument.deleteWave(agreedTo));
    };
    askAbout(std::nullopt);
}

void DeleteWaveButton::refresh()
{
    const auto wave = instrument.ownWaveHere();
    setVisible(wave.has_value());
    if (waveToDelete && waveToDelete != wave)
        askAbout(std::nullopt);
}

// Undo cannot bring it back into the list.
void DeleteWaveButton::askAbout(std::optional<OwnPresetNumber> wave)
{
    if (std::exchange(waveToDelete, wave) != wave)
        deleting.warningAppears();
    const auto isAsking = wave.has_value();
    const auto name = instrument.nameOfWave(instrument.oscillator());
    setButtonText(isAsking ? "Really delete?" : "Delete");
    setTitle(isAsking ? "Really delete the wave " + name + "?" : juce::String{"Delete wave"}); // For a screen reader.
    setTooltip(isAsking ? "Tap again to delete " + name
                        : "Deletes your own wave from this list. Sounds that use it keep it.");
    look::setWarning(*this, isAsking);
    if (isAsking)
        startTimer(1000 * secondsToConfirmWave);
    else
        stopTimer();
}

} // namespace iconsequence
