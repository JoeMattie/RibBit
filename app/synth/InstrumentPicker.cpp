#include "InstrumentPicker.h"
#include "ToText.h"

namespace iconsequence {

namespace {
constexpr int pickerGap = 4;
constexpr int copyWidth = 68;
} // namespace

// The number in the colour that the border of the instrument's notes has in the grid. The empty slot has no colour yet.
class InstrumentPicker::NumberBadge final : public juce::Button {
public:
    explicit NumberBadge(const OpenInstrument& shown) : Button("Instrument"), instrument(shown) {}

private:
    void paintButton(juce::Graphics& g, bool isHovered, bool isPressed) override
    {
        const auto number = instrument.number().value();
        const auto isEmpty = instrument.isEmptySlot();
        const auto background = isEmpty ? look::colour::panel : look::instrumentColour(number);
        getLookAndFeel().drawButtonBackground(g, *this, background, isHovered, isPressed);
        auto area = getLocalBounds();
        g.setColour(isEmpty ? look::colour::text : look::textOn(background));
        if (isEmpty) {
            g.setFont(look::font::label());
            g.drawText("new", area.removeFromBottom(16).translated(0, -3), juce::Justification::centred);
        }
        g.setFont(look::font::readout());
        g.drawText(juce::String(number), area, juce::Justification::centred);
    }

    const OpenInstrument& instrument;
};

InstrumentPicker::InstrumentPicker(OpenInstrument& openInstrument)
    : instrument(openInstrument), badge(std::make_unique<NumberBadge>(openInstrument))
{
    setTitle("Instrument");
    previous.onClick = [this] { instrument.open(instrument.number().value() - 1); };
    next.onClick = [this] { instrument.open(instrument.number().value() + 1); };
    badge->onClick = [this] { openList(); };
    copy.onClick = [this] { instrument.addCopy(); };
    copy.setTooltip("Adds a new instrument with the same sound");

    addAndMakeVisible(previous);
    addAndMakeVisible(*badge);
    addAndMakeVisible(next);
    addAndMakeVisible(copy);
    refresh();
}

void InstrumentPicker::refresh()
{
    const auto number = instrument.number().value();
    const auto isFull = instrument.slotCount() == number && !instrument.isEmptySlot();
    previous.setEnabled(number > 1);
    next.setEnabled(number < instrument.slotCount());
    copy.setEnabled(!instrument.isEmptySlot() && !isFull);

    const auto* sound = instrument.sound();
    const auto name = sound != nullptr ? toText(sound->name) : juce::String{"new"};
    badge->setTitle("Instrument " + juce::String(number) + ", " + name);
    badge->setTooltip(badge->getTitle() + ". Tap to see all instruments.");
    badge->repaint();
}

void InstrumentPicker::resized()
{
    auto area = getLocalBounds();
    const auto place = [&area](juce::Component& component, int componentWidth) {
        component.setBounds(area.removeFromLeft(componentWidth));
        area.removeFromLeft(pickerGap);
    };
    place(previous, look::size::touchTarget);
    place(*badge, look::size::touchTarget + pickerGap);
    place(next, look::size::touchTarget);
    area.removeFromLeft(pickerGap);
    place(copy, copyWidth);
}

void InstrumentPicker::openList()
{
    juce::PopupMenu menu;
    for (int slot = 1; slot <= instrument.slotCount(); ++slot) {
        const auto name = instrument.nameOf(slot);
        menu.addItem(slot, juce::String(slot) + "   " + (name.isEmpty() ? "New instrument" : name), true,
                     slot == instrument.number().value());
    }
    const auto options =
        juce::PopupMenu::Options{}.withTargetComponent(*badge).withStandardItemHeight(look::size::touchTarget);
    menu.showMenuAsync(options, [picker = SafePointer<InstrumentPicker>{this}](int slot) {
        if (picker != nullptr && slot > 0)
            picker->instrument.open(slot);
    });
}

} // namespace iconsequence
