#pragma once

#include "core/model/Instrument.h"
#include "core/support/Result.h"
#include "songfile/format/ReadReport.h"

#include <string>
#include <vector>

namespace iconsequence {

// Which of the person's own sounds. Two folders may each have a sound with the same name.
struct OwnPresetId {
    std::string name;
    std::string folder = {}; // Empty for the only folder there is so far.
};

// The case of the letters in a name does not count, because it does not count on most disks.
bool isSameName(const std::string&, const std::string&);
bool isSamePreset(const OwnPresetId&, const OwnPresetId&);

struct OwnPreset {
    Instrument sound;
    std::string folder = {};
    ReadReport report = {}; // What opening its file says.

    OwnPresetId id() const { return {sound.name, folder}; }
};

// The sounds a person saved with SAVE AS. The screen's thread is the only one that uses it.
//
// The callers have already checked a name with PresetList::problemWithName().
class OwnPresets {
public:
    virtual ~OwnPresets() = default;

    // In the order to show them. Do not keep the reference: the list can change with each message.
    virtual const std::vector<OwnPreset>& all() const = 0;

    // Keeps this sound under its own name, in place of an older one with that name in that folder.
    virtual Status save(OwnPreset) = 0;
    virtual Status rename(const OwnPresetId&, const std::string& newName) = 0;
    virtual Status remove(const OwnPresetId&) = 0;

    // Whether they are still there the next time the app starts. The page warns when they are not.
    virtual bool areKeptForNextTime() const = 0;

    // Tells its listeners, a moment later, when the list has changed without one of the calls above.
    juce::ChangeBroadcaster changes;
};

// Forgets everything when the app closes. For tests and checks, which leave the person's files alone.
class OwnPresetsInMemory final : public OwnPresets {
public:
    const std::vector<OwnPreset>& all() const override { return presets; }
    Status save(OwnPreset) override;
    Status rename(const OwnPresetId&, const std::string& newName) override;
    Status remove(const OwnPresetId&) override;
    bool areKeptForNextTime() const override { return false; }

private:
    void sortByName();

    std::vector<OwnPreset> presets;
};

} // namespace iconsequence
