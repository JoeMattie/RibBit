// The transport against a small model of what it should do, with long blocks, a long way to the ears and a queue
// that is often full. Time is the test's own, so nothing here waits or depends on the computer's speed.

#include "Rig.h"
#include "tests/support/Songs.h"

#include <algorithm>
#include <array>
#include <deque>
#include <random>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr int places = 3;
using Patterns = std::array<std::uint32_t, places>; // What each place plays in its second row.
constexpr Patterns threePatterns{1, 2, 3};
constexpr Patterns sameTwice{1, 1, 2};
// The song leaves these tracks alone, so only a press sounds there.
constexpr int keyTrack = 0;
constexpr int slotTrack = tracksInPattern; // In the second row.
constexpr int unusedTrack = 2 * tracksInPattern;
constexpr int breakTrack = 2 * tracksInPattern + 1; // In the third row.
constexpr int longestPattern = 4;
constexpr int stepFrames = 6000; // At 120 beats per minute and 48 kHz.
constexpr double sampleRate = 48000;
constexpr int longestFade = stepFrames;           // In frames, after a note is let go.
constexpr SlotPosition slotToHold{slotTrack, 10}; // After every pattern break that the test makes.

struct Spot {
    int place = 0;
    int step = 0;

    friend bool operator==(const Spot&, const Spot&) = default;
};

/// What can come next. While Loop is on, these are some of the places only.
struct Range {
    bool loops = false;
    int first = 0;
    int last = places - 1;

    bool has(int place) const { return place >= first && place <= last; }
    friend bool operator==(const Range&, const Range&) = default;
};

constexpr Range wholeSong{};

struct Lengths : std::array<int, places> {
    bool canPlay(Spot spot) const { return spot.step < at(static_cast<std::size_t>(spot.place)); }

    /// Step 1 of the first pattern with any steps, from this place on and once round.
    std::optional<Spot> beginningFrom(int place, const Range& range) const
    {
        int next = range.has(place) ? place : range.first;
        for (int tried = range.first; tried <= range.last; ++tried) {
            if (canPlay({next, 0}))
                return Spot{next, 0};
            next = next == range.last ? range.first : next + 1;
        }
        return std::nullopt;
    }

    std::optional<Spot> whereToStart(Spot wanted, const Range& range) const
    {
        return range.has(wanted.place) && canPlay(wanted) ? wanted : beginningFrom(wanted.place, range);
    }
};

struct Order {
    enum class Kind { play, jumpToStep, jumpToPlace, stop, range, keyDown, keyUp, noise } kind;
    Spot spot{};
    Range range{};
    int track = 0;
    Layer layer = Layer::main;
};

/// What the engine makes of the orders that it accepted.
struct ModelEngine {
    struct State {
        PlayState state = PlayState::stopped;
        Spot spot;
        bool jumpWaits = false;
        std::uint64_t carriedOut = 0;
        bool hasPlayed = false;

        friend bool operator==(const State&, const State&) = default;
    };

    State now;
    std::uint64_t accepted = 0;

    struct Track {
        bool sounds = false;
        int steadyFor = 0; // In frames, since the last press or release at the latest.
    };
    using Tracks = std::array<Track, trackCount>;
    Tracks tracks{};
    Tracks besideSong{}; // The preview layer.

    Track soundOn(int track) const
    {
        const Track& main = tracks.at(static_cast<std::size_t>(track));
        const Track& preview = besideSong.at(static_cast<std::size_t>(track));
        return {main.sounds || preview.sounds, std::min(main.steadyFor, preview.steadyFor)};
    }

    std::size_t room() const { return SongPlayer::mostWaiting - waiting.size(); }

    bool accept(const Order& order)
    {
        if (room() == 0)
            return false;
        waiting.push_back(order);
        ++accepted;
        return true;
    }

    void process(int frames, const Lengths& lengths)
    {
        const int blockLength = frames;
        for (; !waiting.empty(); waiting.pop_front(), ++now.carriedOut)
            carryOut(waiting.front(), lengths);
        for (; now.state == PlayState::playing && frames > framesLeft; framesLeft = stepFrames) {
            frames -= framesLeft;
            goOn(lengths);
            if (now.state != PlayState::playing)
                letGoOfAll(tracks, blockLength - frames);
        }
        framesLeft -= frames;
        now.jumpWaits = jump.has_value();
        for (Tracks* layer : {&tracks, &besideSong})
            for (Track& track : *layer)
                track.steadyFor += blockLength;
    }

private:
    /// The block's whole length is added at its end, so what happens later in it starts below zero.
    static void letGoOfAll(Tracks& layer, int framesIntoBlock)
    {
        for (Track& track : layer)
            track = {.steadyFor = -framesIntoBlock};
    }

    void carryOut(const Order& order, const Lengths& lengths)
    {
        const bool plays = now.state == PlayState::playing;
        const bool isJump = order.kind == Order::Kind::jumpToStep || order.kind == Order::Kind::jumpToPlace;
        if (order.kind == Order::Kind::play || order.kind == Order::Kind::stop)
            letGoOfAll(besideSong, 0);
        if (order.kind == Order::Kind::keyDown || order.kind == Order::Kind::keyUp) {
            Tracks& layer = order.layer == Layer::preview ? besideSong : tracks;
            layer.at(static_cast<std::size_t>(order.track)) = {.sounds = order.kind == Order::Kind::keyDown};
        } else if (order.kind == Order::Kind::play) {
            goTo(lengths.whereToStart(order.spot, range));
            framesLeft = stepFrames;
            jump.reset();
        } else if (order.kind == Order::Kind::stop && plays) {
            now.state = PlayState::stopped;
            jump.reset();
            letGoOfAll(tracks, 0);
        } else if (isJump && plays) {
            jump = order;
        } else if (order.kind == Order::Kind::range) {
            range = order.range;
        }
    }

    void goOn(const Lengths& lengths)
    {
        const int nextStep = now.spot.step + 1;
        const auto wanted = std::exchange(jump, std::nullopt);
        if (wanted && wanted->kind == Order::Kind::jumpToPlace) {
            const Spot sameStep{wanted->spot.place, nextStep};
            return goTo(lengths.canPlay(sameStep) ? sameStep : lengths.beginningFrom(sameStep.place, range));
        }
        if (wanted && lengths.canPlay(wanted->spot))
            return goTo(wanted->spot);
        if (const Spot next{now.spot.place, nextStep}; lengths.canPlay(next))
            return goTo(next);
        goTo(lengths.beginningFrom(now.spot.place + 1, range));
    }

    void goTo(const std::optional<Spot>& next)
    {
        now.state = next ? PlayState::playing : PlayState::nothingToPlay;
        now.spot = next.value_or(now.spot);
        now.hasPlayed = now.hasPlayed || next;
    }

    std::deque<Order> waiting;
    std::optional<Order> jump;
    Range range;
    int framesLeft = 0;
};

/// A finger or the mouse that holds down a note.
struct ModelPress {
    int track;
    Layer layer = Layer::main;
    bool isHeld = false;
    bool owesKeyUp = false;

    bool hold(ModelEngine& engine)
    {
        const bool isAccepted = engine.accept({.kind = Order::Kind::keyDown, .track = track, .layer = layer});
        if (isAccepted)
            *this = {.track = track, .layer = layer, .isHeld = true};
        return isAccepted;
    }

    void letGo(ModelEngine& engine)
    {
        if (isHeld)
            *this = {.track = track, .layer = layer, .owesKeyUp = !sendKeyUp(engine)};
    }

    void sendLateKeyUp(ModelEngine& engine)
    {
        if (owesKeyUp)
            owesKeyUp = !sendKeyUp(engine);
    }

private:
    bool sendKeyUp(ModelEngine& engine) const
    {
        return engine.accept({.kind = Order::Kind::keyUp, .track = track, .layer = layer});
    }
};

using Clock = HeardPlayhead::Clock;

/// What the person should see.
struct ModelScreen {
    bool playing = false;
    bool loops = false;
    bool startsAtStep1 = true;
    bool dragging = false;
    int shown = 0;
    std::optional<PlaceRange> group;
    int nothingToPlay = 0; // How often each message came.
    int notResponding = 0;
    ModelPress key{keyTrack};
    ModelPress slot{slotTrack};
    ModelPress slotBesideSong{slotTrack, Layer::preview};

    ModelScreen(ModelEngine& engineToAsk, Clock::duration wayToTheEars) : engine(engineToAsk), delay(wayToTheEars) {}

    /// Loop repeats the group, or else the place on screen.
    Range range() const
    {
        if (!loops)
            return wholeSong;
        return group ? Range{true, group->first, group->last} : Range{true, shown, shown};
    }

    Spot playhead() const { return hearsLastPlay() && heard.state == PlayState::playing ? heard.spot : waitsAt; }

    void pressPlay(const Lengths& lengths)
    {
        if (playing) {
            const Spot now = playhead();
            if (!engine.accept({Order::Kind::stop}))
                return static_cast<void>(++notResponding);
            waitsAt = now;
            playing = false;
            return follow();
        }
        const bool goesOn = !startsAtStep1 && waitsAt.place == shown;
        Spot wanted = goesOn ? waitsAt : Spot{shown, 0};
        if (!lengths.canPlay(wanted))
            wanted.step = 0;
        const auto start = lengths.whereToStart(wanted, range());
        if (!start)
            return static_cast<void>(++nothingToPlay);
        // All or nothing: a refused Play leaves the slot sounding.
        const std::size_t needed = slot.isHeld || slotBesideSong.isHeld ? 2 : 1;
        if (!sendRange() || engine.room() < needed)
            return static_cast<void>(++notResponding);
        letGoOfSlot();
        engine.accept({Order::Kind::play, *start});
        playing = true;
        lastPlay = engine.accepted;
        waitsAt = *start;
        placeHeard.reset();
        hasEntered = false;
        follow();
    }

    void pressBackToStart(const Lengths& lengths)
    {
        const Spot start = playing ? lengths.beginningFrom(0, wholeSong).value_or(Spot{}) : Spot{};
        lookAt(start.place);
        if (!playing || jump({Order::Kind::jumpToStep, start}))
            waitsAt = start;
        follow();
    }

    void pressLoop()
    {
        loops = !loops;
        if (!sendRange()) {
            loops = !loops;
            ++notResponding;
        }
    }

    /// While the song plays, the note sounds beside it.
    void pressSlot()
    {
        ModelPress& pressed = playing ? slotBesideSong : slot;
        if (!pressed.hold(engine))
            pressed.letGo(engine);
        (playing ? slot : slotBesideSong).letGo(engine);
    }

    void letGoOfSlot()
    {
        slot.letGo(engine);
        slotBesideSong.letGo(engine);
    }

    void tapStep(int step)
    {
        if (playing)
            jump({Order::Kind::jumpToStep, {shown, step}});
        else
            waitsAt = {shown, step};
        follow();
    }

    void tapPlace(int place)
    {
        lookAt(place);
        if (group && !contains(*group, place))
            select(std::nullopt);
        if (playing)
            jump({Order::Kind::jumpToPlace, {place, 0}});
    }

    void lookAt(int place)
    {
        if (std::exchange(shown, place) != place)
            sendRange();
    }

    void select(const std::optional<PlaceRange>& wanted)
    {
        if (std::exchange(group, wanted) != wanted)
            sendRange();
    }

    void drag(bool isDown)
    {
        dragging = isDown;
        if (!isDown)
            letGoOfSlot();
        follow();
    }

    void refresh(Clock::time_point now)
    {
        onTheWay.push_back({now + delay, engine.now});
        const ModelEngine::State before = heard;
        for (; !onTheWay.empty() && onTheWay.front().first <= now; onTheWay.pop_front())
            heard = onTheWay.front().second;
        if (heard != before)
            follow();
    }

private:
    bool hearsLastPlay() const { return playing && heard.carriedOut >= lastPlay; }

    bool sendRange()
    {
        if (sent == range())
            return true;
        const bool isAccepted = engine.accept({.kind = Order::Kind::range, .range = range()});
        if (isAccepted)
            sent = range();
        return isAccepted;
    }

    bool jump(const Order& order)
    {
        const bool isAccepted = sendRange() && engine.accept(order);
        if (isAccepted)
            lastJump = engine.accepted;
        else
            ++notResponding;
        return isAccepted;
    }

    void follow()
    {
        sendRange();
        if (!hearsLastPlay())
            return;
        if (heard.state != PlayState::playing) {
            playing = false;
            if (heard.hasPlayed)
                waitsAt = heard.spot;
            ++nothingToPlay;
            return;
        }
        if (std::exchange(placeHeard, heard.spot.place) != heard.spot.place)
            hasEntered = true;
        const bool jumpIsHeard = heard.carriedOut >= lastJump && !heard.jumpWaits;
        if (dragging || !jumpIsHeard || !std::exchange(hasEntered, false))
            return;
        if (!loops || group)
            lookAt(heard.spot.place);
    }

    ModelEngine& engine;
    Clock::duration delay;
    std::deque<std::pair<Clock::time_point, ModelEngine::State>> onTheWay;
    ModelEngine::State heard;
    Range sent;
    std::uint64_t lastPlay = 0;
    std::uint64_t lastJump = 0;
    Spot waitsAt;
    std::optional<int> placeHeard;
    bool hasEntered = false;
};

struct Messages final : Workspace::Listener {
    void messageToShow(const juce::String& text) override
    {
        nothingToPlay += text.startsWith("Nothing to play") ? 1 : 0;
        notResponding += text.contains("not responding") ? 1 : 0;
        ++all;
    }

    int nothingToPlay = 0;
    int notResponding = 0;
    int all = 0;
};

/// The second row holds the note, and the third one the breaks. Places with the same second row also share the third.
Song songOf(const Patterns& patterns)
{
    Song song = makeNewSong();
    song.patterns.clear();
    song.order.clear();
    for (std::uint32_t number = 1; number <= 2 * places; ++number)
        song.patterns.push_back({.id = PatternId{number}});
    for (const std::uint32_t number : patterns) {
        song.order.push_back({.patterns = {std::nullopt, PatternId{number}, PatternId{number + places}}});
        slotIn(song, static_cast<int>(song.order.size()) - 1, slotToHold) = Note{};
    }
    return song;
}

/// The real transport and the model, side by side. Every action goes to both.
class Both {
public:
    explicit Both(double secondsToTheEars, const Patterns& patternsToPlay = threePatterns)
        : patterns(patternsToPlay),
          delay(secondsToTheEars),
          screen(model, std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(secondsToTheEars)))
    {
        editor.onChange = [this] {
            engine.setSong(editor.snapshot());
            songChanges.sendSynchronousChangeMessage();
        };
        REQUIRE(editor.open(songOf(patterns)).ok());
        engine.prepare(sampleRate, 480);
        toggles.set(Toggle::tapMovesPlayhead, true);
        workspace.setWriting(false);
        workspace.addListener(&messages);
        lengths = {stepCount, stepCount, stepCount};
        for (int place = 0; place < places; ++place)
            setLength(place, 2 + place);
        check();
    }
    ~Both() { workspace.removeListener(&messages); }

    void pressPlay()
    {
        screen.pressPlay(lengths);
        workspace.togglePlay();
        check();
    }
    void pressBackToStart()
    {
        screen.pressBackToStart(lengths);
        workspace.backToStart();
        check();
    }
    void pressLoop()
    {
        screen.pressLoop();
        workspace.setLooping(!workspace.isLooping());
        check();
    }
    void tapStep(int step)
    {
        screen.tapStep(step);
        workspace.tapSlot({0, step});
        check();
    }
    void tapPlace(int place)
    {
        screen.tapPlace(place);
        workspace.goToPlace(place);
        check();
    }
    void select(const std::optional<PlaceRange>& wanted)
    {
        screen.select(wanted);
        workspace.setGroup(wanted);
        check();
    }
    void drag(bool isDown)
    {
        screen.drag(isDown);
        workspace.setDragging(isDown);
        check();
    }
    void pressSlot()
    {
        screen.pressSlot();
        workspace.hearSlot(slotToHold);
        check();
    }
    void letGoOfSlot()
    {
        screen.letGoOfSlot();
        workspace.letGoOfNotes();
        check();
    }
    void pressKey()
    {
        letGoOfKey();
        screen.key.hold(model);
        pianoPress = workspace.pressKey(Pitch(60));
        check();
    }
    void letGoOfKey()
    {
        screen.key.letGo(model);
        workspace.letGo(pianoPress);
        check();
    }
    void lookAt(int place)
    {
        screen.lookAt(place);
        workspace.showPlace(place);
        check();
    }
    void setStartsAtStep1(bool isOn)
    {
        screen.startsAtStep1 = isOn;
        toggles.set(Toggle::playFromPatternStart, isOn);
        check();
    }
    void setLength(int place, int steps)
    {
        const int& length = lengths.at(static_cast<std::size_t>(place));
        if (length < stepCount)
            REQUIRE(editor.apply(setSlot(place, {breakTrack, length}, Empty{})).ok());
        for (int other = 0; other < places; ++other)
            if (patternAt(other) == patternAt(place))
                lengths.at(static_cast<std::size_t>(other)) = steps;
        if (length < stepCount)
            REQUIRE(editor.apply(setSlot(place, {breakTrack, length}, PatternBreak{})).ok());
        check();
    }
    /// Leaves room for this many commands. The next block empties the queue.
    void fillQueue(int room)
    {
        while (model.accepted - model.now.carriedOut + static_cast<std::uint64_t>(room) < SongPlayer::mostWaiting) {
            REQUIRE(model.accept({Order::Kind::noise}));
            REQUIRE(engine.keyUp(unusedTrack));
        }
        check();
    }
    void process(int frames)
    {
        model.process(frames, lengths);
        std::vector<float> left(static_cast<std::size_t>(frames));
        std::vector<float> right(left.size());
        engine.process(left.data(), right.data(), frames);
        checkSound(frames);
        pass(std::chrono::nanoseconds(static_cast<std::int64_t>(frames * 1e9 / sampleRate)));
        check();
    }
    void pass(Clock::duration time) { now += time; }
    void refresh()
    {
        screen.refresh(now);
        if (heard.update(engine.playhead(), now, delay))
            heardChanges.sendSynchronousChangeMessage();
        check();
    }

    /// Once everything has arrived, screen and engine must say the same. This does not use the model.
    void settle()
    {
        process(1);
        refresh();
        pass(std::chrono::seconds(1));
        refresh();
        CHECK(workspace.isPlaying() == (engine.playhead().state == PlayState::playing));
        sendLateKeyUps();
        constexpr int stepBeforeAJump = 1;
        for (int block = 0; block < stepBeforeAJump + longestPattern; ++block) // Loop lets a pattern play to its end.
            process(stepFrames);
        const auto looped = workspace.group().value_or(PlaceRange{screen.shown, screen.shown});
        const bool playsOther = engine.playhead().state == PlayState::playing && !contains(looped, enginePlace());
        CHECK_FALSE((workspace.isLooping() && playsOther));
    }

    /// A note that is let go while the queue is full ends a moment later. Call it when the queue is empty.
    void sendLateKeyUps()
    {
        for (ModelPress* press : {&screen.key, &screen.slot, &screen.slotBesideSong})
            press->sendLateKeyUp(model);
        for (int tries = 0; tries < 50 && engine.commandsSent() < model.accepted; ++tries)
            Rig::waitForTimers(20);
        check();
    }

    bool isPlaying() const { return workspace.isPlaying(); }
    bool isLooping() const { return workspace.isLooping(); }
    int enginePlace() const { return engine.playhead().position.place.value_or(-1); }

private:
    void checkSound(int newFrames)
    {
        const Levels levels = engine.takeLevels();
        for (const int track : {keyTrack, slotTrack}) {
            const auto wanted = model.soundOn(track);
            if (wanted.steadyFor <= longestFade + newFrames)
                continue;
            CAPTURE(track);
            CHECK((levels.tracks.at(static_cast<std::size_t>(track)) > 0.0001f) == wanted.sounds);
        }
    }

    std::uint32_t patternAt(int place) const { return patterns.at(static_cast<std::size_t>(place)); }
    static PlayPosition positionOf(Spot spot) { return {spot.place, spot.step}; }

    void check() const
    {
        CHECK(workspace.isPlaying() == screen.playing);
        CHECK(workspace.isLooping() == screen.loops);
        CHECK(workspace.shownPlace() == screen.shown);
        CHECK(workspace.group() == screen.group);
        CHECK(workspace.playhead() == positionOf(screen.playhead()));
        CHECK(messages.nothingToPlay == screen.nothingToPlay);
        CHECK(messages.notResponding == screen.notResponding);
        CHECK(messages.all == messages.nothingToPlay + messages.notResponding);

        const Playhead real = engine.playhead();
        CHECK(real.command == model.now.carriedOut);
        CHECK(real.state == model.now.state);
        CHECK(real.isJumpWaiting == model.now.jumpWaits);
        const bool hasPlayed = real.position.place.has_value();
        if (hasPlayed)
            CHECK(real.position == positionOf(model.now.spot));
    }

    Patterns patterns;
    double delay;
    Clock::time_point now{};
    Lengths lengths{};
    ModelEngine model;
    ModelScreen screen;

    Editor editor;
    LiveEngine engine;
    HeardPlayhead heard;
    juce::ChangeBroadcaster heardChanges;
    juce::ChangeBroadcaster songChanges;
    juce::PropertySet settings;
    Toggles toggles{settings};
    Workspace workspace{editor, engine, heard, heardChanges, songChanges, toggles};
    Messages messages;
    Press pianoPress = Press::none;
};

} // namespace

TEST_CASE("back to start and a long block keep to the pattern that Loop repeats")
{
    Both both(0);
    both.setLength(0, 1);
    both.lookAt(1);
    both.pressPlay();
    both.process(480);
    both.fillQueue(0);
    both.pressLoop();
    CHECK_FALSE(both.isLooping()); // There was no room, so the button does not claim it.

    both.process(480);
    both.pressLoop();
    CHECK(both.isLooping());
    both.pressBackToStart();
    for (int block = 0; block < 4; ++block) {
        both.process(8192);
        both.refresh();
        CHECK(both.enginePlace() == 0);
    }
}

TEST_CASE("the old end of the song, heard late, does not turn off a new Play")
{
    Both both(0.2);
    both.pressPlay();
    both.process(480);
    for (const int place : {0, 1, 2})
        both.setLength(place, 0);
    both.process(stepFrames);
    both.settle();
    REQUIRE_FALSE(both.isPlaying());

    both.setLength(0, 2);
    both.pressPlay();
    both.process(480);
    both.refresh();
    both.setLength(0, 0);
    both.process(stepFrames); // The engine has come to the same end again.
    both.refresh();
    CHECK(both.isPlaying());
    for (int refresh = 0; refresh < 20 && both.isPlaying(); ++refresh) {
        both.process(480);
        both.refresh();
    }
    both.settle();
    CHECK_FALSE(both.isPlaying());
}

TEST_CASE("when a song has nothing to play from the very first, the playhead stays where it was")
{
    Both both(0);
    both.lookAt(1);
    both.pressPlay();
    for (const int place : {0, 1, 2})
        both.setLength(place, 0);
    both.settle();
    CHECK_FALSE(both.isPlaying());
}

TEST_CASE("the transport does as the model says, whatever happens in whatever order")
{
    constexpr int sessions = 60; // Raise it for a long search.
    constexpr int actionsPerSession = 200;
    constexpr std::array delays{0.0, 0.01, 0.2, 0.5};
    constexpr std::array blocks{64, 480, 2048, 8192};
    constexpr std::array<std::optional<PlaceRange>, 4> groups{std::nullopt, PlaceRange{0, 1}, PlaceRange{1, 2},
                                                              PlaceRange{2, 2}};

    for (int session = 0; session < sessions; ++session) {
        std::mt19937 random(static_cast<unsigned>(session));
        const auto upTo = [&](int most) { return static_cast<int>(random() % static_cast<unsigned>(most + 1)); };
        const auto anyOf = [&](const auto& list) {
            return list.at(static_cast<std::size_t>(upTo(static_cast<int>(list.size()) - 1)));
        };

        const double delay = anyOf(delays);
        Both both(delay, session % 2 == 0 ? threePatterns : sameTwice);
        for (int action = 0; action < actionsPerSession; ++action) {
            CAPTURE(session);
            CAPTURE(action);
            const int chosen = upTo(99);
            if (chosen < 28)
                both.process(anyOf(blocks));
            else if (chosen < 52)
                both.refresh();
            else if (chosen < 61)
                both.pressPlay();
            else if (chosen < 64)
                both.pressBackToStart();
            else if (chosen < 68)
                both.pressLoop();
            else if (chosen < 71)
                both.tapStep(upTo(longestPattern + 1));
            else if (chosen < 74)
                both.tapPlace(upTo(places - 1));
            else if (chosen < 76)
                both.lookAt(upTo(places - 1));
            else if (chosen < 78)
                both.select(anyOf(groups));
            else if (chosen < 81)
                both.drag(upTo(2) == 0);
            else if (chosen < 85)
                both.pressSlot();
            else if (chosen < 87)
                both.pressKey();
            else if (chosen < 88)
                both.letGoOfKey();
            else if (chosen < 93)
                both.setLength(upTo(places - 1), upTo(longestPattern));
            else if (chosen < 95)
                both.setStartsAtStep1(upTo(1) == 1);
            else if (chosen < 98)
                both.fillQueue(upTo(3));
            else
                both.pass(std::chrono::milliseconds(upTo(300)));
        }
        both.drag(false);
        both.settle();
    }
}
