#pragma once

#include "OwnSkin.h"
#include "songfile/storage/Disk.h"

namespace iconsequence::look {

struct NamedSkin {
    juce::String name;
    Skin skin;
};

// The skins that come with the app, in the order of their cards. The first is the look of RibBit.
const std::vector<NamedSkin>& readyMadeSkins();
const NamedSkin* readyMadeSkin(const juce::String& name); // Null when this version has none with that name.

// The one that somebody chose last on this computer, or else the first, as the app draws with it now. A name that this
// version does not know stays in the settings, so that another version still finds it.
NamedSkin chosenSkin(const juce::PropertySet& settings);

// The file of a skin that somebody made. When something else is in it later, it is the file of another skin.
struct FileOfSkin {
    juce::String name;
    Checksum content;

    friend bool operator==(const FileOfSkin&, const FileOfSkin&) = default;
};

struct OwnSkinWithFile {
    OwnSkin skin;
    std::optional<FileOfSkin> file; // The one that it came from or that it was saved in last, if there is any.

    friend bool operator==(const OwnSkinWithFile&, const OwnSkinWithFile&) = default;
};

// The same, if somebody made it. The settings hold all of it, so the app can begin with it before any file is read, and
// also without its file.
std::optional<OwnSkinWithFile> chosenOwnSkin(const juce::PropertySet& settings);

// Whether the notes take a quarter of the hue of their instrument. It belongs to the app and not to a skin, so it stays
// when somebody chooses another one. Off at first.
bool isInstrumentInNotes(const juce::PropertySet& settings);
void setInstrumentInNotes(bool, juce::PropertySet& settings, juce::Component& window); // The notes change at once.
Skin withInstrumentInNotes(Skin, bool);

// Everything in the window changes at once, and the app begins with this skin from now on.
void choose(const NamedSkin&, juce::PropertySet& settings, juce::Component& window);
void choose(const OwnSkinWithFile&, juce::PropertySet& settings, juce::Component& window);

// For when only the name or the file of the chosen skin is another one now.
void remember(const OwnSkinWithFile&, juce::PropertySet& settings);

} // namespace iconsequence::look
