#pragma once

#include "app.h"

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

// Delivers every message that is waiting for the screen's thread, as the running app would.
inline void deliverMessages()
{
#if JUCE_MAC
    while (CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0, true) == kCFRunLoopRunHandledSource) {
    }
#elif JUCE_WINDOWS
    for (MSG message; PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE) != 0;)
        DispatchMessageW(&message);
#endif
}

} // namespace iconsequence::test
