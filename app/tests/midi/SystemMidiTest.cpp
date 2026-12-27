#include "../Messages.h"
#include "PretendKeyboards.h"

#include <iostream>
#include <string>

using namespace iconsequence;
using namespace iconsequence::test;

// The only tests of the way through the system. They open what is connected. On a Mac, one makes a keyboard, which
// every program can hear and could write into a song. So they run on the computers of GitHub and nowhere else.
namespace {

bool isAtGitHub()
{
    const bool isThere = juce::SystemStats::getEnvironmentVariable("GITHUB_ACTIONS", {}) == "true";
    if (!isThere)
        std::cout << "Left out: the way through the system's MIDI. Other programs on this computer could hear the "
                     "keyboard of this test, so it is only made at GitHub."
                  << std::endl;
    return isThere;
}

void sayFoundOut(const juce::String& text)
{
    std::cout << "Found out: " << text << std::endl;
}

} // namespace

TEST_CASE("the keyboards of the system are opened and closed again")
{
    if (!isAtGitHub())
        return;
    MidiKeyboards keyboards;
    auto inputs = midiInputsOfSystem();
    const auto count = inputs->connected().size();
    keyboards.open(std::move(inputs));
    deliverMessages();
    sayFoundOut("this computer has " + juce::String(static_cast<int>(count)) + " MIDI keyboards");
}

#if JUCE_MAC
namespace {

struct Heard final : MidiKeyboards::Listener {
    void midiCame(int, const juce::MidiMessage& message, std::chrono::microseconds age) override
    {
        messages.push_back(wordsFor(message));
        ages.push_back(age);
    }
    void midiKeyboardGone(int) override { ++gone; }

    std::vector<juce::String> messages;
    std::vector<std::chrono::microseconds> ages;
    int gone = 0;
};

bool waitFor(const std::function<bool()>& isSo)
{
    const auto start = juce::Time::getMillisecondCounter();
    while (!isSo() && juce::Time::getMillisecondCounter() - start < 10'000) {
        deliverMessages();
        juce::Thread::sleep(5);
    }
    return isSo();
}

} // namespace

TEST_CASE("a keyboard of the system is opened, heard, missed when it goes and opened when it is back")
{
    if (!isAtGitHub())
        return;
    const juce::String name = "Keyboard of a test";
    auto source = juce::MidiOutput::createNewDevice(name);
    if (source == nullptr) {
        sayFoundOut("this Mac has no MIDI, so the way through the system is not tested");
        return;
    }
    MidiKeyboards keyboards;
    Heard heard;
    keyboards.addListener(&heard);
    auto inputs = midiInputsOfSystem();
    const auto* system = inputs.get();
    REQUIRE(waitFor([&] {
        const auto connected = system->connected();
        return std::ranges::find(connected, name, &juce::MidiDeviceInfo::name) != connected.end();
    }));
    keyboards.open(std::move(inputs));
    CHECK(keyboards.problem().isEmpty());

    const auto start = juce::Time::getMillisecondCounterHiRes();
    source->sendMessageNow(keyDown(48, 90));
    CHECK(waitFor([&] { return !heard.messages.empty(); }));
    sayFoundOut("a key came through the system's MIDI in " +
                juce::String(juce::Time::getMillisecondCounterHiRes() - start, 1) + " ms");
    source->sendMessageNow(keyUp(48));
    CHECK(waitFor([&] { return heard.messages.size() == 2; }));
    CHECK(heard.messages == std::vector<juce::String>{"key 48, velocity 90 (channel 1)", "key 48 let go (channel 1)"});

    // Nobody reads the messages for a while, and yet they say when they came.
    source->sendMessageNow(keyDown(50));
    juce::Thread::sleep(300);
    source->sendMessageNow(keyUp(50));
    REQUIRE(waitFor([&] { return heard.ages.size() == 4; }));
    const auto between = std::chrono::duration_cast<std::chrono::milliseconds>(heard.ages[2] - heard.ages[3]);
    CHECK(between >= std::chrono::milliseconds{250});
    sayFoundOut("two keys that were sent 300 ms apart say that they came " +
                juce::String(static_cast<int>(between.count())) + " ms apart");

    source.reset();
    CHECK(waitFor([&] { return heard.gone == 1; }));
    CHECK_FALSE(keyboards.names().open.contains(name));

    source = juce::MidiOutput::createNewDevice(name);
    REQUIRE(source != nullptr);
    REQUIRE(waitFor([&] { return keyboards.names().open.contains(name); }));
    heard.messages.clear();
    source->sendMessageNow(keyDown(52));
    CHECK(waitFor([&] { return !heard.messages.empty(); }));
    source.reset();
    CHECK(waitFor([&] { return heard.gone == 2; }));
    keyboards.removeListener(&heard);
    sayFoundOut("the way through the system's MIDI works");
}
#endif
