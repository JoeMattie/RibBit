#include "ControlsView.h"
#include "ToText.h"
#include "WaveShape.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

namespace {
constexpr float waveLineThickness = 1.5f;

double widthIn(const OpenInstrument& instrument)
{
    return instrument.value(controlInfo(Control::width));
}
} // namespace

ControlsView::ControlsView(OpenInstrument& openInstrument, NotePreview& notePreview)
    : instrument(openInstrument),
      preview(notePreview),
      oscillators(openInstrument),
      display(openInstrument),
      width(widthIn(openInstrument))
{
    setTitle("Controls");
    setFocusContainerType(FocusContainerType::focusContainer);
    shown = shownControls();
    oscillators.onLeave = [this] { letGo(); };
    oscillators.onOpen = [this] { refresh(); };
    waveList.setWantsKeyboardFocus(false); // The waves have it, and the list follows them.
    waveList.setScrollBarsShown(true, false);
    waveList.setScrollBarThickness(synthpage::scrollBarOfWaves);
    waveList.setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::nonHover);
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
    oscillators.refresh();
    followCursor();
    for (const auto& tile : tiles)
        tile->refresh();
    for (const auto& choices : buttons)
        choices->refresh();
    if (waves() == nullptr)
        return;
    display.refresh();
    showWidth();
    scrollToChosenWave();
}

void ControlsView::followCursor()
{
    const auto noteBefore = std::exchange(arpNote, instrument.arpNoteHere());
    const auto nameBefore = std::exchange(arpNoteName, instrument.arpNoteName());
    if (arpNoteName != nameBefore)
        repaint(); // The heading.
    for (const auto& tile : tiles) {
        if (!arpPitchOf(tile->control()))
            continue;
        if (arpNote != noteBefore)
            tile->letGo();
        tile->refresh();
    }
}

ChoiceButtons* ControlsView::waves() const
{
    for (const auto& choices : buttons)
        if (choices->control().control == Control::waveform)
            return choices.get();
    return nullptr;
}

void ControlsView::showWidth()
{
    if (const auto now = widthIn(instrument); std::exchange(width, now) != now)
        waves()->redrawPictures();
}

// Only when another wave is chosen. Whoever has scrolled away from the chosen one wants to see the others.
void ControlsView::scrollToChosenWave()
{
    const auto chosen = waves()->boundsOfChosen();
    const auto wave = instrument.value(controlInfo(Control::waveform));
    if (chosen.isEmpty() || std::exchange(waveInView, wave) == wave)
        return;
    const auto view = waveList.getViewArea();
    waveList.setViewPosition(0, juce::jlimit(chosen.getBottom() - view.getHeight(), chosen.getY(), view.getY()));
}

ChoiceButtons::DrawPicture ControlsView::pictureFor(const ControlInfo& info) const
{
    if (info.control != Control::waveform)
        return nullptr;
    return [this](juce::Graphics& g, int waveform, juce::Rectangle<float> area) {
        g.strokePath(waveShape(static_cast<Waveform>(waveform), width, area).line,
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
        if (block.heading == synthpage::oscillatorHeading) {
            addAndMakeVisible(oscillators);
            oscillators.setExplicitFocusOrder(order++);
            oscillators.setBounds(block.bounds);
        }
        for (const auto& place : block.places) {
            if (place.control->control == Control::waveform) {
                placeWavesAndDisplay(place, order++);
                displayHeading = block.headingBounds.withLeft(display.getX());
                continue;
            }
            auto& component = componentFor(place);
            addAndMakeVisible(component);
            component.setExplicitFocusOrder(order++);
            component.setBounds(place.bounds);
        }
    }
    repaint();
}

void ControlsView::placeWavesAndDisplay(const synthpage::ControlPlace& place, int order)
{
    const auto places = synthpage::makeRoomForDisplay(place);
    auto& all = buttonsFor(place);
    all.setButtonsInRow(places.wavesInRow);
    waveList.setViewedComponent(&all, false);
    addAndMakeVisible(waveList);
    addAndMakeVisible(display);
    waveList.setExplicitFocusOrder(order);
    waveList.setBounds(places.list);
    all.setSize(places.list.getWidth() - synthpage::scrollBarOfWaves - synthpage::gapInBlock, places.heightOfAllWaves);
    display.setBounds(places.display);
    scrollToChosenWave();
}

ChoiceButtons& ControlsView::buttonsFor(const synthpage::ControlPlace& place)
{
    auto found = std::ranges::find(buttons, place.control, [](const auto& choices) { return &choices->control(); });
    if (found == buttons.end()) {
        found = buttons.insert(
            found, std::make_unique<ChoiceButtons>(instrument, *place.control, pictureFor(*place.control)));
        if (place.control->control == Control::waveform)
            (*found)->onChoose = [this] { preview.hearChosenWaveform(); };
    }
    return **found;
}

juce::Component& ControlsView::componentFor(const synthpage::ControlPlace& place)
{
    if (place.control->choicesInView) {
        auto& choices = buttonsFor(place);
        choices.setButtonsInRow(place.choicesInRow);
        return choices;
    }
    const auto isForThis = [&](const auto& component) { return &component->control() == place.control; };
    auto found = std::ranges::find_if(tiles, isForThis);
    if (found == tiles.end())
        found = tiles.insert(found, std::make_unique<ControlTile>(instrument, *place.control));
    return **found;
}

juce::String ControlsView::headingOf(const synthpage::ControlBlock& block) const
{
    const auto heading = toText(block.heading).toUpperCase();
    const auto showsNote = arpNote && block.heading == controlInfo(Control::arpeggio1).group;
    return showsNote ? heading + ": " + arpNoteName : heading;
}

void ControlsView::paint(juce::Graphics& g)
{
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    for (const auto& block : blocks)
        g.drawText(headingOf(block), block.headingBounds, juce::Justification::centredLeft);
    g.drawText("DISPLAY", displayHeading, juce::Justification::centredLeft);
}

} // namespace iconsequence
