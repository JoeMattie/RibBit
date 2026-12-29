#pragma once

#include "EffectSettings.h"

namespace iconsequence::mixer {

// Opens the list of all kinds of effects that can stand in this place, at its button with the plus. Nothing comes when
// nobody chooses one, or when the button has gone meanwhile.
void openListOfKinds(juce::Component& button, int place, std::function<void(const EffectKind&)> onChoose);

} // namespace iconsequence::mixer
