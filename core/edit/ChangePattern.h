#pragma once

#include "core/edit/Command.h"
#include "core/edit/PatternEdit.h"
#include "core/edit/Refused.h"

#include <functional>
#include <string>
#include <utility>

namespace iconsequence {

inline Error outsideGrid()
{
    return refused("That is outside the grid.");
}

/// A command that changes one pattern, and leaves all tails exactly as the change left them.
/// Most commands want editPattern() instead.
inline Command changePattern(std::string label, PatternId id, std::function<Status(const Song&, Pattern&)> change)
{
    return {std::move(label), id, [id, change = std::move(change)](Song& song) -> Status {
                Pattern* pattern = song.findPattern(id);
                if (!pattern)
                    return refused("That pattern is no longer in the song.");
                return change(song, *pattern);
            }};
}

/// A command that edits one pattern, and then settles its tails. See PatternEdit.
inline Command editPattern(std::string label, PatternId id, std::function<Status(const Song&, PatternEdit&)> change)
{
    return changePattern(std::move(label), id,
        [change = std::move(change)](const Song& song, Pattern& pattern) -> Status {
            PatternEdit edit(pattern);
            Status status = change(song, edit);
            edit.finish();
            return status;
        });
}

} // namespace iconsequence
