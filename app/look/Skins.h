#pragma once

#include "OwnSkin.h"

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
NamedSkin chosenSkin(const juce::PropertySet& settings);

// The same, if somebody made it. The settings hold all of it, so the app can begin with it before any file is read, and
// also without its file.
std::optional<OwnSkin> chosenOwnSkin(const juce::PropertySet& settings);

// Everything in the window changes at once, and the app begins with this skin from now on.
void choose(const NamedSkin&, juce::PropertySet& settings, juce::Component& window);
void choose(const OwnSkin&, juce::PropertySet& settings, juce::Component& window);

} // namespace iconsequence::look
