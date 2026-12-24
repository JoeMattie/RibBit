#pragma once

#include "core/model/Instrument.h"
#include "core/support/Result.h"

#include <string>
#include <vector>

namespace iconsequence {

// The sounds a person saved with SAVE AS. The screen's thread is the only one that uses it.
//
// Names are what tells them apart, whatever the case of the letters, because most disks do the same.
// The callers have already checked a name with PresetList::problemWithName().
class OwnPresets {
public:
    virtual ~OwnPresets() = default;

    // In the order to show them. Do not keep the reference: the list can change with each message.
    virtual const std::vector<Instrument>& all() const = 0;

    // Keeps this sound under its own name, in place of an older one with that name.
    virtual Status save(Instrument sound) = 0;
    virtual Status rename(const std::string& name, const std::string& newName) = 0;
    virtual Status remove(const std::string& name) = 0;

    // Whether they are still there the next time the app starts. The page warns when they are not.
    virtual bool areKeptForNextTime() const = 0;

    // Tells its listeners, a moment later, when the list has changed without one of the calls above.
    juce::ChangeBroadcaster changes;
};

bool isSameName(const std::string&, const std::string&);

// Forgets everything when the app closes. For tests and checks, which leave the person's files alone.
class OwnPresetsInMemory final : public OwnPresets {
public:
    const std::vector<Instrument>& all() const override { return sounds; }
    Status save(Instrument sound) override;
    Status rename(const std::string& name, const std::string& newName) override;
    Status remove(const std::string& name) override;
    bool areKeptForNextTime() const override { return false; }

private:
    void sortByName();

    std::vector<Instrument> sounds;
};

} // namespace iconsequence
