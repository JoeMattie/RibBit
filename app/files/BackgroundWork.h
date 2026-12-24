#pragma once

#include "songfile/storage/WorkQueue.h"

namespace iconsequence {

// File work that must not make the screen wait. One job after the other, on a thread of its own.
//
// The answer of each job arrives on the screen's thread, unless this is deleted by then. Deleting it finishes
// every job first, so nothing that a person saved is lost.
class BackgroundWork {
public:
    template <typename Work, typename Then>
    void run(Work work, Then then)
    {
        ++jobs;
        queue.add([this, work = std::move(work), then = std::move(then), stillThere = std::weak_ptr<bool>{alive}] {
            auto answer = std::make_shared<decltype(work())>(work());
            juce::MessageManager::callAsync([this, answer, then, stillThere] {
                if (!stillThere.lock())
                    return;
                --jobs;
                then(std::move(*answer));
            });
        });
    }

    // Whether an answer is still to come. For tests, which have to wait for it.
    bool isRunning() const { return jobs > 0; }

private:
    int jobs = 0; // Counted on the screen's thread only.
    WorkQueue queue;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true); // Goes first, and no answer arrives after that.
};

} // namespace iconsequence
