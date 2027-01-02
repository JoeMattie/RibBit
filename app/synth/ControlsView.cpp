#include "ControlsView.h"
#include "ToText.h"
#include "WaveShape.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace iconsequence {

namespace {
constexpr float waveLineThickness = 1.5f;
const juce::String howToHearArp = "Set Pitch 1 to hear Arp";

bool isArpeggiator(const synthpage::ControlBlock& block)
{
    return block.heading == controlInfo(Control::arpeggio1).group;
}

bool hasWaves(const synthpage::ControlBlock& block)
{
    return !block.places.empty() && block.places.front().control->control == Control::waveform;
}
} // namespace

ControlsView::ControlsView(OpenInstrument& openInstrument, NotePreview& notePreview, WaveDrawing& waveDrawing)
    : instrument(openInstrument),
      preview(notePreview),
      drawing(waveDrawing),
      oscillators(openInstrument),
      deleteWave(openInstrument),
      display(openInstrument, waveDrawing),
      looks(looksNow())
{
    setTitle("Controls");
    setFocusContainerType(FocusContainerType::focusContainer);
    shown = shownControls();
    oscillators.onLeave = [this] { letGo(); };
    oscillators.onOpen = [this] { refresh(); };
    oscillators.beforeTakeOut = [this] { letGoOfControls(); };
    newWave.onClick = [this] {
        if (!waveList.isCurrentlyScrollingOnDrag())
            drawing.begin();
    };
    display.onDraw = [this] {
        onDraw();
        preview.hearChosenWaveform();
    };
    waveList.setWantsKeyboardFocus(false); // The waves have it, and the list follows them.
    waveList.setScrollBarsShown(true, false);
    waveList.setScrollBarThickness(synthpage::scrollBarOfWaves);
    waveList.setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::nonHover);
}

std::vector<const ControlInfo*> ControlsView::shownControls() const
{
    std::vector<const ControlInfo*> controls;
    for (const auto& info : instrument.controls())
        if (waitsForHand(info) ? std::ranges::find(shown, &info) != shown.end() : instrument.isShown(info))
            controls.push_back(&info);
    return controls;
}

bool ControlsView::waitsForHand(const ControlInfo& info) const
{
    return info.shownWhen && std::ranges::any_of(tiles, [&](const auto& tile) {
        const auto& when = tile->control().shownWhen;
        return tile->isHeld() && when && when->control == info.shownWhen->control;
    });
}

// A hand has let go of a box that other boxes were waiting for.
void ControlsView::handleAsyncUpdate()
{
    if (isVisible()) // Or else refresh() comes before anybody sees it again.
        followHeard();
}

void ControlsView::refresh()
{
    arpPitchIsInNotes.reset();
    showAll();
    if (waves() == nullptr)
        return;
    display.refresh();
    scrollToChosenWave();
}

// Only what is another one than before does any work. The list stays where the person has left it, or it would run away
// under the pointer.
void ControlsView::followHeard()
{
    const auto wave = instrument.placeNow(controlInfo(Control::waveform));
    if (shownControls() != shown || waveInView != wave) {
        showAll();
        waveInView = wave;
    } else {
        followArp();
        oscillators.followHeard();
        for (const auto& tile : tiles)
            tile->followHeard();
        for (const auto& choices : buttons)
            choices->followHeard();
    }
    if (waves() == nullptr)
        return;
    redrawWaves();
    display.followHeard();
}

void ControlsView::showAll()
{
    if (auto controls = shownControls(); controls != shown) {
        shown = std::move(controls);
        makeControls();
    }
    oscillators.refresh();
    followCursor();
    for (const auto& tile : tiles)
        tile->refresh();
    deleteWave.refresh();
    for (const auto& choices : buttons)
        choices->refresh();
    if (waves() == nullptr)
        return;
    if (waves()->buttonCount() != wavesInList)
        makeControls();
    showListOrDrawing();
    redrawWaves();
}

// While the song plays, this comes with each screen refresh, so it looks through the notes only once.
void ControlsView::followArp()
{
    const auto hasOnlyRoot = instrument.hasOnlyRootInArp();
    if (hasOnlyRoot && !arpPitchIsInNotes)
        arpPitchIsInNotes = instrument.isArpPitchInNotes();
    const auto needsPitch = hasOnlyRoot && !*arpPitchIsInNotes;
    if (std::exchange(needsArpPitch, needsPitch) == needsPitch)
        return;
    setDescription(needsPitch ? howToHearArp : juce::String{}); // A screen reader does not see the heading.
    repaint();
}

void ControlsView::followCursor()
{
    followArp();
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

// In pictures as small as these, less than a percent of Width is less than half a pixel. While automation moves it,
// they would all be drawn again at each screen refresh for that.
std::vector<WaveLook> ControlsView::looksNow() const
{
    std::vector<WaveLook> now;
    for (int place = 0; place < instrument.choicesNow(controlInfo(Control::waveform)); ++place) {
        now.push_back(instrument.lookOfWave(place));
        now.back().width = std::round(now.back().width);
    }
    return now;
}

void ControlsView::redrawWaves()
{
    auto now = looksNow();
    if (std::exchange(looks, now) != now)
        waves()->redrawPictures();
}

// Only when another wave is chosen. Whoever has scrolled away from the chosen one wants to see the others.
void ControlsView::scrollToChosenWave()
{
    const auto chosen = waves()->boundsOfChosen();
    const auto wave = instrument.placeNow(controlInfo(Control::waveform));
    if (!chosen.isEmpty() && std::exchange(waveInView, wave) != wave)
        scrollTo(chosen);
}

void ControlsView::scrollTo(juce::Rectangle<int> wave)
{
    const auto view = waveList.getViewArea();
    waveList.setViewPosition(0, juce::jlimit(wave.getBottom() - view.getHeight(), wave.getY(), view.getY()));
}

// The keyboard also gets to a button that is out of view.
void ControlsView::focusOfChildComponentChanged(FocusChangeType)
{
    for (const auto* button : std::initializer_list<juce::Button*>{&newWave, &deleteWave})
        if (button->hasKeyboardFocus(false))
            scrollTo(button->getBounds());
}

ChoiceButtons::DrawPicture ControlsView::pictureFor(const ControlInfo& info) const
{
    if (info.control != Control::waveform)
        return nullptr;
    return [this](juce::Graphics& g, int wave, juce::Rectangle<float> area) {
        if (wave < static_cast<int>(looks.size()))
            g.strokePath(waveShape(looks[static_cast<size_t>(wave)], area).line,
                         juce::PathStrokeType{waveLineThickness, juce::PathStrokeType::curved});
    };
}

void ControlsView::letGo()
{
    drawing.cancel();
    letGoOfControls();
}

void ControlsView::letGoOfControls()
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
                displayHeading = block.headingBounds.withLeft(displayPlace.getX());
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
    auto& all = buttonsFor(place);
    wavesInList = all.buttonCount();
    const auto places = synthpage::makeRoomForDisplay(place, wavesInList);
    all.setButtonsInRow(places.wavesInRow);
    waveList.setViewedComponent(&all, false);
    addChildComponent(waveList);
    addAndMakeVisible(display);
    waveList.setExplicitFocusOrder(order);
    display.setExplicitFocusOrder(order);
    waveList.setBounds(places.list);
    all.setSize(places.list.getWidth() - synthpage::scrollBarOfWaves - synthpage::gapInBlock, places.heightOfAllWaves);
    displayPlace = places.display;
    showListOrDrawing();
    scrollToChosenWave();
}

void ControlsView::showListOrDrawing()
{
    const auto isDrawing = drawing.isOn();
    display.setBounds(isDrawing ? displayPlace.getUnion(waveList.getBounds()) : displayPlace);
    if (waveList.isVisible() != isDrawing)
        return;

    // Otherwise the first control would get the keyboard, and the arrow keys would change it.
    const auto hadKeyboard = waveList.hasKeyboardFocus(true) || display.hasKeyboardFocus(false);
    display.setWantsKeyboardFocus(isDrawing);
    if (isDrawing && hadKeyboard)
        display.grabKeyboardFocus();
    waveList.setVisible(!isDrawing);
    if (!isDrawing && hadKeyboard)
        waves()->grabKeyboardFocus();
    repaint(); // The headings.
}

ChoiceButtons& ControlsView::buttonsFor(const synthpage::ControlPlace& place)
{
    auto found = std::ranges::find(buttons, place.control, [](const auto& choices) { return &choices->control(); });
    if (found == buttons.end()) {
        found = buttons.insert(
            found, std::make_unique<ChoiceButtons>(instrument, *place.control, pictureFor(*place.control)));
        if (place.control->control == Control::waveform) {
            (*found)->onChoose = [this] { preview.hearChosenWaveform(); };
            (*found)->addButton(newWave);
            (*found)->addButton(deleteWave);
        }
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
    if (found == tiles.end()) {
        found = tiles.insert(found, std::make_unique<ControlTile>(instrument, *place.control));
        (*found)->onLetGo = [this] { // Later, because the box may have to go.
            if (shownControls() != shown)
                triggerAsyncUpdate();
        };
    }
    return **found;
}

juce::String ControlsView::headingOf(const synthpage::ControlBlock& block) const
{
    const auto heading = toText(block.heading).toUpperCase();
    return arpNote && isArpeggiator(block) ? heading + ": " + arpNoteName : heading;
}

juce::String ControlsView::hintFor(const synthpage::ControlBlock& block) const
{
    if (drawing.isOn() && hasWaves(block))
        return "DRAW A WAVE";
    return needsArpPitch && isArpeggiator(block) ? howToHearArp : juce::String{};
}

void ControlsView::paint(juce::Graphics& g)
{
    g.setFont(look::font::label());
    for (const auto& block : blocks) {
        const auto hint = hintFor(block);
        g.setColour(hint.isEmpty() ? look::colour::textQuiet : look::colour::active);
        g.drawText(hint.isEmpty() ? headingOf(block) : hint, block.headingBounds, juce::Justification::centredLeft);
    }
    if (drawing.isOn())
        return;
    g.setColour(look::colour::textQuiet);
    g.drawText("DISPLAY", displayHeading, juce::Justification::centredLeft);
}

} // namespace iconsequence
