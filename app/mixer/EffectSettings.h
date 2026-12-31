#pragma once

#include "core/model/EffectControls.h"
#include "core/model/Racks.h"
#include "core/model/Song.h"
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

    // For a setting that does not go back to the amount with which the effect comes into the rack.
    std::optional<int> afterDoubleClick = {};
};

inline bool isOutputVolume(const Effect& effect, const EffectSetting& setting)
{
    return std::string_view{setting.id} == "volume" && !std::holds_alternative<Delay>(effect)
        && !std::holds_alternative<Reverb>(effect);
}

inline bool showsRowMix(const Effect& effect, int place)
{
    return hasRowMix(effect) && (rackOf(place) != Rack::tracks || stripMixOf(effect) == nullptr);
}

// A button of an effect. It switches something on and off, or it is one of several of which only one is lit.
struct EffectButton {
    const char* id; // As automation notes call it, in core/model/EffectControls.h.
    const char* text;
    const char* name; // For screen readers.
    const char* explanation;
    std::optional<int> choice = {}; // Which of several, from 0.
};

struct EffectRow {
    std::vector<EffectSetting> settings;    // Only one of them is shown at a time.
    std::vector<EffectButton> buttons = {}; // At the right end of the row, or all over it where there is no setting.
};

class LargeView;

// Of an effect that is no pedal. Eight of these stand on the shelf side by side without sliding.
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
    // For an effect with several bands. Its pedal shows one at a time, and has a slider before the others that chooses
    // it. Each row then has one setting for each band, in their order. It can have a second one for each after these,
    // if two take turns, as isShown() says.
    int bandCount = 0;
    int bandOf(size_t placeInRow) const { return static_cast<int>(placeInRow) % bandCount; } // Both count from 0.
    int width = boxWidth;            // On the shelf.
    const char* shortName = nullptr; // For the head of its box and beside the sends, if the name is too long for these.
    std::vector<EffectSetting> lists = {}; // Shown on screens with arrows or a dropdown list, instead of sliders.
    // Null as long as it is only a box with rows.
    std::shared_ptr<const PedalDesign> (*pedal)() = [] { return std::shared_ptr<const PedalDesign>{}; };
};

// Whether a design has one place for each row of settings and for each button, one for the choice of a band if there
// are several, all that is needed to draw them, and a glass to open the large view of the effect, if there is one.
bool fits(const PedalDesign&, const EffectKind&);
// Null for a kind that stands in a box, also because its design does not fit.
std::shared_ptr<const PedalDesign> pedalOf(const EffectKind&);

const std::vector<EffectKind>& effectKinds();
const EffectButton& onButton(); // Every kind has it.

const EffectKind* kindOf(const Effect&); // Null for an empty place.
// In FX 1 to 8: the note of the kind, or what is so instead because somebody has chosen Insert or Send.
const char* whatTracksDoIn(const Song&, int place);
juce::String shortNameOf(const Effect&); // Empty for an empty place.

juce::String stepsText(int twelfths); // Such as "1⅓ steps" for 16
template <const auto& all>
juce::String stepsText(StepLengthOf<all> length)
{
    return stepsText(length.twelfths());
}
juce::String gainText(int halfDecibels); // Such as "+3.5 dB"
juce::String signedPercent(int amount);  // Such as "+40%"

// The slider for what an automation note changes, also one that stands only in a large view. Null for something without
// a slider.
const EffectSetting* sliderFor(const EffectControl&);

// What automation notes change with this setting of the effect. Null when it has no such setting.
const EffectControl* controlOf(const Effect&, std::string_view id);
bool isLit(const EffectButton&, const Effect&);

// What automation notes change about the bands that the pedal does not show, for an effect with several of them. The
// band that it shows counts from 0.
std::vector<const EffectControl*> controlsOfOtherBands(const Effect&, int shownBand);

} // namespace iconsequence::mixer
