#pragma once

#include "OpenInstrument.h"

namespace iconsequence {

struct AppContext;

// Changes the colour of the open instrument, in a drawer under its number: a slider each for hue, saturation and
// brightness, a button for any colour at random, and one for the default of the number.
//
// The song has the colour at once, so its notes show it during the drag. One drag is one step to undo, and so is each
// button. Escape takes back a drag.
class ColourPicker final : public juce::Component,
                           private juce::ChangeListener,
                           private Workspace::Listener,
                           private juce::Timer {
public:
    ColourPicker(AppContext&, OpenInstrument&);
    ~ColourPicker() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    // For tests, which have no real keys.
    static inline bool (*isKeyDown)(int keyCode) = [](int keyCode) {
        return juce::KeyPress::isKeyCurrentlyDown(keyCode);
    };

private:
    class ColourSlider;

    // Where the sliders stand, each from 0 to 1. The colour alone does not say it: grey has no hue, and black has no
    // saturation either.
    struct Mix {
        float hue = 0, saturation = 0, brightness = 0;

        // Keeps from `before` what this colour does not say.
        static Mix of(juce::Colour, const Mix& before);
        juce::Colour colour() const { return juce::Colour::fromHSV(hue, saturation, brightness, 1.0f); }
    };

    // From the first movement of a slider until it is let go. The wheel and the arrow keys let go by themselves, a
    // moment after the last movement, but not while an arrow key is still down. The system can take longer than that
    // until it repeats a key.
    struct Turn {
        std::shared_ptr<const OpenInstrument::Turn> step; // To undo.
        std::optional<juce::Colour> chosenBefore;
        Mix mixBefore;
    };

    void add(ColourSlider&, float Mix::* part);
    void moveTo(const Mix&);
    void takeBack();
    void endTurn();
    void choose(std::optional<juce::Colour>);
    void refresh();
    void showMix();

    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void modeChanged() override { refresh(); }
    void timerCallback() override;

    OpenInstrument& instrument;
    Workspace& workspace;
    juce::ChangeBroadcaster& songChanges;

    // What the sliders show, and how.
    InstrumentNumber number;
    juce::Colour colour;
    Mix mix;
    std::optional<Turn> turn;

    std::unique_ptr<ColourSlider> hue, saturation, brightness;
    juce::TextButton randomize{"Randomize"};
    juce::TextButton reset{"Reset to default"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ColourPicker)
};

} // namespace iconsequence
