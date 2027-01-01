#include "InstrumentPicker.h"
#include "ColourPicker.h"

namespace iconsequence {

namespace {
constexpr int pickerGap = 4;
constexpr int copyWidth = 68;
constexpr int changeColour = InstrumentNumber::highest + 1; // In the list, after the numbers of all instruments.
constexpr int pencilSize = 11, pencilMargin = 4;

void drawPencil(juce::Graphics& g, juce::Rectangle<float> area)
{
    juce::Path pencil; // Lying down, with its tip on the left.
    pencil.addTriangle(0.0f, 2.0f, 3.0f, 0.0f, 3.0f, 4.0f);
    pencil.addRectangle(3.0f, 0.0f, 7.0f, 4.0f);
    pencil.addRectangle(11.0f, 0.0f, 2.0f, 4.0f);
    pencil.applyTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::pi / 4));
    g.fillPath(pencil, pencil.getTransformToScaleToFit(area, true));
}
} // namespace

// The number in the colour that the border of the instrument's notes has in the grid. The empty slot has no colour yet.
// In the Edit panel, a pencil says that the colour can be changed. The tooltip says how.
class InstrumentPicker::NumberBadge final : public juce::Button {
public:
    NumberBadge(const OpenInstrument& shown, Place place)
        : Button("Instrument"), instrument(shown), hasPencil(place == Place::editPanel)
    {
    }

    std::function<void()> onRightClick;

    // JUCE would take the release of any button for a click.
    void mouseDown(const juce::MouseEvent& event) override
    {
        isRightClick = event.mods.isPopupMenu();
        if (!isRightClick)
            Button::mouseDown(event);
    }
    void mouseDrag(const juce::MouseEvent& event) override
    {
        if (!isRightClick)
            Button::mouseDrag(event);
    }
    void mouseUp(const juce::MouseEvent& event) override
    {
        if (!isRightClick)
            return Button::mouseUp(event);
        setState(buttonNormal);
        if (contains(event.getPosition()))
            onRightClick();
    }

private:
    void paintButton(juce::Graphics& g, bool isHovered, bool isPressed) override
    {
        const auto number = instrument.number().value();
        const auto isEmpty = instrument.isEmptySlot();
        const auto background = isEmpty ? look::colour::panel : instrument.colour();
        getLookAndFeel().drawButtonBackground(g, *this, background, isHovered, isPressed);
        auto area = getLocalBounds();
        g.setColour(isEmpty ? look::colour::text : look::textOn(background));
        if (isEmpty) {
            g.setFont(look::font::label());
            g.drawText("new", area.removeFromBottom(16).translated(0, -3), juce::Justification::centred);
        }
        g.setFont(look::font::readout());
        g.drawText(juce::String(number), area, juce::Justification::centred);
        if (hasPencil && !isEmpty)
            drawPencil(g, getLocalBounds()
                              .reduced(pencilMargin)
                              .removeFromRight(pencilSize)
                              .removeFromBottom(pencilSize)
                              .toFloat());
    }

    const OpenInstrument& instrument;
    const bool hasPencil;
    bool isRightClick = false;
};

InstrumentPicker::InstrumentPicker(OpenInstrument& openInstrument, AppContext& appContext, Place place)
    : context(appContext),
      instrument(openInstrument),
      workspace(appContext.workspace),
      badge(std::make_unique<NumberBadge>(openInstrument, place))
{
    setTitle("Instrument");
    previous.onClick = [this] { instrument.open(instrument.number().value() - 1); };
    next.onClick = [this] { instrument.open(instrument.number().value() + 1); };
    badge->onClick = [this] {
        if (context.panels.isDrawerOpen())
            context.panels.closeDrawer();
        else
            openList();
    };
    badge->onRightClick = [this] {
        if (context.panels.isDrawerOpen())
            context.panels.closeDrawer();
        else
            openColours();
    };
    setNotes.onClick = [this] {
        if (!workspace.isDragging()) // While a finger holds the grid, a second one must not change what it holds.
            workspace.setInstrumentOfNotes();
    };
    setNotes.setMouseClickGrabsKeyboardFocus(false); // The grid keeps the arrow keys.
    copy.onClick = [this] { instrument.addCopy(); };

    addAndMakeVisible(previous);
    addAndMakeVisible(*badge);
    addAndMakeVisible(next);
    addAndMakeVisible(setNotes);
    addAndMakeVisible(copy);
    workspace.addListener(this);
    refresh();
}

InstrumentPicker::~InstrumentPicker()
{
    workspace.removeListener(this);
}

void InstrumentPicker::refresh()
{
    const auto number = instrument.number().value();
    const auto isFull = instrument.slotCount() == number && !instrument.isEmptySlot();
    previous.setEnabled(number > 1);
    next.setEnabled(number < instrument.slotCount());
    copy.setEnabled(!instrument.isEmptySlot() && !isFull && !instrument.belongsToTrack());
    copy.setTooltip(instrument.belongsToTrack()
                        ? "Instrument Track Lock Mode is on, so there is one instrument for each track"
                        : "Adds a new instrument with the same sound");

    const auto name = instrument.isEmptySlot() ? juce::String{"new"} : instrument.shownName();
    badge->setTitle("Instrument " + juce::String(number) + ", " + name);
    badge->setTooltip(badge->getTitle() + (instrument.isEmptySlot()
                                               ? ". Tap to see all instruments."
                                               : ". Right-click to change the colour, tap to see all instruments."));
    badge->repaint();
    refreshSetNotes();
}

void InstrumentPicker::refreshSetNotes()
{
    const auto isNoteSelected = workspace.isNoteSelected();
    setNotes.setEnabled(isNoteSelected && !workspace.isHalfDone() && !instrument.belongsToTrack());
    setNotes.setTooltip(instrument.belongsToTrack()
                            ? "Instrument Track Lock Mode is on, so a note has the instrument of its track"
                        : isNoteSelected ? "Gives the selected notes this instrument"
                                         : "Select a note first, to give it this instrument");
}

void InstrumentPicker::resized()
{
    auto area = getLocalBounds();
    const auto place = [&area](juce::Component& component, int componentWidth) {
        component.setBounds(area.removeFromLeft(componentWidth));
        area.removeFromLeft(pickerGap);
    };
    const bool compact = getWidth() == stripWidth;
    place(previous, look::size::touchTarget);
    place(*badge, look::size::touchTarget + (compact ? 0 : pickerGap));
    place(next, look::size::touchTarget);
    if (!compact)
        area.removeFromLeft(pickerGap);
    const int lastWidth = compact ? look::size::touchTarget + pickerGap : copyWidth;
    place(setNotes, area.getWidth() - pickerGap - lastWidth);
    place(copy, lastWidth);
}

void InstrumentPicker::openColours()
{
    if (!instrument.isEmptySlot())
        context.panels.openDrawer(*badge, std::make_unique<ColourPicker>(context, instrument));
}

void InstrumentPicker::openList()
{
    juce::PopupMenu menu;
    menu.addItem(changeColour, "Change colour...", !instrument.isEmptySlot());
    menu.addSeparator();
    for (int slot = 1; slot <= instrument.slotCount(); ++slot) {
        const auto name = instrument.nameOf(slot);
        menu.addItem(slot, juce::String(slot) + "   " + (name.isEmpty() ? "New instrument" : name), true,
                     slot == instrument.number().value());
    }
    const auto options =
        juce::PopupMenu::Options{}.withTargetComponent(*badge).withStandardItemHeight(look::size::touchTarget);
    menu.showMenuAsync(options, [picker = SafePointer<InstrumentPicker>{this}](int slot) {
        if (picker == nullptr || slot == 0)
            return;
        if (slot == changeColour)
            picker->openColours();
        else
            picker->instrument.open(slot);
    });
}

} // namespace iconsequence
