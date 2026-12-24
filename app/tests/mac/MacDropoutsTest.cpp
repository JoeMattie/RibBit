#include "app.h"
#include "mac/MacDropouts.h"

#include <doctest/doctest.h>

using namespace iconsequence;

TEST_CASE("without a device to follow there is no count")
{
    MacDropouts dropouts;
    CHECK(dropouts.count() == -1);
    dropouts.follow("");
    CHECK(dropouts.count() == -1);
    dropouts.follow("No device has this name");
    CHECK(dropouts.count() == -1);
}

TEST_CASE("every output of this Mac can be followed, one after another")
{
    const std::unique_ptr<juce::AudioIODeviceType> type(juce::AudioIODeviceType::createAudioIODeviceType_CoreAudio());
    type->scanForDevices();
    MacDropouts dropouts;
    for (const auto& name : type->getDeviceNames()) {
        CAPTURE(name);
        dropouts.follow(name);
        CHECK(dropouts.count() == 0); // Nothing plays, so nothing can be late.
    }
    dropouts.follow("No device has this name");
    CHECK(dropouts.count() == -1);
}
