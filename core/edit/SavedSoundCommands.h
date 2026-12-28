#pragma once

#include "core/edit/Command.h"

#include <string>

namespace iconsequence {

// Changes to Song::savedSounds, the sounds that a person keeps in the song. Their names tell them apart, and capital
// letters count here. None of these changes how an instrument sounds.

/// Keeps the sound of this instrument under this name, at the end of the list. The instrument takes the name as well.
/// Refused when the list is full or has the name already.
Command saveSound(InstrumentNumber number, std::string name);

/// Keeps this sound under the name that it has, at the end of the list. It can come from anywhere. Refused as above.
Command addSavedSound(Instrument sound);

/// As saveSound(), but in the place of the saved sound with the old name, which is lost. It may be the same name.
Command saveSoundOver(std::string oldName, InstrumentNumber number, std::string name);

Command renameSavedSound(std::string oldName, std::string name);
Command removeSavedSound(std::string name);

} // namespace iconsequence
