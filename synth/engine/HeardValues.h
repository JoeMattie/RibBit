#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace iconsequence {

/// What automation notes have made of the controls of a song that plays, so that the screen can show it. The numbers of
/// the controls and their values are those of SongAutomation.h.
///
/// The sound thread writes and the screen's thread reads. Neither ever waits for the other, and only the constructor
/// allocates memory. Each value is right by itself. When several change in one block, a reader can see the first ones a
/// moment before news() says so.
class HeardValues {
public:
    HeardValues();

    /// How far the sound thread was when it last published. It has taken in so many of the songs and commands that were
    /// sent. See LiveEngine::songsSent() and commandsSent(). A Play that waits for the other song to end its step is not
    /// among them yet.
    struct News {
        std::uint64_t songs = 0;
        std::uint64_t commands = 0;
        std::uint32_t changes = 0;

        friend bool operator==(const News&, const News&) = default;
    };

    // Sound thread.
    void set(std::size_t control, float value) noexcept { write(control, value); }
    void setAsInSong(std::size_t control) noexcept;
    /// After each block.
    void publish(std::uint64_t songsTaken, std::uint64_t commandsTaken) noexcept;

    // Screen's thread.
    /// While this stays the same, so do all values. Ask for it before the values, which are at least as new then.
    News news() const noexcept;
    /// Empty while the control is as the song has it.
    std::optional<float> at(std::size_t control) const noexcept;

private:
    void write(std::size_t control, float value) noexcept;

    std::vector<std::atomic<float>> values; ///< Not a number for a control that is as the song has it.
    std::atomic<std::uint64_t> songs{0};
    std::atomic<std::uint64_t> commands{0};
    std::atomic<std::uint32_t> changes{0};
    bool hasChanged = false; ///< Since the last publish(). Sound thread only.
};

} // namespace iconsequence
