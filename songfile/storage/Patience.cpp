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

DiskResult Patience::tryUntilFree(const std::filesystem::path&, const std::function<DiskResult()>& action)
{
    for (int tries = 1;; ++tries) {
        const DiskResult result = action();
        if (tries == mostTries || (result != DiskResult::inUse && result != DiskResult::notAllowed))
            return result;
        wait(betweenTries);
    }
}

} // namespace iconsequence
