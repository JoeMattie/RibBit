// Turns of a control by drag, wheel and arrow keys, and whatever comes in the middle of them.

#include "SynthRig.h"

#include <cmath>
#include <deque>
#include <functional>
#include <random>

using namespace iconsequence;
using test::Pointer;

namespace {
const ControlInfo& control(std::string_view id)
{
    return *std::ranges::find(controlTable(), id, &ControlInfo::id);
}

struct TurnRig : test::SynthRig {
    TurnRig() : SynthRig(controlTable(), builtInPresets()) { openPage(); }

    ControlTile& knob(std::string_view id)
    {
        REQUIRE(tile(id) != nullptr);
        return *tile(id);
    }

    void set(std::string_view id, double value) { instrument.set(control(id), value); }
    void wheel(std::string_view id, int notches) { Pointer{knob(id)}.turnWheel(notches); }

    void drag(std::string_view id, const std::vector<int>& movements)
    {
        Pointer pointer{knob(id)};
        pointer.press();
        for (const auto pixels : movements)
            pointer.moveBy(static_cast<float>(pixels), 0);
        pointer.release();
    }

    std::optional<double> stored(std::string_view id) const
    {
        const auto found = sound().controls.find(std::string{id});
        return found == sound().controls.end() ? std::nullopt : std::optional{std::get<double>(found->second)};
    }

    Workspace& workspace() { return app.workspace; }
    Editor& editor() { return app.editor; }
};

constexpr float wheelStep = Pointer::oneNotch;
constexpr int untilTurnEnds = 400; // Milliseconds. A turn by wheel or keys ends after 300.
} // namespace

TEST_CASE("a turn that Undo has overtaken never writes, so Redo stays")
{
    TurnRig rig;
    rig.drag("width", {-5});
    rig.drag("width", {5});
    REQUIRE(rig.stored("width") == 50);
    rig.wheel("width", -1);
    for (int step = 0; step < 3; ++step)
        rig.workspace().undo();
    CHECK_FALSE(rig.stored("width"));

    test::letTimeGoBy(untilTurnEnds);
    CHECK_FALSE(rig.stored("width"));
    CHECK_FALSE(rig.editor().canUndo());
    for (const auto expected : {49, 50, 49}) {
        rig.workspace().redo();
        CHECK(rig.stored("width") == expected);
    }
}

TEST_CASE("a drag past the end finds its start again when it comes back")
{
    TurnRig rig;
    for (const auto& [start, way] : {std::pair(49.9, 10), std::pair(49.9, 300), std::pair(5.1, -10),
                                     std::pair(37.9, 100), std::pair(12.3, -300), std::pair(45.0, 60)}) {
        CAPTURE(start);
        CAPTURE(way);
        rig.set("width", 20);
        rig.set("width", start);
        const auto before = rig.sound();
        rig.drag("width", {way, -way});
        CHECK(rig.sound() == before);
        rig.drag("width", {way / 2, way - way / 2, -way / 2, way / 2 - way});
        CHECK(rig.sound() == before);
        rig.workspace().undo();
        CHECK(rig.stored("width") == 20);
    }
}

TEST_CASE("a real wheel notch steps a typed Width at once, also back from an end")
{
    TurnRig rig;
    rig.set("width", 48.5);
    const auto before = rig.sound();
    REQUIRE(rig.valueOf("width") == 48.5);
    Pointer pointer{rig.knob("width")};

    const std::array expected{49.0, 50.0, 49.0, 48.5};
    for (std::size_t notch = 0; notch < expected.size(); ++notch) {
        pointer.turnWheel(notch < 2 ? 1 : -1);
        CHECK(rig.valueOf("width") == expected[notch]);
    }
    CHECK(rig.sound() == before);
    CHECK(test::undoStepsIn(rig.editor()) == 1); // Only the typed width; the round turn left none.

    rig.knob("width").letGo();
    pointer.turnWheel(3);
    CHECK(rig.valueOf("width") == 50.0);
    pointer.turnWheel(-1);
    CHECK(rig.valueOf("width") == 49.0);
    pointer.turnWheel(1);
    CHECK(rig.valueOf("width") == 50.0);
    pointer.turnWheel(1);
    CHECK(rig.valueOf("width") == 50.0);
}

TEST_CASE("batched and individual wheel packets deliver the same Width travel")
{
    for (const auto& [packet, stops] : {std::pair{wheelStep, 8.0}, std::pair{0.25f, 9.0}})
        for (const auto direction : {1.0f, -1.0f})
            for (const auto batch : {false, true}) {
                CAPTURE(packet);
                CAPTURE(direction);
                CAPTURE(batch);
                TurnRig rig;
                rig.set("width", 30.0);
                Pointer pointer{rig.knob("width")};
                if (batch) {
                    pointer.turnWheelBy(direction * 8.0f * packet);
                } else {
                    for (int notch = 0; notch < 8; ++notch)
                        pointer.turnWheelBy(direction * packet);
                }
                CHECK(rig.valueOf("width") == 30.0 + direction * stops);
            }
}

TEST_CASE("a split wheel step leaves either Width limit after clipped outward movement")
{
    struct Limit {
        double start;
        double end;
        double next;
        float outward;
    };
    const std::vector<std::vector<float>> splits{{wheelStep / 2, wheelStep / 2},
                                                {1.0f / 64.0f, 14.0f / 64.0f},
                                                {14.0f / 64.0f, 1.0f / 64.0f}};
    for (const auto& [start, end, next, outward] : {Limit{48.5, 50.0, 49.0, 1.0f}, Limit{6.125, 5.0, 6.0, -1.0f}})
        for (const auto clipped : {false, true})
            for (const auto& split : splits) {
                CAPTURE(start);
                CAPTURE(clipped);
                CAPTURE(split.front());
                TurnRig rig;
                rig.set("width", start);
                Pointer pointer{rig.knob("width")};
                pointer.turnWheelBy(outward * wheelStep);
                pointer.turnWheelBy(outward * wheelStep);
                REQUIRE(rig.valueOf("width") == end);
                if (clipped) {
                    pointer.turnWheelBy(outward * wheelStep / 2.0f);
                    CHECK(rig.valueOf("width") == end);
                }
                for (const auto piece : split)
                    pointer.turnWheelBy(-outward * piece);
                CHECK(rig.valueOf("width") == next);
            }
}

TEST_CASE("rounded 0.25 wheel packets keep their extra Width travel however they are split")
{
    const std::vector<std::vector<float>> partitions{{0.25f},
                                                     {0.125f, 0.125f},
                                                     {1.0f / 64.0f, wheelStep},
                                                     {wheelStep, 1.0f / 64.0f},
                                                     {1.0f / 128.0f, wheelStep, 1.0f / 128.0f}};
    for (const auto direction : {1.0f, -1.0f})
        for (const auto& packets : partitions) {
            CAPTURE(direction);
            CAPTURE(packets.front());
            TurnRig rig;
            const auto typed = direction > 0 ? 48.5 : 6.125;
            const auto limit = direction > 0 ? 50.0 : 5.0;
            rig.set("width", typed);
            Pointer pointer{rig.knob("width")};
            pointer.turnWheelBy(direction * 2.0f * wheelStep);
            REQUIRE(rig.valueOf("width") == limit);
            for (const auto packet : packets)
                pointer.turnWheelBy(-direction * packet);
            // One step would leave the limit at the adjacent stop. The extra 1/15 step reaches the typed value.
            CHECK(rig.valueOf("width") == typed);
        }
}

TEST_CASE("repeated 15/64 wheel steps reach the same Width stops however they are split")
{
    struct Limit {
        double start;
        double end;
        float outward;
        std::array<double, 3> inwardStops;
    };
    const std::array limits{Limit{48.5, 50.0, 1.0f, {49.0, 48.5, 48.0}},
                            Limit{6.125, 5.0, -1.0f, {6.0, 6.125, 6.25}}};
    const std::vector<std::vector<float>> partitions{{wheelStep},
                                                     {1.0f / 64.0f, 14.0f / 64.0f},
                                                     {14.0f / 64.0f, 1.0f / 64.0f}};
    for (const auto& [start, end, outward, inwardStops] : limits)
        for (const auto& packets : partitions) {
            CAPTURE(start);
            CAPTURE(packets.front());
            TurnRig rig;
            rig.set("width", start);
            Pointer pointer{rig.knob("width")};
            pointer.turnWheelBy(outward * wheelStep);
            pointer.turnWheelBy(outward * wheelStep);
            REQUIRE(rig.valueOf("width") == end);
            pointer.turnWheelBy(outward * wheelStep / 2.0f);
            REQUIRE(rig.valueOf("width") == end);
            for (const auto stop : inwardStops) {
                CAPTURE(stop);
                for (const auto packet : packets)
                    pointer.turnWheelBy(-outward * packet);
                CHECK(rig.valueOf("width") == stop);
            }
        }
}

TEST_CASE("a 0.50 wheel reversal reaches the same Width however the batch is split")
{
    struct Reversal {
        double start;
        float outward;
        double afterThree;
    };
    const std::array reversals{Reversal{47.5, 1.0f, 50.0}, Reversal{6.5, -1.0f, 5.0},
                               Reversal{30.5, 1.0f, 33.0}, Reversal{30.5, -1.0f, 28.0}};
    const std::vector<std::vector<float>> partitions{{0.5f},
                                                     {1.0f / 32.0f, 15.0f / 32.0f},
                                                     {15.0f / 32.0f, 1.0f / 32.0f},
                                                     {0.25f, 0.25f}};
    for (const auto& [start, outward, afterThree] : reversals)
        for (const auto& packets : partitions) {
            CAPTURE(start);
            CAPTURE(outward);
            CAPTURE(packets.front());
            TurnRig rig;
            rig.set("width", start);
            Pointer pointer{rig.knob("width")};
            for (int notch = 0; notch < 3; ++notch)
                pointer.turnWheelBy(outward * wheelStep);
            REQUIRE(rig.valueOf("width") == afterThree);
            for (const auto packet : packets)
                pointer.turnWheelBy(-outward * packet);
            CHECK(rig.valueOf("width") == start);
        }
}

TEST_CASE("signed fractions retain their travel across wheel direction changes")
{
    constexpr float fraction = 1.0f / 64.0f;
    for (const auto direction : {1.0f, -1.0f}) {
        CAPTURE(direction);
        TurnRig rig;
        rig.set("width", 30.5);
        const auto before = rig.sound();
        Pointer pointer{rig.knob("width")};
        pointer.turnWheelBy(direction * 0.25f);
        CHECK(rig.valueOf("width") == (direction > 0 ? 31.0 : 30.0));
        pointer.turnWheelBy(-direction * fraction);
        CHECK(rig.valueOf("width") == (direction > 0 ? 31.0 : 30.0));
        pointer.turnWheelBy(-direction * fraction);
        CHECK(rig.valueOf("width") == 30.5);
        pointer.turnWheelBy(-direction * (wheelStep - fraction));
        CHECK(rig.sound() == before);
        CHECK(test::undoStepsIn(rig.editor()) == 1);
    }
}

TEST_CASE("splitting a wheel move at a midpoint does not change which Width stop is selected")
{
    for (const auto direction : {1.0f, -1.0f}) {
        CAPTURE(direction);
        const auto start = direction > 0 ? 10.0 : 11.0;
        TurnRig intact;
        intact.set("width", start);
        Pointer{intact.knob("width")}.turnWheelBy(direction * wheelStep / 2.0f);
        const auto atHalf = intact.valueOf("width");

        TurnRig split;
        split.set("width", start);
        Pointer pointer{split.knob("width")};
        pointer.turnWheelBy(direction / 64.0f);
        pointer.turnWheelBy(direction * (wheelStep / 2.0f - 1.0f / 64.0f));
        CHECK(split.valueOf("width") == atHalf);
        pointer.turnWheelBy(direction / 64.0f);
        CHECK(split.valueOf("width") == (direction > 0 ? 11.0 : 10.0));
    }
}

TEST_CASE("a turn that is back at its start has left nothing behind, already before it ends")
{
    const auto byWheel = [](std::string_view id) {
        return [id](TurnRig& rig, int direction) { rig.wheel(id, direction); };
    };
    const auto byKey = [](TurnRig& rig, int direction) {
        const auto code = direction > 0 ? juce::KeyPress::upKey : juce::KeyPress::downKey;
        CHECK(rig.knob("width").keyPressed(juce::KeyPress{code}));
    };
    const std::vector<std::pair<std::string_view, std::function<void(TurnRig&, int direction)>>> ways{
        {"wheel", byWheel("width")}, {"key", byKey}, {"wheel, control without steps", byWheel("cutoff")}};
    for (const auto& [name, turn] : ways) {
        CAPTURE(name);
        TurnRig rig;
        rig.set("glide_time", 4);
        const auto before = rig.sound();
        const auto thereAndBack = [&, &move = turn] {
            move(rig, -1);
            CHECK(rig.sound() != before);
            move(rig, 1);
            CHECK(rig.sound() == before);
        };

        thereAndBack();
        rig.workspace().undo(); // Takes back the edit before.
        CHECK(rig.sound().controls.empty());
        test::letTimeGoBy(untilTurnEnds);
        CHECK_FALSE(rig.editor().canUndo());
        rig.workspace().redo();
        CHECK(rig.sound() == before);

        thereAndBack();
        rig.instrument.setDrum(true);
        test::letTimeGoBy(untilTurnEnds);
        CHECK(test::undoStepsIn(rig.editor()) == 2);
    }
}

TEST_CASE("everything that comes in the middle of a turn ends it")
{
    struct Interruption {
        std::string_view name;
        std::function<void(TurnRig&)> happens;
        double width; // Afterwards, and one notch lower.
        double lower;
        int steps;
    };
    const auto narrow = std::ranges::find_if(builtInPresets(), [](const Preset& preset) {
        const auto width = preset.sound.controls.find("width");
        return width != preset.sound.controls.end() && width->second == ControlValue{12.5};
    });
    REQUIRE(narrow != builtInPresets().end());
    const auto openAnother = [](TurnRig& rig) {
        auto song = makeNewSong();
        song.instruments = {builtInPresets().front().sound};
        REQUIRE(rig.workspace().openSong(song).ok());
    };
    const std::vector<Interruption> interruptions{
        {"Undo", [](TurnRig& rig) { rig.workspace().undo(); }, 50, 49, 2},
        {"Undo and Redo", [](TurnRig& rig) { rig.workspace().undo(), rig.workspace().redo(); }, 48, 47, 3},
        {"Drum", [](TurnRig& rig) { rig.instrument.setDrum(true); }, 48, 47, 4},
        {"wheel on another control", [](TurnRig& rig) { rig.wheel("cutoff", -1); }, 48, 47, 4},
        {"drag of another control", [](TurnRig& rig) { rig.drag("cutoff", {-20}); }, 48, 47, 4},
        {"a choice", [](TurnRig& rig) { rig.set("lfo_shape", 1); }, 48, 47, 4},
        {"another sound", [&](TurnRig& rig) { rig.instrument.load(narrow->sound); }, 12.5, 12, 4},
        {"another instrument", [](TurnRig& rig) { rig.workspace().setInstrument(InstrumentNumber{2}); }, 50, 49, 3},
        {"another song", openAnother, 50, 49, 0},
        {"another page", [](TurnRig& rig) { rig.openPage(); }, 48, 47, 3}};

    for (const auto& interruption : interruptions)
        for (const auto turnsOn : {false, true}) {
            CAPTURE(interruption.name);
            CAPTURE(turnsOn);
            TurnRig rig;
            rig.instrument.addCopy();
            rig.instrument.open(1);
            rig.set("glide_time", 4);
            rig.settle();
            rig.wheel("width", -2);
            REQUIRE(rig.stored("width") == 48);
            interruption.happens(rig);
            CHECK(rig.valueOf("width") == interruption.width);

            if (turnsOn) {
                rig.wheel("width", -1);
                CHECK(rig.valueOf("width") == interruption.lower);
                rig.workspace().undo();
            } else {
                const auto song = rig.editor().snapshot();
                test::letTimeGoBy(untilTurnEnds);
                CHECK(rig.editor().snapshot() == song);
            }
            CHECK(rig.valueOf("width") == interruption.width);
            CHECK(test::undoStepsIn(rig.editor()) == interruption.steps);
        }
}

TEST_CASE("Undo that takes a box away ends the drag and the typing in it, and Redo stays")
{
    struct Case {
        std::string_view held, other;
        double without, with; ///< Of the other control. The box is there only with the second one.
        float down;           ///< The way of the drag, because each control starts at another place.
    };
    const std::vector<Case> cases{
        {"width", "waveform", static_cast<double>(Waveform::hiss), static_cast<double>(Waveform::pulse), 20},
        {"arpeggio_3", "arpeggio", 0, 1, -20},
        {"lfo_hz", "lfo_sync", 1, 0, 20}};
    for (const auto& [held, other, without, with, down] : cases)
        for (const bool isTyping : {false, true})
            for (const bool hasPageHeard : {false, true}) {
                CAPTURE(held);
                CAPTURE(isTyping);
                CAPTURE(hasPageHeard);
                TurnRig rig;
                rig.set(other, without);
                rig.set(other, with);
                rig.settle();
                auto& box = rig.knob(held);
                Pointer finger{box};
                if (isTyping) {
                    box.startTyping("3");
                } else {
                    const double start = rig.valueOf(held);
                    finger.press();
                    finger.moveBy(0, down);
                    REQUIRE(rig.valueOf(held) != start);
                    rig.workspace().undo(); // The drag so far.
                    REQUIRE(rig.valueOf(held) == start);
                }
                rig.settle();
                REQUIRE(rig.tile(held) == &box);
                REQUIRE(box.isHeld());

                rig.workspace().undo();
                REQUIRE(rig.valueOf(other) == without);
                const auto song = rig.editor().snapshot();
                if (hasPageHeard)
                    rig.settle();
                if (rig.tile(held) != nullptr) {
                    if (isTyping) {
                        box.letGo(); // As when the field loses the keyboard. What is in it counts otherwise.
                    } else {
                        finger.moveBy(0, down);
                        finger.release();
                    }
                }
                rig.settle();
                CHECK(rig.editor().snapshot() == song);
                CHECK(rig.editor().canRedo());
                if (const auto* boxNow = rig.tile(held)) {
                    CHECK_FALSE(boxNow->isHeld());
                    CHECK_FALSE(boxNow->isTyping());
                    CHECK_FALSE(boxNow->isEnabled());
                } else {
                    CHECK(held == "lfo_hz"); // Its place is for the length in steps now.
                }
            }
}

TEST_CASE("another instrument and another song end a drag of a box and the typing in it")
{
    auto withSameSound = makeNewSong();
    withSameSound.instruments = {builtInPresets().front().sound};
    SongAside aside;
    const std::vector<std::pair<std::string_view, std::function<void(TurnRig&)>>> others{
        {"another instrument", [](TurnRig& rig) { rig.workspace().setInstrument(InstrumentNumber{2}); }},
        {"another song", [&](TurnRig& rig) { REQUIRE(rig.workspace().openSong(withSameSound).ok()); }},
        {"the other of two songs", [&](TurnRig& rig) {
             aside = SongAside{withSameSound};
             rig.workspace().swapSong(aside);
         }}};
    for (const auto& [name, happens] : others)
        for (const bool isTyping : {false, true}) {
            CAPTURE(name);
            CAPTURE(isTyping);
            TurnRig rig;
            rig.instrument.addCopy();
            rig.instrument.open(1);
            rig.settle();
            auto& box = rig.knob("width");
            Pointer finger{box};
            if (isTyping) {
                box.startTyping("3");
            } else {
                finger.press();
                finger.moveBy(-10, 0);
                REQUIRE(rig.stored("width") == 48);
            }
            REQUIRE(box.isHeld());

            happens(rig);
            rig.settle();
            REQUIRE(&rig.knob("width") == &box);
            CHECK_FALSE(box.isHeld());
            CHECK_FALSE(box.isTyping());
            CHECK(box.isEnabled());
            const auto song = rig.editor().snapshot();
            finger.moveBy(-10, 0);
            finger.release();
            rig.settle();
            CHECK(rig.editor().snapshot() == song);
            CHECK_FALSE(rig.stored("width"));
        }
}

TEST_CASE("only a real movement begins a turn, and without one the turn of another control goes on")
{
    using Act = std::function<void(TurnRig&, Pointer& heldFinger)>;
    const std::vector<std::pair<std::string_view, Act>> withoutMovement{
        {"release", [](TurnRig&, Pointer& finger) { finger.release(); }},
        {"movement that is neither up nor down", [](TurnRig&, Pointer& finger) { finger.moveBy(5, 5); }},
        {"wheel", [](TurnRig& rig, Pointer&) { rig.wheel("tune", 0); }},
        {"press", [](TurnRig& rig, Pointer&) { Pointer{rig.knob("tune")}.press(); }},
        {"tap", [](TurnRig& rig, Pointer&) { Pointer{rig.knob("tune")}.tap(); }}};
    for (const auto& [name, act] : withoutMovement) {
        CAPTURE(name);
        TurnRig rig;
        Pointer finger{rig.knob("width")};
        finger.press();
        finger.moveBy(-10, 0);
        rig.wheel("cutoff", -1);
        act(rig, finger);
        rig.wheel("cutoff", -1);
        rig.workspace().undo();
        CHECK_FALSE(rig.stored("cutoff"));
        CHECK(rig.stored("width") == 48);
        CHECK(test::undoStepsIn(rig.editor()) == 1);
    }

    TurnRig rig;
    Pointer finger{rig.knob("width")};
    finger.press();
    finger.moveBy(-10, 0);
    rig.wheel("cutoff", -1);
    finger.releaseAfter(-5, 0); // This is one, although it comes with the release.
    CHECK(rig.stored("width") == 47);
    rig.workspace().undo();
    CHECK(rig.stored("width") == 48);
    CHECK(rig.stored("cutoff"));
    CHECK(test::undoStepsIn(rig.editor()) == 2);
}

// Random turns against a simple model

namespace {
constexpr double pixelsForStep = 5;
constexpr double pixelsForRange = 220; // Of a control without steps.
constexpr double notch = 0.03;
constexpr double key = 0.01;

bool isAlike(std::optional<double> one, std::optional<double> other)
{
    return one.has_value() == other.has_value() && (!one || std::abs(*one - *other) <= 1e-6 * std::abs(*other));
}

struct Setting {
    std::optional<double> stored;

    bool operator==(const Setting& other) const { return isAlike(stored, other.stored); }
};

struct SoundInModel {
    std::array<Setting, 2> settings;
    bool isDrum = false;

    bool operator==(const SoundInModel&) const = default;
};

// Two controls, Drum and the history. What a turn gives is worked out anew from its start and its way.
class Model {
public:
    Model(const ControlInfo& withSteps, const ControlInfo& without) : infos{&withSteps, &without}
    {
        if (withSteps.scale == ControlScale::stops)
            steps.assign(withSteps.stops.begin(), withSteps.stops.end());
        else
            for (double step = withSteps.lowest; step <= withSteps.highest; ++step)
                steps.push_back(step);
    }

    const SoundInModel& sound() const { return now; }
    bool isTurning() const { return turn.has_value(); }
    bool canUndo() const { return at > 0 || now != history[at]; }
    bool canRedo() const { return at + 1 < history.size() && now == history[at]; }

    void endTurn()
    {
        turn.reset();
        if (now == history[at])
            return;
        history.resize(at + 1);
        history.push_back(now);
        if (constexpr std::size_t mostSteps = EditorOptions{}.mostUndoSteps; history.size() > mostSteps + 1)
            history.pop_front();
        at = history.size() - 1;
    }

    void endTurnOf(std::size_t control)
    {
        if (turn && turn->control == control)
            endTurn();
    }

    void set(std::size_t control, double value)
    {
        if (value == shown(control))
            return; // That is no edit, so a turn goes on.
        endTurn();
        now.settings[control].stored = value;
        endTurn();
    }

    void switchDrum()
    {
        endTurn();
        now.isDrum = !now.isDrum;
        endTurn();
    }

    void undo()
    {
        endTurn();
        now = history[at > 0 ? --at : at];
    }

    void redo()
    {
        endTurn();
        now = history[at + 1 < history.size() ? ++at : at];
    }

    // The way is in steps, or in parts of the whole range of a control that has none.
    void move(std::size_t control, bool isDrag, double distance)
    {
        if (turn && (turn->control != control || turn->isDrag != isDrag))
            endTurn();
        if (!turn)
            turn = Turn{control, isDrag, now.settings[control], shown(control)};
        turn->way += distance;
        const auto value = control == 0 ? step() : amount();
        now.settings[control] = value == turn->value ? turn->before : Setting{value};
    }

private:
    struct Turn {
        std::size_t control;
        bool isDrag;
        Setting before;
        double value;
        double way = 0;
    };

    double shown(std::size_t control) const
    {
        return now.settings[control].stored.value_or(infos[control]->defaultValue);
    }

    // Only a drag can go past an end and has to come back from there.
    double step()
    {
        const auto last = static_cast<double>(steps.size() - 1);
        const auto atOrAbove = std::ranges::lower_bound(steps, turn->value) - steps.begin();
        const auto above = static_cast<double>(atOrAbove);
        const auto isBetween = steps[static_cast<std::size_t>(atOrAbove)] != turn->value;
        const auto below = isBetween ? above - 1 : above;
        if (!turn->isDrag)
            turn->way = std::clamp(turn->way, -above, last - below);
        const auto done = isBetween && std::abs(turn->way) < 1 - 1e-6 ? 0 : std::round(turn->way);
        if (done == 0)
            return turn->value;
        const auto reached = std::clamp((done > 0 ? below : above) + done, 0.0, last);
        return steps[static_cast<std::size_t>(reached)];
    }

    double amount()
    {
        const auto& info = *infos[1];
        const auto start = positionOf(info, turn->value);
        turn->way = std::clamp(turn->way, -start, 1 - start);
        return std::abs(turn->way) < 1e-6 ? turn->value : valueAt(info, start + turn->way);
    }

    std::array<const ControlInfo*, 2> infos;
    std::vector<double> steps;
    std::deque<SoundInModel> history{SoundInModel{}};
    std::size_t at = 0;
    SoundInModel now;
    std::optional<Turn> turn;
};

class RandomTurns {
public:
    RandomTurns(std::string_view withSteps, std::string_view without, unsigned seed, bool shouldWait)
        : ids{withSteps, without}, dice(seed), waits(shouldWait), model(control(withSteps), control(without))
    {
    }

    void doSomething()
    {
        const auto which = static_cast<std::size_t>(pick(2));
        switch (pick(waits ? 9 : 8)) {
        case 0:
        case 1:
        case 2:
            drag(which);
            break;
        case 3:
        case 4:
            for (int times = 1 + pick(4); times > 0; --times)
                turnWheel(which, sign() * (1 + pick(3)));
            break;
        case 5:
            for (int times = 1 + pick(4); times > 0; --times)
                pressKey(which, sign());
            break;
        case 6:
        case 7:
            comeInBetween();
            break;
        case 8:
            log += " wait";
            test::letTimeGoBy(untilTurnEnds);
            model.endTurn();
            break;
        }
        // Only then, because the time may be up on a slow computer.
        if (!model.isTurning())
            rig.settle();
        check();
    }

    void checkHistory()
    {
        for (const auto isBackwards : {true, false})
            while (isBackwards ? model.canUndo() : model.canRedo())
                goThroughHistory(isBackwards);
    }

private:
    int pick(int count) { return static_cast<int>(dice() % static_cast<unsigned>(count)); }
    int sign() { return pick(2) == 0 ? -1 : 1; }

    void drag(std::size_t which)
    {
        constexpr std::array ways{1, 2, 3, 4, 5, 5, 7, 11, 15, 40, 300};
        const auto isBack = pick(3) == 0;
        log += " drag " + std::string{ids[which]};
        Pointer pointer{rig.knob(ids[which])};
        pointer.press();
        model.endTurnOf(which);
        const auto move = [&](int pixels) {
            log += " " + std::to_string(pixels);
            pointer.moveBy(static_cast<float>(pixels), 0);
            model.move(which, true, pixels / (which == 0 ? pixelsForStep : pixelsForRange));
            check();
        };
        int total = sign() * (4 + pick(30)); // Less than 4 is a tap.
        move(total);
        for (int more = pick(7); more > 0; --more) {
            const auto pixels = sign() * ways[static_cast<std::size_t>(pick(static_cast<int>(ways.size())))];
            move(pixels);
            total += pixels;
            if (pick(12) == 0)
                comeInBetween();
            if (pick(12) == 0)
                turnWheel(1 - which, sign());
        }
        if (isBack && total != 0)
            move(-total);
        pointer.release();
        model.endTurnOf(which);
    }

    void turnWheel(std::size_t which, int notches)
    {
        log += " wheel " + std::string{ids[which]} + " " + std::to_string(notches);
        rig.wheel(ids[which], notches);
        model.move(which, false, which == 0 ? notches : notches * notch);
        check();
    }

    void pressKey(std::size_t which, int direction)
    {
        log += " key " + std::string{ids[which]} + " " + std::to_string(direction);
        const auto code = direction > 0 ? juce::KeyPress::upKey : juce::KeyPress::downKey;
        CHECK(rig.knob(ids[which]).keyPressed(juce::KeyPress{code}));
        model.move(which, false, which == 0 ? direction : direction * key);
        check();
    }

    void comeInBetween()
    {
        switch (pick(4)) {
        case 0:
        case 1:
            for (int times = 1 + pick(3); times > 0; --times)
                goThroughHistory(true);
            break;
        case 2:
            goThroughHistory(false);
            break;
        case 3:
            if (pick(2) == 0) {
                log += " drum";
                rig.instrument.setDrum(!rig.instrument.isDrum());
                model.switchDrum();
            } else {
                set(static_cast<std::size_t>(pick(2)));
            }
            break;
        }
        check();
    }

    // To an end, to something that is no step, or anywhere.
    void set(std::size_t which)
    {
        const auto& info = control(ids[which]);
        const auto range = info.highest - info.lowest;
        const std::array values{info.lowest, info.highest, info.lowest + 0.002 * range, info.highest - 0.002 * range,
                                info.lowest + 0.73 * range, info.lowest + 0.161 * range, info.defaultValue};
        const auto wanted = values[static_cast<std::size_t>(pick(static_cast<int>(values.size())))];
        const auto value = std::get<double>(toStore(info, wanted)); // Tune takes whole numbers only.
        log += " set " + std::string{ids[which]} + " " + std::to_string(value);
        rig.set(ids[which], value);
        model.set(which, value);
    }

    void goThroughHistory(bool isBackwards)
    {
        log += isBackwards ? " undo" : " redo";
        if (isBackwards) {
            rig.workspace().undo();
            model.undo();
        } else {
            rig.workspace().redo();
            model.redo();
        }
        check();
    }

    void check()
    {
        CAPTURE(log);
        const auto& expected = model.sound();
        for (const std::size_t which : {0u, 1u}) {
            CAPTURE(ids[which]);
            CAPTURE(rig.stored(ids[which]).value_or(-1));
            CAPTURE(expected.settings[which].stored.value_or(-1));
            REQUIRE(isAlike(rig.stored(ids[which]), expected.settings[which].stored));
        }
        REQUIRE(rig.sound().isDrum == expected.isDrum);
        REQUIRE(rig.editor().canUndo() == model.canUndo());
        REQUIRE(rig.editor().canRedo() == model.canRedo());
    }

    std::array<std::string_view, 2> ids;
    std::mt19937 dice;
    bool waits;
    TurnRig rig;
    Model model;
    std::string log;
};
} // namespace

TEST_CASE("random turns with anything in between do what a simple model does")
{
    using Ids = std::pair<std::string_view, std::string_view>;
    for (const auto& [withSteps, without] : {Ids{"width", "cutoff"}, Ids{"tune", "glide_time"}})
        for (unsigned seed = 0; seed < 25; ++seed) {
            CAPTURE(withSteps);
            CAPTURE(seed);
            RandomTurns turns(withSteps, without, seed, seed < 2);
            for (int action = 0; action < 60; ++action)
                turns.doSomething();
            turns.checkHistory();
        }
}
