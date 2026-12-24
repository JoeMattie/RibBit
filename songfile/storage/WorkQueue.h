#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

namespace iconsequence {

/// A thread that does what it is given, one after the other. File work belongs here, because a drive can take
/// seconds to answer.
class WorkQueue {
public:
    WorkQueue();
    ~WorkQueue(); ///< Finishes everything it was given first.
    WorkQueue(const WorkQueue&) = delete;
    WorkQueue& operator=(const WorkQueue&) = delete;

    void add(std::function<void()> work);

private:
    void run();

    std::mutex mutex;
    std::condition_variable changed;
    std::deque<std::function<void()>> waiting;
    bool ending = false;
    std::thread thread; ///< Last, so that everything it uses is there when it starts.
};

} // namespace iconsequence
