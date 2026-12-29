#pragma once

#include "EffectSettings.h"
#include "PlaceOfEffect.h"

namespace iconsequence::mixer {

// Settings for one kind of effect under a name. Whether the effect is on, its place and what the tracks send to it are
// no part of a preset.
struct EffectPreset {
    std::string name;
    std::string purpose; // What one hears.
    Effect settings;
    Identity id{}; // For Song::effectPresets.
};

// Those that come with the app, for the kind of this effect. The first one has the settings with which it comes into
// the rack. Empty for an empty place.
const std::vector<EffectPreset>& defaultPresetsFor(const Effect&);

bool haveSameSettings(const Effect&, const Effect&); // Whether they are on or off.

// Where the settings of an effect come from.
struct PresetInUse {
    const EffectPreset* preset = nullptr; // Null when nobody knows.
    bool isChanged = false;

    juce::String shownName() const;
};

// `place` counts as in PlaceOfEffect.h. It is the one that somebody chose. When nobody has, it is one with the same
// settings. `lastSeen` is what was in use here before, so that such a one keeps its name, too, after a slider has
// moved.
PresetInUse presetInUse(const Song&, int place, const std::optional<Identity>& lastSeen);

// The one after it or before it. After the last one comes the first. For an empty place there is none.
const EffectPreset* nextPreset(const Effect&, const PresetInUse&, int direction);

} // namespace iconsequence::mixer
