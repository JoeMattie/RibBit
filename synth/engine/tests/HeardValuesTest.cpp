// What the screen gets to know of the controls that automation notes change. The sound itself has tests of its own.

#include "synth/engine/HeardValues.h"
#include "synth/engine/LiveEngine.h"
#include "synth/engine/tests/AutomationRig.h"

#include <doctest/doctest.h>

#include <array>
#include <atomic>
#include <cmath>
#include <set>
#include <string>
#include <thread>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

ControlName named(const char* text)
{
    return ControlName::from(text).value();
}

struct HeardRig {
    explicit HeardRig(const Song& song)
    {
        engine.prepare(sampleRate, 480);
        send(song);
        engine.play({0, 0});
    }

    void send(const Song& song) { engine.setSong(std::make_shared<const Song>(song)); }

    /// So many steps, in blocks of a hundredth of a second.
    void run(double steps)
    {
        std::vector<float> left(480), right(480);
        for (int frames = static_cast<int>(steps * framesInStep); frames > 0; frames -= 480) {
            const std::size_t before = allocationsOnThisThread();
            engine.process(left.data(), right.data(), std::min(frames, 480));
            CHECK(allocationsOnThisThread() == before);
        }
    }

    std::optional<float> heard(const char* control) const
    {
        return engine.heardValues().at(automated::numberOf(named(control)).value());
    }

    LiveEngine engine;
};

AutomationNote changing(ControlChanges changes, bool glide = false)
{
    return {.changes = std::move(changes), .glide = glide};
}

} // namespace

TEST_CASE("every control of the Mixer has a number and a name, and one leads to the other")
{
    std::set<std::string> names;
    for (std::size_t number = automated::firstOfTracks; number < automated::count; ++number) {
        const ControlName name = automated::nameOf(number);
        CAPTURE(name.text());
        CHECK(ControlName::from(name.text()));
        CHECK(automated::numberOf(name) == number);
        names.insert(name.text());
    }
    CHECK(names.size() == automated::count - automated::firstOfTracks);
    CHECK(names.contains("track.16.send_8"));
    CHECK(names.contains("effect.8.delay.volume"));
    CHECK(names.contains("master.effect.4.maximizer.loudness"));
}

TEST_CASE("the screen gets each value that an automation note makes, from its step on")
{
    Song song = ringingSong();
    song.patterns[1].automation[{0, 4}] =
        changing({{"instrument.2.cutoff", 400.0}, {"track.6.volume", 25.0}, {"track.1.mute", "on"}});
    song.patterns[0].automation[{0, 6}] = changing({{"master.volume", 40.0}, {"instrument.1.waveform", "pulse"}});
    HeardRig rig(song);
    rig.run(3.9);
    const auto before = rig.engine.heardValues().news().changes;
    CHECK_FALSE(rig.heard("instrument.2.cutoff"));
    CHECK_FALSE(rig.heard("track.6.volume"));
    rig.run(0.2);
    CHECK(rig.heard("instrument.2.cutoff") == 400.0f);
    CHECK(rig.heard("track.6.volume") == 25.0f);
    CHECK(rig.heard("track.1.mute") == 1.0f);
    CHECK_FALSE(rig.heard("instrument.1.cutoff"));
    CHECK_FALSE(rig.heard("master.volume"));
    const auto after = rig.engine.heardValues().news().changes;
    CHECK(after != before);
    rig.run(1.8);
    CHECK(rig.engine.heardValues().news().changes == after); // Nothing new to look at.
    rig.run(0.2);
    CHECK(rig.heard("master.volume") == 40.0f);
    const auto waveform = automated::numberOf(named("instrument.1.waveform")).value();
    const float wave = rig.heard("instrument.1.waveform").value();
    CHECK(automated::toStore(waveform, wave) == ControlValue(std::string("pulse")));
}

TEST_CASE("with Glide, the screen gets the values on the way")
{
    Song song = ringingSong();
    song.patterns[0].automation[{0, 2}] = changing({{"instrument.1.resonance", 10.0}});
    song.patterns[0].automation[{0, 10}] = changing({{"instrument.1.resonance", 90.0}}, true);
    HeardRig rig(song);
    rig.run(2.1);
    float last = rig.heard("instrument.1.resonance").value();
    CHECK(last == doctest::Approx(10).epsilon(0.2));
    for (int eighth = 0; eighth < 8; ++eighth) {
        const auto changes = rig.engine.heardValues().news().changes;
        rig.run(0.95);
        CHECK(rig.engine.heardValues().news().changes != changes);
        const float now = rig.heard("instrument.1.resonance").value();
        CHECK(now > last + 5);
        CHECK(now < last + 15);
        last = now;
    }
    rig.run(0.5);
    CHECK(rig.heard("instrument.1.resonance") == 90.0f);
}

TEST_CASE("half way to an automation note with Glide, a band of an EQ is in the middle for the ear")
{
    Song song = ringingSong();
    song.effects[3] = Eq{};
    song.tracks[0].sends[3] = Volume{100};
    song.patterns[0].automation[{0, 0}] = changing(
        {{"effect.4.eq.band.2.frequency", 200.0}, {"effect.4.eq.band.2.gain", -12.0}, {"effect.4.eq.band.2.q", 0.5}});
    song.patterns[0].automation[{0, 8}] = changing(
        {{"effect.4.eq.band.2.frequency", 12800.0}, {"effect.4.eq.band.2.gain", 12.0}, {"effect.4.eq.band.2.q", 8.0}},
        true);
    HeardRig rig(song);
    rig.run(4);
    CHECK(rig.heard("effect.4.eq.band.2.frequency") == doctest::Approx(1600).epsilon(0.02));
    CHECK(std::abs(rig.heard("effect.4.eq.band.2.gain").value()) < 0.3f); // In halves, of the 48 on the way.
    CHECK(rig.heard("effect.4.eq.band.2.q") == doctest::Approx(20).epsilon(0.02));
    CHECK_FALSE(rig.heard("effect.4.eq.band.3.frequency"));
    rig.run(4.1);
    CHECK(rig.heard("effect.4.eq.band.2.frequency") == 12800.0f);
    CHECK(rig.heard("effect.4.eq.band.2.gain") == 24.0f);
    CHECK(rig.heard("effect.4.eq.band.2.q") == 80.0f);
}

TEST_CASE("a control is as the song has it again after a hand, a new start or another song")
{
    Song song = ringingSong();
    song.patterns[0].automation[{0, 2}] = changing({{"instrument.1.cutoff", 400.0}, {"track.2.volume", 25.0}});
    song.patterns[0].automation[{0, 20}] = changing({{"instrument.1.cutoff", 500.0}});
    HeardRig rig(song);
    rig.run(3);
    REQUIRE(rig.heard("instrument.1.cutoff") == 400.0f);

    SUBCASE("a hand that changes the song")
    {
        rig.send(setByHand(song, {{"instrument.1.cutoff", 2000.0}}));
        rig.run(0.1);
        CHECK_FALSE(rig.heard("instrument.1.cutoff"));
        CHECK(rig.heard("track.2.volume") == 25.0f);
        rig.run(18);
        CHECK(rig.heard("instrument.1.cutoff") == 500.0f);
    }
    SUBCASE("a hand that sets what the song has already")
    {
        rig.engine.keepByHand(named("track.2.volume"));
        rig.run(0.1);
        CHECK_FALSE(rig.heard("track.2.volume"));
        CHECK(rig.heard("instrument.1.cutoff") == 400.0f);
    }
    SUBCASE("a new start")
    {
        rig.engine.play({0, 0});
        rig.run(1);
        CHECK_FALSE(rig.heard("instrument.1.cutoff"));
        CHECK_FALSE(rig.heard("track.2.volume"));
    }
    SUBCASE("a new start further on, where the song has it changed already")
    {
        rig.engine.play({0, 8});
        rig.run(1);
        CHECK(rig.heard("instrument.1.cutoff") == 400.0f);
    }
    SUBCASE("another song")
    {
        Song other = ringingSong();
        other.identity = Identity{};
        rig.engine.stop();
        rig.send(other);
        rig.run(1);
        CHECK_FALSE(rig.heard("instrument.1.cutoff"));
        CHECK_FALSE(rig.heard("track.2.volume"));
    }
    SUBCASE("but not after a change of the sample rate")
    {
        rig.engine.prepare(44100, 480);
        CHECK(rig.heard("instrument.1.cutoff") == 400.0f);
        rig.run(1);
        CHECK(rig.heard("instrument.1.cutoff") == 400.0f);
        rig.engine.stop();
        rig.engine.play({0, 0});
        rig.run(1);
        CHECK_FALSE(rig.heard("instrument.1.cutoff"));
    }
}

TEST_CASE("the screen learns when the sound thread has taken in a song and a command")
{
    HeardRig rig(ringingSong());
    rig.run(1);
    const auto before = rig.engine.heardValues().news();
    CHECK(before.songs == rig.engine.songsSent());
    CHECK(before.commands == rig.engine.commandsSent());
    rig.send(ringingSong());
    rig.engine.keepByHand(named("track.2.volume"));
    CHECK(rig.engine.heardValues().news() == before);
    rig.run(0.1);
    const auto after = rig.engine.heardValues().news();
    CHECK(after.songs == before.songs + 1);
    CHECK(after.songs == rig.engine.songsSent());
    CHECK(after.commands == before.commands + 1);
    CHECK(after.changes == before.changes);
}

TEST_CASE("each number of a control leads back to its name, and a value to what a song stores")
{
    for (const char* name : {"instrument.1.cutoff", "instrument.7.oscillator.3.tune", "instrument.99.sustain",
             "track.1.volume", "track.16.solo", "track.3.mute", "group.1.volume", "group.4.solo", "master.volume",
             "effect.8.filter.cutoff", "master.effect.1.delay.on", "group.1.effect.1.eq.band.5.gain",
             "group.4.effect.4.gate.release_ms"}) {
        CAPTURE(name);
        CHECK(automated::nameOf(automated::numberOf(named(name)).value()).text() == name);
    }
    const auto stored = [](const char* name, float value) {
        return automated::toStore(automated::numberOf(named(name)).value(), value);
    };
    CHECK(stored("track.1.volume", 24.6f) == ControlValue(25.0));
    CHECK(stored("master.volume", 80.0f) == ControlValue(80.0));
    CHECK(stored("track.1.mute", 1.0f) == ControlValue(std::string("on")));
    CHECK(stored("track.1.solo", 0.0f) == ControlValue(std::string("off")));
    CHECK(stored("group.2.volume", 24.6f) == ControlValue(25.0));
    CHECK(stored("group.2.solo", 1.0f) == ControlValue(std::string("on")));
    CHECK(automated::numberOf(named("own_group.solo")) == automated::numberOf(named("group.1.solo")));
    CHECK(automated::numberOf(named("own_group.effect.2.eq.on"))
        == automated::numberOf(named("group.1.effect.2.eq.on")));
    CHECK(automated::numberOf(named("group.1.send_1")) == std::nullopt);
    CHECK(stored("instrument.1.cutoff", 400.0f) == ControlValue(400.0));
    CHECK(stored("effect.1.reverb.length_ms", 399.6f) == ControlValue(400.0));
    CHECK(stored("effect.2.delay.on", 0.0f) == ControlValue(std::string("off")));
    CHECK(stored("effect.8.filter.type", 2.0f) == ControlValue(std::string("high")));
    CHECK(stored("effect.8.reverb.gap_steps", 15.0f) == ControlValue(1.5));
    CHECK(stored("effect.2.compressor.ratio", 6.6f) == ControlValue(3.5));
}

TEST_CASE("the screen can read while the sound goes on")
{
    Song song = ringingSong();
    song.patterns[0].automation[{0, 0}] = changing({{"instrument.1.resonance", 20.0}});
    song.patterns[0].automation[{0, 31}] = changing({{"instrument.1.resonance", 80.0}}, true);
    HeardRig rig(song);
    std::atomic<bool> isDone{false};
    bool isRight = true;
    std::thread screen([&] {
        const auto control = automated::numberOf(named("instrument.1.resonance")).value();
        while (!isDone) {
            const auto value = rig.engine.heardValues().at(control);
            isRight = isRight && (!value || (*value >= 20 && *value <= 80));
        }
    });
    rig.run(20);
    isDone = true;
    screen.join();
    CHECK(isRight);
}

TEST_CASE("each of two songs has its own values, and a Play that waits for the other one is not reported yet")
{
    const auto songWith = [](int step, double value) {
        Song song = ringingSong();
        song.patterns[0].automation[{0, step}] = changing({{"instrument.1.cutoff", value}});
        return song;
    };
    HeardRig rig(songWith(2, 400.0));
    rig.run(2.2);
    REQUIRE(rig.heard("instrument.1.cutoff") == 400.0f);
    rig.engine.changeSongs();
    rig.send(songWith(5, 4000.0));
    CHECK_FALSE(rig.heard("instrument.1.cutoff"));
    rig.run(0.1);
    CHECK(rig.engine.heardValues().news().songs == rig.engine.songsSent());

    rig.engine.play({0, 0});
    rig.run(0.2);
    REQUIRE(rig.engine.playhead().isTakingOver);
    CHECK(rig.engine.heardValues().news().commands < rig.engine.commandsSent());
    rig.run(1);
    CHECK(rig.engine.heardValues().news().commands == rig.engine.commandsSent());
    CHECK_FALSE(rig.heard("instrument.1.cutoff"));
    rig.run(2);
    CHECK(rig.heard("instrument.1.cutoff") == 4000.0f);
    rig.engine.changeSongs();
    CHECK(rig.heard("instrument.1.cutoff") == 400.0f);
}

TEST_CASE("Write silences the ringing song through the next step and lets playback resume on release")
{
    Song song = ringingSong();
    for (int step : {1, 2})
        song.patterns[0].automation[{0, step}] = changing({{"master.volume", 90.0}});
    HeardRig rig(song);
    const auto peak = [&] {
        std::array<float, 480> left{}, right{};
        const auto before = allocationsOnThisThread();
        rig.engine.process(left.data(), right.data(), 480);
        CHECK(allocationsOnThisThread() == before);
        return std::ranges::max(left, {}, [](float value) { return std::abs(value); });
    };
    rig.run(0.2);
    REQUIRE(std::abs(peak()) > 0.001f);
    REQUIRE(rig.engine.hearWrite(named("master.volume"), 0.0, true));
    REQUIRE(rig.engine.hearWrite(named("instrument.1.cutoff"), 750.0, true));
    rig.run(0.5);
    CHECK(rig.heard("instrument.1.cutoff") == 750.0f);
    for (int block = 0; block < 6; ++block)
        CHECK(peak() == 0);
    rig.engine.endWrite();
    rig.run(1);
    CHECK(std::abs(peak()) > 0.001f);
}
