#pragma once

#include "pedals/PedalDesign.h"

#include <vector>

namespace iconsequence::mixer {

// One thing that a person can set about an effect, as whole numbers for a slider. The functions need an effect of the
// kind that the setting belongs to.
struct EffectSetting {
    const char* name;
    const char* explanation;
    int lowest, highest;
    int (*read)(const Effect&);
    void (*write)(Effect&, int);
    juce::String (*text)(int);
    bool (*isShown)(const Effect&) = [](const Effect&) { return true; };
    int perNotch = 1; // Of the mouse wheel.
    double skew = 1;  // Below 1, small amounts get more of the way of the hand.
    bool (*counts)(const Effect&) = [](const Effect&) { return true; }; // False while it changes nothing.

    // For a setting that can also stand between two amounts of the slider: how to copy it as it is, and what the box
    // shows then instead of the nearest amount.
    void (*copy)(Effect& to, const Effect& from) = nullptr;
    juce::String (*exactText)(const Effect&) = nullptr;
};

// A button among the sliders. It is lit while isOn says so.
struct EffectButton {
    const char* text;
    const char* name; // For screen readers.
    const char* explanation;
    bool (*isOn)(const Effect&);
    void (*press)(Effect&);
};

struct EffectRow {
    std::vector<EffectSetting> settings;    // Only one of them is shown at a time.
    std::vector<EffectButton> buttons = {}; // At the right end of the row, or all over it where there is no setting.
};

class LargeView;

struct EffectKind {
    const char* name;
    Effect usual; // As it comes into the rack.
    std::vector<EffectRow> rows;
    // Stands under the rows. Says what the amounts of the tracks mean, where that is not what people expect.
    const char* note = "";
    // For an effect with more settings than its box has room for. The box has the button Edit then.
    std::unique_ptr<LargeView> (*makeLargeView)(AppContext&) = nullptr;
    int width = 149; // On the shelf. Eight of these stand there side by side without sliding.
    const char* shortName = nullptr; // For the head of its box and beside the sends, if the name is too long for these.
    // Null as long as it is only a box with rows.
    std::shared_ptr<const PedalDesign> (*pedal)() = [] { return std::shared_ptr<const PedalDesign>{}; };
};

// Whether a design has one place for each row of settings and for each button, and all that is needed to draw them. No
// pedal has a place for Edit yet, so none fits an effect with a large view.
bool fits(const PedalDesign&, const EffectKind&);
// Null for a kind that stands in a box, also because its design does not fit.
std::shared_ptr<const PedalDesign> pedalOf(const EffectKind&);

const std::vector<EffectKind>& effectKinds();

const EffectKind* kindOf(const Effect&); // Null for an empty place.
juce::String shortNameOf(const Effect&); // Empty for an empty place.

juce::String gainText(int halfDecibels); // Such as "+3.5 dB"

} // namespace iconsequence::mixer
