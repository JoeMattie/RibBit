// STUB: live recording is not built yet.

#include "core/edit/RecordCommands.h"

namespace iconsequence {

Command recordSlots(std::vector<RecordedSlot>, RecordOptions)
{
    return {"Record", std::nullopt, [](Song&) -> Status {
                return Error{ErrorKind::notBuiltYet, "Live recording is not built yet."};
            }};
}

} // namespace iconsequence
