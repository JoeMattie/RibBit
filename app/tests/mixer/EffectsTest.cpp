// The sends of the tracks and the settings of the effects, in both parts of the mixer.

#include "FaderMouse.h"
#include "MixerRig.h"

using namespace iconsequence;
using test::FaderMouse;
using test::MixerRig;

namespace {
struct EffectsRig : MixerRig {
    const Effect& effect(int place) const { return app.editor.song().effects[static_cast<std::size_t>(place - 1)]; }
    const Delay& delay(int place = 1) const { return std::get<Delay>(effect(place)); }
    const Reverb& reverb(int place = 1) const { return std::get<Reverb>(effect(place)); }
    int sent(int track, int place) const
    {
        return settings(track - 1).sends[static_cast<std::size_t>(place - 1)].value();
    }

    juce::Button& plus(int place) { return test::find(*panel, "Add an effect to FX " + juce::String(place)); }
    juce::Button& remove(int place) { return test::find(*panel, "Remove FX " + juce::String(place)); }
    juce::Button& onButton(int place) { return test::find(*panel, "FX " + juce::String(place) + " on"); }
    void press(juce::Button& button)
    {
        button.onClick();
        deliverChanges();
    }
};

const juce::StringArray settingNames{"Left", "Right", "Repeats", "High cut", "Tape", "Duck", "Volume"};
const juce::StringArray reverbSettingNames{"Length", "Gap", "Low cut", "High cut", "Shimmer", "Duck", "Volume"};
const juce::StringArray compressorSettingNames{"Threshold", "Ratio", "Attack", "Release",
                                               "Gain",      "Mix",   "Sidechain"};
const juce::StringArray tubeDriveSettingNames{"Drive", "Tone", "Clean bass", "Volume"};
const juce::StringArray ampSettingNames{"Gain", "Bass", "Mid", "Sweet spot", "Treble", "Volume"};
const juce::StringArray fuzzSettingNames{"Drive", "Fuzz", "Octave", "Tone", "Starve", "Volume"};
const juce::StringArray crusherSettingNames{"Bits", "Rate", "Jitter", "Tone", "Clean bass", "Volume"};
const juce::StringArray distortionSettingNames{"Gain", "Bass", "Treble", "Scoop", "Sweet spot", "Magic", "Speed",
                                               "Volume"};
const juce::StringArray pumperSettingNames{"Depth", "Attack", "Hold",      "Release",
                                           "Shape", "Shift",  "Sidechain", "Bass only"}; // Beside Speed.
const juce::StringArray gateSettingNames{"Threshold", "Attack", "Hold", "Release", "Range", "Sidechain"};
const juce::StringArray tremoloSettingNames{"Speed", "Depth", "Shape", "Stereo"};

juce::String textOf(mixer::SliderBox& box)
{
    return box.getTextFromValue(box.getValue());
}

mixer::SliderBox& speedOf(MixerRig& rig, int place)
{
    return shownOf(rig, place, "Speed", "Pumper");
}
} // namespace

TEST_CASE("a new song has a delay in FX 1, and no track sends anything")
{
    EffectsRig rig;
    for (int place = 1; place <= effectPlaceCount; ++place) {
        CAPTURE(place);
        CHECK(rig.plus(place).isVisible() == (place > 1));
        CHECK(rig.remove(place).isVisible() == (place == 1));
        CHECK(rig.onButton(place).isVisible() == (place == 1));
        for (const auto& name : settingNames)
            CHECK(rig.isShown(rig.setting(place, name)) == (place == 1));
        for (int track = 1; track <= trackCount; ++track) {
            CHECK(rig.send(track, place).amount() == 0);
            CHECK(rig.send(track, place).isEnabled() == (place == 1));
        }
    }
    const auto says = [&](const juce::String& name) { return textOf(rig.setting(1, name)); };
    CHECK(says("Left") == "2 steps");
    CHECK(says("Right") == "3 steps");
    CHECK(says("Repeats") == "30%");
    CHECK(says("High cut") == "4 kHz");
    CHECK(says("Tape") == "0%");
    CHECK(says("Duck") == "0%");
    CHECK(says("Volume") == "70%");
}

TEST_CASE("each send changes its own amount and no other, and one drag is one step to undo")
{
    for (const auto& [track, place] : {std::pair{1, 1}, {7, 3}, {16, 8}}) {
        CAPTURE(track);
        CAPTURE(place);
        EffectsRig rig;
        for (int other = 2; other <= effectPlaceCount; ++other)
            rig.add("Delay", other);
        Song expected = rig.app.editor.song();
        FaderMouse{rig.send(track, place)}.drag(-105.0f); // 100 count, because the first 5 can still be a tap.
        CHECK(rig.sent(track, place) == 50);
        expected.tracks[static_cast<std::size_t>(track - 1)].sends[static_cast<std::size_t>(place - 1)] = Volume{50};
        CHECK(rig.app.editor.song() == expected);

        rig.app.workspace.undo();
        rig.deliverChanges();
        CHECK(rig.sent(track, place) == 0);
        CHECK(rig.send(track, place).amount() == 0);
        rig.app.workspace.redo();
        rig.deliverChanges();
        CHECK(rig.send(track, place).amount() == 50);
    }
}

TEST_CASE("a tap on a box changes nothing, also with an unsteady hand")
{
    EffectsRig rig;
    const Song before = rig.app.editor.song();
    for (auto* box : {&rig.send(1, 1), &rig.setting(1, "Left"), &rig.setting(1, "High cut")}) {
        FaderMouse mouse{*box};
        mouse.press(10.0f);
        mouse.moveTo(7.0f);
        mouse.moveTo(13.0f);
        mouse.release();
    }
    CHECK(rig.app.editor.song() == before);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("each setting changes only what it is called")
{
    EffectsRig rig;
    const auto dragUp = [&](const juce::String& name) {
        rig.app.workspace.change(setEffect(0, Delay{}));
        rig.deliverChanges();
        FaderMouse{rig.setting(1, name)}.drag(-500.0f);
        return rig.delay();
    };
    Delay expected;
    expected.left = EchoSteps::longest();
    CHECK(dragUp("Left") == expected);
    expected = {};
    expected.right = EchoSteps::longest();
    CHECK(dragUp("Right") == expected);
    expected = {};
    expected.repeats = Repeats{Repeats::highest};
    CHECK(dragUp("Repeats") == expected);
    expected = {};
    expected.highCut = HighCut{HighCut::highest};
    CHECK(dragUp("High cut") == expected);
    expected = {};
    expected.tape = TapeAmount{TapeAmount::highest};
    CHECK(dragUp("Tape") == expected);
    expected = {};
    expected.duck = DuckAmount{DuckAmount::highest};
    CHECK(dragUp("Duck") == expected);
    expected = {};
    expected.volume = Volume{Volume::highest};
    CHECK(dragUp("Volume") == expected);
}

TEST_CASE("the button for Ping-pong switches it on and off, and Undo takes that back")
{
    EffectsRig rig;
    auto& button = test::find<juce::Button>(*rig.panel, "FX 1 Delay Ping-pong");
    CHECK(rig.isShown(button));
    rig.press(button);
    CHECK(rig.delay() == Delay{.pingPong = true});
    CHECK(button.getToggleState());
    CHECK(rig.setting(1, "Right").getTooltip().contains("from each echo on the left side to the next one"));
    rig.press(button);
    CHECK(rig.delay() == Delay{});
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.delay().pingPong);
    CHECK(button.getToggleState());
}

TEST_CASE("the times of a delay and the Speed of a tremolo go from a quarter of a step to 16 steps, each with the "
          "same part of the slider")
{
    EffectsRig rig;
    rig.add("Tremolo", 2);
    const auto expected = juce::StringArray::fromTokens(
        juce::String::fromUTF8("¼ step,⅓ step,½ step,⅔ step,¾ step,1 step,1⅓ steps,1½ steps,2 steps,2⅔ steps,3 steps,"
                               "4 steps,5 steps,6 steps,7 steps,8 steps,9 steps,10 steps,11 steps,12 steps,13 steps,"
                               "14 steps,15 steps,16 steps"),
        ",", "");
    for (auto* shown : {&rig.setting(1, "Left"), &rig.setting(1, "Right"), &shownOf(rig, 2, "Speed", "Tremolo")}) {
        auto& box = *shown;
        CAPTURE(box.getName());
        box.setValue(box.getMinimum(), juce::sendNotificationSync);
        juce::StringArray texts;
        for (int notch = 0; notch < expected.size(); ++notch) {
            texts.add(box.getTextFromValue(box.getValue()));
            CHECK(box.valueToProportionOfLength(box.getValue()) == doctest::Approx(notch / (expected.size() - 1.0)));
            FaderMouse{box}.turnWheel(1);
            rig.deliverChanges();
        }
        CHECK(texts == expected);
    }
    CHECK(rig.delay() == Delay{.left = EchoSteps{16}, .right = EchoSteps{16}});
    CHECK(rig.effect(2) == Effect{Tremolo{.steps = TremoloSteps{16}}});
    rig.setting(1, "Left").setValue(EchoSteps{1, 2}.place(), juce::sendNotificationSync);
    rig.setting(1, "Right").setValue(EchoSteps{2, 3}.place(), juce::sendNotificationSync);
    CHECK(rig.delay() == Delay{.left = EchoSteps{1, 2}, .right = EchoSteps{2, 3}});
}

TEST_CASE("the fonts of the app have every sign in the text of a time in steps")
{
    const auto hasSign = [](const juce::Font& font, juce::juce_wchar sign) {
        return font.getTypefacePtr()->getNominalGlyphForCodepoint(sign).has_value();
    };
    const auto label = look::font::label();
    for (const auto& font : {look::font::tiny(), label, label.boldened(), look::font::body(), look::font::heading()}) {
        CAPTURE(font.getTypefacePtr()->getName());
        CAPTURE(font.getTypefacePtr()->getStyle());
        for (int place = 0; place < StepLength::count; ++place) {
            const auto text = mixer::stepsText(StepLength::at(place));
            CAPTURE(text);
            for (const auto sign : text)
                CHECK(hasSign(font, sign));
        }
        constexpr juce::juce_wchar chineseWater = 0x6c34; // So that the question can also be answered with no.
        CHECK_FALSE(hasSign(font, chineseWater));
    }
}

TEST_CASE("two settings that change before the window has caught up both count")
{
    EffectsRig rig;
    rig.setting(1, "Left").setValue(EchoSteps{5}.place(), juce::sendNotificationSync); // As a screen reader does it.
    rig.setting(1, "Repeats").setValue(50, juce::sendNotificationSync);
    CHECK(rig.delay() == Delay{.left = EchoSteps{5}, .repeats = Repeats{50}});
}

TEST_CASE("High cut goes through even numbers from 200 Hz to 20 kHz, and shows again what it has set")
{
    EffectsRig rig;
    auto& box = rig.setting(1, "High cut");
    juce::StringArray texts;
    int last = 0;
    for (int notch = juce::roundToInt(box.getMinimum()); notch <= juce::roundToInt(box.getMaximum()); ++notch) {
        CAPTURE(notch);
        box.setValue(notch, juce::sendNotificationSync);
        const int hertz = rig.delay().highCut.value();
        CHECK(hertz > last);
        last = hertz;
        rig.deliverChanges();
        CHECK(box.amount() == notch);
        texts.add(box.getTextFromValue(notch));
    }
    CHECK(texts[0] == "200 Hz");
    CHECK(texts[1] == "220 Hz");
    CHECK(texts[14] == "1 kHz");
    CHECK(texts[22] == "2.5 kHz");
    CHECK(texts[texts.size() - 1] == "20 kHz");
}

TEST_CASE("one notch of the wheel changes a send and each percent of a delay by 1, and brings its next time")
{
    EffectsRig rig;
    REQUIRE(rig.app.workspace.change(setSend(2, 0, Volume{50})));
    rig.deliverChanges();
    const auto check = [&](mixer::SliderBox& box, const juce::String& up, const juce::String& now,
                           const juce::String& down) {
        FaderMouse mouse{box};
        const auto turn = [&](int notches, const juce::String& expected) {
            mouse.turnWheel(notches);
            rig.deliverChanges();
            CHECK(box.getTextFromValue(box.getValue()) == expected);
        };
        turn(1, up);
        turn(-1, now);
        turn(-1, down);
        for (int part = 1; part <= 3; ++part)
            mouse.swipe(0.25f);
        turn(0, down);
        mouse.swipe(0.25f);
        turn(0, now);
    };
    check(rig.send(3, 1), "51%", "50%", "49%");
    check(rig.setting(1, "Left"), juce::String::fromUTF8("2⅔ steps"), "2 steps", juce::String::fromUTF8("1½ steps"));
    check(rig.setting(1, "Right"), "4 steps", "3 steps", juce::String::fromUTF8("2⅔ steps"));
    check(rig.setting(1, "Repeats"), "31%", "30%", "29%");
    check(rig.setting(1, "Volume"), "71%", "70%", "69%");
    check(rig.setting(1, "High cut"), "4.5 kHz", "4 kHz", "3.6 kHz"); // A frequency keeps its larger steps.
    CHECK(rig.sent(3, 1) == 50);
    CHECK(rig.delay() == Delay{});
}

TEST_CASE("one notch of the wheel changes Gap in milliseconds by 5, and all else of the other effects by 1 amount")
{
    EffectsRig rig;
    rig.add("Reverb", 2);
    rig.add("Filter", 3);
    rig.add("Compressor", 4);
    rig.add("Tube drive", 5);
    rig.add("Gate", 6);
    rig.add("Amp", 7);
    rig.add("Fuzz", 8);
    const auto check = [&](mixer::SliderBox& box, int step) {
        CAPTURE(box.getTitle());
        FaderMouse mouse{box};
        const int before = box.amount();
        mouse.turnWheel(1);
        rig.deliverChanges();
        CHECK(box.amount() == before + step);
        mouse.turnWheel(-1);
        rig.deliverChanges();
        CHECK(box.amount() == before);
    };
    for (const auto& name : reverbSettingNames)
        check(name == "Gap" ? gapOf(rig, 2) : rig.setting(2, name, "Reverb"), name == "Gap" ? 5 : 1);
    REQUIRE(rig.app.workspace.change(setEffect(1, Reverb{.gapSync = true})));
    rig.deliverChanges();
    check(gapOf(rig, 2), 1);
    for (const char* name : {"Cutoff", "Resonance"})
        check(rig.setting(3, name, "Filter"), 1);
    REQUIRE(rig.app.workspace.change(setEffect(3, Compressor{.mix = CompressorMix{60}}))); // With room above it.
    rig.deliverChanges();
    for (const auto& name : compressorSettingNames)
        check(rig.setting(4, name, "Compressor"), 1);
    for (const auto& name : tubeDriveSettingNames)
        check(rig.setting(5, name, "Tube drive"), 1);
    REQUIRE(rig.app.workspace.change(setEffect(5, Gate{.range = GateRange{12}}))); // With room above it.
    rig.deliverChanges();
    for (const auto& name : gateSettingNames)
        check(rig.setting(6, name, "Gate"), 1);
    for (const auto& name : ampSettingNames)
        check(rig.setting(7, name, "Amp"), 1);
    for (const auto& name : fuzzSettingNames)
        check(rig.setting(8, name, "Fuzz"), 1);
    for (const bool sync : {true, false}) {
        REQUIRE(rig.app.workspace.change(setEffect(6, Tremolo{.sync = sync})));
        rig.deliverChanges();
        for (const auto& name : tremoloSettingNames)
            check(shownOf(rig, 7, name, "Tremolo"), 1);
    }
    REQUIRE(rig.app.workspace.change(setEffect(7, Crusher{})));
    rig.deliverChanges();
    for (const auto& name : crusherSettingNames)
        check(rig.setting(8, name, "Crusher"), 1);
}

TEST_CASE("a box with a larger step for the wheel goes to the next multiple of it, and an arrow key still by 1")
{
    mixer::SliderBox box{"Gap", {0, 250, 12, 5}, [](int amount) { return juce::String(amount) + " ms"; }};
    FaderMouse mouse{box};
    mouse.turnWheel(1);
    CHECK(box.amount() == 15);
    mouse.turnWheel(2);
    CHECK(box.amount() == 25);
    CHECK(box.keyPressed(juce::KeyPress{juce::KeyPress::upKey}));
    CHECK(box.amount() == 26);
    mouse.turnWheel(-1);
    CHECK(box.amount() == 25);
    mouse.turnWheel(-6);
    CHECK(box.amount() == 0);
}

TEST_CASE("turns of the wheel over a box are one step to undo until another one moves")
{
    EffectsRig rig;
    FaderMouse send{rig.send(3, 1)}, repeats{rig.setting(1, "Repeats")}, left{rig.setting(1, "Left")};
    send.turnWheel(1);
    send.turnWheel(1);
    CHECK(rig.sent(3, 1) == 2);
    repeats.turnWheel(1);
    CHECK(rig.delay().repeats == Repeats{31});
    left.turnWheel(1);
    CHECK(rig.delay().left == EchoSteps{8, 3});

    rig.app.workspace.undo();
    CHECK(rig.delay() == Delay{.repeats = Repeats{31}});
    rig.app.workspace.undo();
    CHECK(rig.delay() == Delay{});
    CHECK(rig.sent(3, 1) == 2);
    rig.app.workspace.undo();
    CHECK(rig.sent(3, 1) == 0);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("neither the wheel nor a hand changes a send to an empty place, and there is nothing to undo")
{
    EffectsRig rig;
    const Song before = rig.app.editor.song();
    auto& send = rig.send(3, 2);
    REQUIRE_FALSE(send.isEnabled());
    FaderMouse mouse{send};
    mouse.turnWheel(1);
    mouse.drag(-105.0f);
    mouse.doubleClick();
    CHECK(rig.app.editor.song() == before);
    CHECK_FALSE(rig.app.editor.canUndo());

    rig.add("Delay", 2);
    CHECK(rig.sent(3, 2) == 0);
    mouse.turnWheel(1);
    CHECK(rig.sent(3, 2) == 1);
}

TEST_CASE("arrow keys change a box by the smallest amount, and a double-click returns it to its usual one")
{
    EffectsRig rig;
    auto& send = rig.send(2, 1);
    auto& left = rig.setting(1, "Left");
    CHECK(send.keyPressed(juce::KeyPress{juce::KeyPress::upKey}));
    CHECK(rig.sent(2, 1) == 1);
    CHECK(left.keyPressed(juce::KeyPress{juce::KeyPress::rightKey}));
    CHECK(rig.delay().left == EchoSteps{8, 3});
    FaderMouse{send}.doubleClick();
    CHECK(rig.sent(2, 1) == 0);
    FaderMouse{left}.doubleClick();
    CHECK(rig.delay().left == Delay{}.left);
}

TEST_CASE("a double-click also brings the usual setting when another one looks the same")
{
    EffectsRig rig; // Another program can write such settings into a file.
    const Reverb reverb{.length = ReverbLength{1801}, .lowCut = LowCut{201}, .highCut = HighCut{6310}};
    REQUIRE(rig.app.workspace.change(setEffect(0, Delay{.highCut = HighCut{4010}})));
    REQUIRE(rig.app.workspace.change(setEffect(1, reverb)));
    rig.deliverChanges();
    FaderMouse{rig.setting(1, "High cut")}.doubleClick();
    CHECK(rig.delay() == Delay{});
    for (const char* name : {"Length", "Low cut", "High cut"})
        FaderMouse{rig.setting(2, name, "Reverb")}.doubleClick();
    CHECK(rig.reverb(2) == Reverb{});
}

TEST_CASE("an effect can be put in and taken out, with Undo, and the sends to its place stay")
{
    EffectsRig rig;
    rig.add("Delay", 4);
    CHECK(rig.effect(4) == Effect{Delay{}});
    CHECK(rig.isShown(rig.setting(4, "Left")));
    CHECK(rig.send(1, 4).isEnabled());
    FaderMouse{rig.send(1, 4)}.drag(-65.0f);
    CHECK(rig.sent(1, 4) == 30);

    rig.press(rig.remove(4));
    CHECK(rig.effect(4) == Effect{NoEffect{}});
    CHECK_FALSE(rig.isShown(rig.setting(4, "Left")));
    CHECK(rig.plus(4).isVisible());
    CHECK_FALSE(rig.send(1, 4).isEnabled());
    CHECK(rig.send(1, 4).amount() == 30);

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.effect(4) == Effect{Delay{}});
    CHECK(rig.send(1, 4).isEnabled());
}

TEST_CASE("a reverb from the list of the plus has its usual settings, and Undo takes it out again")
{
    EffectsRig rig;
    rig.add("Reverb", 3);
    CHECK(rig.effect(3) == Effect{Reverb{}});
    CHECK_FALSE(rig.plus(3).isVisible());
    CHECK(rig.onButton(3).getToggleState());
    CHECK(rig.send(1, 3).isEnabled());
    for (const auto& name : settingNames)
        CHECK_FALSE(rig.isShown(rig.setting(3, name)));
    juce::StringArray texts;
    for (const auto& name : reverbSettingNames)
        texts.add(textOf(name == "Gap" ? gapOf(rig, 3) : rig.setting(3, name, "Reverb")));
    CHECK(texts.joinIntoString(", ") == "1.8 s, 10 ms, 200 Hz, 6.3 kHz, 0%, 0%, 70%");

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.effect(3) == Effect{NoEffect{}});
    CHECK(rig.plus(3).isVisible());
    CHECK_FALSE(rig.isShown(rig.setting(3, "Length", "Reverb")));
}

TEST_CASE("each setting of a reverb changes only what it is called")
{
    EffectsRig rig;
    const auto dragUp = [&](const juce::String& name, const Reverb& before = {}) {
        rig.app.workspace.change(setEffect(0, before));
        rig.deliverChanges();
        FaderMouse{name == "Gap" ? gapOf(rig, 1) : rig.setting(1, name, "Reverb")}.drag(-500.0f);
        return rig.reverb();
    };
    CHECK(dragUp("Length") == Reverb{.length = ReverbLength{ReverbLength::highest}});
    CHECK(dragUp("Gap") == Reverb{.gap = ReverbGap{ReverbGap::highest}});
    CHECK(dragUp("Gap", {.gapSync = true}) ==
          Reverb{.gapSync = true, .gapSteps = ReverbGapSteps{ReverbGapSteps::highest}});
    CHECK(dragUp("Low cut") == Reverb{.lowCut = LowCut{LowCut::highest}});
    CHECK(dragUp("High cut") == Reverb{.highCut = HighCut{HighCut::highest}});
    CHECK(dragUp("Shimmer") == Reverb{.shimmer = ShimmerAmount{ShimmerAmount::highest}});
    CHECK(dragUp("Duck") == Reverb{.duck = DuckAmount{DuckAmount::highest}});
    CHECK(dragUp("Volume") == Reverb{.volume = Volume{Volume::highest}});
}

TEST_CASE("Sync changes Gap between milliseconds and steps, and each keeps its amount")
{
    EffectsRig rig;
    rig.add("Reverb", 2);
    auto& sync = test::find(*rig.panel, "FX 2 Reverb Gap sync");
    CHECK_FALSE(sync.getToggleState());
    CHECK(gapOf(rig, 2).getTooltip().contains("22 ms for its first sound.\nDrag"));
    gapOf(rig, 2).setValue(40, juce::sendNotificationSync);
    rig.press(sync);
    CHECK(sync.getToggleState());
    CHECK(rig.reverb(2) == Reverb{.gapSync = true, .gap = ReverbGap{40}});
    CHECK(textOf(gapOf(rig, 2)) == "0.5 steps");
    CHECK(gapOf(rig, 2).getTooltip().contains("22 ms for its first sound.\nDrag"));
    gapOf(rig, 2).setValue(10, juce::sendNotificationSync);
    CHECK(textOf(gapOf(rig, 2)) == "1 step");
    rig.press(sync);
    CHECK(rig.reverb(2) == Reverb{.gap = ReverbGap{40}, .gapSteps = ReverbGapSteps{10}});
    CHECK(textOf(gapOf(rig, 2)) == "40 ms");

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(sync.getToggleState());
    CHECK(textOf(gapOf(rig, 2)) == "1 step");
}

TEST_CASE("a filter has a type, Cutoff and Resonance, and says what the amounts of the tracks mean")
{
    EffectsRig rig;
    const TrackFilter fresh{.gain = FilterGain{5}};
    rig.add("Filter", 5);
    CHECK(rig.effect(5) == Effect{fresh});
    CHECK(textOf(rig.setting(5, "Cutoff", "Filter")) == "1 kHz");
    CHECK(textOf(rig.setting(5, "Resonance", "Filter")) == "20%");
    CHECK(textOf(rig.setting(5, "Gain", "Filter")) == "+2.5 dB");
    const auto button = [&](const juce::String& type) -> juce::Button& {
        return test::find(*rig.panel, "FX 5 Filter " + type);
    };
    const auto lit = [&] {
        juce::StringArray names;
        for (const juce::String type : {"Low", "Band", "High"})
            if (button(type).getToggleState())
                names.add(type);
        return names.joinIntoString(", ");
    };
    CHECK(lit() == "Low");
    using Type = TrackFilter::Type;
    for (const auto& [name, type] : {std::pair{"High", Type::high}, {"Band", Type::band}, {"Low", Type::low}}) {
        rig.press(button(name));
        CHECK(lit() == name);
        CHECK(rig.effect(5) == Effect{TrackFilter{.type = type, .gain = fresh.gain}});
    }
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(lit() == "Band");
    const auto before = rig.app.editor.undoStepNumber();
    rig.press(button("Band")); // It is lit already.
    CHECK(lit() == "Band");
    CHECK(rig.app.editor.undoStepNumber() == before);

    FaderMouse{rig.setting(5, "Cutoff", "Filter")}.dragBy({500.0f, 0.0f}); // It lies on its pedal.
    FaderMouse{rig.setting(5, "Resonance", "Filter")}.drag(-500.0f);
    auto& gain = rig.setting(5, "Gain", "Filter");
    FaderMouse{gain}.drag(-500.0f);
    CHECK(textOf(gain) == "+24.0 dB");
    CHECK(rig.effect(5) == Effect{TrackFilter{Type::band, Cutoff{Cutoff::highest}, Resonance{Resonance::highest},
                                              FilterGain{FilterGain::highest}}});
    FaderMouse{gain}.doubleClick();
    rig.deliverChanges();
    CHECK(textOf(gain) == "0.0 dB");
    CHECK(rig.effect(5) == Effect{TrackFilter{Type::band, Cutoff{Cutoff::highest}, Resonance{Resonance::highest}}});

    const juce::String note{"Tracks go through this effect"};
    CHECK(button("Low").getParentComponent()->getDescription() == note);
    CHECK(rig.send(3, 5).getTooltip().contains(note));
    CHECK_FALSE(rig.send(3, 1).getTooltip().contains(note));
    rig.press(rig.remove(5));
    CHECK_FALSE(rig.send(3, 5).getTooltip().contains(note));
}

TEST_CASE("the keys of a filter choose its slope and its wave, and Sync chooses which Speed counts")
{
    using Shape = TrackFilter::Shape;
    EffectsRig rig;
    rig.add("Filter", 5);
    auto expected = std::get<TrackFilter>(rig.effect(5));
    const auto key = [&](const juce::String& name) -> juce::Button& {
        return test::find(*rig.panel, "FX 5 Filter " + name);
    };
    const auto pressAndCheck = [&](const juce::String& name) {
        CAPTURE(name.toStdString());
        rig.press(key(name));
        CHECK(rig.effect(5) == Effect{expected});
    };
    const auto speed = [&]() -> mixer::SliderBox& { return shownOf(rig, 5, "Speed", "Filter"); };

    CHECK_FALSE(key("24 dB").getToggleState());
    expected.slope = TrackFilter::Slope::of24;
    pressAndCheck("24 dB");
    CHECK(key("24 dB").getToggleState());
    CHECK(key("Low").getToggleState()); // It is no fourth type.
    expected.slope = TrackFilter::Slope::of12;
    pressAndCheck("24 dB");

    CHECK(key("Sine wave").getToggleState());
    for (const auto& [name, shape] : {std::pair{"Random wave", Shape::random},
                                      {"Square wave", Shape::square},
                                      {"Ramp wave", Shape::ramp},
                                      {"Sine wave", Shape::sine}}) {
        expected.shape = shape;
        pressAndCheck(name);
        for (const auto* each : {"Sine wave", "Ramp wave", "Square wave", "Random wave"})
            CHECK(key(each).getToggleState() == (juce::String{each} == name));
    }

    CHECK(key("Speed sync").getToggleState());
    CHECK(textOf(speed()) == "4 steps");
    expected.sync = false;
    pressAndCheck("Speed sync");
    CHECK_FALSE(key("Speed sync").getToggleState());
    CHECK(textOf(speed()) == "5 Hz");
    FaderMouse{speed()}.turnWheel(1);
    CHECK(textOf(speed()) == "5.1 Hz");
}

TEST_CASE("a compressor from the list of the plus has its usual settings, and Undo takes it out again")
{
    EffectsRig rig;
    const juce::String note{"Tracks go through this effect together"};
    rig.add("Compressor", 6);
    CHECK(rig.effect(6) == Effect{Compressor{}});
    CHECK_FALSE(rig.plus(6).isVisible());
    CHECK(rig.remove(6).isVisible());
    CHECK(rig.onButton(6).isVisible());
    CHECK(rig.onButton(6).getToggleState());
    CHECK(rig.send(1, 6).isEnabled());
    CHECK(rig.send(1, 6).getTooltip().contains(note));
    juce::StringArray texts;
    for (const auto& name : compressorSettingNames) {
        CHECK(rig.isShown(rig.setting(6, name, "Compressor")));
        texts.add(textOf(rig.setting(6, name, "Compressor")));
    }
    const auto minus = juce::String::charToString(0x2212);
    CHECK(texts.joinIntoString(", ") == minus + "9 dB, 4:1, 10 ms, 150 ms, 0.0 dB, 100%, Off");
    CHECK(rig.setting(6, "Gain", "Compressor").getParentComponent()->getDescription() == note);

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.effect(6) == Effect{NoEffect{}});
    CHECK(rig.plus(6).isVisible());
    CHECK_FALSE(rig.isShown(rig.setting(6, "Threshold", "Compressor")));
}

TEST_CASE("each setting of a compressor changes only what it is called, and one drag is one step to undo")
{
    EffectsRig rig;
    const Compressor before{CompressorThreshold{-20}, CompressorRatio{3}, CompressorAttack{20}, CompressorRelease{300},
                            CompressorGain{5},        CompressorMix{40},  CompressorSidechain{3}};
    REQUIRE(rig.app.workspace.change(setEffect(0, before)));
    rig.deliverChanges();
    const auto check = [&](const juce::String& name, const juce::String& text, const Compressor& expected) {
        CAPTURE(name);
        auto& box = rig.setting(1, name, "Compressor");
        FaderMouse{box}.drag(-500.0f);
        rig.deliverChanges();
        CHECK(rig.effect(1) == Effect{expected});
        CHECK(textOf(box) == text);
        rig.app.workspace.undo();
        rig.deliverChanges();
        CHECK(rig.effect(1) == Effect{before});
    };
    Compressor expected = before;
    expected.threshold = CompressorThreshold{0};
    check("Threshold", "0 dB", expected);
    expected = before;
    expected.ratio = CompressorRatio{40};
    check("Ratio", "20:1", expected);
    expected = before;
    expected.attack = CompressorAttack{100};
    check("Attack", "100 ms", expected);
    expected = before;
    expected.release = CompressorRelease{2000};
    check("Release", "2000 ms", expected);
    expected = before;
    expected.gain = CompressorGain{48};
    check("Gain", "+24.0 dB", expected);
    expected = before;
    expected.mix = CompressorMix{100};
    check("Mix", "100%", expected);
    expected = before;
    expected.sidechain = CompressorSidechain{16};
    check("Sidechain", "Track 16", expected);
}

TEST_CASE("a tube drive from the list of the plus has its usual settings, and Undo takes it out again")
{
    EffectsRig rig;
    const juce::String note{"Tracks go through this effect"};
    rig.add("Tube drive", 6);
    CHECK(rig.effect(6) == Effect{TubeDrive{}});
    CHECK(rig.remove(6).isVisible());
    CHECK(rig.onButton(6).getToggleState());
    CHECK(rig.send(1, 6).isEnabled());
    CHECK(rig.send(1, 6).getTooltip().contains(note));
    juce::StringArray texts;
    for (const auto& name : tubeDriveSettingNames) {
        CHECK(rig.isShown(rig.setting(6, name, "Tube drive")));
        texts.add(textOf(rig.setting(6, name, "Tube drive")));
    }
    CHECK(texts.joinIntoString(", ") == "40%, 50%, Off, 0.0 dB");
    CHECK(test::find(*rig.panel, "FX 6 Tube drive Tube").getToggleState());
    CHECK_FALSE(test::find(*rig.panel, "FX 6 Tube drive Tape").getToggleState());
    CHECK_FALSE(test::find(*rig.panel, "FX 6 Tube drive Transistor").getToggleState());
    CHECK(rig.setting(6, "Drive", "Tube drive").getParentComponent()->getDescription() == note);

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.effect(6) == Effect{NoEffect{}});
    CHECK(rig.plus(6).isVisible());
    CHECK_FALSE(rig.isShown(rig.setting(6, "Drive", "Tube drive")));
}

TEST_CASE("each setting of a tube drive changes only what it is called, and one drag is one step to undo")
{
    EffectsRig rig;
    const TubeDrive before{TubeDriveAmount{20}, TubeDriveTone{30}, TubeDriveVolume{-5}};
    REQUIRE(rig.app.workspace.change(setEffect(0, before)));
    rig.deliverChanges();
    const auto check = [&](const juce::String& name, const juce::String& text, const TubeDrive& expected) {
        CAPTURE(name);
        auto& box = rig.setting(1, name, "Tube drive");
        FaderMouse{box}.drag(-500.0f);
        rig.deliverChanges();
        CHECK(rig.effect(1) == Effect{expected});
        CHECK(textOf(box) == text);
        rig.app.workspace.undo();
        rig.deliverChanges();
        CHECK(rig.effect(1) == Effect{before});
    };
    TubeDrive expected = before;
    expected.drive = TubeDriveAmount{100};
    check("Drive", "100%", expected);
    expected = before;
    expected.tone = TubeDriveTone{100};
    check("Tone", "100%", expected);
    expected = before;
    expected.cleanBass = TubeDriveBass{500};
    check("Clean bass", "500 Hz", expected);
    expected = before;
    expected.volume = TubeDriveVolume{48};
    check("Volume", "+24.0 dB", expected);

    auto& tube = test::find(*rig.panel, "FX 1 Tube drive Tube");
    auto& tape = test::find(*rig.panel, "FX 1 Tube drive Tape");
    auto& transistor = test::find(*rig.panel, "FX 1 Tube drive Transistor");
    CHECK(tube.getToggleState());
    CHECK_FALSE(tape.getToggleState());
    CHECK_FALSE(transistor.getToggleState());

    rig.press(tape);
    expected = before;
    expected.mode = TubeDrive::Mode::tape;
    CHECK(rig.effect(1) == Effect{expected});
    CHECK_FALSE(tube.getToggleState());
    CHECK(tape.getToggleState());
    CHECK_FALSE(transistor.getToggleState());

    rig.press(transistor);
    expected.mode = TubeDrive::Mode::transistor;
    CHECK(rig.effect(1) == Effect{expected});
    CHECK_FALSE(tube.getToggleState());
    CHECK_FALSE(tape.getToggleState());
    CHECK(transistor.getToggleState());

    rig.app.workspace.undo();
    rig.deliverChanges();
    expected.mode = TubeDrive::Mode::tape;
    CHECK(rig.effect(1) == Effect{expected});
    CHECK(tape.getToggleState());
    rig.app.workspace.redo();
    rig.deliverChanges();
    expected.mode = TubeDrive::Mode::transistor;
    CHECK(rig.effect(1) == Effect{expected});
    CHECK(transistor.getToggleState());
}

TEST_CASE("an amp from the list of the plus has its usual settings, and Undo takes it out again")
{
    EffectsRig rig;
    const juce::String note{"Tracks go through this effect"};
    rig.add("Amp", 6);
    CHECK(rig.effect(6) == Effect{Amp{}});
    CHECK(rig.remove(6).isVisible());
    CHECK(rig.onButton(6).getToggleState());
    CHECK(rig.send(1, 6).isEnabled());
    CHECK(rig.send(1, 6).getTooltip().contains(note));
    juce::StringArray texts;
    for (const auto& name : ampSettingNames) {
        CHECK(rig.isShown(rig.setting(6, name, "Amp")));
        texts.add(textOf(rig.setting(6, name, "Amp")));
    }
    CHECK(texts.joinIntoString(", ") == "50%, 50%, 50%, 525 Hz, 50%, 0.0 dB");
    CHECK(rig.isShown(rig.setting(6, "Model", "Amp")));
    CHECK(textOf(rig.setting(6, "Model", "Amp")) == "British crunch");
    CHECK(rig.isShown(rig.setting(6, "Box", "Amp")));
    CHECK(textOf(rig.setting(6, "Box", "Amp")) == "Standard");
    CHECK(rig.isShown(rig.setting(6, "Mic", "Amp")));
    CHECK(textOf(rig.setting(6, "Mic", "Amp")) == "Near center");

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.effect(6) == Effect{NoEffect{}});
    CHECK(rig.plus(6).isVisible());
    CHECK_FALSE(rig.isShown(rig.setting(6, "Gain", "Amp")));
    CHECK_FALSE(rig.isShown(rig.setting(6, "Box", "Amp")));
    CHECK_FALSE(rig.isShown(rig.setting(6, "Mic", "Amp")));
}

TEST_CASE("Sweet spot goes from 150 Hz to 4 kHz, and a hand and a double click find back to where it began")
{
    EffectsRig rig;
    rig.add("Amp", 2);
    auto& box = rig.setting(2, "Sweet spot", "Amp");
    CHECK(box.getTooltip().contains("Which middle tones Mid makes louder or quieter."));
    FaderMouse mouse{box};
    const auto turn = [&](int notches) {
        mouse.turnWheel(notches);
        rig.deliverChanges();
        return textOf(box);
    };
    CHECK(turn(1) == "580 Hz");
    CHECK(turn(-1) == "525 Hz");
    CHECK(rig.effect(2) == Effect{Amp{}});
    CHECK(turn(-1) == "470 Hz");
    CHECK(turn(1) == "525 Hz");
    CHECK(turn(-100) == "150 Hz");
    CHECK(rig.effect(2) == Effect{Amp{.sweetSpot = AmpSweetSpot{150}}});
    CHECK(turn(100) == "4 kHz");
    CHECK(rig.effect(2) == Effect{Amp{.sweetSpot = AmpSweetSpot{4000}}});
    mouse.doubleClick();
    rig.deliverChanges();
    CHECK(rig.effect(2) == Effect{Amp{}});
}

TEST_CASE("each setting of an amp changes only what it is called, and one drag is one step to undo")
{
    EffectsRig rig;
    const Amp before{AmpGain{20}, AmpBass{30}, AmpMid{40}, AmpTreble{50}, AmpVolume{-5}};
    REQUIRE(rig.app.workspace.change(setEffect(0, before)));
    rig.deliverChanges();
    const auto check = [&](const juce::String& name, const juce::String& text, const Amp& expected) {
        CAPTURE(name);
        auto& box = rig.setting(1, name, "Amp");
        FaderMouse{box}.drag(-500.0f);
        rig.deliverChanges();
        CHECK(rig.effect(1) == Effect{expected});
        CHECK(textOf(box) == text);
        rig.app.workspace.undo();
        rig.deliverChanges();
        CHECK(rig.effect(1) == Effect{before});
    };
    Amp expected = before;
    expected.gain = AmpGain{100};
    check("Gain", "100%", expected);
    expected = before;
    expected.bass = AmpBass{100};
    check("Bass", "100%", expected);
    expected = before;
    expected.mid = AmpMid{100};
    check("Mid", "100%", expected);
    expected = before;
    expected.sweetSpot = AmpSweetSpot{4000};
    check("Sweet spot", "4 kHz", expected);
    expected = before;
    expected.treble = AmpTreble{100};
    check("Treble", "100%", expected);
    expected = before;
    expected.volume = AmpVolume{48};
    check("Volume", "+24.0 dB", expected);

    const auto checkList = [&](const juce::String& name, int choice, const juce::String& text, const Amp& expectedAmp) {
        CAPTURE(name);
        auto& box = rig.setting(1, name, "Amp");
        box.setValue(choice, juce::sendNotificationSync);
        rig.deliverChanges();
        CHECK(rig.effect(1) == Effect{expectedAmp});
        CHECK(textOf(box) == text);
        rig.app.workspace.undo();
        rig.deliverChanges();
        CHECK(rig.effect(1) == Effect{before});
    };
    expected = before;
    expected.box = Amp::Box::wall;
    checkList("Box", 3, "Wall", expected);
    expected = before;
    expected.mic = Amp::Mic::farRim;
    checkList("Mic", 3, "Far rim", expected);
}

TEST_CASE("a fuzz from the list of the plus has its usual settings, and Undo takes it out again")
{
    EffectsRig rig;
    rig.add("Fuzz", 6);
    CHECK(rig.effect(6) == Effect{Fuzz{}});
    CHECK(rig.remove(6).isVisible());
    CHECK(rig.onButton(6).getToggleState());
    CHECK(rig.send(1, 6).isEnabled());
    CHECK(rig.send(1, 6).getTooltip().contains("Tracks go through this effect"));
    juce::StringArray texts;
    for (const auto& name : fuzzSettingNames) {
        CHECK(rig.isShown(rig.setting(6, name, "Fuzz")));
        texts.add(textOf(rig.setting(6, name, "Fuzz")));
    }
    CHECK(texts.joinIntoString(", ") == "60%, 0%, 0%, 50%, 0%, 0.0 dB");

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.effect(6) == Effect{NoEffect{}});
    CHECK(rig.plus(6).isVisible());
    CHECK_FALSE(rig.isShown(rig.setting(6, "Drive", "Fuzz")));
}

TEST_CASE("each setting of a fuzz changes only what it is called, and one drag is one step to undo")
{
    EffectsRig rig;
    const Fuzz before{FuzzDrive{20}, FuzzAmount{30}, FuzzTone{40}, FuzzVolume{-5}};
    REQUIRE(rig.app.workspace.change(setEffect(0, before)));
    rig.deliverChanges();
    const auto check = [&](const juce::String& name, const juce::String& text, const Fuzz& expected) {
        CAPTURE(name);
        auto& box = rig.setting(1, name, "Fuzz");
        FaderMouse{box}.dragBy({500.0f, 0.0f}); // It lies on its pedal.
        rig.deliverChanges();
        CHECK(rig.effect(1) == Effect{expected});
        CHECK(textOf(box) == text);
        rig.app.workspace.undo();
        rig.deliverChanges();
        CHECK(rig.effect(1) == Effect{before});
    };
    Fuzz expected = before;
    expected.drive = FuzzDrive{100};
    check("Drive", "100%", expected);
    expected = before;
    expected.fuzz = FuzzAmount{100};
    check("Fuzz", "100%", expected);
    expected = before;
    expected.octave = FuzzOctave{100};
    check("Octave", "100%", expected);
    expected = before;
    expected.tone = FuzzTone{100};
    check("Tone", "100%", expected);
    expected = before;
    expected.starve = FuzzStarve{100};
    check("Starve", "100%", expected);
    expected = before;
    expected.volume = FuzzVolume{48};
    check("Volume", "+24.0 dB", expected);
}

TEST_CASE("a crusher from the list of the plus has its usual settings, and Undo takes it out again")
{
    EffectsRig rig;
    const juce::String note{"Tracks go through this effect"};
    rig.add("8-Bit Hero (Crusher)", 6);
    CHECK(rig.effect(6) == Effect{Crusher{}});
    CHECK_FALSE(rig.plus(6).isVisible());
    CHECK(rig.onButton(6).getToggleState());
    CHECK(rig.send(1, 6).isEnabled());
    CHECK(rig.send(1, 6).getTooltip().contains(note));
    juce::StringArray texts;
    for (const auto& name : crusherSettingNames) {
        CHECK(rig.isShown(rig.setting(6, name, "Crusher")));
        texts.add(textOf(rig.setting(6, name, "Crusher")));
    }
    CHECK(texts.joinIntoString(", ") == "4, 8 kHz, 0%, 70%, Off, 0.0 dB");

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.effect(6) == Effect{NoEffect{}});
    CHECK(rig.plus(6).isVisible());
    CHECK_FALSE(rig.isShown(rig.setting(6, "Bits", "Crusher")));
}

TEST_CASE("each setting of a crusher changes only what it is called, and one drag is one step to undo")
{
    EffectsRig rig;
    const Crusher before{.bits = CrusherBits{6},
                         .rate = CrusherRate{11000},
                         .jitter = CrusherJitter{20},
                         .tone = CrusherTone{30},
                         .cleanBass = CrusherBass{120},
                         .volume = CrusherVolume{-5}};
    REQUIRE(rig.app.workspace.change(setEffect(0, before)));
    rig.deliverChanges();
    const auto check = [&](const juce::String& name, float way, const juce::String& text, const Crusher& expected) {
        CAPTURE(name);
        CAPTURE(way);
        auto& box = rig.setting(1, name, "Crusher");
        FaderMouse{box}.drag(way);
        rig.deliverChanges();
        CHECK(rig.effect(1) == Effect{expected});
        CHECK(textOf(box) == text);
        rig.app.workspace.undo();
        rig.deliverChanges();
        CHECK(rig.effect(1) == Effect{before});
    };
    constexpr float up = -500, down = 500;
    Crusher expected = before;
    expected.bits = CrusherBits{16};
    check("Bits", up, "16", expected);
    expected.bits = CrusherBits{1};
    check("Bits", down, "1", expected);
    expected = before;
    expected.rate = CrusherRate{48000};
    check("Rate", up, "48 kHz", expected);
    expected.rate = CrusherRate{1000};
    check("Rate", down, "1 kHz", expected);
    expected = before;
    expected.jitter = CrusherJitter{100};
    check("Jitter", up, "100%", expected);
    expected = before;
    expected.tone = CrusherTone{100};
    check("Tone", up, "100%", expected);
    expected = before;
    expected.cleanBass = CrusherBass{500};
    check("Clean bass", up, "500 Hz", expected);
    expected.cleanBass = {};
    check("Clean bass", down, "Off", expected);
    expected = before;
    expected.volume = CrusherVolume{48};
    check("Volume", up, "+24.0 dB", expected);
}

TEST_CASE("Rate of a crusher goes through round values, and shows the one that sounds for a value between them")
{
    EffectsRig rig;
    REQUIRE(rig.app.workspace.change(setEffect(1, Crusher{.rate = CrusherRate{10300}}))); // From another program.
    rig.deliverChanges();
    auto& rate = rig.setting(2, "Rate", "Crusher");
    CHECK(textOf(rate) == "10.5 kHz");
    CHECK(rig.effect(2) == Effect{Crusher{.rate = CrusherRate{10300}}});
    struct Turn {
        int notches;
        const char* text;
        int hertz;
    };
    FaderMouse mouse{rate};
    for (const auto& [notches, text, hertz] :
         {Turn{1, "11 kHz", 11000}, Turn{1, "12 kHz", 12000}, Turn{-3, "10 kHz", 10000}, Turn{-1, "9.5 kHz", 9500}}) {
        mouse.turnWheel(notches);
        rig.deliverChanges();
        CHECK(textOf(rate) == text);
        CHECK(rig.effect(2) == Effect{Crusher{.rate = CrusherRate{hertz}}});
    }
}

TEST_CASE("Clean bass of a crusher goes from Off to its lowest, and shows a value between two steps as it is")
{
    EffectsRig rig;
    REQUIRE(rig.app.workspace.change(setEffect(1, Crusher{})));
    rig.deliverChanges();
    auto& cleanBass = rig.setting(2, "Clean bass", "Crusher");
    const auto isNow = [&](std::optional<CrusherBass> expected, const char* text) {
        CHECK(rig.effect(2) == Effect{Crusher{.cleanBass = expected}});
        CHECK(textOf(cleanBass) == text);
    };
    FaderMouse mouse{cleanBass};
    mouse.turnWheel(1);
    rig.deliverChanges();
    isNow(CrusherBass{60}, "60 Hz");
    mouse.turnWheel(-1);
    rig.deliverChanges();
    isNow({}, "Off");
    REQUIRE(rig.app.workspace.change(setEffect(1, Crusher{.cleanBass = CrusherBass{123}}))); // From another program.
    rig.deliverChanges();
    isNow(CrusherBass{123}, "123 Hz");
}

TEST_CASE("a setting of a crusher is grey while it changes nothing, and has its amount when it counts again")
{
    EffectsRig rig;
    struct Case {
        int bits, hertz;
        const char* grey;
    };
    for (const auto& [bits, hertz, grey] : {Case{16, 48000, "Jitter, Tone, Clean bass"}, Case{4, 48000, "Jitter"},
                                            Case{16, 45000, ""}, Case{4, 8000, ""}}) {
        CAPTURE(bits);
        CAPTURE(hertz);
        const Crusher crusher{.bits = CrusherBits{bits}, .rate = CrusherRate{hertz}, .jitter = CrusherJitter{40}};
        REQUIRE(rig.app.workspace.change(setEffect(1, crusher)));
        rig.deliverChanges();
        juce::StringArray found;
        for (const auto& name : crusherSettingNames)
            if (!rig.setting(2, name, "Crusher").isEnabled())
                found.add(name);
        CHECK(found.joinIntoString(", ") == grey);
        CHECK(textOf(rig.setting(2, "Jitter", "Crusher")) == "40%");
    }
}

TEST_CASE("a gate from the list of the plus has its usual settings, and Undo takes it out again")
{
    EffectsRig rig;
    const juce::String note{"Tracks go through this effect"};
    rig.add("Gate", 6);
    CHECK(rig.effect(6) == Effect{Gate{}});
    CHECK_FALSE(rig.plus(6).isVisible());
    CHECK(rig.remove(6).isVisible());
    CHECK(rig.onButton(6).isVisible());
    CHECK(rig.onButton(6).getToggleState());
    CHECK(rig.send(1, 6).isEnabled());
    CHECK(rig.send(1, 6).getTooltip().contains(note));
    juce::StringArray texts;
    for (const auto& name : gateSettingNames) {
        CHECK(rig.isShown(rig.setting(6, name, "Gate")));
        texts.add(textOf(rig.setting(6, name, "Gate")));
    }
    const auto minus = juce::String::charToString(0x2212);
    CHECK(texts.joinIntoString(", ") == minus + "18 dB, 1 ms, 20 ms, 50 ms, Full, Off");
    CHECK(rig.setting(6, "Hold", "Gate").getParentComponent()->getDescription() == note);

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.effect(6) == Effect{NoEffect{}});
    CHECK(rig.plus(6).isVisible());
    CHECK_FALSE(rig.isShown(rig.setting(6, "Threshold", "Gate")));
}

TEST_CASE("each setting of a gate changes only what it is called, and one drag is one step to undo")
{
    EffectsRig rig;
    const Gate before{
        GateThreshold{-30}, GateAttack{5}, GateHold{40}, GateRelease{300}, GateRange{12}, Sidechain{3}};
    REQUIRE(rig.app.workspace.change(setEffect(0, before)));
    rig.deliverChanges();
    const auto check = [&](const juce::String& name, const juce::String& text, const Gate& expected) {
        CAPTURE(name);
        auto& box = rig.setting(1, name, "Gate");
        FaderMouse{box}.drag(-500.0f);
        rig.deliverChanges();
        CHECK(rig.effect(1) == Effect{expected});
        CHECK(textOf(box) == text);
        rig.app.workspace.undo();
        rig.deliverChanges();
        CHECK(rig.effect(1) == Effect{before});
    };
    Gate expected = before;
    expected.threshold = GateThreshold{0};
    check("Threshold", "0 dB", expected);
    expected = before;
    expected.attack = GateAttack{100};
    check("Attack", "100 ms", expected);
    expected = before;
    expected.hold = GateHold{1000};
    check("Hold", "1000 ms", expected);
    expected = before;
    expected.release = GateRelease{2000};
    check("Release", "2000 ms", expected);
    expected = before;
    expected.range = GateRange{61};
    check("Range", "Full", expected);
    expected = before;
    expected.sidechain = Sidechain{16};
    check("Sidechain", "Track 16", expected);
}

TEST_CASE("a gate shows any time of a song exactly, and a double-click brings back the usual one")
{
    EffectsRig rig;
    const Gate between{.attack = GateAttack{11},
                       .hold = GateHold{123},
                       .release = GateRelease{1234},
                       .range = GateRange{60},
                       .sidechain = Sidechain{2}};
    REQUIRE(rig.app.workspace.change(setEffect(0, between)));
    rig.deliverChanges();
    const auto texts = [&] {
        juce::StringArray all;
        for (const char* name : {"Attack", "Hold", "Release", "Range", "Sidechain"})
            all.add(textOf(rig.setting(1, name, "Gate")));
        return all.joinIntoString(", ");
    };
    const auto rangeAndTrack = ", " + juce::String::charToString(0x2212) + "60 dB, Track 2";
    CHECK(texts() == "11 ms, 123 ms, 1234 ms" + rangeAndTrack);
    CHECK(rig.effect(1) == Effect{between});

    CHECK(rig.setting(1, "Hold", "Gate").keyPressed(juce::KeyPress{juce::KeyPress::upKey}));
    rig.deliverChanges();
    CHECK(texts() == "11 ms, 130 ms, 1234 ms" + rangeAndTrack);
    for (const char* name : {"Attack", "Hold", "Release", "Range", "Sidechain"})
        FaderMouse{rig.setting(1, name, "Gate")}.doubleClick();
    rig.deliverChanges();
    CHECK(rig.effect(1) == Effect{Gate{}});
    CHECK(texts() == "1 ms, 20 ms, 50 ms, Full, Off");
}

TEST_CASE("Attack and Release show any time of a song exactly, and a double-click brings back the usual one")
{
    EffectsRig rig;
    const Compressor between{
        .ratio = CompressorRatio{7}, .attack = CompressorAttack{11}, .release = CompressorRelease{151}};
    REQUIRE(rig.app.workspace.change(setEffect(0, between)));
    rig.deliverChanges();
    auto& attack = rig.setting(1, "Attack", "Compressor");
    auto& release = rig.setting(1, "Release", "Compressor");
    CHECK(textOf(attack) == "11 ms");
    CHECK(textOf(release) == "151 ms");
    CHECK(textOf(rig.setting(1, "Ratio", "Compressor")) == "3.5:1");
    CHECK(rig.effect(1) == Effect{between});

    CHECK(release.keyPressed(juce::KeyPress{juce::KeyPress::upKey}));
    CHECK(textOf(release) == "160 ms");
    rig.app.workspace.undo();
    rig.deliverChanges();
    FaderMouse{attack}.doubleClick();
    FaderMouse{release}.doubleClick();
    rig.deliverChanges();
    CHECK(rig.effect(1) == Effect{Compressor{.ratio = CompressorRatio{7}}});
    CHECK(textOf(release) == "150 ms");
}

TEST_CASE("a time of a song just beside an end of its slider can still go to that end")
{
    EffectsRig rig;
    const auto check = [&](const Effect& before, const juce::String& name, int key, const juce::String& end) {
        const auto* kind = mixer::kindOf(before);
        REQUIRE(kind != nullptr);
        CAPTURE(kind->name);
        CAPTURE(name);
        CAPTURE(end);
        REQUIRE(rig.app.workspace.change(setEffect(0, before)));
        rig.deliverChanges();
        auto& box = rig.setting(1, name, kind->name);
        CHECK(box.keyPressed(juce::KeyPress{key}));
        CHECK(textOf(box) == end);
    };
    check(Compressor{.attack = CompressorAttack{99}}, "Attack", juce::KeyPress::upKey, "100 ms");
    check(Compressor{.release = CompressorRelease{1999}}, "Release", juce::KeyPress::upKey, "2000 ms");
    check(Compressor{.release = CompressorRelease{21}}, "Release", juce::KeyPress::downKey, "20 ms");
    check(Gate{.hold = GateHold{999}}, "Hold", juce::KeyPress::upKey, "1000 ms");
    check(Gate{.hold = GateHold{11}}, "Hold", juce::KeyPress::downKey, "10 ms");
    check(Gate{.release = GateRelease{11}}, "Release", juce::KeyPress::downKey, "10 ms");
}

TEST_CASE("a pumper from the list of the plus has its usual settings, and Undo takes it out again")
{
    EffectsRig rig;
    const juce::String note{"Tracks go through this effect"};
    rig.add("Pumper", 6);
    CHECK(rig.effect(6) == Effect{Pumper{}});
    CHECK_FALSE(rig.plus(6).isVisible());
    CHECK(rig.effectButton("FX 6 Dolphin Jumper (Pumper)").getToggleState());
    CHECK(rig.send(1, 6).isEnabled());
    CHECK(rig.send(1, 6).getTooltip().contains(note));
    juce::StringArray texts{textOf(speedOf(rig, 6))};
    for (const auto& name : pumperSettingNames) {
        CHECK(rig.isShown(rig.setting(6, name, "Pumper")));
        texts.add(textOf(rig.setting(6, name, "Pumper")));
    }
    CHECK(texts.joinIntoString(", ") == "4 steps, 70%, 2%, 0%, 60%, 50%, 0%, Off, Off");
    CHECK(speedOf(rig, 6).getParentComponent()->getDescription() == note);

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.effect(6) == Effect{NoEffect{}});
    CHECK(rig.plus(6).isVisible());
    CHECK_FALSE(rig.isShown(rig.setting(6, "Depth", "Pumper")));
}

TEST_CASE("the mixer shows the pumper of a song that opens, and nothing takes its place before somebody takes it out")
{
    const Effect pumper{Pumper{.sync = false, .depth = PumperDepth{85}, .shift = PumperShift{-20}}};
    Song song = makeNewSong();
    song.effects[2] = pumper;
    song.tracks[0].sends[2] = Volume{40};
    EffectsRig rig;
    REQUIRE(rig.app.workspace.openSong(song).ok());
    rig.deliverChanges();
    CHECK(rig.isShown(rig.setting(3, "Depth", "Pumper")));
    CHECK(textOf(rig.setting(3, "Depth", "Pumper")) == "85%");
    CHECK_FALSE(rig.plus(3).isVisible());
    CHECK(rig.send(1, 3).isEnabled());

    rig.send(1, 3).setValue(70, juce::sendNotificationSync);
    rig.deliverChanges();
    CHECK(rig.sent(1, 3) == 70);
    CHECK(rig.effect(3) == pumper);

    rig.press(rig.remove(3));
    CHECK(rig.plus(3).isVisible());
    rig.add("Delay", 3);
    CHECK(rig.effect(3) == Effect{Delay{}});
    CHECK_FALSE(rig.isShown(rig.setting(3, "Depth", "Pumper")));

    for (int undo = 0; undo < 2; ++undo)
        rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.effect(3) == pumper);
    CHECK(rig.isShown(rig.setting(3, "Depth", "Pumper")));
    CHECK(rig.sent(1, 3) == 70);
}

TEST_CASE("Sync changes Speed of a pumper between steps and hertz, and each keeps its amount")
{
    EffectsRig rig;
    rig.add("Pumper", 2);
    auto& sync = test::find(*rig.panel, "FX 2 Pumper Speed sync");
    CHECK(sync.getToggleState());
    speedOf(rig, 2).setValue(PumperSteps{8}.place(), juce::sendNotificationSync);
    rig.press(sync);
    CHECK_FALSE(sync.getToggleState());
    CHECK(rig.effect(2) == Effect{Pumper{.sync = false, .steps = PumperSteps{8}}});
    CHECK(textOf(speedOf(rig, 2)) == "2 Hz");
    speedOf(rig, 2).setValue(35, juce::sendNotificationSync);
    CHECK(textOf(speedOf(rig, 2)) == "3.5 Hz");
    rig.press(sync);
    CHECK(rig.effect(2) == Effect{Pumper{.steps = PumperSteps{8}, .speed = PumperSpeed{35}}});
    CHECK(textOf(speedOf(rig, 2)) == "8 steps");

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK_FALSE(sync.getToggleState());
    CHECK(textOf(speedOf(rig, 2)) == "3.5 Hz");
}

TEST_CASE("a tremolo from the list of the plus has its usual settings, and Undo takes it out again")
{
    EffectsRig rig;
    const juce::String note{"Tracks go through this effect"};
    rig.add("Tremolo", 6);
    CHECK(rig.effect(6) == Effect{Tremolo{}});
    CHECK_FALSE(rig.plus(6).isVisible());
    CHECK(rig.onButton(6).getToggleState());
    CHECK(rig.send(1, 6).isEnabled());
    CHECK(rig.send(1, 6).getTooltip().contains(note));
    juce::StringArray texts;
    for (const auto& name : tremoloSettingNames)
        texts.add(textOf(shownOf(rig, 6, name, "Tremolo")));
    CHECK(texts.joinIntoString(", ") == "2 steps, 60%, 0%, 30%");
    CHECK(rig.setting(6, "Depth", "Tremolo").getParentComponent()->getDescription() == note);

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.effect(6) == Effect{NoEffect{}});
    CHECK(rig.plus(6).isVisible());
    CHECK_FALSE(rig.isShown(rig.setting(6, "Depth", "Tremolo")));
}

TEST_CASE("each setting of a tremolo changes only what it is called, and one drag is one step to undo")
{
    EffectsRig rig;
    Tremolo before{.steps = TremoloSteps{3},
                   .speed = TremoloSpeed{65},
                   .depth = TremoloDepth{45},
                   .shape = TremoloShape{20},
                   .stereo = TremoloStereo{10}};
    const auto check = [&](const juce::String& name, const juce::String& text, const Tremolo& expected) {
        CAPTURE(name);
        REQUIRE(rig.app.workspace.change(setEffect(0, before)));
        rig.deliverChanges();
        auto& box = shownOf(rig, 1, name, "Tremolo");
        FaderMouse{box}.drag(-500.0f);
        rig.deliverChanges();
        CHECK(rig.effect(1) == Effect{expected});
        CHECK(textOf(box) == text);
        rig.app.workspace.undo();
        rig.deliverChanges();
        CHECK(rig.effect(1) == Effect{before});
    };
    Tremolo expected = before;
    expected.steps = TremoloSteps{16};
    check("Speed", "16 steps", expected);
    expected = before;
    expected.depth = TremoloDepth{100};
    check("Depth", "100%", expected);
    expected = before;
    expected.shape = TremoloShape{100};
    check("Shape", "100%", expected);
    expected = before;
    expected.stereo = TremoloStereo{100};
    check("Stereo", "100%", expected);
    before.sync = false;
    expected = before;
    expected.speed = TremoloSpeed{200};
    check("Speed", "20 Hz", expected);
}

TEST_CASE("Sync changes Speed of a tremolo between steps and hertz, and each keeps its amount")
{
    EffectsRig rig;
    rig.add("Tremolo", 2);
    const auto speed = [&]() -> mixer::SliderBox& { return shownOf(rig, 2, "Speed", "Tremolo"); };
    auto& sync = test::find(*rig.panel, "FX 2 Tremolo Speed sync");
    CHECK(sync.getToggleState());
    speed().setValue(TremoloSteps{8}.place(), juce::sendNotificationSync);
    rig.press(sync);
    CHECK_FALSE(sync.getToggleState());
    CHECK(rig.effect(2) == Effect{Tremolo{.sync = false, .steps = TremoloSteps{8}}});
    CHECK(textOf(speed()) == "5 Hz");
    speed().setValue(65, juce::sendNotificationSync);
    CHECK(textOf(speed()) == "6.5 Hz");
    rig.press(sync);
    CHECK(rig.effect(2) == Effect{Tremolo{.steps = TremoloSteps{8}, .speed = TremoloSpeed{65}}});
    CHECK(textOf(speed()) == "8 steps");

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK_FALSE(sync.getToggleState());
    CHECK(textOf(speed()) == "6.5 Hz");
}

TEST_CASE("an effect that comes back while the list is open is not written over")
{
    EffectsRig rig;
    const Delay slow{.left = EchoSteps{9}};
    {
        test::ListsInside lists{*rig.panel};
        rig.plus(2).onClick();
        rig.app.workspace.change(setEffect(1, slow));
        lists.choose("Reverb");
        test::deliverMessages();
    }
    CHECK(rig.effect(2) == Effect{slow});
}

TEST_CASE("every setting shows again what it has set")
{
    const std::vector<Effect> effects{
        Delay{},      Reverb{},    Reverb{.gapSync = true}, TrackFilter{}, TrackFilter{.sync = false},
        Compressor{}, TubeDrive{}, Amp{},                   Fuzz{},        Crusher{},
        Distortion{}, Distortion{.sync = false},            Pumper{},      Pumper{.sync = false},
        Gate{},       Tremolo{},   Tremolo{.sync = false},  Chorus{}, Chorus{.sync = true}, Maximizer{},
        RingMod{},    RingMod{.sync = true, .followNotes = true}, TinySpeaker{}, Stutter{}, Vinyl{},
        Flanger{}, Flanger{.sync = true, .throughZero = true}};
    for (const auto& effect : effects) {
        const auto* kind = mixer::kindOf(effect);
        REQUIRE(kind != nullptr);
        CHECK(kind->usual.index() == effect.index());
        const auto checkSetting = [&](const mixer::EffectSetting& setting) {
            CAPTURE(setting.name);
            Effect changed = effect;
            setting.write(changed, setting.read(effect));
            CHECK(changed == effect); // The box shows the usual amount as it is.
            for (int amount = setting.lowest; amount <= setting.highest; ++amount) {
                setting.write(changed, amount);
                CHECK(setting.read(changed) == amount);
            }
        };
        for (const auto& list : kind->lists)
            checkSetting(list);
        for (const auto& row : kind->rows)
            for (const auto& setting : row.settings)
                if (setting.isShown(effect))
                    checkSetting(setting);
    }
}

TEST_CASE("the short name of every effect has room in the head of its box and beside the sends")
{
    constexpr int roomBesideSends = 41;
    for (const auto& kind : mixer::effectKinds()) {
        const auto name = mixer::shortNameOf(kind.usual);
        CAPTURE(name);
        CHECK(name.isNotEmpty());
        CHECK(juce::GlyphArrangement::getStringWidthInt(look::font::label(), name) <= roomBesideSends);
    }
    CHECK(mixer::shortNameOf(NoEffect{}).isEmpty());
}

TEST_CASE("On switches an effect off and on, and its settings and sends stay and can still change")
{
    EffectsRig rig;
    FaderMouse{rig.send(1, 1)}.drag(-65.0f);
    rig.deliverChanges();
    const auto before = rig.app.editor.song();
    CHECK(rig.onButton(1).getToggleState());

    rig.press(rig.onButton(1));
    Delay off;
    off.isOn = false;
    CHECK(rig.effect(1) == Effect{off});
    CHECK(rig.sent(1, 1) == 30);
    CHECK_FALSE(rig.onButton(1).getToggleState());

    FaderMouse{rig.setting(1, "Volume")}.drag(-20.0f);
    FaderMouse{rig.send(2, 1)}.drag(-65.0f);
    rig.deliverChanges();
    CHECK(rig.delay().volume > off.volume);
    CHECK(rig.sent(2, 1) == 30);
    CHECK_FALSE(rig.delay().isOn);

    rig.press(rig.onButton(1));
    CHECK(rig.delay().isOn);
    CHECK(rig.onButton(1).getToggleState());
    for (int step = 0; step < 4; ++step)
        rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.app.editor.song() == before);
    CHECK(rig.onButton(1).getToggleState());
}

TEST_CASE("undo or another song while a box is held sticks, until the box is pressed again")
{
    for (const bool isSend : {false, true})
        for (const bool opensSong : {false, true}) {
            CAPTURE(isSend);
            CAPTURE(opensSong);
            EffectsRig rig;
            auto& box = isSend ? rig.send(1, 1) : rig.setting(1, "Volume");
            const int usual = box.amount();
            FaderMouse mouse{box};
            mouse.press(100.0f);
            mouse.moveTo(60.0f);
            REQUIRE(box.amount() != usual);
            if (opensSong)
                REQUIRE(rig.app.workspace.openSong(makeNewSong()).ok());
            else
                rig.app.workspace.undo();
            const Song after = rig.app.editor.song();
            mouse.moveTo(20.0f);
            mouse.release();
            CHECK(rig.app.editor.song() == after);
            CHECK(box.amount() == usual);
            mouse.drag(-45.0f);
            CHECK(box.amount() > usual);
        }
}

TEST_CASE("taking an effect out while one of its settings is held leaves the place empty")
{
    EffectsRig rig;
    FaderMouse mouse{rig.setting(1, "Volume")};
    mouse.press(100.0f);
    mouse.moveTo(60.0f);
    rig.app.workspace.change(setEffect(0, NoEffect{}));
    mouse.moveTo(20.0f);
    mouse.release();
    CHECK(rig.effect(1) == Effect{NoEffect{}});
}

TEST_CASE("the panel may close while a box is held, and that ends the step to undo")
{
    EffectsRig rig;
    FaderMouse mouse{rig.send(1, 1)};
    mouse.press(100.0f);
    mouse.moveTo(60.0f);
    const int sent = rig.sent(1, 1);
    REQUIRE(sent > 0);
    rig.panel.reset();
    CHECK(rig.sent(1, 1) == sent);
    rig.app.workspace.undo();
    CHECK(rig.sent(1, 1) == 0);
    CHECK_FALSE(rig.app.editor.canUndo());
}

namespace {
// Where a press goes to it. The glass of a pedal is smaller than its bounds, which have room for the rings around it.
juce::Rectangle<int> pressable(juce::Component& component)
{
    auto* glass = dynamic_cast<mixer::GlassButton*>(&component);
    if (glass == nullptr)
        return component.getLocalBounds();
    juce::Rectangle<int> all;
    for (int y = 0; y < glass->getHeight(); ++y)
        for (int x = 0; x < glass->getWidth(); ++x)
            if (glass->hitTest(x, y))
                all = all.getUnion({x, y, 1, 1});
    return all;
}
} // namespace

TEST_CASE("every box lies in its part of the mixer, and none covers another")
{
    EffectsRig rig;
    for (int place = 2; place <= effectPlaceCount; ++place)
        rig.add(place == 8       ? "Compressor"
                : place == 7     ? "Gate"
                : place == 6     ? "Tube drive"
                : place == 5     ? "Filter"
                : place == 4     ? "Tremolo"
                : place == 2     ? "Reverb"
                                 : "Fuzz",
                place);
    const auto check = [](juce::Component& part) {
        std::vector<juce::Rectangle<int>> places;
        const std::function<void(juce::Component&)> collect = [&](juce::Component& component) {
            for (auto* child : component.getChildren()) {
                if (dynamic_cast<juce::Slider*>(child) != nullptr || dynamic_cast<juce::Button*>(child) != nullptr ||
                    dynamic_cast<juce::Label*>(child) != nullptr) {
                    if (child->isVisible())
                        places.push_back(part.getLocalArea(child, pressable(*child)));
                } else if (child->isVisible()) {
                    collect(*child);
                }
            }
        };
        collect(part);
        for (std::size_t one = 0; one < places.size(); ++one) {
            CAPTURE(places[one].toString());
            CHECK(part.getLocalBounds().contains(places[one]));
            CHECK(places[one].getHeight() >= 17); // The small wave keys of the filter are the lowest.
            for (std::size_t other = one + 1; other < places.size(); ++other)
                CHECK_FALSE(places[one].intersects(places[other]));
        }
        return static_cast<int>(places.size());
    };
    // Each track has a fader, a number, MUTE and SOLO beside its sends. Four tracks together have the same beside their
    // places, and Master the first two and its places. FX 1 to 8 have only their places. The headings of these six
    // columns lead to their racks.
    constexpr int inTracks = trackCount * (effectPlaceCount + 4), inGroups = rowCount * (groupPlaceCount + 4);
    CHECK(check(rig.board()) == inTracks + inGroups + 2 + masterPlaceCount + effectPlaceCount + rowCount + 2);
    // A delay with Ping-pong and a glass, a reverb with Sync, Freeze and a glass, a fuzz, a tremolo with Sync, Steps
    // and a glass, a filter with three types, 24 dB, Wobble, Follow and a glass, a tube drive with Clean bass and three
    // modes, a gate, and a compressor with Auto Gain, its glass and Edit. Each has On and Remove.
    auto& allOnShelf = *test::find<mixer::EffectCard>(*rig.panel, "FX 1").getParentComponent();
    CHECK(check(allOnShelf) == 11 + 12 + 8 + 9 + 19 + 9 + 8 + 13);

    // Swap FX 3 (Fuzz, 8 controls) to Distortion (8 sliders + Roll + Shoot + Sync + On + Remove = 13 controls).
    REQUIRE(rig.app.workspace.change(setEffect(2, Distortion{})));
    rig.deliverChanges();
    CHECK(check(allOnShelf) == 11 + 12 + 13 + 9 + 19 + 9 + 8 + 13);

    // Swap FX 3 to Amp (6 sliders + Model + Box + Mic + On + Remove = 11 controls).
    REQUIRE(rig.app.workspace.change(setEffect(2, Amp{})));
    rig.deliverChanges();
    CHECK(check(allOnShelf) == 11 + 12 + 11 + 9 + 19 + 9 + 8 + 13);

    // On Master, a Maximizer has 3 sliders + Compare + On + Remove = 6 controls, beside 7 empty plus buttons.
    REQUIRE(rig.app.workspace.change(setMasterEffect(0, Maximizer{})));
    rig.deliverChanges();
    test::find<juce::Button>(*rig.panel, "Master rack").onClick();
    rig.deliverChanges();
    auto& masterShelf = *test::find<mixer::EffectCard>(*rig.panel, "Master 1").getParentComponent();
    CHECK(check(masterShelf) == 6 + 7);
}

TEST_CASE("a distortion from the list of the plus has its usual settings, switches Roll/Shoot and Sync, and undoes")
{
    EffectsRig rig;
    rig.add("Distortion", 7);
    CHECK(rig.effect(7) == Effect{Distortion{}});
    CHECK_FALSE(rig.plus(7).isVisible());
    CHECK(rig.onButton(7).getToggleState());
    juce::StringArray texts;
    for (const auto& name : distortionSettingNames)
        texts.add(textOf(shownOf(rig, 7, name, "Distortion")));
    CHECK(texts.joinIntoString(", ") == "60%, 50%, 50%, 0%, 525 Hz, 0%, 4 steps, 0.0 dB");

    auto& roll = test::find(*rig.panel, "FX 7 Distortion Roll");
    auto& shoot = test::find(*rig.panel, "FX 7 Distortion Shoot");
    auto& sync = test::find(*rig.panel, "FX 7 Distortion Speed sync");
    CHECK(roll.getToggleState());
    CHECK_FALSE(shoot.getToggleState());
    CHECK(sync.getToggleState());

    rig.press(shoot);
    CHECK(std::get<Distortion>(rig.effect(7)).ball == Distortion::Ball::shoot);
    CHECK_FALSE(roll.getToggleState());
    CHECK(shoot.getToggleState());

    shownOf(rig, 7, "Speed", "Distortion").setValue(DistortionSteps{8}.place(), juce::sendNotificationSync);
    rig.press(sync);
    CHECK_FALSE(sync.getToggleState());
    CHECK(textOf(shownOf(rig, 7, "Speed", "Distortion")) == "1 Hz");
    shownOf(rig, 7, "Speed", "Distortion").setValue(25, juce::sendNotificationSync);
    CHECK(textOf(shownOf(rig, 7, "Speed", "Distortion")) == "2.5 Hz");

    rig.press(sync);
    CHECK(sync.getToggleState());
    CHECK(textOf(shownOf(rig, 7, "Speed", "Distortion")) == "8 steps");

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK_FALSE(sync.getToggleState());
    CHECK(textOf(shownOf(rig, 7, "Speed", "Distortion")) == "2.5 Hz");
}

TEST_CASE("Final Bell II switches Frequency and Speed units and remembers both settings through Undo")
{
    EffectsRig rig;
    REQUIRE(mixer::kindOf(RingMod{}) != nullptr);
    rig.add("Final Bell II (Ring mod)", 7);
    REQUIRE(rig.effect(7) == Effect{RingMod{}});
    const auto slider = [&](const char* name) -> mixer::SliderBox& { return shownOf(rig, 7, name, "Ring mod"); };
    juce::StringArray texts;
    for (const auto* name : {"Frequency", "Wave", "Direction", "Wobble", "Speed", "Mix"})
        texts.add(textOf(slider(name)));
    CHECK(texts.joinIntoString(", ") == "220 Hz, Sine, Both, 0%, 2 Hz, 50%");
    slider("Direction").setValue(2, juce::sendNotificationSync);
    CHECK(std::get<RingMod>(rig.effect(7)).direction == RingMod::Direction::down);
    auto& follow = test::find(*rig.panel, "FX 7 Ring mod Follow notes");
    auto& sync = test::find(*rig.panel, "FX 7 Ring mod Speed sync");
    rig.press(follow);
    CHECK(textOf(slider("Frequency")) == "0 st");
    slider("Frequency").setValue(12, juce::sendNotificationSync);
    rig.press(sync);
    slider("Speed").setValue(RingModSteps{32}.place(), juce::sendNotificationSync);
    CHECK(textOf(slider("Speed")) == "32 steps");
    rig.press(follow);
    CHECK(textOf(slider("Frequency")) == "220 Hz");
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(textOf(slider("Frequency")) == "+12 st");
    rig.press(sync);
    CHECK(textOf(slider("Speed")) == "2 Hz");
    rig.press(rig.onButton(7));
    CHECK_FALSE(std::get<RingMod>(rig.effect(7)).isOn);
}

TEST_CASE("4xAA starts with six sliders and restores Speaker with Undo")
{
    EffectsRig rig;
    const auto* kind = mixer::kindOf(TinySpeaker{});
    REQUIRE(kind != nullptr);
    rig.add("4xAA (Tiny speaker)", 7);
    REQUIRE(rig.effect(7) == Effect{TinySpeaker{}});
    const auto slider = [&](const char* name) -> mixer::SliderBox& { return shownOf(rig, 7, name, "Tiny speaker"); };
    juce::StringArray texts;
    for (const auto* name : {"Speaker", "Size", "Dirt", "Battery", "Noise", "Volume"})
        texts.add(textOf(slider(name)));
    CHECK(texts.joinIntoString(", ") == "Pocket radio, 50%, 30%, 100%, 0%, 0.0 dB");
    slider("Speaker").setValue(4, juce::sendNotificationSync);
    CHECK(textOf(slider("Speaker")) == "Megaphone");
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.effect(7) == Effect{TinySpeaker{}});
    rig.press(rig.onButton(7));
    CHECK_FALSE(std::get<TinySpeaker>(rig.effect(7)).isOn);
}

TEST_CASE("Fry Switch sets the six repeat controls, keys and bypass through the mixer")
{
    REQUIRE(mixer::kindOf(Stutter{}) != nullptr);
    EffectsRig rig;
    rig.add("Fry Switch (Stutter)", 7);
    REQUIRE(rig.effect(7) == Effect{Stutter{}});
    const auto slider = [&](const char* name) -> mixer::SliderBox& { return shownOf(rig, 7, name, "Stutter"); };
    juce::StringArray texts;
    for (const auto* name : {"Length", "Every", "Chance", "Pitch", "Fade", "Slow down"})
        texts.add(textOf(slider(name)));
    CHECK(texts.joinIntoString(", ") == "1/2 step, 16 steps, 100%, 0 st, 0%, 0%");
    slider("Every").setValue(0, juce::sendNotificationSync);
    CHECK(textOf(slider("Every")) == "Off");
    rig.press(test::find(*rig.panel, "FX 7 Stutter Reverse"));
    rig.press(test::find(*rig.panel, "FX 7 Stutter Chop"));
    CHECK(std::get<Stutter>(rig.effect(7)).chop);
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.effect(7) == Effect{Stutter{.every = StutterEvery{0}, .reverse = true}});
    rig.press(rig.onButton(7));
    CHECK_FALSE(std::get<Stutter>(rig.effect(7)).isOn);
}

TEST_CASE("Couch Co-Op opens with six sliders and keeps both Speeds when Sync changes")
{
    EffectsRig rig;
    REQUIRE(mixer::kindOf(Chorus{}) != nullptr);
    rig.add("Chorus", 7);
    REQUIRE(rig.effect(7) == Effect{Chorus{}});
    const auto slider = [&](const char* name) -> mixer::SliderBox& { return shownOf(rig, 7, name, "Chorus"); };
    juce::StringArray texts;
    for (const auto* name : {"Speed", "Depth", "Voices", "Stereo", "Clean bass", "Mix"})
        texts.add(textOf(slider(name)));
    CHECK(texts.joinIntoString(", ") == "0.6 Hz, 45%, 3, 75%, Off, 50%");
    auto& sync = test::find(*rig.panel, "FX 7 Chorus Speed sync");
    auto& warm = test::find(*rig.panel, "FX 7 Chorus Warm");
    slider("Speed").setValue(5, juce::sendNotificationSync);
    CHECK(textOf(slider("Speed")) == "0.05 Hz");
    rig.press(sync);
    slider("Speed").setValue(ChorusSteps{32}.place(), juce::sendNotificationSync);
    CHECK(textOf(slider("Speed")) == "32 steps");
    rig.press(sync);
    CHECK(textOf(slider("Speed")) == "0.05 Hz");
    rig.press(warm);
    CHECK(std::get<Chorus>(rig.effect(7)).warm);
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK_FALSE(warm.getToggleState());
    CHECK(std::get<Chorus>(rig.effect(7)).steps == ChorusSteps{32});
}

TEST_CASE("Astro-Matic shows six controls and remembers both Speed units through Undo")
{
    REQUIRE(mixer::kindOf(Flanger{}) != nullptr);
    EffectsRig rig;
    rig.add("Astro-Matic (Flanger)", 7);
    REQUIRE(rig.effect(7) == Effect{Flanger{}});
    const auto slider = [&](const char* name) -> mixer::SliderBox& { return shownOf(rig, 7, name, "Flanger"); };
    juce::StringArray texts;
    for (const auto* name : {"Speed", "Depth", "Delay", "Feedback", "Stereo", "Mix"})
        texts.add(textOf(slider(name)));
    CHECK(texts.joinIntoString(", ") == "0.35 Hz, 60%, 1.5 ms, +50%, 50%, 50%");
    auto& sync = test::find(*rig.panel, "FX 7 Flanger Speed sync");
    rig.press(sync);
    slider("Speed").setValue(FlangerSteps{64}.place(), juce::sendNotificationSync);
    CHECK(textOf(slider("Speed")) == "64 steps");
    rig.press(sync);
    CHECK(textOf(slider("Speed")) == "0.35 Hz");
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(textOf(slider("Speed")) == "64 steps");
    rig.press(test::find(*rig.panel, "FX 7 Flanger Through zero"));
    CHECK(std::get<Flanger>(rig.effect(7)).throughZero);
    rig.press(rig.onButton(7));
    CHECK_FALSE(std::get<Flanger>(rig.effect(7)).isOn);
}

TEST_CASE("The Bubbler starts at 1970 and Undo releases Stop")
{
    EffectsRig rig;
    REQUIRE(mixer::kindOf(Vinyl{}) != nullptr);
    rig.add("The Bubbler (Vinyl)", 7);
    REQUIRE(rig.effect(7) == Effect{Vinyl{}});
    juce::StringArray texts;
    for (const auto* name : {"Year", "Wear", "Crackle", "Warp", "Noise", "Mix"})
        texts.add(textOf(shownOf(rig, 7, name, "Vinyl")));
    CHECK(texts.joinIntoString(", ") == "1970, 25%, 20%, 15%, 15%, 100%");
    auto& year = shownOf(rig, 7, "Year", "Vinyl");
    year.setValue(1919, juce::sendNotificationSync);
    CHECK(textOf(year) == "1920");
    year.setValue(1991, juce::sendNotificationSync);
    CHECK(textOf(year) == "1990");
    rig.press(test::find(*rig.panel, "FX 7 Vinyl Stop"));
    CHECK(std::get<Vinyl>(rig.effect(7)).stop);
    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK_FALSE(std::get<Vinyl>(rig.effect(7)).stop);
    rig.press(rig.onButton(7));
    CHECK_FALSE(std::get<Vinyl>(rig.effect(7)).isOn);
}
