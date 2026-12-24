#include "app.h"
#include "mac/MacDropouts.h"

#include <doctest/doctest.h>

using namespace iconsequence;

TEST_CASE("without an open output there is no count")
{
    MacDropouts dropouts;
    CHECK(dropouts.count() == -1);
    dropouts.follow();
    CHECK(dropouts.count() == -1);
}

// Fails when a new version of JUCE names its device differently. Without this the count would only
// go missing. That a dropout really counts takes sound: see SoundCheck.cpp.
TEST_CASE("the output that JUCE has open is followed until it closes")
{
    const std::unique_ptr<juce::AudioIODeviceType> type(juce::AudioIODeviceType::createAudioIODeviceType_CoreAudio());
    type->scanForDevices();
    const auto name = type->getDeviceNames()[type->getDefaultDeviceIndex(false)];
    if (name.isEmpty()) {
        MESSAGE("This Mac has no output, so there is nothing to follow.");
        return;
    }

    MacDropouts dropouts;
    std::unique_ptr<juce::AudioIODevice> device(type->createDevice(name, {}));
    REQUIRE(device != nullptr);
    dropouts.follow();
    CHECK(dropouts.count() == 0); // Nothing plays, so nothing can be late.

    device.reset();
    constexpr int longestWait = 1000; // Milliseconds. macOS still lists a closed output for a few.
    for (int waited = 0; dropouts.count() != -1 && waited < longestWait; ++waited) {
        juce::Thread::sleep(1);
        dropouts.follow();
    }
    CHECK(dropouts.count() == -1);
}
