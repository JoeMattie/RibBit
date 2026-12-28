// What one notch of the mouse wheel does to each control of the Synth panel. More about Width is in WidthTest.cpp and
// TurnTest.cpp.

#include "SynthRig.h"
#include "synth/ToText.h"

#include <array>
#include <set>
#include <vector>

using namespace iconsequence;
using test::Pointer;

namespace {
const ControlInfo& control(std::string_view id)
{
    return *std::ranges::find(controlTable(), id, &ControlInfo::id);
}

struct PanelRig : test::SynthRig {
    PanelRig() : SynthRig(controlTable(), builtInPresets()) { openPage(); }

    ControlTile& knob(std::string_view id)
    {
        REQUIRE(tile(id) != nullptr);
        return *tile(id);
    }
    void set(std::string_view id, double value)
    {
        instrument.set(control(id), value);
        settle();
    }
    void turn(std::string_view id, int notches)
    {
        Pointer{knob(id)}.turnWheel(notches);
        settle();
    }
    // The next movement is a run of its own.
    void rest(std::string_view id) { knob(id).letGo(); }
    juce::String text(std::string_view id) const { return instrument.text(control(id)); }
    void undo()
    {
        app.workspace.undo();
        settle();
    }
};

constexpr std::array percents{"sub_level", "resonance", "sustain", "lfo_amount", "pan"};
constexpr auto oneNotch = Pointer::oneNotch;
} // namespace

TEST_CASE("one notch of the wheel changes every percent of the panel by exactly 1, over its whole range")
{
    for (const auto* id : percents) {
        CAPTURE(id);
        PanelRig rig;
        const auto& info = control(id);
        rig.set(id, info.lowest);
        for (double percent = info.lowest + 1; percent <= info.highest; ++percent) {
            rig.turn(id, 1);
            CHECK(rig.valueOf(id) == percent);
        }
        for (double percent = info.highest - 1; percent >= info.lowest; --percent) {
            rig.turn(id, -1);
            CHECK(rig.valueOf(id) == percent);
        }
    }
}

TEST_CASE("one notch from between two whole percents goes to the next one, and the notch after that by 1")
{
    struct Way {
        double start;
        int notch;
        double next;
    };
    const std::vector<Way> ways{{37.4, 1, 38}, {37.4, -1, 37}, {99.6, 1, 100}, {0.3, -1, 0}};
    for (const auto* id : percents)
        for (const auto& [start, notch, next] : ways) {
            CAPTURE(id);
            CAPTURE(start);
            CAPTURE(notch);
            PanelRig rig;
            rig.set(id, start);
            rig.turn(id, notch);
            CHECK(rig.valueOf(id) == next);
            rig.turn(id, -notch);
            CHECK(rig.valueOf(id) == next - notch);
        }
    PanelRig rig;
    rig.set("pan", -37.4);
    rig.turn("pan", 1);
    CHECK(rig.valueOf("pan") == -37);
    rig.turn("pan", -1);
    CHECK(rig.valueOf("pan") == -38);
}

TEST_CASE("one notch changes each other control of the panel by one step, or by its larger one")
{
    struct Notch {
        const char* id;
        double start;
        juce::String after;
    };
    const std::vector<Notch> notches{// By 1, or by one step.
                                     {"tune", 0, "+1 st"},
                                     {"fine_tune", 0, "+1 ct"},
                                     {"sub_octave", 1, "2 oct"},
                                     {"width", 30, "31%"},
                                     {"arpeggio_2", 0, "+1 st"},
                                     {"arpeggio_3", 0, "+1 st"},
                                     {"arpeggio_4", 0, "+1 st"},
                                     {"arpeggio_5", -25, "-24 st"},
                                     // The next one in the list.
                                     {"arpeggio_speed", 0, toText(controlInfo(Control::arpeggioSpeed).choices[1].name)},
                                     {"filter_type", 0, "Band"},
                                     {"lfo_shape", 0, "Ramp"},
                                     {"lfo_target", 0, "Cutoff"},
                                     // By 3% of the way of the knob.
                                     {"cutoff", 1000, "1.23 kHz"},
                                     {"glide_time", 1, "1.13 steps"},
                                     {"sweep_time", 200, "246 ms"},
                                     {"attack", 100, "129 ms"},
                                     {"decay", 300, "369 ms"},
                                     {"release", 50, "61.5 ms"},
                                     {"length_ms", 1000, "1.23 s"},
                                     {"lfo_hz", 5, "5.98 Hz"},
                                     {"sweep_to_pitch", 0, "+0.01 st"},
                                     {"sweep_to_cutoff", 0, "+0.48 oct"},
                                     {"volume", 1, "+0.7 dB"},
                                     {"sound_volume", 1, "+0.7 dB"},
                                     // These two come last, because each takes the place of another one.
                                     {"length_sync", 0, "On"},
                                     {"length_steps", 21, "6 steps"},
                                     {"lfo_sync", 0, "On"},
                                     {"lfo_steps", 5, "3 steps"}};
    PanelRig rig;
    rig.instrument.setArpeggiator(true);
    rig.settle();
    std::set<std::string_view> seen(percents.begin(), percents.end());
    for (const auto& [id, start, after] : notches) {
        CAPTURE(id);
        seen.insert(id);
        rig.set(id, start);
        rig.turn(id, 1);
        CHECK(rig.text(id) == after);
    }
    // Somebody has to decide about each new control.
    for (const auto& info : controlTable()) {
        CAPTURE(info.id);
        CHECK((info.hidden || info.choicesInView || seen.contains(info.id)));
    }
}

TEST_CASE("one run of the wheel over a percent is one undo step, and none when it comes back to its start")
{
    for (const auto* id : percents) {
        CAPTURE(id);
        PanelRig rig;
        rig.set(id, 50);
        const auto steps = test::undoStepsIn(rig.app.editor);
        rig.turn(id, 3);
        rig.turn(id, -1);
        rig.rest(id);
        rig.turn(id, 1);
        CHECK(rig.valueOf(id) == 53);
        rig.undo();
        CHECK(rig.valueOf(id) == 52);
        rig.undo();
        CHECK(rig.valueOf(id) == 50);

        rig.rest(id);
        rig.turn(id, 2);
        rig.turn(id, -2);
        rig.rest(id);
        CHECK(rig.valueOf(id) == 50);
        CHECK(test::undoStepsIn(rig.app.editor) == steps);
    }
}

TEST_CASE("at its end a percent stays, and one notch back changes it at once")
{
    for (const auto* id : percents)
        for (const int outward : {1, -1}) {
            CAPTURE(id);
            CAPTURE(outward);
            PanelRig rig;
            const auto end = outward > 0 ? control(id).highest : control(id).lowest;
            rig.set(id, end);
            const auto steps = test::undoStepsIn(rig.app.editor);
            rig.turn(id, 3 * outward);
            CHECK(rig.valueOf(id) == end);
            CHECK(test::undoStepsIn(rig.app.editor) == steps);
            rig.turn(id, -outward);
            CHECK(rig.valueOf(id) == end - outward);
        }
}

TEST_CASE("48 points of a trackpad change a percent by 1, and what runs on after the fingers does not count")
{
    for (const auto* id : percents) {
        CAPTURE(id);
        PanelRig rig;
        rig.set(id, 50);
        Pointer pointer{rig.knob(id)};
        constexpr float twelvePoints = 12 * 0.5f / 256.0f; // As JUCE reports them.
        for (const auto expected : {50, 50, 50, 51, 51, 51, 51, 52}) {
            pointer.turnWheelBy(twelvePoints);
            CHECK(rig.valueOf(id) == expected);
        }
        pointer.turnWheel({0.0f, 5 * oneNotch, false, true, true});
        CHECK(rig.valueOf(id) == 52);
    }
}

TEST_CASE("Shift and a wheel to the side do the same on the panel as over every other value")
{
    constexpr auto shift = juce::ModifierKeys::shiftModifier, none = juce::ModifierKeys::noModifiers;
    struct Way {
        const char* name;
        int keys;
        float x, y; // As JUCE reports one notch. To the right is negative.
    };
    const std::vector<Way> ways{{"Shift on Windows", shift, 0.0f, oneNotch},
                                {"Shift on a Mac", shift, oneNotch, 0.0f},
                                {"to the right", none, -oneNotch, 0.0f}};
    for (const auto* id : {"sustain", "tune"})
        for (const auto& way : ways) {
            CAPTURE(id);
            CAPTURE(way.name);
            PanelRig rig;
            rig.set(id, 20);
            Pointer{rig.knob(id)}.turnWheel({way.x, way.y, false, false, false}, way.keys);
            CHECK(rig.valueOf(id) == 21);
            Pointer{rig.knob(id)}.turnWheel({way.x, way.y, true, false, false}, way.keys); // Reversed, as pages scroll.
            CHECK(rig.valueOf(id) == 20);
        }
}

TEST_CASE("after the wheel, the arrow keys go on from the percent that it reached, and the wheel from theirs")
{
    PanelRig rig;
    rig.set("sustain", 40);
    auto& knob = rig.knob("sustain");
    rig.turn("sustain", 1);
    CHECK(knob.keyPressed(juce::KeyPress{juce::KeyPress::upKey, juce::ModifierKeys::shiftModifier, 0}));
    CHECK(rig.valueOf("sustain") == doctest::Approx(41.1));
    rig.turn("sustain", 1);
    CHECK(rig.valueOf("sustain") == 42);
    CHECK(knob.keyPressed(juce::KeyPress{juce::KeyPress::downKey}));
    CHECK(rig.valueOf("sustain") == 41);
}

#if JUCE_MAC
TEST_CASE("a Mac reports an ordinary wheel by its speed, and each notch is one step all the same")
{
    for (const auto* id : {"sustain", "tune", "width"}) {
        CAPTURE(id);
        PanelRig rig;
        rig.set(id, 20);
        Pointer pointer{rig.knob(id)};
        double expected = 20;
        for (const auto reported : {0.004f, 0.04f, 0.4f, 2.0f}) {
            pointer.turnWheel({0.0f, reported, false, false, false});
            ++expected;
            CHECK(rig.valueOf(id) == expected);
        }
    }
}
#endif
