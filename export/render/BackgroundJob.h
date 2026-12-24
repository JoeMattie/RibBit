#pragma once

#include "core/support/JobControl.h"
#include "core/support/Result.h"

#include <atomic>
#include <functional>
#include <optional>
#include <thread>

namespace iconsequence {

/// Runs one long job, such as an export, on a thread of its own. Use it from one thread, the screen's.
class BackgroundJob {
public:
    using Work = std::function<Status(const JobControl&)>;

    /// Starts at once. Give the work its own copy of the song.
    explicit BackgroundJob(Work newWork);

    /// Cancels the job if it still runs, and waits for it to stop.
    ~BackgroundJob();
    BackgroundJob(const BackgroundJob&) = delete;
    BackgroundJob& operator=(const BackgroundJob&) = delete;

    double fractionDone() const { return fraction.load(std::memory_order_relaxed); }

    /// Asks the job to stop. It still takes a moment, until result() has something.
    void cancel() { shouldCancel.store(true, std::memory_order_relaxed); }

    /// How the job ended, or empty while it runs. Then everything that the work wrote can be read.
    std::optional<Status> result() const;

private:
    void run();

    Work work;
    std::atomic<double> fraction{0};
    std::atomic<bool> shouldCancel{false};
    std::atomic<bool> hasEnded{false};
    std::optional<Status> ending;
    std::thread thread; // The last one, so that everything else is ready when it starts.
};

/// The control for one part of a longer job, whose progress goes from `from` to `to` in the whole.
JobControl partOf(const JobControl& job, double from, double to);

} // namespace iconsequence
