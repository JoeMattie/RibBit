#include "export/render/BackgroundJob.h"

#include <doctest/doctest.h>

#include <chrono>
#include <stdexcept>
#include <thread>
#include <vector>

using namespace iconsequence;

namespace {

Status waitFor(const BackgroundJob& job)
{
    const auto giveUp = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (!job.result()) {
        REQUIRE(std::chrono::steady_clock::now() < giveUp);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return *job.result();
}

Status workUntilCancelled(const JobControl& control)
{
    while (!control.cancelled())
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    return Error{ErrorKind::cancelled, "Cancelled."};
}

} // namespace

TEST_CASE("a job runs on another thread, and what it made can be read when it has ended")
{
    std::thread::id worker;
    std::vector<int> made;
    BackgroundJob job([&](const JobControl& control) -> Status {
        worker = std::this_thread::get_id();
        for (int i = 0; i < 1000; ++i)
            made.push_back(i);
        control.report(1);
        return Done{};
    });
    CHECK(waitFor(job).ok());
    CHECK(worker != std::this_thread::get_id());
    CHECK(made.size() == 1000);
    CHECK(job.fractionDone() == 1);
}

TEST_CASE("cancel stops a job")
{
    BackgroundJob job(workUntilCancelled);
    CHECK_FALSE(job.result());
    job.cancel();
    const Status status = waitFor(job);
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().kind == ErrorKind::cancelled);
}

TEST_CASE("a job that is thrown away stops")
{
    bool hasStopped = false;
    {
        const BackgroundJob job([&](const JobControl& control) -> Status {
            const Status status = workUntilCancelled(control);
            hasStopped = true;
            return status;
        });
    }
    CHECK(hasStopped);
}

TEST_CASE("an exception ends the job and not the app")
{
    BackgroundJob job([](const JobControl&) -> Status { throw std::runtime_error("No memory."); });
    CHECK_FALSE(waitFor(job).ok());
}

TEST_CASE("the progress of a part fits into the whole")
{
    double whole = 0;
    bool stop = false;
    const JobControl job{.onProgress = [&](double done) { whole = done; }, .shouldCancel = [&] { return stop; }};
    const JobControl part = partOf(job, 0.8, 1);
    part.report(0);
    CHECK(whole == doctest::Approx(0.8));
    part.report(0.5);
    CHECK(whole == doctest::Approx(0.9));
    part.report(1);
    CHECK(whole == doctest::Approx(1));
    CHECK_FALSE(part.cancelled());
    stop = true;
    CHECK(part.cancelled());
    CHECK_FALSE(partOf({}, 0, 1).cancelled());
}
