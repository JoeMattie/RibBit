#include "TestGrid.h"

#include "core/edit/SongCommands.h"
#include "files/OwnSkins.h"
#include "mcp/McpServer.h"
#include "mixer/OwnEffects.h"
#include "synth/OwnPresets.h"

#include <doctest/doctest.h>

#include <vector>

using namespace iconsequence;

namespace {
constexpr double sampleRate = 48000;
constexpr int framesPerStep = 6000; // At 120 beats per minute.
constexpr int blockFrames = 300;    // A twentieth of a step, so that every time below is a whole number of blocks.
constexpr int patternSteps = 8;
constexpr PatternId a{1}, b{2}, c{3};

// The grid while a song of short patterns plays, in made-up time. The sound takes this many steps to the ears.
class PlayingSong : private PanelHost {
public:
    PlayingSong(const std::vector<PatternId>& order, int stepsOfDelay) : delay(stepsOfDelay * secondsPerStep)
    {
        editor.onChange = [this] {
            engine.setSong(editor.snapshot());
            songChanges.sendSynchronousChangeMessage();
        };
        auto song = editor.song();
        song.patterns.clear();
        for (const auto id : {a, b, c}) {
            Pattern pattern{.id = id};
            pattern.at({0, patternSteps}) = PatternBreak{};
            song.patterns.push_back(pattern);
        }
        song.order.clear();
        for (const auto id : order)
            song.order.push_back(Column::with(id));
        engine.prepare(sampleRate, blockFrames);
        REQUIRE(workspace.openSong(song).ok());
        grid.setSize(layout::areaBounds().grid.getWidth(), layout::areaBounds().grid.getHeight());
    }

    // Beside this one. It has one short pattern, and its steps last twice as long.
    void openOther(int stepsInPattern)
    {
        Song song = makeNewSong();
        song.tempo = Tempo{60};
        song.patterns.at(0).at({0, stepsInPattern}) = PatternBreak{};
        other = SongAside(song);
    }

    void change()
    {
        const auto before = lineStep();
        workspace.swapSong(other);
        CHECK(shownLineStep() == before); // Also before the next refresh of the screen.
    }

    // Until a quarter of the first step is heard.
    void play()
    {
        workspace.togglePlay();
        hear(delay / secondsPerStep + 0.25);
    }

    void hear(double steps)
    {
        for (int block = juce::roundToInt(steps * framesPerStep / blockFrames); block > 0; --block) {
            std::vector<float> left(blockFrames), right(blockFrames);
            engine.process(left.data(), right.data(), blockFrames, now());
            if (heard.update(engine.playhead(), now(), delay, engine.playheadInBackground()))
                heardChanges.sendSynchronousChangeMessage();
            ++blocksPlayed;
        }
    }

    // The line glides over this place, which is on screen, from one step to another.
    void checkGlide(int place, double from, double to)
    {
        for (double step = from; step < to; step += 0.5) {
            CAPTURE(place);
            CAPTURE(step);
            CHECK(workspace.shownPlace() == place);
            const auto line = lineStep();
            REQUIRE(line);
            CHECK(*line == doctest::Approx(step).epsilon(0.001));
            hear(0.5);
        }
    }

    void checkHidden(double steps)
    {
        for (double step = 0; step < steps; step += 0.5) {
            CAPTURE(step);
            CHECK_FALSE(lineStep());
            hear(0.5);
        }
    }

    // At the next refresh of the screen, in steps from the start of the pattern.
    std::optional<double> lineStep()
    {
        grid.playheadLine().follow(now());
        return shownLineStep();
    }

private:
    std::optional<double> shownLineStep()
    {
        const auto x = grid.playheadLine().x();
        const auto slots = grid.slotPlaces().allSlots();
        return x ? std::optional(stepCount * (*x - slots.getX()) / slots.getWidth()) : std::nullopt;
    }

    static constexpr double secondsPerStep = framesPerStep / sampleRate;

    void openPanel(const juce::String&, std::unique_ptr<juce::Component>) override {}
    void closePanel() override {}

    LineMotion::Clock::time_point now() const
    {
        const std::chrono::duration<double> sinceStart{1000 + blocksPlayed * blockFrames / sampleRate};
        return LineMotion::Clock::time_point{std::chrono::duration_cast<LineMotion::Clock::duration>(sinceStart)};
    }

    double delay;
    int blocksPlayed = 0;
    juce::PropertySet settings;
    Editor editor;
    LiveEngine engine;
    juce::ChangeBroadcaster songChanges, heardChanges;
    HeardPlayhead heard;
    Toggles toggles{settings};

public:
    Workspace workspace{editor, engine, heard, heardChanges, songChanges, toggles};

private:
    SongAside other;
    ListeningVolume listeningVolume{settings};
    EngineSource engineSource{engine, listeningVolume};
    SoundOutput sound{engineSource};
    MidiKeyboards midi;
    SongDesk desk{editor, workspace, settings, SongFiles::none()};
    OwnPresetsInMemory ownPresets;
    OwnEffects ownEffects;
    OwnSkins ownSkins{AppFolders{}, settings, {}};
    McpServer mcp{{editor, engine, heard, workspace, toggles, desk, ownPresets, ownEffects, settings, songChanges,
                   heardChanges},
                  settings};
    AppContext context{.editor = editor,
                       .engine = engine,
                       .heard = heard,
                       .heardChanges = heardChanges,
                       .songChanges = songChanges,
                       .workspace = workspace,
                       .toggles = toggles,
                       .sound = sound,
                       .listeningVolume = listeningVolume,
                       .midi = midi,
                       .settings = settings,
                       .panels = *this,
                       .desk = desk,
                       .ownPresets = ownPresets,
                       .ownEffects = ownEffects,
                       .ownSkins = ownSkins,
                       .mcp = mcp};
    GridArea grid{context};
};

// With different patterns and with the same one everywhere, and with sound that is heard at once or late.
void forEverySong(const std::function<void(PlayingSong&, int stepsOfDelay)>& check)
{
    for (const auto& order : {std::vector{a, b, c}, std::vector{a, a, a}})
        for (const int stepsOfDelay : {0, 2}) {
            INFO("second pattern ", static_cast<int>(order[1]), ", steps of delay ", stepsOfDelay);
            PlayingSong t{order, stepsOfDelay};
            check(t, stepsOfDelay);
        }
}
} // namespace

TEST_CASE("the line glides to the end of a pattern and goes on at the start of the next one")
{
    forEverySong([](PlayingSong& t, int) {
        t.play();
        t.checkGlide(0, 0.25, patternSteps);
        t.checkGlide(1, 0.25, patternSteps);
        t.checkGlide(2, 0.25, patternSteps);
    });
}

TEST_CASE("after a tap in the song strip, the line waits out of sight and then goes on in the tapped place")
{
    for (const bool loops : {false, true})
        forEverySong([&](PlayingSong& t, int stepsOfDelay) {
            CAPTURE(loops);
            t.workspace.setLooping(loops);
            t.play();
            t.checkGlide(0, 0.25, 1);
            t.workspace.goToPlace(2);
            const auto jump = 2 + stepsOfDelay; // The step that the engine works on ends first.
            t.checkHidden(jump - 1.25);
            t.checkGlide(2, jump + 0.25, patternSteps);
            if (loops)
                t.checkGlide(2, 0.25, 3);
        });
}

TEST_CASE("a tap back to the place that was just left puts the line where that is heard now")
{
    forEverySong([](PlayingSong& t, int stepsOfDelay) {
        t.play();
        t.workspace.goToPlace(1);
        t.checkHidden(1 + stepsOfDelay);
        t.checkGlide(1, 1.25 + stepsOfDelay, 2 + stepsOfDelay);
        t.workspace.goToPlace(0);
        t.checkHidden(1 + stepsOfDelay);
        t.checkGlide(0, 3.25 + 2 * stepsOfDelay, patternSteps);
    });
}

TEST_CASE("the line glides on when the place that plays is moved, and when that is undone")
{
    forEverySong([](PlayingSong& t, int) {
        t.play();
        t.checkGlide(0, 0.25, 1);
        REQUIRE(t.workspace.change(moveInOrder(0, 1)));
        t.checkGlide(1, 1.25, 4);
        t.workspace.undo();
        t.checkGlide(0, 4.25, 5);
        t.workspace.redo();
        t.checkGlide(1, 5.25, patternSteps);
        t.checkGlide(2, 0.25, 3);
    });
}

TEST_CASE("when the place that plays is deleted, the line is out of sight until the next one plays")
{
    forEverySong([](PlayingSong& t, int) {
        t.play();
        t.checkGlide(0, 0.25, 1);
        REQUIRE(t.workspace.change(removeFromOrder(0)));
        t.checkHidden(patternSteps - 1.25);
        t.checkGlide(0, 0.25, patternSteps);
        t.checkGlide(1, 0.25, 3);
    });
}

TEST_CASE("when a delete is undone while the place still plays, the line is where that is heard")
{
    forEverySong([](PlayingSong& t, int) {
        t.play();
        t.checkGlide(0, 0.25, 1);
        REQUIRE(t.workspace.change(removeFromOrder(0)));
        t.checkHidden(4);
        t.workspace.undo();
        t.checkGlide(0, 5.25, patternSteps);
        t.checkGlide(1, 0.25, 3);
    });
}

TEST_CASE("the line goes round a group in a loop, also after a move inside it")
{
    forEverySong([](PlayingSong& t, int) {
        t.workspace.setGroup(PlaceRange{0, 1});
        t.workspace.setLooping(true);
        t.play();
        for (int round = 0; round < 2; ++round) {
            t.checkGlide(0, 0.25, patternSteps);
            t.checkGlide(1, 0.25, patternSteps);
        }
        t.checkGlide(0, 0.25, 3);
        REQUIRE(t.workspace.change(moveInOrder(0, 1)));
        t.checkGlide(1, 3.25, patternSteps);
        t.checkGlide(0, 0.25, patternSteps);
        t.checkGlide(1, 0.25, 3);
    });
}

TEST_CASE("the line crosses the song in view as the one in the background plays, also past an END")
{
    forEverySong([](PlayingSong& t, int) {
        t.openOther(3);
        t.play();
        t.checkGlide(0, 0.25, 2);
        t.change();
        t.checkGlide(0, 2.25, patternSteps);
        t.checkGlide(0, 0.25, patternSteps);
        t.checkGlide(0, 0.25, 3);
        t.change();
        t.checkGlide(2, 3.25, patternSteps);
    });
}

TEST_CASE("the line glides on without a break when the song in view takes over, and then at its tempo")
{
    forEverySong([](PlayingSong& t, int stepsOfDelay) {
        t.openOther(patternSteps);
        t.play();
        t.checkGlide(0, 0.25, 1);
        t.change();
        t.workspace.togglePlay();
        const double takeover = 2 + stepsOfDelay; // The step that the engine works on ends first.
        for (double steps = 1.25; steps < takeover + 4; steps += 0.25) {
            CAPTURE(steps);
            const auto line = t.lineStep();
            REQUIRE(line);
            const double expected = steps < takeover ? steps : takeover + (steps - takeover) / 2;
            CHECK(*line == doctest::Approx(expected).epsilon(0.001));
            t.hear(0.25);
        }
    });
}
