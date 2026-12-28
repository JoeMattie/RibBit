#include "../TimeGoesBy.h"
#include "MidiRig.h"

#include <array>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// Writes down everything that comes, such as "1: key 48, velocity 100 (channel 1)".
struct Reader final : MidiKeyboards::Listener {
    explicit Reader(MidiKeyboards& keyboards) : midi(keyboards) { midi.addListener(this); }
    ~Reader() override { midi.removeListener(this); }

    void midiCame(int keyboard, const juce::MidiMessage& message, std::chrono::microseconds age) override
    {
        ages.push_back(age);
        CHECK(juce::MessageManager::getInstance()->isThisTheMessageThread());
        lines.add(juce::String(keyboard) + ": " + wordsFor(message));
    }
    void midiKeyboardGone(int keyboard) override { lines.add(juce::String(keyboard) + " gone"); }

    MidiKeyboards& midi;
    juce::StringArray lines;
    std::vector<std::chrono::microseconds> ages;
};

struct TwoKeyboards {
    TwoKeyboards()
    {
        pretend.plugIn("Keyboard A");
        pretend.plugIn("Keyboard B");
        midi.open(pretend.inputs());
    }

    PretendKeyboards pretend;
    MidiKeyboards midi;
    Reader reader{midi};
};

} // namespace

TEST_CASE("everything that a keyboard sends comes to the screen's thread, with the keyboard that it is from")
{
    TwoKeyboards rig;
    rig.pretend.sendOnly("Keyboard A", keyDown(48));
    rig.pretend.sendOnly("Keyboard B", juce::MidiMessage::controllerEvent(12, 74, 53));
    rig.pretend.sendOnly("Keyboard A", juce::MidiMessage::midiClock());
    CHECK(rig.reader.lines.isEmpty());
    deliverMessages();
    CHECK(rig.reader.lines.joinIntoString("; ") ==
          "1: key 48, velocity 100 (channel 1); 2: knob 74, value 53 (channel 12); 1: other message, f8");
}

TEST_CASE("a message says how long ago it came, and one without a time or in the future counts as new")
{
    TwoKeyboards rig;
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    for (const double time : {now - 1.5, now - 1.25, 0.0, now + 0.1, now + 3600, now - 12})
        rig.pretend.sendOnly("Keyboard A", keyDown(48).withTimeStamp(time));
    deliverMessages();
    REQUIRE(rig.reader.ages.size() == 6);
    using std::chrono::milliseconds;
    CHECK(rig.reader.ages[0] >= milliseconds{1500});
    CHECK(rig.reader.ages[0] - rig.reader.ages[1] > milliseconds{249});
    CHECK(rig.reader.ages[0] - rig.reader.ages[1] < milliseconds{251});
    CHECK(rig.reader.ages[2] == milliseconds{0});
    CHECK(rig.reader.ages[3] == milliseconds{0});
    CHECK(rig.reader.ages[4] == milliseconds{0});
    CHECK(rig.reader.ages[5] >= milliseconds{11999});
}

TEST_CASE("a message from either side of the wrap of the 32-bit millisecond clock says how long ago it came")
{
    TwoKeyboards rig;
    constexpr double wrapSeconds = 4294967296.0 / 1000.0;
    rig.midi.clock = [] { return wrapSeconds + 5.0; };
    rig.pretend.sendOnly("Keyboard A", keyDown(48).withTimeStamp(wrapSeconds - 1.0)); // 6 seconds ago, before the wrap.
    rig.pretend.sendOnly("Keyboard A", keyDown(50).withTimeStamp(0.5)); // 4.5 seconds ago, after the wrap.
    deliverMessages();
    REQUIRE(rig.reader.ages.size() == 2);
    using std::chrono::milliseconds;
    CHECK(rig.reader.ages[0] >= milliseconds{5999});
    CHECK(rig.reader.ages[0] <= milliseconds{6001});
    CHECK(rig.reader.ages[1] >= milliseconds{4499});
    CHECK(rig.reader.ages[1] <= milliseconds{4501});
}

TEST_CASE("nothing is lost and the order stays when two keyboards send at once")
{
    constexpr int messages = 5000;
    TwoKeyboards rig;
    const auto sendMany = [&rig](const juce::String& name) {
        for (int number = 0; number < messages; ++number)
            rig.pretend.sendOnly(name, juce::MidiMessage::pitchWheel(1, number));
    };
    std::thread one{[&] { sendMany("Keyboard A"); }};
    std::thread other{[&] { sendMany("Keyboard B"); }};
    for (int time = 0; time < 100; ++time) // Reads in between, as the app does.
        deliverMessages();
    one.join();
    other.join();
    deliverMessages();

    std::array<int, 3> next{};
    int wrong = 0;
    for (const auto& line : rig.reader.lines) {
        const auto keyboard = static_cast<std::size_t>(line.getIntValue());
        const int value = line.fromFirstOccurrenceOf("value ", false, false).getIntValue();
        wrong += value == next.at(keyboard)++ ? 0 : 1;
    }
    CHECK(wrong == 0);
    CHECK(next[1] == messages);
    CHECK(next[2] == messages);
}

TEST_CASE("a keyboard that is unplugged is closed, and what is still on its way from it does not count")
{
    TwoKeyboards rig;
    rig.pretend.sendOnly("Keyboard A", keyDown(48));
    rig.pretend.sendWhenClosed("Keyboard A", keyDown(49));
    rig.pretend.unplug("Keyboard A");
    CHECK_FALSE(rig.pretend.isOpen("Keyboard A"));
    rig.pretend.send("Keyboard A", keyDown(50));
    rig.pretend.send("Keyboard B", keyDown(52));
    CHECK(rig.reader.lines.joinIntoString("; ") ==
          "1: key 48, velocity 100 (channel 1); 1 gone; 2: key 52, velocity 100 (channel 1)");
}

TEST_CASE("a keyboard that was away for so short a time that the system did not notice is unplugged and works again")
{
    TwoKeyboards rig;
    rig.pretend.unplugAndPlugIn("Keyboard B");
    CHECK(rig.reader.lines.joinIntoString("; ") == "2 gone");
    CHECK(rig.pretend.isOpen("Keyboard A"));
    rig.pretend.send("Keyboard B", keyDown(48));
    CHECK(rig.reader.lines[1] == "3: key 48, velocity 100 (channel 1)");
}

TEST_CASE("a keyboard that is plugged in while RibBit runs works at once, also the first one and one that comes back")
{
    PretendKeyboards pretend;
    MidiKeyboards midi;
    Reader reader{midi};
    midi.open(pretend.inputs());
    CHECK_FALSE(midi.hasKeyboards());
    for (const char* line : {"1: key 48, velocity 100 (channel 1)", "2: key 48, velocity 100 (channel 1)"}) {
        reader.lines.clear();
        pretend.plugIn("Keyboard A");
        CHECK(midi.status() == "Connected: Keyboard A. Nothing has come from there yet.");
        pretend.send("Keyboard A", keyDown(48));
        CHECK(reader.lines.joinIntoString("; ") == line);
        pretend.unplug("Keyboard A");
        CHECK_FALSE(midi.hasKeyboards());
    }
    pretend.plugIn("Keyboard B");
    pretend.plugIn("Keyboard A");
    CHECK(pretend.isOpen("Keyboard A"));
    CHECK(pretend.isOpen("Keyboard B"));
}

TEST_CASE("a keyboard that cannot be opened in its first moment is opened a second later, without a message")
{
    PretendKeyboards pretend;
    Rig rig;
    Ear ear(rig.app.workspace);
    rig.model.openMidi(pretend.inputs());
    pretend.plugInWhileInUse("Keyboard A");
    CHECK_FALSE(pretend.isOpen("Keyboard A"));
    CHECK(rig.app.midi.problem().isEmpty());
    pretend.useElsewhere("Keyboard A", false);
    waitInRealTime(1100); // The one test of this second on a real clock.
    CHECK(pretend.isOpen("Keyboard A"));
    CHECK(ear.message.isEmpty());
}

TEST_CASE("a keyboard that is plugged in while RibBit runs and that another program has is named once")
{
    PretendKeyboards pretend;
    Rig rig;
    Ear ear(rig.app.workspace);
    rig.model.openMidi(pretend.inputs());
    pretend.plugInWhileInUse("Keyboard A");
    Rig::waitForTimers(1100);
    CHECK(ear.message == "RibBit cannot use Keyboard A. Another program may be using it.");
    CHECK(rig.app.midi.problem() == ear.message);

    ear.message.clear();
    pretend.plugIn("Keyboard B");
    Rig::waitForTimers(1100);
    CHECK(pretend.isOpen("Keyboard B"));
    CHECK(ear.message.isEmpty());
}

TEST_CASE("an unplugged keyboard that the system still lists is not blamed on another program, and is tried again")
{
    PretendKeyboards pretend;
    pretend.plugIn("Keyboard A");
    Rig rig;
    Ear ear(rig.app.workspace);
    rig.model.openMidi(pretend.inputs());
    pretend.useElsewhere("Keyboard A", true); // Here it stands for a keyboard that is not there.
    pretend.unplugAndPlugIn("Keyboard A");
    Rig::waitForTimers(1100);
    CHECK_FALSE(pretend.isOpen("Keyboard A"));
    CHECK(ear.message.isEmpty());
    CHECK(rig.app.midi.names().lost.joinIntoString(", ") == "Keyboard A");
    pretend.useElsewhere("Keyboard A", false);
    Rig::waitForTimers(1100);
    CHECK(pretend.isOpen("Keyboard A"));
    CHECK(rig.app.midi.names().lost.isEmpty());
}

TEST_CASE("the app can close while messages are on their way")
{
    PretendKeyboards pretend;
    pretend.plugIn("Keyboard A");
    std::atomic<bool> isOver{false};
    std::thread hands{[&] {
        while (!isOver)
            pretend.sendOnly("Keyboard A", keyDown(48));
    }};
    for (int time = 0; time < 200; ++time) {
        MidiKeyboards midi;
        midi.open(pretend.inputs());
        if (time % 2 == 0)
            deliverMessages();
    }
    isOver = true;
    hands.join();
    deliverMessages();
    CHECK_FALSE(pretend.isOpen("Keyboard A"));
}

TEST_CASE("without a keyboard there is nothing to say")
{
    PretendKeyboards none;
    MidiKeyboards midi;
    CHECK(midi.status().isEmpty()); // Not opened, as in a check of the app.
    midi.open(none.inputs());
    CHECK(midi.status().isEmpty());
    CHECK(midi.problem().isEmpty());
}

TEST_CASE("a keyboard that another program has is named, and the others work")
{
    PretendKeyboards pretend;
    pretend.plugInWhileInUse("Keyboard A");
    pretend.plugIn("Keyboard B");
    Rig rig;
    Ear ear(rig.app.workspace);
    rig.model.openMidi(pretend.inputs());
    CHECK(ear.message == "RibBit cannot use Keyboard A. Another program may be using it.");
    CHECK(rig.app.midi.status() == "Connected: Keyboard B. Nothing has come from there yet.");
    CHECK(pretend.isOpen("Keyboard B"));

    pretend.unplug("Keyboard B");
    CHECK(rig.app.midi.status() == "RibBit cannot use Keyboard A. Another program may be using it.");
    pretend.unplug("Keyboard A");
    CHECK(rig.app.midi.status().isEmpty());
}

TEST_CASE("two keyboards that cannot be used are in one message, and it is silent when all can")
{
    PretendKeyboards inUse;
    inUse.plugInWhileInUse("Keyboard A");
    inUse.plugInWhileInUse("Keyboard B");
    Rig rig;
    Ear ear(rig.app.workspace);
    rig.model.openMidi(inUse.inputs());
    CHECK(ear.message == "RibBit cannot use Keyboard A, Keyboard B. Another program may be using them.");

    MidiRig free;
    Ear other(free.app.workspace);
    CHECK(free.app.midi.problem().isEmpty());
    CHECK(other.message.isEmpty());
}

TEST_CASE("the line shows what came last, but not the clock, and goes with its keyboard")
{
    MidiRig rig;
    const auto line = [&rig] { return rig.app.midi.status(); };
    CHECK(line() == "Connected: Keyboard A, Keyboard B. Nothing has come from there yet.");
    rig.midi.send("Keyboard A", juce::MidiMessage::controllerEvent(12, 74, 53));
    CHECK(line() == "Last from Keyboard A: knob 74, value 53 (channel 12)");
    rig.midi.send("Keyboard A", juce::MidiMessage::midiClock());
    rig.midi.send("Keyboard B", juce::MidiMessage(0xfe)); // Some keyboards say 3 times in a second that they are there.
    CHECK(line() == "Last from Keyboard A: knob 74, value 53 (channel 12)");
    rig.hitOnB(35, 90); // Too low to play anything.
    CHECK(line() == "Last from Keyboard B: key 35, velocity 90 (channel 1)");
    rig.midi.unplug("Keyboard B");
    CHECK(line() == "Connected: Keyboard A. Nothing has come from there yet.");
    rig.midi.unplug("Keyboard A");
    CHECK(line().isEmpty());
}

TEST_CASE("every kind of message has its words and all its numbers")
{
    using Message = juce::MidiMessage;
    CHECK(wordsFor(keyDown(48, 90)) == "key 48, velocity 90 (channel 1)");
    CHECK(wordsFor(keyUp(48, 16)) == "key 48 let go (channel 16)");
    CHECK(wordsFor(keyDown(48, 0)) == "key 48 let go (channel 1)");
    CHECK(wordsFor(Message::aftertouchChange(2, 48, 30)) == "key 48, pressure 30 (channel 2)");
    CHECK(wordsFor(Message::controllerEvent(3, 7, 127)) == "knob 7, value 127 (channel 3)");
    CHECK(wordsFor(Message::pitchWheel(4, 8192)) == "pitch wheel, value 8192 (channel 4)");
    CHECK(wordsFor(Message::channelPressureChange(5, 20)) == "pressure 20 (channel 5)");
    CHECK(wordsFor(Message::programChange(6, 9)) == "program 9 (channel 6)");
    CHECK(wordsFor(Message::midiStart()) == "start");
    CHECK(wordsFor(Message::midiContinue()) == "continue");
    CHECK(wordsFor(Message::midiStop()) == "stop");
    const std::array<juce::uint8, 12> data{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    CHECK(wordsFor(Message::createSysExMessage(data.data(), static_cast<int>(data.size()))) ==
          "other message, f0 01 02 03 04 05 06 07");
}
