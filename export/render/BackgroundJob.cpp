#include "export/render/BackgroundJob.h"

#include <exception>
#include <utility>

namespace iconsequence {

BackgroundJob::BackgroundJob(Work newWork) : work(std::move(newWork)), thread([this] { run(); }) {}

BackgroundJob::~BackgroundJob()
{
    cancel();
    thread.join();
}

std::optional<Status> BackgroundJob::result() const
{
    return hasEnded.load(std::memory_order_acquire) ? ending : std::nullopt;
}

void BackgroundJob::run()
{
    const JobControl control{
        .onProgress = [this](double done) { fraction.store(done, std::memory_order_relaxed); },
        .shouldCancel = [this] { return shouldCancel.load(std::memory_order_relaxed); }};
    try {
        ending = work(control);
    } catch (const std::exception&) { // Such as too little memory. Left alone, it would end the app.
        ending = Error{ErrorKind::cannotWrite, "Something went wrong, so the job was stopped."};
    }
    hasEnded.store(true, std::memory_order_release);
}

JobControl partOf(const JobControl& job, double from, double to)
{
    return {.onProgress = [job, from, to](double done) { job.report(from + done * (to - from)); },
        .shouldCancel = job.shouldCancel};
}

} // namespace iconsequence
