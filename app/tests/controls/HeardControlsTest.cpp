// When the screen shows what automation has made of a control. What the panels do with it has tests beside them.

#include "Rig.h"
#include "controls/HeardControls.h"
#include "core/edit/AutomationCommands.h"
#include "core/edit/InstrumentCommands.h"
#include "synth/engine/SongAutomation.h"

#include <chrono>
#include <cmath>

using namespace iconsequence;
using namespace iconsequence::test;
using namespace std::chrono_literals;

namespace {

const ControlName cutoff = *ControlName::from("instrument.1.cutoff");
const ControlName trackVolume = *ControlName::from("track.3.volume");

/// An engine with a song, and a clock that the test moves. In step 3, automation makes 4 kHz of the Cutoff and 40% of
/// track 3. In step 7 it makes 800 Hz of the Cutoff.
struct HeardRig {
    HeardRig()
    {
        engine.prepare(Rig::sampleRate, 480);
        Song first = songWithFourPatterns();
        REQUIRE(setControl(cutoff, 400.0).change(first).ok());
        const auto put = [&](const SlotPosition& slot, ControlChanges changes) {
            REQUIRE(setAutomationNote(0, slot, {.changes = std::move(changes)}).change(first).ok());
        };
        put({0, 2}, {{"instrument.1.cutoff", 4000.0}, {"track.3.volume", 40.0}});
        put({0, 6}, {{"instrument.1.cutoff", 800.0}});
        send(first);
    }

    void send(const Song& next)
    {
        song = std::make_shared<const Song>(next);
        engine.setSong(song);
        heard.followSong(song);
    }
    void change(const ControlName& name, const ControlValue& value)
    {
        Song next = *song;
        REQUIRE(setControl(name, value).change(next).ok());
        send(next);
    }

    void play()
    {
        engine.play({0, 0});
        playCommand = engine.commandsSent();
        isPlaying = true;
        refresh();
    }
    bool refresh()
    {
        return heard.update({.instrument = instrument,
                             .isPlaying = isPlaying,
                             .playCommand = playCommand,
                             .now = now,
                             .delaySeconds = delay,
                             .isCovered = isCovered});
    }
    /// So many steps of an eighth of a second. The screen looks every hundredth of a second.
    void run(double steps)
    {
        std::vector<float> left(480), right(480);
        for (int blocks = static_cast<int>(std::lround(steps * Rig::framesPerStep / 480)); blocks > 0; --blocks) {
            engine.process(left.data(), right.data(), 480);
            now += 10ms;
            refresh();
        }
    }

    /// What the screen shows.
    double shownCutoff() const
    {
        const Song* asHeard = heard.over(song);
        return std::get<double>((asHeard ? *asHeard : *song).instruments.front().controls.at("cutoff"));
    }
    int shownVolume() const
    {
        const Song* asHeard = heard.over(song);
        return (asHeard ? *asHeard : *song).tracks[2].volume.value();
    }

    LiveEngine engine;
    HeardControls heard{engine};
    std::shared_ptr<const Song> song;
    InstrumentNumber instrument{1};
    HeardControls::Clock::time_point now{};
    double delay = 0;
    std::uint64_t playCommand = 0;
    bool isPlaying = false;
    bool isCovered = false;
};

} // namespace

TEST_CASE("the screen shows a value when the ears get it, and not when the engine works it out")
{
    HeardRig rig;
    const auto view = rig.heard.show(HeardControls::Part::instrument);
    rig.delay = 0.2;
    rig.play();
    rig.run(2.5);
    REQUIRE(rig.engine.heardValues().at(automated::numberOf(cutoff).value()) == 4000.0f);
    CHECK(rig.shownCutoff() == 400);
    rig.run(1);
    CHECK(rig.shownCutoff() == 400);
    rig.run(0.24); // The step began 0.22 seconds ago.
    CHECK(rig.shownCutoff() == 4000);
    rig.isPlaying = false; // The song's own settings are back at once, as the Play button is.
    CHECK(rig.refresh());
    CHECK(rig.shownCutoff() == 400);
    CHECK_FALSE(rig.refresh());
}

TEST_CASE("a change by hand is on the screen at once and stays there, although older sound still has to be heard")
{
    HeardRig rig;
    const auto view = rig.heard.show(HeardControls::Part::instrument);
    rig.delay = 0.2;
    rig.play();
    rig.run(5);
    REQUIRE(rig.shownCutoff() == 4000);
    double wanted = 1000;
    SUBCASE("another value")
    {
        rig.change(cutoff, 1000.0);
    }
    SUBCASE("the value that the song has already")
    {
        wanted = 400;
        REQUIRE(rig.engine.keepByHand(cutoff));
        rig.heard.changedByHand(cutoff);
    }
    CHECK(rig.shownCutoff() == wanted);
    for (int look = 0; look < 6; ++look) {
        rig.run(0.16);
        CHECK(rig.shownCutoff() == wanted);
    }
    rig.run(1.5); // The note on step 7 is worked out, and not heard yet.
    REQUIRE(rig.engine.heardValues().at(automated::numberOf(cutoff).value()) == 800.0f);
    CHECK(rig.shownCutoff() == wanted);
    rig.run(1.5);
    CHECK(rig.shownCutoff() == 800);
}

TEST_CASE("only what is in view moves, and it shows at once what is heard when it comes into view")
{
    HeardRig rig;
    rig.play();
    rig.run(2.5);
    CHECK(rig.heard.over(rig.song) == nullptr);
    {
        const auto view = rig.heard.show(HeardControls::Part::mixer);
        CHECK(rig.refresh());
        CHECK(rig.shownVolume() == 40);
        CHECK(rig.shownCutoff() == 400);
    }
    CHECK(rig.refresh());
    CHECK(rig.heard.over(rig.song) == nullptr);
    const auto view = rig.heard.show(HeardControls::Part::instrument);
    rig.refresh();
    CHECK(rig.shownVolume() == TrackSettings{}.volume.value());
    CHECK(rig.shownCutoff() == 4000);
    rig.instrument = InstrumentNumber{2};
    CHECK(rig.refresh());
    CHECK(rig.heard.over(rig.song) == nullptr);
}

TEST_CASE("for the grid, MUTE and SOLO follow what is heard, also beside an armed note, and nothing else does")
{
    HeardRig rig;
    const ControlValue on{std::string{"on"}};
    Song song = *rig.song;
    const AutomationNote silences{.changes = {{"track.3.mute", on}, {"group.2.solo", on}}};
    REQUIRE(setAutomationNote(0, {1, 1}, silences).change(song).ok());
    rig.send(song);
    const auto view = rig.heard.show(HeardControls::Part::muteAndSolo);
    const auto shown = [&] {
        const Song* asHeard = rig.heard.over(rig.song);
        return asHeard ? *asHeard : *rig.song;
    };
    rig.play();
    rig.run(0.5);
    CHECK(shown() == *rig.song);
    rig.run(1);
    Song expected = *rig.song;
    expected.tracks[2].mute = expected.trackGroups[1].solo = true;
    CHECK(shown() == expected);
    rig.run(1);
    REQUIRE(rig.engine.heardValues().at(automated::numberOf(trackVolume).value()) == 40.0f);
    CHECK(shown() == expected);
    {
        const auto mixer = rig.heard.show(HeardControls::Part::mixer);
        rig.isCovered = true; // An armed note has the Mixer.
        rig.refresh();
        CHECK(shown() == expected);
        rig.isCovered = false;
        rig.refresh();
        CHECK(shown().tracks[2].mute);
        CHECK(rig.shownVolume() == 40);
    }
    rig.isPlaying = false;
    CHECK(rig.refresh());
    CHECK(shown() == *rig.song);
}

TEST_CASE("a control stays still while any hand is on it, and only the song moves it")
{
    HeardRig rig;
    const auto view = rig.heard.show(HeardControls::Part::instrument);
    rig.play();
    rig.run(2.5);
    auto hand = rig.heard.hold(cutoff), other = rig.heard.hold(cutoff);
    rig.run(4);
    CHECK(rig.shownCutoff() == 4000);
    hand.reset();
    rig.run(0.5);
    CHECK(rig.shownCutoff() == 4000);
    SUBCASE("until it goes")
    {
        other.reset();
        CHECK(rig.refresh());
        CHECK(rig.shownCutoff() == 800);
    }
    SUBCASE("such as with Undo")
    {
        rig.change(cutoff, 500.0);
        CHECK(rig.shownCutoff() == 500);
        rig.run(1);
        CHECK(rig.shownCutoff() == 500);
    }
}

TEST_CASE("a hand holds nothing any more once Undo has taken the instrument away")
{
    HeardRig rig;
    const Song without = *rig.song;
    Song with = without;
    REQUIRE(addInstrument(Instrument{with.instruments.front()}).change(with).ok());
    const auto ofSecond = *ControlName::from("instrument.2.cutoff");
    REQUIRE(setAutomationNote(0, {0, 1}, {.changes = {{ofSecond.text(), 900.0}}}).change(with).ok());
    rig.send(with);
    auto view = rig.heard.show(HeardControls::Part::instrument);
    rig.instrument = InstrumentNumber{2};
    rig.play();
    rig.run(1.5);
    REQUIRE(rig.heard.over(rig.song) != nullptr);
    const auto hand = rig.heard.hold(ofSecond);
    rig.instrument = InstrumentNumber{1};
    rig.run(0.2);
    REQUIRE(rig.heard.over(rig.song) != nullptr); // The hand still keeps it.

    rig.send(without);
    CHECK(rig.heard.over(rig.song) == nullptr);
    rig.refresh();
    CHECK(rig.heard.over(rig.song) == nullptr);
    rig.run(1);
    CHECK(rig.shownCutoff() == 4000); // The other instrument goes on.
    rig.run(4);
    CHECK(rig.shownCutoff() == 800);
}

TEST_CASE("an edit of anything else leaves what is heard on the screen")
{
    HeardRig rig;
    const auto view = rig.heard.show(HeardControls::Part::instrument);
    const auto mixer = rig.heard.show(HeardControls::Part::mixer);
    rig.play();
    rig.run(2.5);
    rig.change(*ControlName::from("instrument.1.resonance"), 70.0);
    CHECK(rig.shownCutoff() == 4000);
    CHECK(rig.shownVolume() == 40);
    rig.change(trackVolume, 55.0);
    CHECK(rig.shownCutoff() == 4000);
    CHECK(rig.shownVolume() == 55);
    rig.run(0.5);
    CHECK(rig.shownCutoff() == 4000);
    CHECK(rig.shownVolume() == 55);
}

TEST_CASE("a new start shows nothing from before it")
{
    HeardRig rig;
    const auto view = rig.heard.show(HeardControls::Part::instrument);
    rig.play();
    rig.run(2.5);
    REQUIRE(rig.shownCutoff() == 4000);
    REQUIRE(rig.engine.stop());
    rig.play(); // Between two looks of the screen, and before the engine knows of either.
    CHECK(rig.shownCutoff() == 400);
    rig.run(1.5);
    CHECK(rig.shownCutoff() == 400);
    rig.run(1);
    CHECK(rig.shownCutoff() == 4000);
}

TEST_CASE("a song that comes back while it plays shows at once what is heard, and the other one nothing of it")
{
    HeardRig rig;
    const auto view = rig.heard.show(HeardControls::Part::instrument);
    rig.delay = 0.2;
    rig.play();
    rig.run(5);
    REQUIRE(rig.shownCutoff() == 4000);
    const auto change = [&](std::shared_ptr<const Song> next, bool isPlaying) {
        rig.engine.changeSongs();
        rig.engine.setSong(next);
        rig.song = next;
        rig.isPlaying = isPlaying;
        rig.heard.changeSongs(next, isPlaying);
    };
    const auto first = rig.song;
    Song second = *first;
    REQUIRE(setControl(cutoff, 1000.0).change(second).ok());
    change(std::make_shared<const Song>(second), false);
    CHECK(rig.shownCutoff() == 1000);
    rig.run(0.5);
    CHECK(rig.shownCutoff() == 1000);

    change(first, true);
    CHECK(rig.refresh());
    CHECK(rig.shownCutoff() == 4000);
    rig.run(1.7); // The note on step 7 is worked out, and not heard yet.
    REQUIRE(rig.engine.heardValues().at(automated::numberOf(cutoff).value()) == 800.0f);
    CHECK(rig.shownCutoff() == 4000);
    rig.run(1.6);
    CHECK(rig.shownCutoff() == 800);
}

TEST_CASE("when an armed note gives the controls back, they show at once what is heard")
{
    HeardRig rig;
    const auto view = rig.heard.show(HeardControls::Part::instrument);
    rig.delay = 0.2;
    rig.play();
    rig.run(4);
    REQUIRE(rig.shownCutoff() == 4000);
    rig.isCovered = true;
    CHECK(rig.refresh());
    rig.run(0.5);
    CHECK(rig.shownCutoff() == 400);
    rig.isCovered = false;
    CHECK(rig.refresh());
    CHECK(rig.shownCutoff() == 4000);
}
