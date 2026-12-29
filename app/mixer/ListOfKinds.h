#pragma once

#include "EffectSettings.h"

namespace iconsequence::mixer {

// Opens the list of all kinds of effects at this button, which has a plus. Nothing comes when nobody chooses one, or
// when the button has gone meanwhile.
void openListOfKinds(juce::Component& button, std::function<void(const EffectKind&)> onChoose);

} // namespace iconsequence::mixer
