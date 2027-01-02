// Freeze of a reverb in a song that plays: by hand and by an automation note. What it does to the sound itself has tests
// in synth/mix/tests/ReverbEffectTest.cpp.

#include "core/edit/MoveEffect.h"
#include "core/edit/SongCommands.h"
#include "core/model/Racks.h"
#include "synth/engine/tests/AutomationRig.h"

#include <doctest/doctest.h>

#include <optional>
#include <string>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr const char* freezeOfFirst = "effect.1.reverb.freeze";

/// All that sounds goes into a reverb in this place.
Song songWithReverb(int place)
{
    Song song = ringingSong();
    effectAt(song, place) = Reverb{.length = ReverbLength{2000}};
    for (const std::size_t track : {0, 1, 5})
        song.tracks[track].sends[0] = Volume{80};
    return song;
}

struct Rig {
    explicit Rig(const Song& firstSong) : song(playable(firstSong)) { recorder.player->showHeardOn(&screen); }

    void play() { recorder.player->play({0, 0}); }
    void freeze(bool isOn, int place = 0) { recorder.player->add(SetFreeze{place, isOn}); }
    void run(double steps) { recorder.record(*song, static_cast<int>(steps * framesInStep)); }

    /// Whether the button is lit.
    bool isFrozen(int place = 0) const { return screen.at(automated::freezeOf(place)).value_or(0) == 1; }

    HeardValues screen;
    Recorder recorder;
    std::shared_ptr<const PlayableSong> song;
};

} // namespace

TEST_CASE("a hand holds a reverb just as an automation note does, wherever it stands")
{
    int place = 0;
    std::string rack;
    SUBCASE("among FX 1 to 8") {}
    SUBCASE("on four tracks")
    {
        place = firstPlaceOf(Rack::group1);
        rack = "group.1.";
    }
    SUBCASE("on Master")
    {
        place = firstPlaceOf(Rack::master);
        rack = "master.";
    }
    const Song song = songWithReverb(place);
    Song automated = song;
    automated.patterns[0].automation[{3, 8}].changes = {{rack + freezeOfFirst, "on"}};
    automated.patterns[0].automation[{3, 18}].changes = {{rack + freezeOfFirst, "off"}};
    Rig rig(song);
    rig.play();
    rig.recorder.record(*rig.song, 8 * framesInStep - shortlyAhead);
    rig.freeze(true, place);
    rig.run(10);
    CHECK(rig.isFrozen(place));
    rig.freeze(false, place);
    rig.run(6);
    CHECK_FALSE(rig.isFrozen(place));
    const std::vector<float> byNote = played(automated, rig.recorder.frames());
    CHECK(isSame(rig.recorder.sound, byNote));
    CHECK_FALSE(isSame(byNote, played(song, rig.recorder.frames())));
}

TEST_CASE("a live key after Stop keeps a hand Freeze even when the song had automation")
{
    Song song = songWithReverb(0);
    song.patterns[0].automation[{3, 2}].changes = {{"track.1.volume", 50.0}};
    Rig rig(song);
    rig.play();
    rig.run(4);
    rig.recorder.player->stop();
    rig.run(0.25);
    rig.freeze(true);
    rig.run(1);
    REQUIRE(rig.isFrozen());
    rig.recorder.player->sound(0, Note{.pitch = Pitch{65}}, 2);
    rig.run(30);
    CHECK(rig.isFrozen());
    CHECK_FALSE(rig.recorder.player->isSilent());
}

TEST_CASE("a held reverb rings out at Stop and at the end of the song, and its button goes out")
{
    Song song = songWithReverb(0);
    Rig rig(song);
    SUBCASE("held by hand, and Stop")
    {
        rig.play();
        rig.run(4);
        rig.freeze(true);
        rig.run(80);
        rig.recorder.player->stop();
    }
    SUBCASE("held by a note, and Stop")
    {
        song.patterns[0].automation[{3, 4}].changes = {{freezeOfFirst, "on"}};
        rig.song = playable(song);
        rig.play();
        rig.run(80);
        rig.recorder.player->stop();
    }
    SUBCASE("held by a note, and the song ends")
    {
        song.patterns[0].automation[{3, 4}].changes = {{freezeOfFirst, "on"}};
        rig.song = playable(song);
        rig.recorder.player->setOptions({.repeatSong = false});
        rig.play();
        rig.run(31);
    }
    SUBCASE("held while the song stood still, and Stop")
    {
        rig.recorder.player->sound(0, Note{.pitch = Pitch{60}}, 2);
        rig.run(3);
        rig.freeze(true);
        rig.recorder.player->sound(0, Note{.pitch = Pitch{65}}, 2); // This key does not end it.
        rig.run(80);
        rig.recorder.player->stop();
    }
    CHECK(rig.isFrozen());
    CHECK_FALSE(rig.recorder.player->isSilent());
    rig.run(2);
    CHECK_FALSE(rig.isFrozen());
    CHECK(rig.recorder.player->state() != PlayState::playing);
    rig.run(40); // 5 seconds.
    CHECK(rig.recorder.player->isSilent());
}

TEST_CASE("a jump past an earlier Freeze off keeps the more recent hand press")
{
    Song song = songWithReverb(0);
    song.patterns[0].automation[{3, 2}].changes = {{freezeOfFirst, "off"}};
    song.order.push_back(song.order.front());
    song.order.back().identity = Identity();
    Rig rig(song);
    rig.play();
    rig.run(4);
    rig.freeze(true);
    rig.run(1);
    REQUIRE(rig.isFrozen());
    rig.recorder.player->jumpTo({1, 0});
    rig.run(1.5);
    REQUIRE(rig.recorder.player->position().place == 1);
    CHECK(rig.isFrozen());
    rig.run(2);
    CHECK_FALSE(rig.isFrozen());
}

TEST_CASE("Freeze by hand lasts over a jump, but not over a new Play")
{
    Song song = songWithReverb(0);
    song.order.push_back(song.order.front());
    song.order.back().identity = Identity();
    const auto playWith = [&](bool useFreeze) {
        Rig rig(song);
        rig.play();
        rig.run(4.5);
        if (useFreeze)
            rig.freeze(true);
        rig.run(1);
        rig.recorder.player->jumpTo({1, 0});
        rig.run(20);
        CHECK(rig.recorder.player->position().place == 1);
        CHECK(rig.isFrozen() == useFreeze);
        rig.play();
        const int start = rig.recorder.frames();
        rig.run(10);
        CHECK_FALSE(rig.isFrozen());
        return std::vector<float>(rig.recorder.sound.begin() + 2 * (start + framesInStep), rig.recorder.sound.end());
    };
    CHECK(isSame(playWith(true), playWith(false)));
}

TEST_CASE("of a hand and an automation note, the last one counts")
{
    Song song = songWithReverb(0);
    song.patterns[0].automation[{3, 4}].changes = {{freezeOfFirst, "on"}};
    song.patterns[0].automation[{3, 12}].changes = {{freezeOfFirst, "off"}};
    song.patterns[0].automation[{3, 20}].changes = {{freezeOfFirst, "on"}};
    Rig rig(song);
    rig.play();
    rig.run(2);
    rig.freeze(true);
    rig.run(1);
    CHECK(rig.isFrozen());
    rig.run(3);
    rig.freeze(false);
    rig.run(1);
    CHECK_FALSE(rig.isFrozen());
    rig.freeze(true);
    rig.run(4);
    CHECK(rig.isFrozen());
    rig.run(2);
    CHECK_FALSE(rig.isFrozen());
    rig.run(8);
    CHECK(rig.isFrozen());
}

TEST_CASE("a frozen reverb lets sound in again after a rack edit loses the held sound")
{
    Song song = songWithReverb(0);
    song.patterns[0].automation[{3, 2}].changes = {{freezeOfFirst, "on"}};
    Rig rig(song);
    rig.play();
    rig.run(4);
    REQUIRE(rig.isFrozen());
    SUBCASE("bypass") { std::get<Reverb>(song.effects[0]).isOn = false; }
    SUBCASE("move") { REQUIRE(moveEffect(0, 1).change(song).ok()); }
    SUBCASE("remove") { REQUIRE(setEffect(0, Delay{}).change(song).ok()); }
    rig.song = playable(song);
    rig.run(1);
    CHECK_FALSE(rig.isFrozen());
    CHECK_FALSE(rig.isFrozen(1));
}

TEST_CASE("a reverb that is taken out while it is held is not held when it comes back")
{
    const Song song = songWithReverb(0);
    Song without = song;
    without.effects[0] = Delay{};
    Rig rig(song);
    rig.freeze(true, 1); // Nothing stands there.
    rig.play();
    rig.run(4);
    CHECK_FALSE(rig.isFrozen(1));
    rig.freeze(true);
    rig.run(1);
    CHECK(rig.isFrozen());
    rig.song = playable(without);
    rig.run(1);
    CHECK_FALSE(rig.isFrozen());
    rig.song = playable(song);
    rig.run(1);
    CHECK_FALSE(rig.isFrozen());
}

TEST_CASE("a mid-column jump keeps a hand Freeze until a played off note in both mixes")
{
    Song song = songWithReverb(0);
    song.order.push_back(song.order.front());
    song.order.back().identity = Identity();
    song.patterns[0].automation[{3, 3}].changes = {{freezeOfFirst, "off"}};
    bool staysFrozen = true;
    SUBCASE("the off note was skipped") {}
    SUBCASE("another off note plays on landing")
    {
        song.patterns[0].automation[{3, 4}].changes = {{freezeOfFirst, "off"}};
        staysFrozen = false;
    }

    const auto prepared = playable(song);
    Sequencer sequencer(sampleRate);
    std::vector<NoteEvent> events;
    HeardSettings heard;
    sequencer.play({0, 0});
    sequencer.render(prepared->song(), 1, events);
    heard.follow(*prepared);
    heard.beginStep(*prepared, sequencer);
    heard.freezeByHand(0, prepared->song(), false);
    heard.follow(*prepared);
    const auto frozen = [](const HeardSettings::Mix& mix) {
        return std::get<HeardReverb>(mix.rack.effects[0]).isFrozen;
    };
    REQUIRE(frozen(heard.mix()));
    sequencer.jumpTo({1, 4});
    CHECK(frozen(heard.mixOfNextStep(*prepared, sequencer)) == staysFrozen);
    sequencer.render(prepared->song(), framesInStep, events);
    REQUIRE(sequencer.position() == PlayPosition{1, 4});
    heard.beginStep(*prepared, sequencer);
    CHECK(frozen(heard.mix()) == staysFrozen);
}
