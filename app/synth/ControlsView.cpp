#include "ControlsView.h"
#include "ToText.h"
#include "WaveShape.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

namespace {
constexpr float waveLineThickness = 1.5f;

double widthOfPulse(const OpenInstrument& instrument)
{
    return instrument.value(controlInfo(Control::width));
}
} // namespace

ControlsView::ControlsView(OpenInstrument& openInstrument, NotePreview& notePreview)
    : instrument(openInstrument), preview(notePreview), pulseWidth(widthOfPulse(openInstrument))
{
    setTitle("Controls");
    setFocusContainerType(FocusContainerType::focusContainer);
    shown = shownControls();
}

std::vector<const ControlInfo*> ControlsView::shownControls() const
{
    std::vector<const ControlInfo*> controls;
    for (const auto& info : instrument.controls())
        if (instrument.isShown(info))
            controls.push_back(&info);
    return controls;
}

void ControlsView::refresh()
{
    if (auto controls = shownControls(); controls != shown) {
        shown = std::move(controls);
        makeControls();
    }
    for (const auto& tile : tiles)
        tile->refresh();
    for (const auto& choices : buttons)
        choices->refresh();
    showWidthOfPulse();
}

void ControlsView::showWidthOfPulse()
{
    if (const auto now = widthOfPulse(instrument); std::exchange(pulseWidth, now) == now)
        return;
    for (const auto& choices : buttons)
        if (choices->control().control == Control::waveform)
            choices->redrawPicture(static_cast<int>(Waveform::pulse));
}

ChoiceButtons::DrawPicture ControlsView::pictureFor(const ControlInfo& info) const
{
    if (info.control != Control::waveform)
        return nullptr;
    return [this](juce::Graphics& g, int waveform, juce::Rectangle<float> area) {
        g.strokePath(waveShape(static_cast<Waveform>(waveform), pulseWidth, area),
                     juce::PathStrokeType{waveLineThickness, juce::PathStrokeType::curved});
    };
}

void ControlsView::letGo()
{
    for (const auto& tile : tiles)
        tile->letGo();
    for (const auto& choices : buttons)
        choices->letGo();
}

void ControlsView::resized()
{
    makeControls();
}

// Keeps the ones that stay, because one of them may have the focus or be the reason for the change.
void ControlsView::makeControls()
{
    blocks = synthpage::layOut(shown, getLocalBounds());
    const auto isGone = [this](const auto& component) {
        return std::ranges::find(shown, &component->control()) == shown.end();
    };
    std::erase_if(tiles, isGone);
    std::erase_if(buttons, isGone);

    int order = 1;
    for (const auto& block : blocks) {
        for (const auto& place : block.places) {
            auto& component = componentFor(place);
            addAndMakeVisible(component);
            component.setExplicitFocusOrder(order++);
            component.setBounds(place.bounds);
        }
    }
    repaint();
}

juce::Component& ControlsView::componentFor(const synthpage::ControlPlace& place)
{
    const auto isForThis = [&](const auto& component) { return &component->control() == place.control; };
    if (place.control->choicesInView) {
        auto found = std::ranges::find_if(buttons, isForThis);
        if (found == buttons.end()) {
            found = buttons.insert(
                found, std::make_unique<ChoiceButtons>(instrument, *place.control, pictureFor(*place.control)));
            if (place.control->control == Control::waveform)
                (*found)->onChoose = [this] { preview.hearChosenWaveform(); };
        }
        (*found)->setButtonsInRow(place.choicesInRow);
        return **found;
    }
    auto found = std::ranges::find_if(tiles, isForThis);
    if (found == tiles.end())
        found = tiles.insert(found, std::make_unique<ControlTile>(instrument, *place.control));
    return **found;
}

void ControlsView::paint(juce::Graphics& g)
{
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    for (const auto& block : blocks)
        g.drawText(toText(block.heading).toUpperCase(), block.headingBounds, juce::Justification::centredLeft);
}

} // namespace iconsequence
