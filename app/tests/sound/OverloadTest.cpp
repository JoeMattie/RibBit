#include "FakeDevices.h"
#include "sound/OverloadLine.h"

#include <doctest/doctest.h>

#include <initializer_list>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
// Lets time go by without waiting for it.
struct Computer {
    OverloadWatch watch;

    // With the dropouts at the start.
    Overload run(double seconds, double load, int dropouts = 0)
    {
        for (int check = 0; check < juce::roundToInt(seconds * OverloadWatch::checksPerSecond); ++check)
            watch.update({.secondsTaken = load / OverloadWatch::checksPerSecond,
                          .secondsMade = 1.0 / OverloadWatch::checksPerSecond,
                          .dropouts = std::exchange(dropouts, 0)});
        return watch.state();
    }
};

class SlowSource final : public SoundSource {
public:
    void prepare(double, int) override {}
    void process(float*, float*, int, Clock::time_point) noexcept override { juce::Thread::sleep(milliseconds); }

    int milliseconds = 0;
};

constexpr int widthInSoundSettings = 1200;

struct Line {
    FakeComputer computer;
    SlowSource source;
    SoundOutput output{source, std::make_unique<FakeDeviceManager>(computer)};
    OverloadLine line{output};
    std::vector<juce::String> announced;

    Line()
    {
        line.setSize(widthInSoundSettings, OverloadLine::height);
        line.announce = [this](const juce::String& text) { announced.push_back(text); };
    }

    void show(Overload overload, double load = 0.7, int seconds = 1)
    {
        for (; seconds > 0; --seconds)
            line.show({.overload = overload, .averageLoad = load});
    }
};
} // namespace

TEST_CASE("close to the limit comes after two seconds at 60% and goes after the number is below 50% for two seconds")
{
    Computer computer;
    CHECK(computer.run(60, 0.59) == Overload::none);
    CHECK(computer.run(1, 0.3) == Overload::none);
    CHECK(computer.run(1.5, 0.61) == Overload::none);
    CHECK(computer.run(0.5, 0.61) == Overload::closeToLimit);
    CHECK(computer.watch.averageLoad() == doctest::Approx(0.61));

    CHECK(computer.run(60, 0.51) == Overload::closeToLimit);
    CHECK(computer.run(2.5, 0.49) == Overload::closeToLimit);
    CHECK(computer.run(0.5, 0.49) == Overload::none);
    CHECK(computer.run(60, 0.59) == Overload::none);
}

TEST_CASE("a load that moves around the limit does not make the text flicker")
{
    Computer computer;
    int changes = 0;
    auto before = Overload::none;
    for (int second = 0; second < 120; ++second) {
        const auto now = computer.run(1, second % 2 == 0 ? 0.55 : 0.65);
        changes += now != before ? 1 : 0;
        before = now;
    }
    CHECK(changes <= 1);
}

TEST_CASE("a short peak says nothing")
{
    Computer computer;
    for (int peak = 0; peak < 20; ++peak) {
        CHECK(computer.run(1, 0.9) == Overload::none);
        CHECK(computer.run(1, 0.1) == Overload::none);
    }
}

TEST_CASE("a beat with two busy half seconds does not make the text flicker")
{
    Computer computer;
    int changes = 0;
    auto before = Overload::none;
    for (int beat = 0; beat < 60; ++beat) {
        for (const double load : {0.47, 0.75, 0.75, 0.47}) {
            const auto now = computer.run(0.5, load);
            changes += now != before ? 1 : 0;
            before = now;
        }
    }
    CHECK(changes <= 1);
}

TEST_CASE("a minute of a second for each part of 47, 75, 75 and 47 percent does not make the text flicker")
{
    const double parts[] = {0.47, 0.75, 0.75, 0.47};
    for (int offset = 0; offset < OverloadWatch::checksPerSecond * 4; ++offset) {
        CAPTURE(offset);
        Computer computer;
        int changes = 0;
        auto before = Overload::none;
        for (int check = 0; check < 60 * OverloadWatch::checksPerSecond; ++check) {
            const auto now = computer.run(0.5, parts[((check + offset) / OverloadWatch::checksPerSecond) % 4]);
            changes += now != before ? 1 : 0;
            before = now;
        }
        CHECK(changes <= 1);
        CHECK(before == Overload::closeToLimit);
    }
}

TEST_CASE("a beat that needs much only now and then does not make the text flicker")
{
    Computer computer;
    for (int beat = 0; beat < 40; ++beat) {
        CHECK(computer.run(0.5, 0.75) == Overload::none);
        CHECK(computer.run(0.5, 0.47) == Overload::none);
        CHECK(computer.run(0.5, 0.47) == Overload::none);
    }
}

TEST_CASE("close to the limit needs two full seconds from the start")
{
    Computer computer;
    CHECK(computer.run(1.5, 0.9) == Overload::none);
    CHECK(computer.run(0.5, 0.9) == Overload::closeToLimit);
}

TEST_CASE("dropping out comes with the third dropout in five seconds and goes five seconds after the last")
{
    Computer computer;
    CHECK(computer.run(2, 0.95, 1) == Overload::closeToLimit);
    CHECK(computer.run(2, 0.95, 1) == Overload::closeToLimit);
    CHECK(computer.run(0.5, 0.95, 1) == Overload::droppingOut);

    CHECK(computer.run(4, 0.95) == Overload::droppingOut);
    CHECK(computer.run(0.5, 0.95, 1) == Overload::droppingOut);
    CHECK(computer.run(4.5, 0.95) == Overload::droppingOut);
    CHECK(computer.run(0.5, 0.95) == Overload::closeToLimit);
}

TEST_CASE("after the last dropout the text stays for five seconds, also when the song has stopped")
{
    Computer computer;
    REQUIRE(computer.run(1, 1.5, 20) == Overload::droppingOut);
    CHECK(computer.run(4, 0) == Overload::droppingOut);
    CHECK(computer.run(0.5, 0) == Overload::none);
}

TEST_CASE("dropouts that are rare, or come while the computer has time to spare, say nothing")
{
    Computer computer;
    for (int minute = 0; minute < 10; ++minute)
        CHECK(computer.run(3, 0.55, 1) == Overload::none);
    CHECK(computer.run(1, 0.1, 50) == Overload::none);
}

TEST_CASE("the load and the dropouts come from the blocks that the device asked for")
{
    Line rig;
    rig.computer.bufferSizes = {48000}; // JUCE cuts a block that is longer than this, and each piece has less time.
    auto manager = std::make_unique<FakeDeviceManager>(rig.computer);
    auto& devices = *manager;
    SoundOutput output{rig.source, std::move(manager)};
    output.open({.bufferFrames = 48000});

    const auto play = [&](int blocks, int frames) {
        for (int block = 0; block < blocks; ++block)
            devices.device()->playBlock(frames);
        output.checkDevices();
    };
    play(1, 48000);
    CHECK(output.status().overload == Overload::none);
    CHECK(output.status().averageLoad < 0.5);

    rig.source.milliseconds = 5;
    play(3, 48); // 1 ms each.
    play(3, 48);
    CHECK(output.status().overload == Overload::droppingOut);

    for (int check = 0; check < 10; ++check)
        play(0, 0);
    CHECK(output.status().averageLoad == 0);
    CHECK(output.status().overload == Overload::none);
}

TEST_CASE("a dropout just before the buffer changes still counts")
{
    Line rig;
    auto manager = std::make_unique<FakeDeviceManager>(rig.computer);
    auto& devices = *manager;
    SoundOutput output{rig.source, std::move(manager)};
    output.open({});

    const auto play = [&](int blocks, int frames) {
        for (int block = 0; block < blocks; ++block)
            devices.device()->playBlock(frames);
        output.checkDevices();
    };
    rig.source.milliseconds = 5;
    play(2, 48); // Two dropouts, seen by a check, with a load above 50%.
    REQUIRE(output.status().dropouts == 2);
    CHECK(output.status().averageLoad >= 0.5);
    CHECK(output.status().overload != Overload::droppingOut);

    devices.device()->playBlock(48); // The third dropout, before the next check.
    output.open({.bufferFrames = 128});

    output.checkDevices();
    CHECK(output.status().averageLoad >= 0.5);
    CHECK(output.status().overload == Overload::droppingOut);
}

TEST_CASE("the count is reset after two dropouts, then one more dropout")
{
    Line rig;
    rig.computer.bufferSizes = {48000}; // JUCE cuts a block that is longer than this, and each piece has less time.
    auto manager = std::make_unique<FakeDeviceManager>(rig.computer);
    auto& devices = *manager;
    SoundOutput output{rig.source, std::move(manager)};
    output.open({.bufferFrames = 48000});

    const auto play = [&](int blocks, int frames) {
        for (int block = 0; block < blocks; ++block)
            devices.device()->playBlock(frames);
        output.checkDevices();
    };
    rig.source.milliseconds = 5;
    play(2, 48);
    REQUIRE(output.status().dropouts == 2);

    output.resetDropouts();
    CHECK(output.status().dropouts == 0);

    rig.source.milliseconds = 0;
    devices.device()->playBlock(48000);
    rig.source.milliseconds = 5;
    devices.device()->playBlock(48);
    rig.source.milliseconds = 0;
    devices.device()->playBlock(48000);
    output.checkDevices();

    CHECK(output.status().dropouts == 1);
    CHECK(output.status().averageLoad < 0.5);
    CHECK(output.status().overload != Overload::droppingOut);
    CHECK(output.status().dropouts >= 0);
    CHECK(output.status().averageLoad >= 0);
}

TEST_CASE("the line has the real number, says what helps, and is gone when all is well")
{
    Line rig;
    CHECK_FALSE(rig.line.isVisible());

    rig.show(Overload::closeToLimit, 0.748);
    CHECK(rig.line.isVisible());
    CHECK(rig.line.getTitle() == "Sound is at 75% of what this computer can do.");

    rig.show(Overload::droppingOut, 1.2);
    CHECK(rig.line.getTitle() ==
          "Sound is dropping out. Try a larger buffer in Sound settings, or use fewer notes at once.");

    rig.show(Overload::none, 0.1);
    CHECK_FALSE(rig.line.isVisible());
}

TEST_CASE("the line never shows a number below 50 while close to the limit is up")
{
    Computer computer;
    Line rig;
    REQUIRE(computer.run(2, 0.75) == Overload::closeToLimit);
    rig.line.show({.overload = computer.watch.state(), .averageLoad = computer.watch.averageLoad()});
    CHECK(rig.line.getTitle() == "Sound is at 75% of what this computer can do.");

    bool went = false;
    for (int check = 0; check < 10; ++check) {
        const auto state = computer.run(0.5, 0); // Nothing plays any more.
        rig.line.show({.overload = state, .averageLoad = computer.watch.averageLoad()});
        if (state == Overload::none) {
            went = true;
            break;
        }
        const auto percentage = rig.line.getTitle().fromFirstOccurrenceOf("Sound is at ", false, false).getIntValue();
        CHECK(percentage >= 50);
        CHECK(rig.line.isVisible());
    }
    CHECK(went);
}

TEST_CASE("a screen reader hears each text once, and again only after a minute without trouble")
{
    Line rig;
    for (const double load : {0.61, 0.7, 0.65, 0.8})
        rig.show(Overload::closeToLimit, load);
    CHECK(rig.announced == std::vector<juce::String>{"Sound is at 61% of what this computer can do."});

    for (int time = 0; time < 5; ++time) {
        rig.show(Overload::droppingOut, 1, 5);
        rig.show(Overload::closeToLimit);
        rig.show(Overload::none, 0, 30);
    }
    CHECK(rig.announced.size() == 2);
    CHECK(rig.announced.back().startsWith("Sound is dropping out."));

    rig.show(Overload::none, 0, 30);
    rig.show(Overload::closeToLimit);
    CHECK(rig.announced.size() == 3);
}

TEST_CASE("the percentage is announced too when it comes after the dropouts")
{
    Line rig;
    rig.show(Overload::droppingOut, 1, 5);
    rig.show(Overload::closeToLimit, 0.7, 5);
    rig.show(Overload::droppingOut, 1, 5);
    rig.show(Overload::closeToLimit, 0.7, 5);
    REQUIRE(rig.announced.size() == 2);
    CHECK(rig.announced[0].startsWith("Sound is dropping out."));
    CHECK(rig.announced[1].startsWith("Sound is at"));
}

TEST_CASE("both texts fit in the line")
{
    Line rig;
    for (const auto overload : {Overload::closeToLimit, Overload::droppingOut}) {
        rig.show(overload, 1);
        juce::AttributedString text;
        text.append(rig.line.getTitle(), look::font::label());
        juce::TextLayout lines;
        lines.createLayout(text, static_cast<float>(rig.line.getWidth()));
        CHECK(lines.getNumLines() <= 2);
        CHECK(lines.getHeight() <= static_cast<float>(rig.line.getHeight()));
    }
}

TEST_CASE("the page says in a few words what is wrong, also that there is no sound, and the tooltip has the sentence")
{
    Line rig;
    OverloadLine corner{rig.output, OverloadLine::Room::fewWords};
    corner.setBounds(layout::areaBounds().soundWarning.withZeroOrigin());
    corner.show({});
    CHECK_FALSE(corner.isVisible());
    CHECK(corner.getTooltip().isEmpty());

    corner.show({.overload = Overload::closeToLimit, .averageLoad = 0.748});
    CHECK(corner.isVisible());
    CHECK(corner.getTooltip() == "Sound is at 75% of what this computer can do.");
    corner.show({.overload = Overload::droppingOut, .averageLoad = 1.2});
    CHECK(corner.getTooltip().startsWith("Sound is dropping out. Try a larger buffer"));
    corner.show({.problem = "No sound device found"});
    CHECK(corner.isVisible());
    CHECK(corner.getTooltip() == "No sound: No sound device found");

    rig.line.show({.problem = "No sound device found"});
    CHECK_FALSE(rig.line.isVisible()); // Sound settings says it above this line.
    corner.show({});
    CHECK_FALSE(corner.isVisible());
}

TEST_CASE("the few words fit in the place of the song's name")
{
    const auto room = static_cast<float>(layout::areaBounds().soundWarning.getWidth());
    for (const auto* words : {"No sound", "Sound is dropping out", "Sound at 100% of the limit"})
        CHECK(juce::GlyphArrangement::getStringWidth(look::font::heading(), words) <= room);
}
