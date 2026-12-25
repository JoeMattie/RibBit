#pragma once

#include "core/edit/Command.h"

#include <vector>

namespace iconsequence {

/// One slot that live recording filled or passed over.
struct RecordedSlot {
    int place = 0; ///< The column of the song.
    SlotPosition position;
    /// A Note for a key press and a Stop for a release. Empty means that the playhead passed the slot
    /// while recording and nothing was played there.
    Slot slot;
};

/// What live recording does to old notes that the playhead passes.
enum class OldNotes { keep, wipe };

struct RecordOptions {
    OldNotes oldNotes = OldNotes::keep;
};

/// Writes what was recorded since the last call. Wrap a whole take in Editor::beginGroup() and
/// endGroup() to undo it in one go.
Command recordSlots(std::vector<RecordedSlot> recorded, RecordOptions options = {});

} // namespace iconsequence
