#pragma once

#include "PlaceOfEffect.h"
#include "core/model/EffectGoals.h"

namespace iconsequence::mixer {

// One line in the list of all ways that the sound can go through an effect.
struct WayToGoal {
    EffectGoal goal;
    juce::String name, effect; // Such as "Send to 5-8", or "Send to FX 4" and " - Lily Echo (Delay)".
    juce::String note;
    bool canBeChosen = true;

    friend bool operator==(const WayToGoal&, const WayToGoal&) = default;
};

// Empty for an effect that has only one way.
std::vector<WayToGoal> waysFor(const Song&, int place);

// Stands between an effect and its preset and says how the sound goes through that effect: "Insert", or "Send to" and
// below it where to. A press opens the list to choose from. Where there is only one way, it is gray and keeps its
// place.
class GoalButton final : public juce::Button {
public:
    static constexpr int width = 92;

    GoalButton();

    void show(const Song&, int place);
    bool hasChoice() const { return !shown.ways.empty(); }

    std::function<void()> beforeChoice = [] {}; // The news of a change may still be on its way. Then nothing comes.
    std::function<void(int place, const EffectGoal&)> onChoose = [](int, const EffectGoal&) {};

private:
    struct Shown {
        std::optional<Identity> song;
        int place = -1;
        EffectGoal goal;
        std::vector<WayToGoal> ways;

        friend bool operator==(const Shown&, const Shown&) = default;
    };

    struct OpenList {};

    void openList();
    void closeList();
    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

    Shown shown;
    juce::String above, words; // Nothing stands above "Insert".
    std::shared_ptr<OpenList> list; // Only while it is on the screen.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GoalButton)
};

} // namespace iconsequence::mixer
