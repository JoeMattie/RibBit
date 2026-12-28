#pragma once

#include "../TimeGoesBy.h"
#include "app.h"

#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace iconsequence::test {

/// The app without a window or a sound device. The test turns the handle of the sound engine itself.
struct Rig {
    /// Most tests need a pattern in each row.
    explicit Rig(std::unique_ptr<juce::PropertySet> settings = std::make_unique<juce::PropertySet>())
        : Rig(std::move(settings), SongFiles::none())
    {
        REQUIRE(app.workspace.openSong(songWithFourPatterns()).ok());
        deliverChanges();
    }

    /// With the new song that the app starts with.
    Rig(std::unique_ptr<juce::PropertySet> settings, SongFiles files) : model(std::move(settings), std::move(files))
    {
        app.engine.prepare(sampleRate, 480);
        app.workspace.keyClock = [this] { return clock; };
    }

    static constexpr double sampleRate = 48000;
    static constexpr int framesPerStep = 6000; // At 120 beats per minute.

    /// Lets this much sound go by, then does what each screen refresh does. Returns the loudest sample.
    float run(int frames)
    {
        const float loudest = process(frames);
        model.refreshHeardPlayhead();
        return loudest;
    }

    /// Lets this much sound go by between two screen refreshes. Returns the loudest sample.
    float process(int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames));
        std::vector<float> right(left.size());
        app.engine.process(left.data(), right.data(), frames);
        float loudest = 0;
        for (const float sample : left)
            loudest = std::max(loudest, std::abs(sample));
        return loudest;
    }

    /// Lets timers go off, as the running app does. The clock goes forward for it, so nobody really waits.
    static void waitForTimers(int milliseconds = 100)
    {
        juce::Timer::callPendingTimersSynchronously(); // Or an unanswered timer from before holds up the others.
        letTimeGoBy(milliseconds);
    }

    /// Fills the engine's queue, as when the sound device has stopped for a while. Leaves room for this many
    /// commands. run() empties it again.
    void fillQueue(int roomToLeave = 0)
    {
        constexpr int unusedTrack = trackCount - 1;
        int room = 0;
        while (app.engine.keyUp(unusedTrack))
            ++room;
        if (roomToLeave == 0)
            return;
        run(1);
        for (int command = roomToLeave; command < room; ++command)
            REQUIRE(app.engine.keyUp(unusedTrack));
    }

    void runSteps(int steps) { run(steps * framesPerStep); }

    /// The same, with a screen refresh in every step.
    void playStepByStep(int steps)
    {
        for (int step = 0; step < steps; ++step)
            runSteps(1);
    }

    /// Delivers the messages about changes to the song, which otherwise arrive a moment later.
    void deliverChanges() { app.songChanges.dispatchPendingMessages(); }

    const Slot& at(int track, int step) const { return app.workspace.shownSlot({track, step}); }
    const Note* noteAt(int track, int step) const { return std::get_if<Note>(&at(track, step)); }

    void put(int track, int step, const Slot& slot)
    {
        REQUIRE(app.editor.apply(setSlot(app.workspace.shownPlace(), {track, step}, slot)).ok());
        deliverChanges();
    }

    /// Whether the core can do this yet. While parts of it are stubs, tests that need them end early.
    bool coreCan(const Command& command) const
    {
        Song copy = app.editor.song();
        const Status status = command.change(copy);
        const bool isStub = !status && status.error().kind == ErrorKind::notBuiltYet;
        if (isStub)
            MESSAGE("Not tested, because the core cannot do this yet: ", command.label);
        return !isStub;
    }

    /// Opens a song with two columns. The second one plays a single pattern, in the first row.
    void openTwoColumns()
    {
        Song song = songWithFourPatterns();
        const auto next = patternWithNumber(rowCount);
        song.patterns.push_back({.id = next});
        song.order.push_back(Column::with(next));
        REQUIRE(app.workspace.openSong(song).ok());
        deliverChanges();
    }

    /// Any edit of the playing order, as from the songs screen.
    void editOrder(const std::function<void(std::vector<Column>&)>& edit)
    {
        const Command change{"Order", std::nullopt, [&edit](Song& song) -> Status {
                                 edit(song.order);
                                 return Done{};
                             }};
        REQUIRE(app.workspace.change(change));
        deliverChanges();
    }

    void addPlace(int before, PatternId pattern)
    {
        editOrder([&](auto& order) { order.insert(order.begin() + before, Column::with(pattern)); });
    }
    void removePlace(int place)
    {
        editOrder([&](auto& order) { order.erase(order.begin() + place); });
    }
    /// The place comes to stand at `to`, and those in between make room.
    void movePlace(int from, int to)
    {
        editOrder([&](auto& order) {
            const Column moved = order[static_cast<std::size_t>(from)];
            order.erase(order.begin() + from);
            order.insert(order.begin() + to, moved);
        });
    }

    /// Another order, in which places that are still there stay the same places.
    void setOrder(const std::vector<PatternId>& wanted)
    {
        editOrder([&](auto& order) {
            std::vector<Column> left = std::exchange(order, {});
            for (const PatternId pattern : wanted) {
                const auto same = std::ranges::find(left, Column::with(pattern));
                order.push_back(same == left.end() ? Column::with(pattern) : *same);
                if (same != left.end())
                    left.erase(same);
            }
        });
    }

    struct NoPanels final : PanelHost {
        void openPanel(const juce::String&, std::unique_ptr<juce::Component>) override {}
        void closePanel() override {}
    };

    NoPanels panels;
    /// The time at which keys go down and up. It stands still unless the test moves it, so all keys come together.
    LiveEngine::Clock::time_point clock{};
    AppModel model;
    AppContext app = model.contextWith(panels);
};

/// Counts what a workspace says and keeps its last message.
struct Ear final : Workspace::Listener {
    explicit Ear(Workspace& workspaceToHear) : workspace(workspaceToHear) { workspace.addListener(this); }
    ~Ear() override { workspace.removeListener(this); }

    void shownPlaceChanged() override { ++patternChanges; }
    void selectionChanged() override { ++selectionChanges; }
    void playheadMoved() override { ++playheadMoves; }
    void modeChanged() override { ++modeChanges; }
    void messageToShow(const juce::String& text) override { message = text; }

    Workspace& workspace;
    int patternChanges = 0;
    int selectionChanges = 0;
    int playheadMoves = 0;
    int modeChanges = 0;
    juce::String message;
};

/// Finds a child, at any depth, by the name that screen readers use.
template <typename Kind = juce::Button>
Kind& find(juce::Component& parent, const juce::String& title)
{
    Kind* found = nullptr;
    const std::function<void(juce::Component&)> search = [&](juce::Component& component) {
        for (auto* child : component.getChildren()) {
            if (auto* match = dynamic_cast<Kind*>(child); match && match->getTitle() == title)
                found = match;
            search(*child);
        }
    };
    search(parent);
    REQUIRE_MESSAGE(found, "Nothing is called ", title);
    return *found;
}

/// What a click does, at once instead of through the message loop.
inline void click(juce::Component& parent, const juce::String& title)
{
    auto& button = find(parent, title);
    REQUIRE_MESSAGE(button.isEnabled(), "Disabled: ", title);
    button.onClick();
}

inline Note noteWith(int pitch, int velocity = 127)
{
    return {.pitch = Pitch(pitch), .velocity = Velocity(velocity)};
}

} // namespace iconsequence::test
