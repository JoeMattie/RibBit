// The transport against a small model of what it should do, with long blocks, a long way to the ears and a queue
// that is often full. Time is the test's own, so nothing here waits or depends on the computer's speed.

#include "Rig.h"

#include <array>
#include <deque>
#include <random>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr int places = 3; // Each has a pattern of its own.
// The song leaves these tracks alone, so only a press sounds there.
constexpr int keyTrack = 0;
constexpr int slotTrack = 3;
constexpr int unusedTrack = 6;
constexpr int breakTrack = 7;
constexpr int framesPerStep = 6000; // At 120 beats per minute and 48 kHz.
constexpr double sampleRate = 48000;
constexpr int longestFade = framesPerStep;        // In frames, after a note is let go.
constexpr SlotPosition slotToHold{slotTrack, 10}; // After every pattern break that the test makes.

struct Spot {
    int place = 0;
    int step = 0;
};

struct Lengths : std::array<int, places> {
    bool canPlay(Spot spot) const { return spot.step < at(static_cast<std::size_t>(spot.place)); }

    /// Step 1 of the first pattern with any steps, from this place on.
    std::optional<Spot> beginningFrom(int place) const
    {
        for (int tried = 0; tried < places; ++tried)
            if (const Spot spot{(place + tried) % places, 0}; canPlay(spot))
                return spot;
        return std::nullopt;
    }

    std::optional<Spot> whereToStart(Spot wanted, bool loops) const
    {
        for (const Spot spot : {wanted, Spot{wanted.place, 0}})
            if (canPlay(spot))
                return spot;
        return loops ? std::nullopt : beginningFrom(wanted.place + 1);
    }
};

struct Order {
    enum class Kind { play, jump, stop, loop, keyDown, keyUp, noise } kind;
    Spot spot{};
    bool loops = false;
    int track = 0;
};

/// What the engine makes of the orders that it accepted.
struct ModelEngine {
    PlayState state = PlayState::stopped;
    Spot spot;
    std::uint64_t carriedOut = 0;
    std::uint64_t accepted = 0;
    bool hasPlayed = false;

    struct Track {
        bool sounds = false;
        int steadyFor = 0; // In frames, since the last press or release at the latest.
    };
    std::array<Track, trackCount> tracks{};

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
        for (; !waiting.empty(); waiting.pop_front(), ++carriedOut)
            carryOut(waiting.front(), lengths);
        for (; state == PlayState::playing && frames > framesLeft; framesLeft = framesPerStep) {
            frames -= framesLeft;
            goOn(lengths);
        }
        framesLeft -= frames;
        for (Track& track : tracks)
            track.steadyFor += blockLength;
    }

private:
    void letGoOfAll()
    {
        for (Track& track : tracks)
            track = {};
    }

    void carryOut(const Order& order, const Lengths& lengths)
    {
        const bool plays = state == PlayState::playing;
        if (order.kind == Order::Kind::keyDown || order.kind == Order::Kind::keyUp) {
            tracks.at(static_cast<std::size_t>(order.track)) = {.sounds = order.kind == Order::Kind::keyDown};
        } else if (order.kind == Order::Kind::play) {
            if (plays)
                letGoOfAll();
            goTo(lengths.whereToStart(order.spot, loops));
            framesLeft = framesPerStep;
            jump.reset();
        } else if (order.kind == Order::Kind::stop && plays) {
            state = PlayState::stopped;
            jump.reset();
            letGoOfAll();
        } else if (order.kind == Order::Kind::jump && plays) {
            jump = order.spot;
        } else if (order.kind == Order::Kind::loop) {
            loops = order.loops;
        }
    }

    void goOn(const Lengths& lengths)
    {
        const auto wanted = std::exchange(jump, std::nullopt);
        if (wanted && lengths.canPlay(*wanted))
            return goTo(wanted);
        if (const Spot next{spot.place, spot.step + 1}; lengths.canPlay(next))
            return goTo(next);
        goTo(loops ? lengths.whereToStart({spot.place, 0}, true) : lengths.beginningFrom(spot.place + 1));
    }

    void goTo(const std::optional<Spot>& next)
    {
        state = next ? PlayState::playing : PlayState::nothingToPlay;
        if (!next)
            letGoOfAll();
        spot = next.value_or(spot);
        hasPlayed = hasPlayed || next;
    }

    std::deque<Order> waiting;
    std::optional<Spot> jump;
    bool loops = false;
    int framesLeft = 0;
};

/// A finger or the mouse that holds down a note.
struct ModelPress {
    int track;
    bool isHeld = false;
    bool owesKeyUp = false;

    bool hold(ModelEngine& engine)
    {
        const bool isAccepted = engine.accept({.kind = Order::Kind::keyDown, .track = track});
        if (isAccepted)
            *this = {.track = track, .isHeld = true};
        return isAccepted;
    }

    void letGo(ModelEngine& engine)
    {
        if (isHeld)
            *this = {.track = track, .owesKeyUp = !engine.accept({.kind = Order::Kind::keyUp, .track = track})};
    }

    void sendLateKeyUp(ModelEngine& engine)
    {
        if (owesKeyUp)
            owesKeyUp = !engine.accept({.kind = Order::Kind::keyUp, .track = track});
    }
};

using Clock = HeardPlayhead::Clock;

/// What the person should see.
struct ModelScreen {
    bool playing = false;
    bool loops = false;
    bool startsAtStep1 = true;
    int shown = 0;
    int nothingToPlay = 0; // How often each message came.
    int notResponding = 0;
    ModelPress key{keyTrack};
    ModelPress slot{slotTrack};

    explicit ModelScreen(Clock::duration wayToTheEars) : delay(wayToTheEars) {}

    Spot playhead() const { return hearsLastPlay() && heard.state == PlayState::playing ? heard.spot : waitsAt; }

    void pressPlay(ModelEngine& engine, const Lengths& lengths)
    {
        if (playing) {
            const Spot now = playhead();
            if (!engine.accept({Order::Kind::stop}))
                return static_cast<void>(++notResponding);
            waitsAt = now;
            playing = false;
            return;
        }
        const bool goesOn = !startsAtStep1 && waitsAt.place == shown;
        const auto start = lengths.whereToStart(goesOn ? waitsAt : Spot{shown, 0}, loops);
        if (!start)
            return static_cast<void>(++nothingToPlay);
        // All or nothing: a refused Play leaves the slot sounding.
        const std::size_t needed = slot.isHeld ? 2 : 1;
        if (engine.room() < needed)
            return static_cast<void>(++notResponding);
        slot.letGo(engine);
        playFrom(*start, engine);
        playing = true;
        placeSeen.reset();
    }

    void pressBackToStart(ModelEngine& engine, const Lengths& lengths)
    {
        const Spot start = playing ? lengths.beginningFrom(0).value_or(Spot{}) : Spot{};
        if (playing && !engine.accept({Order::Kind::jump, start}))
            return static_cast<void>(++notResponding);
        waitsAt = start;
        shown = start.place;
    }

    void pressLoop(ModelEngine& engine)
    {
        if (engine.accept({.kind = Order::Kind::loop, .loops = !loops}))
            loops = !loops;
        else
            ++notResponding;
    }

    void pressSlot(ModelEngine& engine)
    {
        if (playing || !slot.hold(engine))
            slot.letGo(engine);
    }

    void tap(int step, ModelEngine& engine)
    {
        if (playing)
            engine.accept({Order::Kind::jump, {shown, step}});
        else
            waitsAt = {shown, step};
    }

    void refresh(const ModelEngine& engine, Clock::time_point now)
    {
        onTheWay.push_back({now + delay, engine.state, engine.spot, engine.carriedOut, engine.hasPlayed});
        for (; !onTheWay.empty() && onTheWay.front().heardAt <= now; onTheWay.pop_front())
            heard = onTheWay.front();
        if (!hearsLastPlay())
            return;
        if (heard.state == PlayState::playing) {
            if (std::exchange(placeSeen, heard.spot.place) != heard.spot.place)
                shown = heard.spot.place;
            return;
        }
        playing = false;
        if (heard.hasPlayed)
            waitsAt = heard.spot;
        ++nothingToPlay;
    }

private:
    struct Heard {
        Clock::time_point heardAt;
        PlayState state = PlayState::stopped;
        Spot spot;
        std::uint64_t carriedOut = 0;
        bool hasPlayed = false;
    };

    bool hearsLastPlay() const { return playing && heard.carriedOut >= lastPlay; }

    bool playFrom(Spot start, ModelEngine& engine)
    {
        if (!engine.accept({Order::Kind::play, start})) {
            ++notResponding;
            return false;
        }
        lastPlay = engine.accepted;
        waitsAt = start;
        return true;
    }

    Clock::duration delay;
    std::deque<Heard> onTheWay;
    Heard heard;
    std::uint64_t lastPlay = 0;
    Spot waitsAt;
    std::optional<int> placeSeen;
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

Song songOfThree()
{
    Song song = makeNewSong();
    song.patterns.clear();
    song.order.clear();
    for (const int number : {1, 2, 3}) {
        song.patterns.push_back({.id = PatternId{static_cast<std::uint32_t>(number)}});
        song.patterns.back().at(slotToHold) = Note{};
        song.order.push_back(song.patterns.back().id);
    }
    song.nextPatternId = PatternId{places + 1};
    return song;
}

/// The real transport and the model, side by side. Every action goes to both.
class Both {
public:
    explicit Both(double secondsToTheEars)
        : delay(secondsToTheEars),
          screen(std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(secondsToTheEars)))
    {
        editor.onChange = [this] {
            engine.setSong(editor.snapshot());
            songChanges.sendSynchronousChangeMessage();
        };
        REQUIRE(editor.open(songOfThree()).ok());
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
        screen.pressPlay(model, lengths);
        workspace.togglePlay();
        check();
    }
    void pressBackToStart()
    {
        screen.pressBackToStart(model, lengths);
        workspace.backToStart();
        check();
    }
    void pressLoop()
    {
        screen.pressLoop(model);
        workspace.setLooping(!workspace.isLooping());
        check();
    }
    void tap(int step)
    {
        screen.tap(step, model);
        workspace.tapSlot({0, step});
        check();
    }
    void pressSlot()
    {
        screen.pressSlot(model);
        workspace.hearSlot(slotToHold);
        check();
    }
    void letGoOfSlot()
    {
        screen.slot.letGo(model);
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
        screen.shown = place;
        workspace.showPattern(idAt(place), place);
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
        int& length = lengths.at(static_cast<std::size_t>(place));
        if (length < stepCount)
            REQUIRE(editor.apply(setSlot(idAt(place), {breakTrack, length}, Empty{})).ok());
        length = steps;
        if (length < stepCount)
            REQUIRE(editor.apply(setSlot(idAt(place), {breakTrack, length}, PatternBreak{})).ok());
        check();
    }
    /// Leaves room for this many commands. The next block empties the queue.
    void fillQueue(int room)
    {
        while (model.accepted - model.carriedOut + static_cast<std::uint64_t>(room) < SongPlayer::mostWaiting) {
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
        screen.refresh(model, now);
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
        for (int block = 0; block < 3; ++block)
            process(longestFade);
    }

    /// A note that is let go while the queue is full ends a moment later. Call it when the queue is empty.
    void sendLateKeyUps()
    {
        for (ModelPress* press : {&screen.key, &screen.slot})
            press->sendLateKeyUp(model);
        for (int tries = 0; tries < 50 && engine.commandsSent() < model.accepted; ++tries)
            Rig::waitForTimers(20);
        check();
    }

    bool isPlaying() const { return workspace.isPlaying(); }
    bool isLooping() const { return workspace.isLooping(); }
    int enginePlace() const { return engine.playhead().position.orderIndex.value_or(-1); }

private:
    void checkSound(int newFrames)
    {
        const Levels levels = engine.takeLevels();
        for (const int track : {keyTrack, slotTrack}) {
            const auto& wanted = model.tracks.at(static_cast<std::size_t>(track));
            if (wanted.steadyFor <= longestFade + newFrames)
                continue;
            CAPTURE(track);
            CHECK((levels.tracks.at(static_cast<std::size_t>(track)) > 0.0001f) == wanted.sounds);
        }
    }

    static PatternId idAt(int place) { return PatternId{static_cast<std::uint32_t>(place + 1)}; }
    static PlayPosition positionOf(Spot spot) { return {idAt(spot.place), spot.place, spot.step}; }

    void check() const
    {
        CHECK(workspace.isPlaying() == screen.playing);
        CHECK(workspace.isLooping() == screen.loops);
        CHECK(workspace.shownOrderIndex() == screen.shown);
        CHECK(workspace.playhead() == positionOf(screen.playhead()));
        CHECK(messages.nothingToPlay == screen.nothingToPlay);
        CHECK(messages.notResponding == screen.notResponding);
        CHECK(messages.all == messages.nothingToPlay + messages.notResponding);

        const Playhead real = engine.playhead();
        CHECK(real.command == model.carriedOut);
        CHECK(real.state == model.state);
        const bool hasPlayed = real.position.pattern != PatternId{};
        if (hasPlayed)
            CHECK(real.position == positionOf(model.spot));
    }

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
    both.process(framesPerStep);
    both.settle();
    REQUIRE_FALSE(both.isPlaying());

    both.setLength(0, 2);
    both.pressPlay();
    both.process(480);
    both.refresh();
    both.setLength(0, 0);
    both.process(framesPerStep); // The engine has come to the same end again.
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

    for (int session = 0; session < sessions; ++session) {
        std::mt19937 random(static_cast<unsigned>(session));
        const auto upTo = [&](int most) { return static_cast<int>(random() % static_cast<unsigned>(most + 1)); };
        const auto anyOf = [&](const auto& list) {
            return list.at(static_cast<std::size_t>(upTo(static_cast<int>(list.size()) - 1)));
        };

        Both both(anyOf(delays));
        for (int action = 0; action < actionsPerSession; ++action) {
            CAPTURE(session);
            CAPTURE(action);
            const int chosen = upTo(99);
            if (chosen < 28)
                both.process(anyOf(blocks));
            else if (chosen < 54)
                both.refresh();
            else if (chosen < 64)
                both.pressPlay();
            else if (chosen < 68)
                both.pressBackToStart();
            else if (chosen < 72)
                both.pressLoop();
            else if (chosen < 75)
                both.tap(upTo(5));
            else if (chosen < 80)
                both.pressSlot();
            else if (chosen < 81)
                both.letGoOfSlot();
            else if (chosen < 83)
                both.pressKey();
            else if (chosen < 84)
                both.letGoOfKey();
            else if (chosen < 86)
                both.lookAt(upTo(places - 1));
            else if (chosen < 92)
                both.setLength(upTo(places - 1), upTo(4));
            else if (chosen < 94)
                both.setStartsAtStep1(upTo(1) == 1);
            else if (chosen < 98)
                both.fillQueue(upTo(3));
            else
                both.pass(std::chrono::milliseconds(upTo(300)));
        }
        both.settle();
    }
}
