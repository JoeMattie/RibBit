// The playing order changes while the song plays: columns come, go, move and get other patterns, with undo,
// jumps and loops. Every note must still start on its exact sample, from the patterns the spec names.

#include "synth/engine/LiveEngine.h"
#include "tests/support/Songs.h"
#include "tests/timing/ArrangementPlayer.h"
#include "tests/timing/RandomArranger.h"
#include "tests/timing/SequencerRun.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#if defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define IS_THREAD_CHECK true
#endif
#endif
#ifndef IS_THREAD_CHECK
#define IS_THREAD_CHECK false
#endif

using namespace iconsequence;
using reference::ArrangementPlayer;

namespace {

constexpr int firstSampleRate = 44100;

struct Devices {
    int firstSampleRate;
    RandomArranger::SampleRates sampleRates;
    int mostFrames; ///< In one block.
};

/// The thread check is about a hundred times slower and has a time limit. So only there, the engine plays as much
/// music with far fewer samples.
constexpr Devices engineDevices = IS_THREAD_CHECK ? Devices{8000, {8000, 11025, 12000, 24000}, 600}
                                                  : Devices{44100, {8000, 44100, 48000, 96000}, 3000};

bool isPlaying(const ArrangementPlayer& player)
{
    return player.state() == ArrangementPlayer::State::playing;
}

void tell(ArrangementPlayer& player, const Act& act, const Song& seen, bool& repeats)
{
    switch (act.kind) {
    case Act::Kind::play: return player.play(seen, act.place, act.step);
    case Act::Kind::stop: return player.stop();
    case Act::Kind::jumpToStep: return player.jumpToStep(seen, act.place, act.step);
    case Act::Kind::tapBox: return player.jumpToBox(seen, act.place);
    case Act::Kind::loopOff: return player.loopNothing();
    case Act::Kind::loopPlace: return player.loopPlace();
    case Act::Kind::loopGroup: return player.loopGroup(seen, act.place, act.lastPlace);
    case Act::Kind::changeDevice: return player.carryOnAt(act.sampleRate);
    case Act::Kind::switchRepeat:
        repeats = !repeats;
        player.setRepeats(repeats);
        player.loopNothing();
    }
}

PlayOptions optionsAfter(const Act& act, bool repeats)
{
    if (act.kind == Act::Kind::loopGroup)
        return {.loopPattern = true, .repeatSong = repeats, .group = PlaceRange{act.place, act.lastPlace}};
    return {.loopPattern = act.kind == Act::Kind::loopPlace, .repeatSong = repeats};
}

std::string nameOf(const PlayPosition& position)
{
    return "place " + std::to_string(position.place.value_or(-1)) + ", step " + std::to_string(position.step);
}

std::string nameOf(const reference::Expected& event)
{
    const std::string where = " on track " + std::to_string(event.track) + " at " + std::to_string(event.frame);
    const auto* note = std::get_if<Note>(&event.slot);
    if (!note)
        return "a stop" + where;
    return "step " + std::to_string(note->pitch.value() - 40) + " of tag " + std::to_string(note->velocity.value())
        + where;
}

std::string differenceInPlayhead(
    PlayState state, const PlayPosition& shown, const ArrangementPlayer& player, const Song& song)
{
    if (static_cast<int>(state) != static_cast<int>(player.state()))
        return "the state is " + std::to_string(static_cast<int>(state)) + ", not "
            + std::to_string(static_cast<int>(player.state()));
    const PlayPosition wanted{player.place(song), player.step()};
    return shown == wanted ? "" : "the playhead shows " + nameOf(shown) + ", not " + nameOf(wanted);
}

/// Drives the sequencer. Nothing is edited between a command and the next block.
class SequencerSession {
public:
    explicit SequencerSession(unsigned seed) : person(seed), run(firstSampleRate), player(firstSampleRate) {}

    /// The first difference from the spec, or nothing.
    std::string playBlock()
    {
        for (int edits = person.oneIn(6) ? person.between(1, 3) : 0; edits > 0; --edits)
            person.edit();
        if (person.oneIn(8))
            carryOut(person.act());
        else if (!isPlaying(player) && person.oneIn(3))
            carryOut(person.actOf(Act::Kind::play));
        const int frames = person.oneIn(4) ? person.between(1, 200) : person.between(200, 3000);
        run.block(person.song(), frames);
        player.render(person.song(), frames, expected);
        return findDifference();
    }

    std::string story() const { return person.story(); }

private:
    void carryOut(const Act& act)
    {
        const Song& song = person.song();
        tell(player, act, song, repeats);
        player.render(song, 0, expected);
        switch (act.kind) {
        case Act::Kind::play: return run.sequencer.play(placeInSong(song, act.place, act.step));
        case Act::Kind::stop: return run.sequencer.stop();
        case Act::Kind::jumpToStep: return run.sequencer.jumpTo(placeInSong(song, act.place, act.step));
        case Act::Kind::tapBox: return run.sequencer.jumpToPlace(act.place);
        case Act::Kind::changeDevice: return changeDevice(act.sampleRate);
        default: return run.sequencer.setOptions(optionsAfter(act, repeats));
        }
    }

    void changeDevice(int sampleRate)
    {
        const Sequencer old = std::exchange(run.sequencer, Sequencer(sampleRate));
        run.sequencer.carryOnFrom(old);
    }

    std::string findDifference()
    {
        const auto [real, wanted] = std::ranges::mismatch(run.events, expected);
        if (real != run.events.end() || wanted != expected.end())
            return "the player gives " + (real == run.events.end() ? "nothing more" : nameOf(*real)) + ", but the spec "
                + (wanted == expected.end() ? "nothing more" : nameOf(*wanted));
        run.events.clear();
        expected.clear();
        if (run.sequencer.takeRefusedJump() != player.takeRefusal())
            return "only one of them refused a command";
        return differenceInPlayhead(run.sequencer.state(), run.sequencer.position(), player, person.song());
    }

    RandomArranger person;
    SequencerRun run;
    ArrangementPlayer player;
    bool repeats = true;
    std::vector<reference::Expected> expected;
};

/// Drives the engine as the app does. Several edits and commands may come before the sound thread looks,
/// and they must take effect in the order they were sent, each at the place that was on the screen.
class EngineSession {
public:
    explicit EngineSession(unsigned seed)
        : person(seed, engineDevices.sampleRates), player(engineDevices.firstSampleRate)
    {
        engine.prepare(engineDevices.firstSampleRate, 512);
        sendSong();
    }

    std::string playBlock()
    {
        for (int things = person.oneIn(3) ? person.between(1, 5) : 0; things > 0; --things) {
            if (person.oneIn(2))
                carryOut(person.act());
            else
                editAndSend();
        }
        if (!isPlaying(player) && waiting.empty() && person.oneIn(3))
            carryOut(person.actOf(Act::Kind::play));
        constexpr int fewFrames = engineDevices.mostFrames / 15;
        const int frames
            = person.oneIn(4) ? person.between(1, fewFrames) : person.between(fewFrames, engineDevices.mostFrames);
        engine.process(left.data(), right.data(), frames);
        editsAreOver = false;
        renderExpected(frames);
        if (engine.takeRefusedJump() != player.takeRefusal())
            return "only one of them refused a command";
        return differenceInPlayhead(engine.playhead().state, engine.playhead().position, player, person.song());
    }

    std::string story() const { return person.story(); }

private:
    /// The sound thread has not seen it yet.
    struct WaitingAct {
        Act act;
        std::shared_ptr<const Song> seen;
        std::vector<std::shared_ptr<const Song>> editsSince = {};
    };

    void editAndSend()
    {
        if (editsAreOver)
            return;
        // A whole group that is deleted comes back with undo in the same block. The engine and the model then
        // follow it from different songs, so nothing else is edited in that block.
        editsAreOver = groupHasGone;
        std::exchange(groupHasGone, false) ? person.undo() : person.edit();
        sendSong();
        player.followGroup(*seen);
        const bool hadGroup = onScreen.hasGroup();
        onScreen.followGroup(*seen);
        groupHasGone = hadGroup && !onScreen.hasGroup();
        for (WaitingAct& each : waiting)
            each.editsSince.push_back(seen);
    }

    void sendSong()
    {
        Song song = person.song();
        for (Pattern& pattern : song.patterns) // Only the playhead is compared, and silence takes far less time.
            for (auto& track : pattern.slots)
                for (Slot& slot : track)
                    if (std::holds_alternative<Note>(slot))
                        slot = Empty{};
        seen = std::make_shared<const Song>(std::move(song));
        engine.setSong(seen);
    }

    void carryOut(const Act& act)
    {
        waiting.push_back({act, seen});
        bool ignored = true;
        tell(onScreen, act, *seen, ignored);
        const bool repeatsThen = repeatsOnScreen != (act.kind == Act::Kind::switchRepeat);
        repeatsOnScreen = repeatsThen;
        switch (act.kind) {
        case Act::Kind::play: CHECK(engine.play(placeInSong(*seen, act.place, act.step))); break;
        case Act::Kind::stop: CHECK(engine.stop()); break;
        case Act::Kind::jumpToStep: CHECK(engine.jumpTo(placeInSong(*seen, act.place, act.step))); break;
        case Act::Kind::tapBox: CHECK(engine.jumpToPlace(act.place)); break;
        case Act::Kind::changeDevice: engine.prepare(act.sampleRate, 512); break;
        default: CHECK(engine.setOptions(optionsAfter(act, repeatsThen)));
        }
    }

    void renderExpected(int frames)
    {
        std::vector<reference::Expected> events; // They cannot be seen from outside the engine.
        player.render(*seen, 0, events);
        for (const WaitingAct& each : std::exchange(waiting, {})) {
            tell(player, each.act, *each.seen, repeats);
            if (each.act.kind == Act::Kind::loopGroup)
                for (const auto& edited : each.editsSince)
                    player.followGroup(*edited);
            player.render(*seen, 0, events);
        }
        player.render(*seen, frames, events);
    }

    RandomArranger person;
    LiveEngine engine;
    ArrangementPlayer player;
    std::shared_ptr<const Song> seen;
    std::vector<WaitingAct> waiting;
    bool repeats = true;
    bool repeatsOnScreen = true;
    /// Knows the group that was chosen last, although the sound thread may not have seen it yet.
    ArrangementPlayer onScreen{engineDevices.firstSampleRate};
    bool groupHasGone = false;
    bool editsAreOver = false; ///< Until the next block.
    std::vector<float> left = std::vector<float>(engineDevices.mostFrames);
    std::vector<float> right = std::vector<float>(engineDevices.mostFrames);
};

template <typename Session>
void playsAsTheSpecSays(int sessions, int blocks)
{
    int failures = 0;
    for (int seed = 1; seed <= sessions && failures < 5; ++seed) {
        Session session(static_cast<unsigned>(seed));
        std::string difference;
        for (int block = 0; block < blocks && difference.empty(); ++block)
            difference = session.playBlock();
        if (difference.empty())
            continue;
        ++failures;
        FAIL_CHECK("seed " << seed << ": " << difference << "\n" << session.story());
    }
}

/// Four places of one step, one after the other.
Song fourShortPlaces()
{
    Song song = songWithFourPatterns();
    while (song.order.size() < 4)
        addTo(song);
    for (int place = 0; place < 4; ++place)
        slotIn(song, place, {0, 1}) = PatternBreak{};
    return song;
}

/// Loops places 2 to 4 of this song.
class LoopingEngine {
public:
    explicit LoopingEngine(const Song& song)
    {
        engine.prepare(48000, 512);
        send(song);
        engine.setOptions({.loopPattern = true, .group = PlaceRange{1, 3}});
    }

    void send(const Song& song) { engine.setSong(std::make_shared<const Song>(song)); }
    void play(const PlayPosition& from) { engine.play(from); }

    void lookAtTheSong()
    {
        float sound = 0;
        engine.process(&sound, &sound, 1);
    }

    std::vector<PlayPosition> nextFourSteps()
    {
        std::vector<float> sound(6000); // One step.
        std::vector<PlayPosition> played;
        for (int step = 0; step < 4; ++step) {
            engine.process(sound.data(), sound.data(), 6000);
            played.push_back(engine.playhead().position);
        }
        return played;
    }

private:
    LiveEngine engine;
};

std::vector<PlayPosition> placesInSong(const Song& song, const std::vector<int>& places)
{
    std::vector<PlayPosition> positions;
    for (const int place : places)
        positions.push_back(placeInSong(song, place));
    return positions;
}

} // namespace

TEST_CASE("a looped group keeps the places that are left when the first or the last one is deleted")
{
    for (const int deleted : {1, 3})
        for (const bool groupWasSeen : {true, false})
            for (const bool playComesFirst : {true, false}) {
                CAPTURE(deleted);
                CAPTURE(groupWasSeen);
                CAPTURE(playComesFirst);
                Song song = fourShortPlaces();
                LoopingEngine engine(song);
                if (groupWasSeen)
                    engine.lookAtTheSong();
                if (playComesFirst)
                    engine.play(placeInSong(song, 0)); // Outside the group, so it starts at the group's first place.
                song.order.erase(song.order.begin() + deleted);
                song.order[2].at(0) = PatternId{1}; // An old copy of the song would play another one there.
                engine.send(song);
                if (!playComesFirst)
                    engine.play(placeInSong(song, 1));
                CHECK(engine.nextFourSteps() == placesInSong(song, {1, 2, 1, 2}));
            }
}

TEST_CASE("a looped group goes on when it is deleted and brought back before the sound thread looks")
{
    for (const bool groupWasSeen : {true, false}) {
        CAPTURE(groupWasSeen);
        const Song song = fourShortPlaces();
        LoopingEngine engine(song);
        if (groupWasSeen)
            engine.lookAtTheSong();
        Song withoutGroup = song;
        withoutGroup.order.erase(withoutGroup.order.begin() + 1, withoutGroup.order.end());
        engine.send(withoutGroup);
        engine.send(song);
        engine.play(placeInSong(song, 1));
        CHECK(engine.nextFourSteps() == placesInSong(song, {1, 2, 3, 1}));
    }
}

TEST_CASE("a waiting jump goes to its place, whatever plays there by then")
{
    constexpr PatternId tapped{5};
    Song song = songWithFourPatterns();
    addTo(song).at({0, 9}) = Note{};
    REQUIRE(song.order[1].at(0) == tapped);
    addTo(song);
    SequencerRun run(48000);
    run.sequencer.play(placeInSong(song, 0));
    run.sequencer.jumpTo(placeInSong(song, 1, 9));
    run.block(song, 480);

    std::optional<int> jumpedTo = 1;
    SUBCASE("the same") {}
    SUBCASE("another pattern") { song.order[1].at(0) = PatternId{6}; }
    SUBCASE("another pattern with the same number") { song.findPattern(tapped)->identity = Identity(); }
    SUBCASE("its pattern in another row") { std::swap(song.order[1].at(0), song.order[1].at(3)); }
    SUBCASE("a break before the step")
    {
        song.order[1].at(2) = PatternId{6};
        song.findPattern(PatternId{6})->at({1, 9}) = PatternBreak{};
        jumpedTo.reset();
    }
    SUBCASE("the place is gone, although its pattern plays elsewhere")
    {
        song.order.erase(song.order.begin() + 1);
        song.order[1].at(0) = tapped;
        jumpedTo.reset();
    }
    REQUIRE_FALSE(findProblem(song).has_value());
    run.block(song, 6000);
    CHECK(run.sequencer.takeRefusedJump() == !jumpedTo);
    CHECK(run.sequencer.position() == placeInSong(song, jumpedTo.value_or(0), jumpedTo ? 9 : 1));
}

TEST_CASE("random edits of the playing order, undo, jumps and loops always play what the spec names")
{
    playsAsTheSpecSays<SequencerSession>(120, 500);
}

TEST_CASE("edits and commands that wait for the same block take effect in the order they were sent")
{
    playsAsTheSpecSays<EngineSession>(40, 200);
}
