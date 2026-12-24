#include "songfile/storage/WorkQueue.h"

#include <utility>

namespace iconsequence {

WorkQueue::WorkQueue() : thread([this] { run(); }) {}

WorkQueue::~WorkQueue()
{
    {
        const std::lock_guard guard(mutex);
        ending = true;
    }
    changed.notify_one();
    thread.join();
}

void WorkQueue::add(std::function<void()> work)
{
    {
        const std::lock_guard guard(mutex);
        waiting.push_back(std::move(work));
    }
    changed.notify_one();
}

void WorkQueue::run()
{
    while (true) {
        std::unique_lock guard(mutex);
        changed.wait(guard, [this] { return ending || !waiting.empty(); });
        if (waiting.empty())
            return;
        const std::function<void()> work = std::move(waiting.front());
        waiting.pop_front();
        guard.unlock();
        work();
    }
}

} // namespace iconsequence
