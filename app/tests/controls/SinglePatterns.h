#pragma once

#include "Rig.h"

#include "tests/support/Songs.h"

namespace iconsequence::test {

// For songs in which every place plays a single pattern, in the first row.

inline PatternId idAt(const Rig& rig, int place)
{
    return rig.app.editor.song().order.at(static_cast<std::size_t>(place)).at(0).value();
}

inline PatternId shownId(const Rig& rig)
{
    return idAt(rig, rig.app.workspace.shownPlace());
}

/// The place that plays must be in the song.
inline PatternId heardId(const Rig& rig)
{
    return idAt(rig, rig.app.workspace.playhead().place.value());
}

/// Opens a song that plays pattern 1 and then pattern 2.
inline void openTwoPatterns(Rig& rig)
{
    Song song = songWithFourPatterns();
    song.order = inFirstRow({PatternId{1}, PatternId{2}});
    REQUIRE(rig.app.workspace.openSong(song).ok());
    rig.deliverChanges();
}

} // namespace iconsequence::test
