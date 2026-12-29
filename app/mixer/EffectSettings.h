#pragma once

#include "core/model/EffectControls.h"
#include "pedals/PedalDesign.h"

#include <vector>

namespace iconsequence::mixer {

// One thing that a person can set about an effect, as whole numbers for a slider. The functions need an effect of the
// kind that the setting belongs to.
struct EffectSetting {
    const char* id; // As automation notes call it, in core/model/EffectControls.h.
    const char* name;
    const char* explanation;
    int lowest, highest;
    int (*read)(const Effect&);
    void (*write)(Effect&, int);
    juce::String (*text)(int);
    bool (*isShown)(const Effect&) = [](const Effect&) { return true; };
    int perNotch = 1;                                                   // Of the mouse wheel.
    double skew = 1;                                                    // Below 1, small amounts get more of the way.
    bool (*counts)(const Effect&) = [](const Effect&) { return true; }; // False while it changes nothing.

    // For a setting that can also stand between two amounts of the slider: what the box shows then instead of the
    // nearest amount.
    juce::String (*exactText)(const Effect&) = nullptr;

    // For a setting whose tooltip depends on the effect: what it says now instead of the explanation, in sentences.
    juce::String (*explanationNow)(const Effect&) = nullptr;
};

// A button of an effect. It switches something on and off, or it is one of several of which only one is lit.
struct EffectButton {
    const char* id; // As automation notes call it, in core/model/EffectControls.h. Null when they cannot change it.
    const char* text;
    const char* name; // For screen readers.
    const char* explanation;
    std::optional<int> choice = {}; // Which of several, from 0.

    // Only for a button without an id.
    bool (*isOn)(const Effect&) = nullptr;
    void (*press)(Effect&) = nullptr;
};

struct EffectRow {
    std::vector<EffectSetting> settings;    // Only one of them is shown at a time.
    std::vector<EffectButton> buttons = {}; // At the right end of the row, or all over it where there is no setting.
};

class LargeView;

// Of an effect that is no pedal, or that makes room for its large view. Eight of these stand on the shelf side by side
// without sliding.
inline constexpr int boxWidth = 149;

struct EffectKind {
    const char* name;
    Effect usual; // As it comes into the rack.
    std::vector<EffectRow> rows;
    // Stands under the rows. Says what the amounts of the tracks mean, where that is not what people expect.
    const char* note = "";
    // For an effect that has more to show than its place in the rack has room for. A box has the button Edit then, and
    // on a pedal its glass opens the view.
    std::unique_ptr<LargeView> (*makeLargeView)(AppContext&) = nullptr;
    // The engine does not say yet what goes into one on Master, so its large view would stay empty.
    bool isLargeOnlyInRack = false;
    // All of controlsBehindEdit() in words, for "A right click takes ... out of the note". Null when there is nothing.
    const char* behindEdit = nullptr;
    int width = boxWidth;            // On the shelf.
    const char* shortName = nullptr; // For the head of its box and beside the sends, if the name is too long for these.
    // Null as long as it is only a box with rows.
    std::shared_ptr<const PedalDesign> (*pedal)() = [] { return std::shared_ptr<const PedalDesign>{}; };
};

inline bool opensLarge(const EffectKind& kind, bool isMaster)
{
    return kind.makeLargeView != nullptr && !(isMaster && kind.isLargeOnlyInRack);
}

// Whether a design has one place for each row of settings and for each button, all that is needed to draw them, and a
// glass to open the large view of the effect, if there is one.
bool fits(const PedalDesign&, const EffectKind&);
// Null for a kind that stands in a box, also because its design does not fit.
std::shared_ptr<const PedalDesign> pedalOf(const EffectKind&);

const std::vector<EffectKind>& effectKinds();
const EffectButton& onButton(); // Every kind has it.

const EffectKind* kindOf(const Effect&); // Null for an empty place.
juce::String shortNameOf(const Effect&); // Empty for an empty place.

juce::String gainText(int halfDecibels); // Such as "+3.5 dB"

// The slider for what an automation note changes, also one that stands only in a large view. Null for something without
// a slider.
const EffectSetting* sliderFor(const EffectControl&);

// What automation notes change with this setting of the effect. Null when it has no such setting.
const EffectControl* controlOf(const Effect&, std::string_view id);
bool isLit(const EffectButton&, const Effect&);

// What automation notes change about this effect and only its large view shows. In the rack, Edit stands for all of it.
std::vector<const EffectControl*> controlsBehindEdit(const Effect&);

} // namespace iconsequence::mixer
