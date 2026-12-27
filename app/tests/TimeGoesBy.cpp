#include "TimeGoesBy.h"
#include "Messages.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>

#if JUCE_MAC
#include <dlfcn.h>
#include <mach/mach_time.h>
#elif JUCE_WINDOWS
#include <timeapi.h>
#endif

// JUCE asks the system for the time with one function on a Mac and with two on Windows. The linker prefers what is in
// the program to what is in a library of the system, so in a test program JUCE asks the functions below. The clock of
// std::chrono goes ahead with it on both, because the app ends some sounds by that one.

#if JUCE_MAC
namespace {
std::atomic<std::uint64_t> ticksAhead{0}; // Of the system's clock. The same time as below.
std::atomic<int> millisecondsAhead{0};

void goAhead(int milliseconds)
{
    mach_timebase_info_data_t tick{};
    mach_timebase_info(&tick);
    ticksAhead += static_cast<std::uint64_t>(milliseconds) * 1'000'000 * tick.denom / tick.numer;
    millisecondsAhead += milliseconds;
}

template <typename Function>
Function systems(const char* name)
{
    if (auto* found = dlsym(RTLD_NEXT, name))
        return reinterpret_cast<Function>(found);
    std::fprintf(stderr, "TimeGoesBy.cpp cannot move the clock for tests: this macOS has no function %s\n", name);
    std::abort();
}
} // namespace

extern "C" std::uint64_t mach_absolute_time()
{
    static const auto ofTheSystem = systems<std::uint64_t (*)()>("mach_absolute_time");
    return ofTheSystem() + ticksAhead;
}

std::chrono::steady_clock::time_point std::chrono::steady_clock::now() noexcept
{
    static const auto ofTheSystem = systems<time_point (*)()>("_ZNSt3__16chrono12steady_clock3nowEv");
    return ofTheSystem() + milliseconds{millisecondsAhead};
}

#elif JUCE_WINDOWS
namespace {
std::atomic<DWORD> millisecondsAhead{0}; // Of the system's clock.

void goAhead(int milliseconds)
{
    millisecondsAhead += static_cast<DWORD>(milliseconds);
}

// The runtime library asks for the time before it is ready for a static variable that a function starts.
template <typename Function>
Function systems(std::atomic<Function>& found, const wchar_t* library, const char* name)
{
    if (found == nullptr)
        found = reinterpret_cast<Function>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(library), name)));
    return found;
}

std::atomic<decltype(&timeGetTime)> systemsTime{nullptr};
std::atomic<decltype(&QueryPerformanceCounter)> systemsCounter{nullptr};

DWORD WINAPI timeOfTheTest()
{
    return systems(systemsTime, L"winmm.dll", "timeGetTime")() + millisecondsAhead;
}

BOOL WINAPI counterOfTheTest(LARGE_INTEGER* ticks)
{
    LARGE_INTEGER perSecond{};
    const auto isKnown = systems(systemsCounter, L"kernel32.dll", "QueryPerformanceCounter")(ticks);
    if (isKnown && QueryPerformanceFrequency(&perSecond))
        ticks->QuadPart += perSecond.QuadPart * millisecondsAhead / 1000;
    return isKnown;
}
} // namespace

// Windows programs call such a function through a pointer with this name. The clock of std::chrono does so too.
extern "C" {
extern const decltype(&timeGetTime) __imp_timeGetTime = timeOfTheTest;
extern const decltype(&QueryPerformanceCounter) __imp_QueryPerformanceCounter = counterOfTheTest;
}
#endif

namespace iconsequence::test {

namespace {
// Is over after all timers that were to go off before it.
class Moment final : private juce::Timer {
public:
    explicit Moment(int milliseconds) { startTimer(milliseconds); }
    bool isOver() const { return !isTimerRunning(); }

private:
    void timerCallback() override { stopTimer(); }
};
} // namespace

void letTimeGoBy(int milliseconds)
{
    // A timer that goes off can start the next one, so the time goes by in small parts.
    constexpr int longestPart = 20;
    while (milliseconds > 0) {
        const auto part = std::min(milliseconds, longestPart);
        milliseconds -= part;
        // JUCE takes the time since it last looked off every timer, also off one that has just begun.
        goAhead(part);
        const Moment end{part};
        while (!end.isOver()) {
            deliverMessages();
            juce::Thread::yield();
        }
    }
}

void waitInRealTime(int milliseconds)
{
    const auto end = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(milliseconds);
    while (juce::Time::getMillisecondCounter() < end) {
        juce::Thread::sleep(2);
        deliverMessages();
    }
}

} // namespace iconsequence::test
