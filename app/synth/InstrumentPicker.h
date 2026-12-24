#pragma once

#include "OpenInstrument.h"
#include "SmallButtons.h"

namespace iconsequence {

// Chooses the open instrument by its number, and copies it. The step after the last instrument is an
// empty slot for a new one.
class InstrumentPicker final : public juce::Component {
public:
    explicit InstrumentPicker(OpenInstrument&);

    static constexpr int width = 228;

    void refresh();
    void resized() override;

private:
    class NumberBadge;

    void openList();

    OpenInstrument& instrument;
    ArrowButton previous{"Previous instrument", ArrowButton::Points::left};
    std::unique_ptr<NumberBadge> badge;
    ArrowButton next{"Next instrument", ArrowButton::Points::right};
    juce::TextButton copy{"Copy"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InstrumentPicker)
};

} // namespace iconsequence
