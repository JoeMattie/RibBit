#pragma once

#include "Skin.h"

namespace iconsequence::look {

struct NamedSkin {
    juce::String name;
    Skin skin;
};

// The skins that come with the app, in the order of their cards. The first is the look of RibBit.
const std::vector<NamedSkin>& readyMadeSkins();
const NamedSkin* readyMadeSkin(const juce::String& name); // Null when this version has none with that name.

// The one that somebody chose last on this computer, or else the first. A name that this version does not know stays in
// the settings, so that another version still finds it.
const NamedSkin& chosenSkin(const juce::PropertySet& settings);

// Everything in the window changes at once, and the app begins with this skin from now on.
void choose(const NamedSkin&, juce::PropertySet& settings, juce::Component& window);

} // namespace iconsequence::look
