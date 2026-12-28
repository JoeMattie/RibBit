#pragma once

#include "OwnPresets.h"

namespace iconsequence {

struct AppContext;

// The sounds that a person keeps in the open song itself. They are a part of the song: its file holds them, and each
// change here is one Undo step. No instrument sounds different after it. Draws nothing.
//
// The case of the letters in a name does not count here, as with the person's own sounds. A song from elsewhere can
// have two names that differ in nothing else, and keeps both.
//
// The callers have already checked a new name with PresetList::problemWithName().
class SongSounds {
public:
    explicit SongSounds(AppContext&);

    // In the order in which they were saved. Do not keep the reference: each change to the song can end it.
    const std::vector<Instrument>& all() const { return editor.song().savedSounds; }
    // The one with this name, or null. Of two, it is the one that is written the same way, or else the first.
    const Instrument* find(const juce::String& name) const;

    // The name to begin with when somebody saves this sound. One of Defaults always gets a number, such as "Kick 1", so
    // that people know their own version from it. Any other keeps its name while that is free, or else gets a number.
    juce::String suggestName(const std::string& sound, bool isFromDefaults) const;

    // What else belongs to the same Undo step.
    using Also = std::function<Status(Song&)>;

    // Keeps the sound of this instrument, which takes the name. `toReplace` is what find() gave for the name when the
    // person agreed to lose that one, or nothing for a new sound. Refused when it is not so any more.
    Status save(InstrumentNumber, const juce::String& name, const std::optional<std::string>& toReplace = {},
                const Also& = {});
    // Keeps it in the place of the saved sound with exactly this name, which the instrument takes.
    Status saveOver(InstrumentNumber, const std::string& name, const Also& = {});
    // Keeps a sound that comes from elsewhere, under the name that it has. suggestName() gives a free one.
    Status add(const Instrument&, const Also& = {});
    // These two change no instrument. The old name is the exact one.
    Status rename(const std::string& oldName, const juce::String& name, const Also& = {});
    Status remove(const std::string& name);

private:
    Status change(Command, const Also& = {});

    const Editor& editor;
    Workspace& workspace;
};

} // namespace iconsequence
