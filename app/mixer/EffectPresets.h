#pragma once

#include "../synth/NamesInList.h"
#include "EffectSettings.h"
#include "OwnEffects.h"
#include "PlaceOfEffect.h"

namespace iconsequence::mixer {

// Settings for one kind of effect under a name. Whether the effect is on, its place and what the tracks send to it are
// no part of a preset.
struct EffectPreset {
    std::string name;
    std::string purpose; // What one hears.
    Effect settings;
    SoundFolder folder = {};
    SoundId id = Identity(); // As in the list of sounds, but one of Defaults has an identity too.

    bool isOwn() const { return folder.kind == SoundFolder::Kind::own; }
};

// Those that come with the app, for the kind of this effect. The first one has the settings with which it comes into
// the rack. Empty for an empty place.
const std::vector<EffectPreset>& defaultPresetsFor(const Effect&);

bool haveSameSettings(const Effect&, const Effect&); // As far as a preset has them.

// Where the settings of an effect come from.
struct PresetInUse {
    std::optional<EffectPreset> preset; // Nothing when nobody knows.
    bool isChanged = false;
    // An own one that somebody has picked or saved for this effect since the song was opened, and nothing else has
    // changed it since. Only then may Save put these settings into it without a question.
    bool isSure = false;

    juce::String shownName() const;
};

// All presets for one kind of effect: those that come with the app, then the person's own, folder by folder.
class EffectPresets {
public:
    EffectPresets(const OwnEffects& ownEffects, const Effect& ofThisKind) : own(ownEffects), kind(ofThisKind) {}

    std::vector<EffectPreset> all() const;
    std::vector<SoundFolder> folders() const;
    std::vector<EffectPreset> in(const SoundFolder&) const;

    // Which one the effect at this place has, which counts as in PlaceOfEffect.h. It is the one that somebody picked or
    // saved. When nobody has, it is one with the same settings. `lastSeen` is what was in use here before, so that such
    // a one keeps its name, too, after a slider has moved.
    PresetInUse inUse(const Song&, int place, const std::optional<SoundId>& lastSeen) const;
    // The one after it or before it in this folder. After the last one comes the first. None when the folder is empty.
    std::optional<EffectPreset> next(const PresetInUse&, const SoundFolder&, int direction) const;

private:
    const OwnEffects& own;
    const Effect kind;
};

} // namespace iconsequence::mixer
