// The single-threaded browser runs timers on the same queue as input and animation frames.
#define JUCE_CORE_INCLUDE_NATIVE_HEADERS 1
#include <juce_events/juce_events.h>
#include <juce_events/messages/juce_ApplicationBase.cpp>
#include <juce_events/messages/juce_DeletedAtShutdown.cpp>
#include <juce_events/messages/juce_MessageListener.cpp>
#include <juce_events/messages/juce_MessageManager.cpp>
#include <juce_events/broadcasters/juce_ActionBroadcaster.cpp>
#include <juce_events/broadcasters/juce_AsyncUpdater.cpp>
#include <juce_events/broadcasters/juce_LockingAsyncUpdater.cpp>
#include <juce_events/broadcasters/juce_ChangeBroadcaster.cpp>
#include <juce_events/timers/juce_MultiTimer.cpp>
#include <chrono>
#include <map>

namespace juce {
using Clock = std::chrono::steady_clock;

class Timer::TimerThread {
public:
    std::map<Timer*, Clock::time_point> deadlines;
};

Timer::Timer() noexcept = default;
Timer::Timer(const Timer&) noexcept {}
Timer::~Timer() { stopTimer(); }

void Timer::startTimer(int ms) noexcept
{
    timerPeriodMs = std::max(1, ms);
    timerThread->deadlines[this] = Clock::now() + std::chrono::milliseconds(getTimerInterval());
}

void Timer::startTimerHz(int hz) noexcept
{
    if (hz > 0)
        startTimer(1000 / hz);
    else
        stopTimer();
}

void Timer::stopTimer() noexcept
{
    if (timerPeriodMs.exchange(0))
        timerThread->deadlines.erase(this);
}

void Timer::callPendingTimersSynchronously()
{
    auto shared = SharedResourcePointer<TimerThread>::getSharedObjectWithoutCreating();
    if (!shared)
        return;
    auto& deadlines = (*shared)->deadlines;
    const auto now = Clock::now();
    // A callback can delete any timer or restart it with a later deadline.
    for (;;) {
        const auto next = std::min_element(deadlines.begin(), deadlines.end(),
                                           [](auto& a, auto& b) { return a.second < b.second; });
        if (next == deadlines.end() || next->second > now)
            break;
        auto* timer = next->first;
        next->second = now + std::chrono::milliseconds(timer->getTimerInterval());
        timer->timerCallback();
    }
}

void Timer::callAfterDelay(int ms, std::function<void()> callback)
{
    struct Once final : Timer, DeletedAtShutdown {
        std::function<void()> action;
        void timerCallback() override
        {
            auto run = std::move(action);
            delete this;
            if (run)
                run();
        }
    };
    auto* timer = new Once;
    timer->action = std::move(callback);
    timer->startTimer(ms);
}
} // namespace juce
