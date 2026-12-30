#pragma once

#include <atomic>
#include <memory>
#include <utility>

namespace iconsequence {

/// Something that needs much memory, and that most songs never use. One thread makes it, and the sound thread may use
/// it from then on.
template <typename Sound>
class WhenNeeded {
public:
    template <typename... Args>
    void make(Args&&... args)
    {
        if (made)
            return;
        made = std::make_unique<Sound>(std::forward<Args>(args)...);
        ready.store(made.get(), std::memory_order_release);
    }
    /// Null until it is made.
    Sound* get() const { return ready.load(std::memory_order_acquire); }
    bool isSilent() const
    {
        const Sound* sound = get();
        return sound == nullptr || sound->isSilent();
    }
    bool isAtRest() const
    {
        const Sound* sound = get();
        return sound == nullptr || sound->isAtRest();
    }
    bool needsPlayed() const
    {
        const Sound* sound = get();
        return sound != nullptr && sound->needsPlayed();
    }
    void clear()
    {
        if (Sound* sound = get())
            sound->clear();
    }

private:
    std::unique_ptr<Sound> made; ///< Not for the sound thread.
    std::atomic<Sound*> ready{nullptr};
};

} // namespace iconsequence
