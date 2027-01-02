#pragma once

#include "OpenInstrument.h"
#include "SmallButtons.h"

namespace iconsequence {

// Chooses the open instrument by its number, copies it and changes its colour. The step
// after the last instrument is an empty slot for a new one.
class InstrumentPicker final : public juce::Component {
public:
    enum class Place { strip, editPanel };

    InstrumentPicker(OpenInstrument&, AppContext&, Place = Place::strip);
    ~InstrumentPicker() override;

    static constexpr int width = 220;
    static constexpr int stripWidth = 192;

    int copyWidth() const { return copy.getWidth(); }
    void refresh();
    void resized() override;

private:
    class NumberBadge;

    void openList();
    void openColours();

    AppContext& context;
    OpenInstrument& instrument;
    ArrowButton previous{"Previous instrument", ArrowButton::Points::left};
    std::unique_ptr<NumberBadge> badge;
    ArrowButton next{"Next instrument", ArrowButton::Points::right};
    juce::TextButton copy{"Copy"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InstrumentPicker)
};

} // namespace iconsequence
