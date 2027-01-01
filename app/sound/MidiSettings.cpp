#include "MidiSettings.h"

namespace iconsequence {

namespace {
constexpr int titleHeight = 20;
} // namespace

MidiSettings::MidiSettings(MidiKeyboards& midiKeyboards) : midi(midiKeyboards)
{
    for (auto* label : {&heading, &status}) {
        label->setFont(look::font::label());
        look::setColour(*label, juce::Label::textColourId, &look::Skin::textQuiet);
        addAndMakeVisible(label);
    }
#if defined(__EMSCRIPTEN__)
    heading.setText("MIDI keyboards need a browser that supports Web MIDI and your permission.",
                    juce::dontSendNotification);
#else
    heading.setText("MIDI keyboard", juce::dontSendNotification);
#endif
    status.setTitle("MIDI keyboard");
    addAndMakeVisible(keyboards);
    midi.addListener(this);
    refresh();
}

MidiSettings::~MidiSettings()
{
    midi.removeListener(this);
}

void MidiSettings::resized()
{
    auto area = getLocalBounds().reduced(look::size::gap, 0);
    heading.setBounds(area.removeFromTop(titleHeight));
    const auto border = heading.getBorderSize(); // So that all texts begin at the same place.
    keyboards.setBounds(area.removeFromTop(MidiKeyboardField::height)
                            .withTrimmedLeft(border.getLeft())
                            .withTrimmedRight(border.getRight()));
    area.removeFromTop(look::size::gap);
    status.setBounds(area.removeFromTop(titleHeight));
}

void MidiSettings::refresh()
{
    status.setText(midi.status(), juce::dontSendNotification);
    keyboards.show(midi.names());
}

} // namespace iconsequence
