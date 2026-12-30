// Two songs are open at once. What plays in one goes on while the other is in view, and nothing of one reaches the
// other.

#include "synth/engine/SongPlayer.h"
#include "synth/engine/tests/TwoSongsRig.h"
#include "synth/mix/Limiter.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::twosongs;

TEST_CASE("the song that plays goes on to the last bit while the other one is opened, edited and left again")
{
    const Song song = songWithNotes(40);
    Rig alone(song), rig(song);
    for (LiveEngine* engine : {&alone.engine, &rig.engine})
        engine->play(startOfSong(song));
    alone.sound.hear(alone.engine, 120);
    REQUIRE(alone.sound.loudest() > 0.01f);

    rig.sound.hear(rig.engine, 5);
    Song other = songWithNotes(60);
    rig.openSecond(other);
    rig.sound.hear(rig.engine, 20);
    for (int edit = 0; edit < 10; ++edit) {
        other.tempo = Tempo{60 + edit * 20};
        other.masterVolume = Volume{edit * 10};
        other.order.clear();
        other.order.push_back(Column::with(PatternId{1}));
        rig.engine.setSong(shared(other));
        rig.engine.setOptions({.loopPattern = true});
        rig.engine.jumpTo({0, 7});
        rig.engine.stop();
        rig.sound.hear(rig.engine, 3);
    }
    rig.engine.changeSongs();
    rig.sound.hear(rig.engine, 120 - 5 - 20 - 30);
    CHECK(rig.sound == alone.sound);
    CHECK(rig.engine.playhead() == alone.engine.playhead());
}

TEST_CASE("keys, taps and previews of the second song sound with its own sounds beside the first song")
{
    const Song song = songWithNotes(40);
    Song other = songWithNotes(60);
    other.instruments[0].controls["waveform"] = std::string("square");
    other.tracks[3].volume = Volume{20};
    const std::vector<std::function<void(LiveEngine&)>> touches{
        [](LiveEngine& engine) { engine.keyDown(3, Note{}); },
        [](LiveEngine& engine) { engine.previewDown(3, Note{}); },
        [](LiveEngine& engine) { engine.soundSlot(0, {3, 0}); },
        [](LiveEngine& engine) { engine.stepDown(0, 3); },
    };
    int framesInBlock = blockFrames;
    SUBCASE("in short blocks") {}
    SUBCASE("in blocks that the engine adds up in several slices") { framesInBlock = 5000; }
    for (std::size_t touch = 0; touch < touches.size(); ++touch) {
        CAPTURE(touch);
        Rig first(song), second(other), both(song);
        first.engine.play(startOfSong(song));
        both.engine.play(startOfSong(song));
        both.openSecond(other);
        for (Rig* rig : {&first, &second, &both})
            rig->sound.hearFrames(rig->engine, 14400, framesInBlock);
        for (Rig* rig : {&second, &both})
            touches[touch](rig->engine);
        for (Rig* rig : {&first, &second, &both})
            rig->sound.hearFrames(rig->engine, 28800, framesInBlock);
        CHECK(second.sound.loudest() > 0.001f);
        CHECK(both.sound == sumOf(first.sound, second.sound));
    }
}

TEST_CASE("two loud songs together stay below full scale")
{
    const Song song = songWithNotes(40, Volume{100});
    const Song other = songWithNotes(41, Volume{100});
    Rig first(song), second(other), both(song);
    both.openSecond(other);
    for (Rig* rig : {&first, &second, &both})
        for (int track = 0; track < trackCount; ++track)
            rig->engine.keyDown(track, Note{.pitch = Pitch{50 + track}});
    both.engine.changeSongs();
    for (int track = 0; track < trackCount; ++track)
        both.engine.keyDown(track, Note{.pitch = Pitch{50 + track}});
    for (Rig* rig : {&first, &second, &both})
        rig->sound.hear(rig->engine, 100);
    REQUIRE(sumOf(first.sound, second.sound).loudest() > 1.0f);
    CHECK(both.sound.loudest() <= Limiter::ceiling);
    CHECK(both.sound.loudest() > 0.9f * Limiter::ceiling);
    const Levels levels = both.engine.takeLevels();
    CHECK(std::max(levels.left, levels.right) == both.sound.loudest());
}

TEST_CASE("each song has its own playhead, commands and levels")
{
    const Song song = songWithNotes(40);
    Rig rig(song);
    CHECK(rig.engine.playheadInBackground() == Playhead{});
    rig.engine.play({0, 2});
    rig.sound.hear(rig.engine, blocksInStep);
    rig.openSecond(songWithNotes(60));
    const std::uint64_t before = rig.engine.commandsSent();
    rig.sound.hear(rig.engine);
    CHECK(rig.engine.playhead().state == PlayState::stopped);
    CHECK(rig.engine.settled());
    CHECK(std::ranges::all_of(rig.engine.takeLevels().tracks, [](float level) { return level == 0; }));
    CHECK(rig.engine.playheadInBackground().state == PlayState::playing);
    CHECK(rig.engine.playheadInBackground().position == PlayPosition{0, 3});

    rig.engine.stop();
    rig.engine.keyDown(0, Note{});
    CHECK(rig.engine.commandsSent() == before + 2);
    rig.sound.hear(rig.engine);
    CHECK(rig.engine.playheadInBackground().state == PlayState::playing);
    CHECK(std::ranges::any_of(rig.engine.takeLevels().tracks, [](float level) { return level > 0; }));

    rig.engine.changeSongs();
    CHECK(rig.engine.playhead().position == PlayPosition{0, 3});
    CHECK(rig.engine.playheadInBackground().state == PlayState::stopped);
}

TEST_CASE("a song in the background that does not repeat stops at its end")
{
    Song song = songWithNotes(40);
    song.order.resize(1);
    Rig rig(song);
    rig.engine.setOptions({.repeatSong = false});
    rig.engine.play({0, stepCount - 2});
    rig.openSecond(songWithNotes(60));
    rig.sound.hear(rig.engine, blocksInStep);
    CHECK(rig.engine.playheadInBackground().state == PlayState::playing);
    rig.sound.hear(rig.engine, blocksInStep);
    CHECK(rig.engine.playheadInBackground().state == PlayState::songEnded);
}

TEST_CASE("a jump that was refused is told at once or never, not when its song comes back")
{
    for (const bool isInView : {true, false}) {
        CAPTURE(isInView);
        Song song = songWithNotes(40);
        Rig rig(song);
        rig.engine.play({0, 0});
        rig.sound.hear(rig.engine, 5);
        rig.engine.jumpToPlace(1);
        rig.sound.hear(rig.engine);
        song.order.resize(1);
        rig.engine.setSong(shared(song));
        if (!isInView)
            rig.openSecond(songWithNotes(60));
        rig.sound.hear(rig.engine, blocksInStep);
        if (!isInView)
            rig.engine.changeSongs();
        CHECK(rig.engine.takeRefusedJump() == isInView);
        CHECK(rig.engine.playhead().position == PlayPosition{0, 1});
    }
}

TEST_CASE("the metronome and half speed count for both songs, also for one that is opened later")
{
    const Song silent = makeNewSong();
    Rig rig(silent);
    CHECK(rig.engine.setMetronome(true));
    CHECK(rig.engine.setHalfSpeed(true));
    rig.openSecond(silent);
    for (const bool isSecond : {true, false}) {
        CAPTURE(isSecond);
        rig.engine.play({0, 0});
        rig.sound = {};
        rig.sound.hear(rig.engine, blocksInStep);
        CHECK(rig.sound.loudest() > 0.1f);
        CHECK(rig.engine.playhead().position.step == 0);
        rig.sound.hear(rig.engine, blocksInStep);
        CHECK(rig.engine.playhead().position.step == 1);
        rig.engine.stop();
        rig.sound.hear(rig.engine);
        rig.engine.changeSongs();
    }

    rig.engine.setMetronome(false);
    rig.engine.setHalfSpeed(false);
    rig.sound.hear(rig.engine, 20);
    for (const bool isSecond : {true, false}) {
        CAPTURE(isSecond);
        rig.engine.play({0, 0});
        rig.sound = {};
        rig.sound.hear(rig.engine, blocksInStep);
        CHECK(rig.sound.loudest() == 0);
        CHECK(rig.engine.playhead().position.step == 1);
        rig.engine.stop();
        rig.engine.changeSongs();
    }
}

TEST_CASE("the direction counts for both songs, also for one that opens later")
{
    const Song silent = makeNewSong();
    Rig rig(silent);
    CHECK(rig.engine.setDirection(PlayDirection::backwards));
    rig.openSecond(silent);
    for (const auto& [direction, next] : {std::pair{PlayDirection::backwards, 4}, {PlayDirection::forwards, 6}}) {
        CHECK(rig.engine.setDirection(direction));
        for (const bool isSecond : {true, false}) {
            CAPTURE(next);
            CAPTURE(isSecond);
            rig.engine.play({0, 5});
            rig.sound.hear(rig.engine, blocksInStep);
            CHECK(rig.engine.playhead().position.step == next);
            rig.engine.stop();
            rig.sound.hear(rig.engine);
            rig.engine.changeSongs();
        }
    }
}

TEST_CASE("the meters show the song in view, and after a change only what it has sounded like since then")
{
    const Song song = songWithNotes(40);
    Rig rig(song);
    rig.engine.play(startOfSong(song));
    rig.openSecond(songWithNotes(60));
    rig.sound.hear(rig.engine, blocksInStep);
    const Levels whileSilent = rig.engine.takeLevels();
    CHECK(whileSilent.song == 0);
    CHECK(std::ranges::all_of(whileSilent.tracks, [](float level) { return level == 0; }));
    CHECK(whileSilent.left > 0); // Of everything that is heard.

    rig.engine.changeSongs();
    const Levels atFirst = rig.engine.takeLevels();
    CHECK(atFirst.song == 0);
    CHECK(std::ranges::all_of(atFirst.tracks, [](float level) { return level == 0; }));
    rig.sound.hear(rig.engine, blocksInStep);
    const Levels whilePlaying = rig.engine.takeLevels();
    CHECK(whilePlaying.song > 0);
    CHECK(std::ranges::any_of(whilePlaying.tracks, [](float level) { return level > 0; }));
}

TEST_CASE("the EQ or the filter on screen is always one of the song in view")
{
    Effect ofFirst, ofSecond;
    SUBCASE("two EQs") { ofFirst = ofSecond = Eq{}; }
    SUBCASE("two filters") { ofFirst = ofSecond = TrackFilter{}; }
    SUBCASE("a filter and an EQ")
    {
        ofFirst = TrackFilter{};
        ofSecond = Eq{};
    }
    const auto with = [](const Effect& effect, Song song) {
        song.effects[3] = effect;
        song.tracks[0].sends[3] = Volume{100};
        return song;
    };
    const Song song = with(ofFirst, songWithNotes(40));
    Rig rig(song);
    rig.engine.watchedSound().watch(3);
    rig.engine.watchedSoundOnPedal(3).watch(3);
    rig.engine.play(startOfSong(song));
    rig.sound.hear(rig.engine);
    const std::uint64_t framesOfFirst = rig.engine.watchedSound().framesHeard();
    CHECK(framesOfFirst == blockFrames);

    rig.openSecond(with(ofSecond, songWithNotes(60)));
    CHECK(rig.engine.watchedSound().place() == 3);
    rig.sound.hear(rig.engine, 20); // Long enough to fall asleep.
    const std::uint64_t whileSilent = rig.engine.watchedSound().framesHeard();
    rig.sound.hear(rig.engine);
    CHECK(rig.engine.watchedSound().framesHeard() == whileSilent);
    rig.engine.keyDown(0, Note{});
    rig.sound.hear(rig.engine);
    CHECK(rig.engine.watchedSound().framesHeard() == whileSilent + blockFrames);
    CHECK(rig.engine.watchedSoundOnPedal(3).framesHeard() == whileSilent + blockFrames);

    rig.engine.changeSongs();
    CHECK(rig.engine.watchedSound().place() == 3);
    CHECK(rig.engine.watchedSound().framesHeard() == framesOfFirst);
    CHECK(rig.engine.watchedSoundOnPedal(3).framesHeard() == framesOfFirst);
    rig.engine.watchedSound().watch(std::nullopt);
    rig.engine.changeSongs();
    CHECK_FALSE(rig.engine.watchedSound().place().has_value());
    CHECK(rig.engine.watchedSoundOnPedal(3).place() == 3);
}

TEST_CASE("the compressor on screen is always one of the song in view")
{
    const auto withCompressor = [](Song song) {
        song.effects[3] = Compressor{};
        song.tracks[0].sends[3] = Volume{100};
        return song;
    };
    const Song song = withCompressor(songWithNotes(40));
    Rig rig(song);
    const auto isHeard = [&] {
        rig.sound.hear(rig.engine, blocksInStep);
        return std::ranges::any_of(
            rig.engine.watchedCompressor().takeNew(), [](const CompressedPiece& piece) { return piece.before > 0; });
    };
    rig.engine.watchedCompressor().watch(3);
    rig.engine.play(startOfSong(song));
    CHECK(isHeard());

    rig.openSecond(withCompressor(songWithNotes(60)));
    CHECK(rig.engine.watchedCompressor().place() == 3);
    CHECK_FALSE(isHeard()); // Only the other one plays.
    rig.engine.keyDown(0, Note{});
    CHECK(isHeard());

    rig.engine.changeSongs();
    CHECK(rig.engine.watchedCompressor().place() == 3);
    CHECK(rig.engine.watchedCompressor().takeNew().empty()); // Nothing from before.
    CHECK(isHeard());
    rig.engine.watchedCompressor().watch(std::nullopt);
    rig.engine.changeSongs();
    CHECK_FALSE(rig.engine.watchedCompressor().place().has_value());
}

TEST_CASE("the delay on screen is always one of the song in view")
{
    const auto withDelay = [](Song song) {
        song.effects[3] = Delay{};
        song.tracks[0].sends[3] = Volume{100};
        return song;
    };
    const Song song = withDelay(songWithNotes(40));
    Rig rig(song);
    const auto isHeard = [&] {
        rig.sound.hear(rig.engine, blocksInStep);
        return std::ranges::any_of(
            rig.engine.watchedSends().takeNew(), [](const SentPiece& piece) { return piece.left > 0; });
    };
    rig.engine.watchedSends().watch(3);
    rig.engine.play(startOfSong(song));
    CHECK(isHeard());

    rig.openSecond(withDelay(songWithNotes(60)));
    CHECK(rig.engine.watchedSends().place() == 3);
    CHECK_FALSE(isHeard()); // Only the other one plays.
    rig.engine.keyDown(0, Note{});
    CHECK(isHeard());

    rig.engine.changeSongs();
    CHECK(rig.engine.watchedSends().place() == 3);
    CHECK(rig.engine.watchedSends().takeNew().empty()); // Nothing from before.
    CHECK(isHeard());
    rig.engine.watchedSends().watch(std::nullopt);
    rig.engine.changeSongs();
    CHECK_FALSE(rig.engine.watchedSends().place().has_value());
}

TEST_CASE("what the effects do on screen is always that of the song in view")
{
    constexpr int firstOfGroup = firstPlaceOf(rackOfGroup(0));
    const auto withAll = [](Song song, std::size_t place) {
        song.effects[place] = Compressor{.threshold = CompressorThreshold{-36}};
        song.effects[place + 1] = Reverb{};
        song.effects[place + 2] = Gate{.threshold = GateThreshold{-60}};
        for (TrackSettings& track : song.tracks)
            track.sends[place] = track.sends[place + 1] = track.sends[place + 2] = Volume{100};
        song.masterEffects[place / 2] = TubeDrive{};
        song.masterEffects[place / 2 + 1] = Delay{};
        song.masterEffects[0] = Pumper{};
        effectAt(song, firstOfGroup + static_cast<int>(place) % 4) = TrackFilter{};
        return song;
    };
    const Song song = withAll(songWithNotes(40), 2);
    Rig rig(song);
    rig.engine.watchCompressors(true);
    rig.engine.watchReverbs(true);
    rig.engine.watchGates(true);
    rig.engine.watchLoudnessIn(true);
    rig.engine.watchIntoDelays(true);
    rig.engine.watchRounds(true);
    rig.engine.watchCutoffs(true);
    const auto hasFilter = [&](std::size_t place) { return rig.engine.cutoffsNow()[firstOfGroup + place] > 0; };
    const auto placeInRound = [&] { return rig.engine.roundIn(effectPlaceCount).share; };
    const auto isNothing = [&] {
        const bool isSquashed = rig.engine.takeSquash() != SquashOfPlaces{};
        const bool isOpen = rig.engine.takeGateOpenings() != OpeningOfPlaces{};
        const bool isAnythingGoingIn = rig.engine.takeLoudnessIn() != LoudnessIntoPlaces{};
        const bool isAnythingEchoed = rig.engine.takeIntoDelays() != LoudnessIntoDelays{};
        return rig.engine.takeReverbLoudness() == LoudnessOfPlaces{} && !isSquashed && !isOpen && !isAnythingGoingIn &&
               !isAnythingEchoed;
    };
    rig.engine.play(startOfSong(song));
    rig.sound.hear(rig.engine, blocksInStep);
    CHECK(rig.engine.takeSquash()[2] > 0);
    CHECK(rig.engine.takeReverbLoudness()[3] > 0);
    CHECK(rig.engine.takeGateOpenings()[4] == 1);
    CHECK(rig.engine.takeLoudnessIn()[effectPlaceCount + 1] > 0);
    CHECK(rig.engine.takeIntoDelays().left[effectPlaceCount + 2] > 0);
    const auto placeBefore = placeInRound();
    CHECK(placeBefore.has_value());
    CHECK(hasFilter(2));

    rig.openSecond(withAll(songWithNotes(60), 5));
    CHECK(isNothing());
    CHECK(rig.engine.cutoffsNow() == CutoffOfPlaces{});
    CHECK_FALSE(placeInRound().has_value());
    rig.sound.hear(rig.engine, blocksInStep);
    CHECK(isNothing()); // Only the other one plays.
    rig.engine.keyDown(0, Note{});
    rig.sound.hear(rig.engine, blocksInStep);
    const SquashOfPlaces ofSecond = rig.engine.takeSquash();
    CHECK(ofSecond[2] == 0);
    CHECK(ofSecond[5] > 0);
    const LoudnessOfPlaces reverbsOfSecond = rig.engine.takeReverbLoudness();
    CHECK(reverbsOfSecond[3] == 0);
    CHECK(reverbsOfSecond[6] > 0);
    const OpeningOfPlaces gatesOfSecond = rig.engine.takeGateOpenings();
    CHECK(gatesOfSecond[4] == 0);
    CHECK(gatesOfSecond[7] == 1);
    const LoudnessIntoPlaces drivesOfSecond = rig.engine.takeLoudnessIn();
    CHECK(drivesOfSecond[effectPlaceCount + 1] == 0);
    CHECK(drivesOfSecond[effectPlaceCount + 2] > 0);
    const LoudnessIntoDelays delaysOfSecond = rig.engine.takeIntoDelays();
    CHECK(delaysOfSecond.left[effectPlaceCount + 2] == 0);
    CHECK(delaysOfSecond.left[effectPlaceCount + 3] > 0);
    CHECK(hasFilter(1));
    CHECK_FALSE(hasFilter(2));

    rig.engine.changeSongs();
    CHECK(isNothing()); // Nothing from before.
    CHECK(rig.engine.cutoffsNow() == CutoffOfPlaces{});
    rig.sound.hear(rig.engine, 4 * blocksInStep);
    const SquashOfPlaces ofFirst = rig.engine.takeSquash();
    CHECK(ofFirst[2] > 0);
    CHECK(ofFirst[5] == 0);
    const LoudnessOfPlaces reverbsOfFirst = rig.engine.takeReverbLoudness();
    CHECK(reverbsOfFirst[3] > 0);
    CHECK(reverbsOfFirst[6] == 0);
    const OpeningOfPlaces gatesOfFirst = rig.engine.takeGateOpenings();
    CHECK(gatesOfFirst[4] == 1);
    CHECK(gatesOfFirst[7] == 0);
    CHECK(placeInRound().has_value());
    CHECK(placeInRound() != placeBefore); // It has gone on with the song.
    const LoudnessIntoPlaces drivesOfFirst = rig.engine.takeLoudnessIn();
    CHECK(drivesOfFirst[effectPlaceCount + 1] > 0);
    CHECK(drivesOfFirst[effectPlaceCount + 2] == 0);
    const LoudnessIntoDelays delaysOfFirst = rig.engine.takeIntoDelays();
    CHECK(delaysOfFirst.left[effectPlaceCount + 2] > 0);
    CHECK(delaysOfFirst.left[effectPlaceCount + 3] == 0);
    CHECK(hasFilter(2));
    CHECK_FALSE(hasFilter(1));
}

TEST_CASE("a solo counts for the sound that it names, whichever song is in view")
{
    const Song song = songWithNotes(40);
    Rig rig(song);
    rig.engine.play(startOfSong(song));
    rig.openSecond(songWithNotes(60));
    rig.engine.setSolo(OscillatorSolo{song.instruments[0].sound.tag(), 1});
    rig.sound.hear(rig.engine, 20);
    rig.sound = {};
    rig.sound.hear(rig.engine, 40);
    CHECK(rig.sound.loudest() == 0); // It is on the second oscillator, which is off in this sound.
    rig.engine.keyDown(0, Note{});
    rig.sound.hear(rig.engine, 20);
    CHECK(rig.sound.loudest() > 0.001f);
}

TEST_CASE("after any silence a song sounds just as if it had been worked out all the time")
{
    Song song = songWithNotes(40);
    SUBCASE("with echoes") {}
    SUBCASE("with a compressor that lets go long after the last sound")
    {
        song.effects[0] = Compressor{.threshold = CompressorThreshold{-36}, .release = CompressorRelease{2000}};
    }
    SUBCASE("with a pumper that lets go long after the last sound") { song.effects[0] = Pumper{}; }
    SUBCASE("with such a pumper on Master") { song.masterEffects[2] = Pumper{}; }
    constexpr Gate slow{.threshold = GateThreshold{-60}, .hold = GateHold{1000}, .release = GateRelease{2000}};
    SUBCASE("with a gate that shuts long after the last sound") { song.effects[0] = slow; }
    SUBCASE("with such a gate on Master") { song.masterEffects[2] = slow; }
    SUBCASE("with a tremolo") { song.effects[0] = Tremolo{.steps = TremoloSteps{5}}; }
    SUBCASE("with a tremolo on Master") { song.masterEffects[2] = Tremolo{.sync = false}; }
    SUBCASE("with a crusher") { song.effects[0] = Crusher{}; }
    SUBCASE("with a crusher on Master") { song.masterEffects[2] = Crusher{}; }
    SUBCASE("with a distortion") { song.effects[0] = Distortion{}; }
    SUBCASE("with a distortion on Master") { song.masterEffects[2] = Distortion{}; }
    SUBCASE("with a ring mod") { song.effects[0] = RingMod{.direction = RingMod::Direction::up}; }
    SUBCASE("with a ring mod on Master") { song.masterEffects[2] = RingMod{.followNotes = true}; }
    SUBCASE("with a chorus") { song.effects[0] = Chorus{}; }
    SUBCASE("with a chorus on Master") { song.masterEffects[2] = Chorus{}; }
    SUBCASE("with a flanger") { song.effects[0] = Flanger{}; }
    SUBCASE("with a flanger on Master") { song.masterEffects[2] = Flanger{.throughZero = true}; }
    SUBCASE("with a reverb") { song.effects[0] = Reverb{.length = ReverbLength{600}}; }
    SUBCASE("with a filter in the rack that rings for long")
    {
        song.effects[0] = TrackFilter{.cutoff = Cutoff{40}, .resonance = Resonance{100}};
    }
    SUBCASE("with a tube drive") { song.effects[0] = TubeDrive{.drive = TubeDriveAmount{80}}; }
    SUBCASE("with an amp") { song.effects[0] = Amp{.gain = AmpGain{80}}; }
    SUBCASE("with a fuzz") { song.effects[0] = Fuzz{.drive = FuzzDrive{80}, .fuzz = FuzzAmount{80}}; }
    SUBCASE("with an LFO")
    {
        song.instruments[0].controls["lfo_target"] = std::string("cutoff");
        song.instruments[0].controls["lfo_amount"] = 60.0;
    }
    SUBCASE("with an arpeggio")
    {
        song.instruments[0].controls["arpeggio"] = std::string("on");
        song.instruments[0].controls["arpeggio_2"] = 4.0;
    }
    Rig rig(song);
    SongPlayer player(sampleRate);
    player.makeRoomFor(song);
    Sound expected;
    auto playable = std::make_unique<PlayableSong>(shared(song));
    const auto hear = [&](int blocks) {
        rig.sound.hear(rig.engine, blocks);
        for (int block = 0; block < blocks; ++block) {
            const std::size_t before = expected.left.size();
            expected.left.resize(before + blockFrames);
            expected.right.resize(expected.left.size());
            const StereoBlock all{expected.left, expected.right};
            player.render(*playable, all.part(static_cast<int>(before), blockFrames));
        }
    };
    const auto edit = [&](Volume volume, Volume send) {
        song.tracks[2].volume = volume;
        song.tracks[2].sends[0] = send;
        rig.engine.setSong(shared(song));
        playable = std::make_unique<PlayableSong>(shared(song));
    };
    const auto touch = [&](int blocksHeld) {
        rig.engine.keyDown(2, Note{});
        player.add(SoundNote{2, Note{}, std::nullopt, {}, {}});
        hear(blocksHeld);
        rig.engine.keyUp(2);
        player.add(LetGoOfNote{2, {}, {}});
    };
    hear(100);
    touch(5);
    hear(400); // Until the last echo is over, and longer.
    edit(Volume{90}, Volume{70});
    hear(1); // The faders are still on their way.
    touch(1);
    hear(400);
    edit(Volume{30}, Volume{100});
    hear(100);
    touch(20);
    hear(3);
    rig.engine.play({0, 3});
    player.play({0, 3});
    hear(30);
    rig.engine.stop();
    player.stop();
    hear(600);
    touch(5);
    REQUIRE(expected.loudest() > 0.001f);
    CHECK(rig.sound == expected);
}

TEST_CASE("both songs go on after a change of sample rate")
{
    const Song song = songWithNotes(40);
    Rig rig(song);
    rig.engine.play({0, 4});
    rig.openSecond(songWithNotes(60));
    rig.sound.hear(rig.engine, blocksInStep);
    rig.engine.prepare(44100, blockFrames);
    rig.sound = {};
    rig.sound.hear(rig.engine, blocksInStep);
    CHECK(rig.sound.loudest() > 0.001f);
    CHECK(rig.engine.playheadInBackground().state == PlayState::playing);
    CHECK(rig.engine.playheadInBackground().position == PlayPosition{0, 6});
    rig.engine.changeSongs();
    rig.engine.stop();
    rig.engine.changeSongs();
    rig.engine.play({0, 9});
    rig.sound.hear(rig.engine);
    CHECK(rig.engine.playhead().position == PlayPosition{0, 9});
}

TEST_CASE("a song that slept during a change of sample rate sounds and counts as one that began with the new rate")
{
    constexpr double newRate = 44100;
    const Song other = songWithNotes(60);
    Rig alone(other, newRate), rig(songWithNotes(40));
    rig.openSecond(other);
    rig.sound.hear(rig.engine, 50);
    rig.engine.prepare(newRate, blockFrames);
    for (Rig* each : {&alone, &rig}) {
        each->sound.hear(each->engine, 50);
        each->sound = {};
        each->engine.keyDown(3, Note{});
        each->sound.hear(each->engine, 20);
        each->engine.play({0, 2});
        const double begins = each->engine.soundClock().secondsMade;
        each->sound.hear(each->engine, blocksInStep);
        for (const double secondsLater : {0.0, 0.125}) {
            const auto step = each->engine.nextStepCrossing();
            REQUIRE(step.has_value());
            CHECK(step->start == doctest::Approx(begins + secondsLater).epsilon(0.0001));
        }
    }
    CHECK(alone.sound.loudest() > 0.001f);
    CHECK(rig.sound == alone.sound);
}

TEST_CASE("a second song can be opened before there is a sound device")
{
    LiveEngine engine;
    engine.setSong(shared(songWithNotes(40)));
    engine.changeSongs();
    engine.setSong(shared(songWithNotes(60)));
    engine.play({0, 1});
    engine.prepare(sampleRate, blockFrames);
    Sound sound;
    sound.hear(engine, 10);
    CHECK(sound.loudest() > 0.001f);
    CHECK(engine.playhead().position == PlayPosition{0, 1});
    CHECK(engine.playheadInBackground().state == PlayState::stopped);
}

TEST_CASE("both songs count the time of the sound alike")
{
    Rig rig(songWithNotes(40));
    rig.sound.hear(rig.engine, 50);
    rig.openSecond(songWithNotes(60));
    rig.engine.play({0, 0});
    const double begins = rig.engine.soundClock().secondsMade;
    rig.sound.hear(rig.engine);
    const auto step = rig.engine.nextStepCrossing();
    REQUIRE(step.has_value());
    CHECK(step->start == doctest::Approx(begins));
    CHECK(rig.engine.soundClock().secondsMade == doctest::Approx(begins + blockFrames / sampleRate));
}

TEST_CASE("the screen gets the steps of both songs, whichever is in view")
{
    Rig rig(songWithNotes(40));
    std::vector<int> steps;
    const auto look = [&] {
        while (const auto step = rig.engine.nextStepCrossingInBackground())
            steps.push_back(step->position.step);
    };
    look(); // There is no other song yet.
    rig.engine.play({0, 0});
    rig.sound.hear(rig.engine, blocksInStep);
    rig.openSecond(songWithNotes(60));
    look();
    CHECK(steps == std::vector{0, 1});
    rig.sound.hear(rig.engine, blocksInStep);
    CHECK_FALSE(rig.engine.nextStepCrossing());
    look();
    CHECK(steps == std::vector{0, 1, 2});

    rig.engine.changeSongs();
    rig.sound.hear(rig.engine, blocksInStep);
    look();
    CHECK(steps.size() == 3);
    const auto next = rig.engine.nextStepCrossing();
    REQUIRE(next.has_value());
    CHECK(next->position.step == 3);
}

TEST_CASE("the sound thread never allocates with two songs")
{
    const Song song = songWithNotes(40);
    Rig rig(song);
    rig.engine.play(startOfSong(song));
    std::vector<float> left(5000), right(5000);
    std::size_t allocations = 0;
    for (int block = 0; block < 200; ++block) {
        if (block % 7 == 0)
            rig.engine.changeSongs();
        if (block % 3 == 0)
            rig.engine.setSong(shared(songWithNotes(40 + block % 20)));
        if (block % 11 == 0)
            rig.engine.play({0, block % stepCount});
        rig.engine.keyDown(block % trackCount, Note{});
        const std::size_t before = allocationsOnThisThread() + releasesOnThisThread();
        rig.engine.process(left.data(), right.data(), 1 + block * 131 % 5000);
        allocations += allocationsOnThisThread() + releasesOnThisThread() - before;
    }
    CHECK(allocations == 0);
}

TEST_CASE("a second song can be opened and used while another thread plays")
{
    for (int round = 0; round < 5; ++round) {
        Rig rig(songWithNotes(40, Volume{100}));
        rig.engine.play({0, 0});
        std::atomic<bool> isEnding{false};
        std::atomic<int> blocks{0};
        bool isSane = true;
        std::thread soundThread([&] {
            Sound sound;
            while (!isEnding) {
                sound = {};
                sound.hear(rig.engine, 1, 1 + blocks * 131 % 2048);
                isSane = isSane && sound.loudest() <= Limiter::ceiling;
                ++blocks;
            }
        });
        for (int action = 0; action < 60; ++action) {
            const int before = blocks;
            if (action % 3 == 0)
                rig.engine.changeSongs();
            rig.engine.setSong(shared(songWithNotes(40 + action % 20, Volume{100})));
            rig.engine.keyDown(action % trackCount, Note{});
            if (action % 5 == 0)
                rig.engine.play({0, action % stepCount});
            rig.engine.setHalfSpeed(action % 2 == 0);
            rig.engine.takeLevels();
            while (rig.engine.nextStepCrossing() || rig.engine.nextStepCrossingInBackground()) {
            }
            static_cast<void>(rig.engine.playheadInBackground());
            while (blocks == before)
                std::this_thread::yield();
        }
        isEnding = true;
        soundThread.join();
        CHECK(isSane);
        const bool isHeardHere = rig.engine.playhead().state == PlayState::playing;
        CHECK_FALSE((isHeardHere && rig.engine.playheadInBackground().state == PlayState::playing));
    }
}
