#include "core/edit/SavedSoundCommands.h"

#include "core/edit/Refused.h"

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace iconsequence {

namespace {

std::vector<Instrument>::iterator savedSound(Song& song, const std::string& name)
{
    return std::ranges::find(song.savedSounds, name, &Instrument::name);
}

Error nameIsTaken()
{
    return refused("This song already has a saved sound with this name.");
}

Error noSuchSound()
{
    return refused("This song does not have that saved sound any more.");
}

/// Renames the instrument, and gives back its sound to keep. Nothing when there is no such instrument.
std::optional<Instrument> nameAndCopy(Song& song, InstrumentNumber number, const std::string& name)
{
    if (!song.findInstrument(number))
        return std::nullopt;
    Instrument& instrument = song.instruments.at(number.value() - 1);
    instrument.name = name;
    Instrument copy = instrument;
    copy.sound = Identity();
    copy.colour.reset(); // It belongs to the number.
    return copy;
}

} // namespace

Command saveSound(InstrumentNumber number, std::string name)
{
    return {"Save sound", std::nullopt, [number, newName = std::move(name)](Song& song) -> Status {
                if (savedSound(song, newName) != song.savedSounds.end())
                    return nameIsTaken();
                if (song.savedSounds.size() >= mostSavedSounds)
                    return refused("This song already has " + std::to_string(mostSavedSounds)
                        + " saved sounds, and no room for more. Delete one first.");
                auto sound = nameAndCopy(song, number, newName);
                if (!sound)
                    return refused("There is no such instrument.");
                song.savedSounds.push_back(std::move(*sound));
                return Done{};
            }};
}

Command saveSoundOver(std::string oldName, InstrumentNumber number, std::string name)
{
    return {"Save sound", std::nullopt,
        [old = std::move(oldName), number, newName = std::move(name)](Song& song) -> Status {
            const auto replaced = savedSound(song, old);
            if (replaced == song.savedSounds.end())
                return noSuchSound();
            if (newName != old && savedSound(song, newName) != song.savedSounds.end())
                return nameIsTaken();
            auto sound = nameAndCopy(song, number, newName);
            if (!sound)
                return refused("There is no such instrument.");
            sound->sound = replaced->sound; // It is the same one with other settings, for whoever came from it.
            *replaced = std::move(*sound);
            return Done{};
        }};
}

Command renameSavedSound(std::string oldName, std::string name)
{
    return {"Rename sound", std::nullopt, [old = std::move(oldName), newName = std::move(name)](Song& song) -> Status {
                const auto renamed = savedSound(song, old);
                if (renamed == song.savedSounds.end())
                    return noSuchSound();
                if (newName != old && savedSound(song, newName) != song.savedSounds.end())
                    return nameIsTaken();
                renamed->name = newName;
                return Done{};
            }};
}

Command removeSavedSound(std::string name)
{
    return {"Delete sound", std::nullopt, [removed = std::move(name)](Song& song) -> Status {
                const auto found = savedSound(song, removed);
                if (found == song.savedSounds.end())
                    return noSuchSound();
                song.savedSounds.erase(found);
                return Done{};
            }};
}

} // namespace iconsequence
