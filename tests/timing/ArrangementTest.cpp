// The playing order changes while the song plays: places come, go, move and get other patterns, with undo,
// jumps and loops. Every note must still start on its exact sample, from the pattern the spec names.

#include "synth/engine/LiveEngine.h"
#include "tests/timing/ArrangementPlayer.h"
#include "tests/timing/RandomArranger.h"
#include "tests/timing/SequencerRun.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using reference::ArrangementPlayer;

namespace {

constexpr int firstSampleRate = 44100;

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
    return "place " + std::to_string(position.orderIndex.value_or(-1)) + ", pattern "
        + std::to_string(static_cast<unsigned>(position.pattern)) + ", step " + std::to_string(position.step);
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
    const PlayPosition wanted{player.pattern(song), player.place(song), player.step()};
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
    explicit EngineSession(unsigned seed) : person(seed), player(firstSampleRate)
    {
        engine.prepare(firstSampleRate, 512);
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
        const int frames = person.oneIn(4) ? person.between(1, 200) : person.between(200, 3000);
        engine.process(left.data(), right.data(), frames);
        groupWaits = false;
        renderExpected(frames);
        if (engine.takeRefusedJump() != player.takeRefusal())
            return "only one of them refused a command";
        return differenceInPlayhead(engine.playhead().state, engine.playhead().position, player, person.song());
    }

    std::string story() const { return person.story(); }

private:
    void editAndSend()
    {
        if (groupWaits) // See T8 below.
            return;
        person.edit();
        sendSong();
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
        waiting.push_back([act, seenThen = seen, this] { tell(player, act, *seenThen, repeats); });
        groupWaits = groupWaits || act.kind == Act::Kind::loopGroup;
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
        for (const auto& carryOutNow : std::exchange(waiting, {})) {
            carryOutNow();
            player.render(*seen, 0, events);
        }
        player.render(*seen, frames, events);
    }

    RandomArranger person;
    LiveEngine engine;
    ArrangementPlayer player;
    std::shared_ptr<const Song> seen;
    std::vector<std::function<void()>> waiting;
    bool repeats = true;
    bool repeatsOnScreen = true;
    bool groupWaits = false;
    std::vector<float> left = std::vector<float>(3000);
    std::vector<float> right = std::vector<float>(3000);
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

/// One pattern of one step, at four places.
Song fourPlacesOfOneStep()
{
    Song song = makeNewSong();
    song.patterns[0].at({0, 1}) = PatternBreak{};
    song.order = {PatternId{1}, PatternId{1}, PatternId{1}, PatternId{1}};
    return song;
}

std::vector<int> nextFourPlaces(LiveEngine& engine)
{
    std::vector<float> sound(6000); // One step.
    std::vector<int> played;
    for (int step = 0; step < 4; ++step) {
        engine.process(sound.data(), sound.data(), 6000);
        played.push_back(engine.playhead().position.orderIndex.value_or(-1));
    }
    return played;
}

/// Loops places 2 to 4, deletes place 2 and plays.
std::vector<int> placesWithoutTheFirst(bool soundThreadSawTheGroup)
{
    Song song = fourPlacesOfOneStep();
    LiveEngine engine;
    engine.prepare(48000, 512);
    engine.setSong(std::make_shared<const Song>(song));
    engine.setOptions({.loopPattern = true, .group = PlaceRange{1, 3}});
    if (soundThreadSawTheGroup) {
        float sound = 0;
        engine.process(&sound, &sound, 1);
    }
    song.order.erase(song.order.begin() + 1);
    engine.setSong(std::make_shared<const Song>(song));
    engine.play(placeInSong(song, 1));
    return nextFourPlaces(engine);
}

} // namespace

TEST_CASE("a looped group keeps the places that are left when its first one is deleted")
{
    CHECK(placesWithoutTheFirst(true) == std::vector{1, 2, 1, 2});
}

// Open bugs. Each test fails until its bug is fixed. Then doctest reports an error, and the mark has to go.

// The group is found by its two ends when the edit comes before the sound thread has seen it.
TEST_CASE("T8: the same when the sound thread has not seen the group yet" * doctest::should_fail())
{
    CHECK(placesWithoutTheFirst(false) == std::vector{1, 2, 1, 2});
}

TEST_CASE("T9: the same when Play was pressed just before the first one is deleted" * doctest::should_fail())
{
    Song song = fourPlacesOfOneStep();
    LiveEngine engine;
    engine.prepare(48000, 512);
    engine.setSong(std::make_shared<const Song>(song));
    engine.setOptions({.loopPattern = true, .group = PlaceRange{1, 3}});
    engine.play(placeInSong(song, 0)); // Outside the group, so it starts at the first place of the group.
    song.order.erase(song.order.begin() + 1);
    engine.setSong(std::make_shared<const Song>(song));
    CHECK(nextFourPlaces(engine) == std::vector{1, 2, 1, 2});
}

TEST_CASE("a waiting jump is refused when its pattern is gone, also when another one has got its number")
{
    constexpr PatternId tapped{2};
    Song song = makeNewSong();
    addTo(song).at({0, 9}) = Note{};
    REQUIRE(song.order[1] == tapped);
    SequencerRun run(48000);
    run.sequencer.play(placeInSong(song, 0));
    run.sequencer.jumpTo(placeInSong(song, 1, 9));
    run.block(song, 480);

    song.order[1].pattern = PatternId{1}; // The place stays.
    bool isRefused = true;
    SUBCASE("gone") { std::erase_if(song.patterns, [&](const Pattern& pattern) { return pattern.id == tapped; }); }
    SUBCASE("replaced") { song.findPattern(tapped)->identity = Identity(); }
    SUBCASE("only its place plays another one now") { isRefused = false; }
    REQUIRE_FALSE(findProblem(song).has_value());
    run.block(song, 6000);
    CHECK(run.sequencer.takeRefusedJump() == isRefused);
    CHECK(run.sequencer.position().step == (isRefused ? 1 : 9));
}

TEST_CASE("random edits of the playing order, undo, jumps and loops always play what the spec names")
{
    playsAsTheSpecSays<SequencerSession>(120, 500);
}

TEST_CASE("edits and commands that wait for the same block take effect in the order they were sent")
{
    playsAsTheSpecSays<EngineSession>(40, 200);
}
