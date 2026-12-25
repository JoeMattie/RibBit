#pragma once

#include "app.h"

#include <doctest/doctest.h>

#if JUCE_MAC
#include <CoreFoundation/CoreFoundation.h>
#elif JUCE_WINDOWS
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace iconsequence::test {

// Delivers every message that is waiting for the screen's thread, and those that they bring, as the running app would.
inline void deliverMessages()
{
#if JUCE_MAC
    while (CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0, true) == kCFRunLoopRunHandledSource) {
    }
#elif JUCE_WINDOWS
    const auto deliverOne = [] {
        MSG message;
        if (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE) == 0)
            return false;
        DispatchMessageW(&message);
        return true;
    };

    // JUCE has a list of its own and wakes Windows only for the first message in it, a moment after that one is there.
    // When it comes from another thread, such as that of the timers, Windows can still have nothing for us while our
    // messages wait behind it. So this sends one more and goes on until that has come. It does so a few times, because
    // a message can send the next one: a key brings a click, and the click brings the answer.
    constexpr int times = 4;
    constexpr juce::uint32 longestWait = 5000;
    for (int time = 0; time < times; ++time) {
        const auto hasCome = std::make_shared<bool>(false);
        juce::MessageManager::callAsync([hasCome] { *hasCome = true; });
        const auto start = juce::Time::getMillisecondCounter();
        while (!*hasCome) {
            if (juce::Time::getMillisecondCounter() - start > longestWait)
                FAIL("Windows did not deliver a message within 5 seconds.");
            if (!deliverOne())
                juce::Thread::yield();
        }
    }
    while (deliverOne()) {
    }
#endif
}

} // namespace iconsequence::test
