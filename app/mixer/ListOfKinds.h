#pragma once

#include "EffectSettings.h"

namespace iconsequence::mixer {

// The list of all kinds of effects that can stand in a place, which its button with the plus opens.
class ListOfKinds final {
public:
    ListOfKinds() = default;

    // Nothing comes when nobody chooses one, or when this has gone meanwhile. `isStillEmpty` is asked right after the
    // choice, because Undo may have brought an effect back while the list was open.
    void open(juce::Component& button, int place, std::function<bool()> isStillEmpty,
              std::function<void(const EffectKind&)> onChoose);

    // For another song, which it was not opened for. Nothing comes any more, also when somebody has just chosen.
    void close();

private:
    struct Opened {
        bool isOnScreen = true;
    };
    std::shared_ptr<Opened> opened;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ListOfKinds)
};

} // namespace iconsequence::mixer
