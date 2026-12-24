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

    // In the order to show them. The list stays as it is until one of the changes below.
    virtual const std::vector<Instrument>& all() const = 0;

    // Keeps this sound under its own name, in place of an older one with that name.
    virtual Status save(Instrument sound) = 0;
    virtual Status rename(const std::string& name, const std::string& newName) = 0;
    virtual Status remove(const std::string& name) = 0;

    // Whether they are still there the next time the app starts. The page warns when they are not.
    virtual bool areKeptForNextTime() const = 0;
};

bool isSameName(const std::string&, const std::string&);

// STUB: stands in until sounds are saved as files, as docs/spec/saving-and-export.md describes. It forgets
// everything when the app closes. What takes its place is one more OwnPresets, made where SynthArea makes this.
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
