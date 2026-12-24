#pragma once

#include "synth/engine/CommandQueue.h"
#include "synth/engine/Handover.h"
#include "synth/engine/SongPlayer.h"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace iconsequence {

/// Brings songs and commands from the screen's thread to the sound thread. Nobody locks or waits.
///
/// Whenever the sound thread looks, it finds both in the order they were sent:
///   - A command never meets a song from before the one it was sent after.
///   - A song is never used without the commands that were sent before it. So a song that is opened
///     after a Stop is not heard before that Stop.
class Inbox {
public:
    /// Screen's thread.
    void send(PlayableSong song);

    /// Screen's thread. False when no more commands fit, and this one is then lost.
    bool send(const PlayerCommand& command);

    /// Screen's thread.
    std::uint64_t commandsSent() const { return sent; }

    /// Screen's thread. How many more commands will fit at least.
    std::size_t room() const noexcept { return commands.room(); }

    // The sound thread calls these three in this order. Something may be sent between any two of them.
    void countCommands() noexcept;
    const PlayableSong* newestSong() noexcept; ///< Null before the first one. Valid until the next call.
    std::optional<PlayerCommand> nextCommand() noexcept; ///< Empty after the last one that goes with the song.

    /// Sound thread.
    std::uint64_t commandsTaken() const { return taken; }

private:
    struct SentSong {
        PlayableSong song;
        std::uint64_t commandsBefore;
    };

    Handover<SentSong> songs;
    CommandQueue<PlayerCommand, SongPlayer::mostWaiting> commands;

    std::uint64_t sent = 0; // Screen's thread only.

    // Sound thread only.
    std::uint64_t taken = 0;
    std::uint64_t due = 0; ///< How many of all commands to take before the song is used.
};

} // namespace iconsequence
