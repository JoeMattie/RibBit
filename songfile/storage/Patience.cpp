#include "songfile/storage/Patience.h"

#include <thread>
#include <utility>

namespace iconsequence {

namespace {

constexpr int mostTries = 40;
constexpr std::chrono::milliseconds betweenTries{50};

void sleep(std::chrono::milliseconds time)
{
    std::this_thread::sleep_for(time);
}

} // namespace

Patience::Patience(std::function<void(std::chrono::milliseconds)> usedWait) : wait(usedWait ? std::move(usedWait) : sleep) {}

DiskResult Patience::tryUntilFree(const std::filesystem::path& path, const std::function<DiskResult()>& action)
{
    const int most = isKnownAsHeld(path) ? 1 : mostTries;
    for (int tries = 1;; ++tries) {
        const DiskResult result = action();
        const bool isHeld = result == DiskResult::inUse || result == DiskResult::notAllowed;
        if (!isHeld || tries == most) {
            remember(path, isHeld);
            return result;
        }
        wait(betweenTries);
    }
}

bool Patience::isKnownAsHeld(const std::filesystem::path& path)
{
    const std::lock_guard guard(mutex);
    return held.contains(path);
}

void Patience::remember(const std::filesystem::path& path, bool isHeld)
{
    const std::lock_guard guard(mutex);
    if (isHeld)
        held.insert(path);
    else
        held.erase(path);
}

} // namespace iconsequence
