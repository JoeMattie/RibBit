#pragma once

#include "synth/engine/SoundRecording.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <memory>
#include <utility>

namespace iconsequence {

/// A column of a song as it sounds forwards, up to one of its steps.
struct WorkedOutColumn {
    SoundRecording recording;
    SoundRecording::Step lastStep;
};

/// Hands worked-out columns to the sound thread, and gets them back, without locks. The one who works them out
/// allocates and frees them. What the sound thread still plays stays until it gives it back.
class ColumnShelf {
public:
    static constexpr std::size_t places = 8;

    // The one who works out.

    /// False when there is no room.
    bool put(std::unique_ptr<const WorkedOutColumn> column)
    {
        for (Place& place : all)
            if (place.state.load(std::memory_order_acquire) == State::empty) {
                place.column = std::move(column);
                place.state.store(State::offered, std::memory_order_release);
                return true;
            }
        return false;
    }

    bool hasRoom() const
    {
        return std::ranges::any_of(
            all, [](const Place& place) { return place.state.load(std::memory_order_acquire) == State::empty; });
    }

    /// Whether this step of a column can be played from here.
    bool has(const SoundRecording::Step& step) const
    {
        for (const Place& place : all) {
            if (place.state.load(std::memory_order_acquire) != State::offered)
                continue;
            const SoundRecording::Step& last = place.column->lastStep;
            if (last.column == step.column && last.sound == step.sound && last.number >= step.number)
                return true;
        }
        return false;
    }

    /// Asks for every column back that is not needed any more, and frees those that have come back.
    template <typename IsNeeded>
    void tidy(const IsNeeded& isNeeded)
    {
        for (Place& place : all) {
            const State state = place.state.load(std::memory_order_acquire);
            if (state == State::offered && !isNeeded(*place.column)) {
                place.state.store(State::askedBack, std::memory_order_release);
            } else if (state == State::givenBack) {
                place.column.reset();
                place.state.store(State::empty, std::memory_order_release);
            }
        }
    }

    /// Only while the sound thread does not run.
    void clear()
    {
        for (Place& place : all) {
            place.column.reset();
            place.state.store(State::empty, std::memory_order_release);
        }
    }

    // The sound thread.

    /// Null when nothing is offered in this place. What it gets stays until giveBack().
    const WorkedOutColumn* at(std::size_t place) const noexcept
    {
        return all[place].state.load(std::memory_order_acquire) == State::offered ? all[place].column.get() : nullptr;
    }

    template <typename IsInUse>
    void giveBack(const IsInUse& isInUse) noexcept
    {
        for (Place& place : all)
            if (place.state.load(std::memory_order_acquire) == State::askedBack && !isInUse(*place.column))
                place.state.store(State::givenBack, std::memory_order_release);
    }

private:
    enum class State { empty, offered, askedBack, givenBack };

    struct Place {
        std::unique_ptr<const WorkedOutColumn> column;
        std::atomic<State> state{State::empty};
    };

    std::array<Place, places> all;
};

} // namespace iconsequence
