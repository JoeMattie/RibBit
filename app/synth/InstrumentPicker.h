#pragma once

#include "OpenInstrument.h"
#include "SmallButtons.h"

namespace iconsequence {

// Chooses the open instrument by its number, gives it to the selected notes, copies it and changes its colour. The step
// after the last instrument is an empty slot for a new one.
class InstrumentPicker final : public juce::Component, private Workspace::Listener {
public:
    enum class Place { strip, editPanel };

    InstrumentPicker(OpenInstrument&, AppContext&, Place = Place::strip);
    ~InstrumentPicker() override;

    static constexpr int width = 312;
    static constexpr int stripWidth = 267;

    void refresh();
    void resized() override;

private:
    class NumberBadge;

    void openList();
    void openColours();
    void refreshSetNotes();
    void selectionChanged() override { refreshSetNotes(); }
    void modeChanged() override { refreshSetNotes(); }
    void shownPlaceChanged() override { refreshSetNotes(); }

    AppContext& context;
    OpenInstrument& instrument;
    Workspace& workspace;
    ArrowButton previous{"Previous instrument", ArrowButton::Points::left};
    std::unique_ptr<NumberBadge> badge;
    ArrowButton next{"Next instrument", ArrowButton::Points::right};
    juce::TextButton setNotes{"Set notes"};
    juce::TextButton copy{"Copy"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InstrumentPicker)
};

} // namespace iconsequence
