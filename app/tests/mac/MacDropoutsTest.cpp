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

} // namespace

TEST_CASE("without an output there is no count")
{
    MacDropouts dropouts;
    CHECK(dropouts.count() == -1);
    dropouts.follow();
    CHECK(dropouts.count() == -1);
}

// Fails when a new version of JUCE names its device differently. Without this the count would only
// go missing. SoundCheck.cpp shows that a dropout really counts.
TEST_CASE("there is a count as soon as there is an output, and it stays when the output goes")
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
    std::unique_ptr<juce::AudioIODevice> device(type->createDevice(name, {}));
    REQUIRE(device != nullptr);
    dropouts.follow();
    CHECK(dropouts.count() == 0);

    REQUIRE(device->open({}, 3, 0, 0).isEmpty()); // 3 means the first two outputs.
    device->start(&silence);
    CHECK(dropouts.count() >= 0);

    device->close();
    CHECK(dropouts.count() >= 0);
    device.reset();
    CHECK(dropouts.count() >= 0);
}
