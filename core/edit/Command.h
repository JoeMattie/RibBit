#pragma once

#include "core/model/Song.h"
#include "core/support/Result.h"

#include <functional>
#include <optional>
#include <string>

namespace iconsequence {

/// One change to a song. Make one with the functions in SlotCommands.h, SongCommands.h,
/// InstrumentCommands.h or RecordCommands.h, and hand it to Editor::apply.
///
/// To add a new kind of change, write a function that returns a Command. Undo then works by itself,
/// because Editor keeps the song from before the change.
struct Command {
    std::string label;        ///< What Undo shows, such as "Paste".
    std::optional<int> place; ///< Which column of the song to show after undo or redo, if the change is in one.

    /// Changes the song it is given, or returns an Error. After an Error the song is thrown away,
    /// so a half-made change does no harm.
    std::function<Status(Song&)> change;

    /// True only for a change that writes nothing but velocities. A held chord goes on through Undo and Redo of it.
    bool changesOnlyVelocity = false;
};

} // namespace iconsequence
