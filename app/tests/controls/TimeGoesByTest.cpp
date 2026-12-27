#include "../TimeGoesBy.h"
#include "../Messages.h"

#include <chrono>

using namespace iconsequence;

TEST_CASE("time goes by at once for the clocks of the app and for timers, also for one that another timer starts")
{
    juce::String wentOff;
    juce::TimedCallback second{[&] {
        second.stopTimer();
        wentOff += "second ";
    }};
    juce::TimedCallback first{[&] {
        first.stopTimer();
        wentOff += "first ";
        second.startTimer(50);
    }};
    juce::TimedCallback late{[&] {
        late.stopTimer();
        wentOff += "late ";
    }};
    late.startTimer(5000);
    first.startTimer(280);

    const auto counter = juce::Time::getMillisecondCounter();
    const auto finerCounter = juce::Time::getMillisecondCounterHiRes();
    const auto steady = std::chrono::steady_clock::now();
    test::letTimeGoBy(400);
    CHECK(wentOff == "first second ");
    CHECK(juce::Time::getMillisecondCounter() - counter >= 400);
    CHECK(juce::Time::getMillisecondCounterHiRes() - finerCounter >= 400);
    CHECK(std::chrono::steady_clock::now() - steady >= std::chrono::milliseconds{400}); // A short sound ends by it.

    // The clock of the calendar never goes ahead, so it tells whether this has waited after all.
    const auto start = std::chrono::system_clock::now();
    test::letTimeGoBy(5000);
    CHECK(wentOff == "first second late ");
    CHECK(std::chrono::system_clock::now() - start < std::chrono::milliseconds{4000});
}
