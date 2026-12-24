#include "app.h"
#include "mac/MacDropouts.h"

#include <doctest/doctest.h>

using namespace iconsequence;

namespace {

class Silence final : public juce::AudioIODeviceCallback {
    void audioDeviceIOCallbackWithContext(const float* const*, int, float* const* outputs, int outputCount,
                                          int frameCount, const juce::AudioIODeviceCallbackContext&) override
    {
        for (int output = 0; output < outputCount; ++output)
            juce::FloatVectorOperations::clear(outputs[output], frameCount);
    }
    void audioDeviceAboutToStart(juce::AudioIODevice*) override {}
    void audioDeviceStopped() override {}
};

// macOS takes a few milliseconds to notice that sound began or ended.
bool soonCounts(const MacDropouts& dropouts, bool shouldCount)
{
    constexpr int longestWait = 1000; // Milliseconds.
    for (int waited = 0; (dropouts.count() >= 0) != shouldCount && waited < longestWait; ++waited)
        juce::Thread::sleep(1);
    return (dropouts.count() >= 0) == shouldCount;
}

} // namespace

TEST_CASE("without an output there is no count")
{
    MacDropouts dropouts;
    CHECK(dropouts.count() == -1);
    CHECK(dropouts.countOnOutput() == -1);
    dropouts.follow();
    CHECK(dropouts.count() == -1);
}

// Fails when a new version of JUCE names its device differently. Without this the count would only
// go missing. SoundCheck.cpp shows that a dropout really counts.
TEST_CASE("there is a count only while the output plays")
{
    const std::unique_ptr<juce::AudioIODeviceType> type(juce::AudioIODeviceType::createAudioIODeviceType_CoreAudio());
    type->scanForDevices();
    const auto name = type->getDeviceNames()[type->getDefaultDeviceIndex(false)];
    if (name.isEmpty()) {
        MESSAGE("This Mac has no output, so there is nothing to follow.");
        return;
    }

    Silence silence;
    MacDropouts dropouts;
    const std::unique_ptr<juce::AudioIODevice> device(type->createDevice(name, {}));
    REQUIRE(device != nullptr);
    dropouts.follow();
    CHECK(dropouts.count() == -1);

    REQUIRE(device->open({}, 3, 0, 0).isEmpty()); // 3 means the first two outputs.
    CHECK(dropouts.count() == -1);

    device->start(&silence);
    CHECK(soonCounts(dropouts, true));
    CHECK(dropouts.countOnOutput() >= 0);

    device->close(); // The device itself stays.
    CHECK(soonCounts(dropouts, false));
    CHECK(dropouts.countOnOutput() >= 0);
    dropouts.follow();
    CHECK(dropouts.count() == -1);
}
