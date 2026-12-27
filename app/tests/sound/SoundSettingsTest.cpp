#include "FakeDevices.h"
#include "sound/SoundSettings.h"
#include "sound/SoundStatusText.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
class Silence final : public SoundSource {
    void prepare(double, int) override {}
    void process(float* left, float* right, int frameCount, Clock::time_point) noexcept override
    {
        juce::FloatVectorOperations::clear(left, frameCount);
        juce::FloatVectorOperations::clear(right, frameCount);
    }
};

struct OpenPanel {
    FakeComputer computer;
    Silence source;
    SoundOutput output{source, std::make_unique<FakeDeviceManager>(computer)};
    MidiKeyboards midi;
    std::unique_ptr<SoundSettings> panel;

    explicit OpenPanel(const SoundChoice& choice = {})
    {
        output.open(choice);
        panel = std::make_unique<SoundSettings>(output, midi);
    }

    juce::ComboBox& menu(const juce::String& title)
    {
        for (auto* child : panel->getChildren())
            if (auto* match = dynamic_cast<juce::ComboBox*>(child); match != nullptr && match->getTitle() == title)
                return *match;
        FAIL("no such menu");
        throw std::runtime_error("no such menu");
    }

    void pick(const juce::String& title, const juce::String& item)
    {
        auto& box = menu(title);
        for (int index = 0; index < box.getNumItems(); ++index)
            if (box.getItemText(index) == item)
                return box.setSelectedItemIndex(index, juce::sendNotificationSync);
        FAIL("no such item");
    }
};
} // namespace

TEST_CASE("picking a device and a buffer takes effect at once")
{
    OpenPanel open;
    CHECK(open.menu("Play through").getText() == "System default");
    CHECK(open.menu("Buffer").getText() == "Automatic");

    open.pick("Play through", "Headphones");
    CHECK(open.output.status().device == "Headphones");
    CHECK(open.output.choice().device == "Headphones");

    open.pick("Buffer", "1024 (21.3 ms)");
    CHECK(open.output.status().bufferFrames == 1024);
    CHECK(open.output.choice().device == "Headphones");

    open.pick("Buffer", "Automatic");
    open.pick("Play through", "System default");
    CHECK(open.output.choice() == SoundChoice{});
    CHECK(open.output.status().device == "Speakers");
}

TEST_CASE("a chosen device that is not connected is still shown as the choice")
{
    OpenPanel open{{.device = "Studio box"}};
    CHECK(open.menu("Play through").getText() == "Studio box (not connected)");
    CHECK(open.output.status().device == "Speakers");
}

TEST_CASE("a saved buffer that the device does not offer shows which one is used instead")
{
    OpenPanel open{{.bufferFrames = 96}}; // The device offers 128, 480 and 1024, and prefers 480.
    CHECK(open.output.status().bufferFrames == 128);
    CHECK(open.menu("Buffer").getText() == "128 (2.7 ms), nearest to 96");

    SUBCASE("Automatic goes back to what the device prefers")
    {
        open.pick("Buffer", "Automatic");
        CHECK(open.output.status().bufferFrames == 480);
        CHECK(open.output.choice().bufferFrames == 0);
    }
    SUBCASE("a size that the device offers replaces the saved one")
    {
        open.pick("Buffer", "128 (2.7 ms)");
        CHECK(open.output.choice().bufferFrames == 128);
    }
    CHECK_FALSE(open.menu("Buffer").getText().contains("nearest"));
    CHECK(open.menu("Buffer").getNumItems() == 4);
}

TEST_CASE("a saved buffer that makes no sense never stands in for Automatic")
{
    juce::PropertySet settings;
    SUBCASE("1, which is the first item's own number")
    {
        settings.setValue("sound.bufferFrames", 1);
        OpenPanel open{SoundChoice::load(settings)};
        CHECK(open.menu("Buffer").getNumItems() == 5);
        CHECK(open.menu("Buffer").getText() == "128 (2.7 ms), nearest to 1");

        open.pick("Buffer", "Automatic");
        CHECK(open.output.choice().bufferFrames == 0);
        CHECK(open.output.status().bufferFrames == 480);
    }
    SUBCASE("less than nothing")
    {
        settings.setValue("sound.bufferFrames", -128);
        OpenPanel open{SoundChoice::load(settings)};
        CHECK(open.menu("Buffer").getText() == "Automatic");
        CHECK(open.output.status().bufferFrames == 480);
    }
}

TEST_CASE("the sound line says what plays, how well, or what is wrong")
{
    CHECK(describe({}) == "Sound is off");
    CHECK(describe({.problem = "It is busy.\nTry again"}) == "No sound: It is busy. Try again");

    SoundStatus status{.device = "Speakers",
                       .sampleRate = 48000,
                       .bufferFrames = 480,
                       .bufferMilliseconds = 10,
                       .delayMilliseconds = 20.04,
                       .dropouts = 3};
    CHECK(describe(status) == "Speakers   |   Buffer 480 (10.0 ms)   |   Delay 20.0 ms   |   Dropouts 3");
    status.dropoutsAreEstimated = true;
    CHECK(describe(status).endsWith("Dropouts 3 (estimate)"));
}
