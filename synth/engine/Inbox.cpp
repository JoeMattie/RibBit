#include "synth/engine/Inbox.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

void Inbox::send(PlayableSong song)
{
    songs.publish({std::move(song), sent, ++sentSongs});
}

bool Inbox::send(const PlayerCommand& command)
{
    const bool accepted = commands.push(command);
    if (accepted)
        ++sent;
    return accepted;
}

void Inbox::countCommands() noexcept
{
    due = std::max<std::uint64_t>(due, taken + commands.waiting());
}

const PlayableSong* Inbox::newestSong() noexcept
{
    const SentSong* newest = songs.newest();
    if (!newest)
        return nullptr;
    due = std::max(due, newest->commandsBefore);
    takenSong = newest->number;
    return &newest->song;
}

std::optional<PlayerCommand> Inbox::nextCommand() noexcept
{
    if (taken == due)
        return std::nullopt;
    ++taken;
    return commands.pop();
}

} // namespace iconsequence
