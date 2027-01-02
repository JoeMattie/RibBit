// Escape while the mouse holds a slider, a fader or a control of the synth, on the whole page. Presses, movements and
// keys go the whole way through JUCE.

#include "../DoubleClickTime.h"
#include "PageWithButtons.h"
#include "mixer/EqCurve.h"
#include "synth/ControlTile.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct Control {
    const char* title;
    const char* panel; // The button that opens it, or nothing.
};

// Playback Volume is not here, because it is not in the song.
constexpr std::array controls{
    Control{"Tempo", ""},
    Control{"Shuffle %", ""},
    Control{"Velocity", ""},
    Control{"Track 3 volume", "Mixer"},
    Control{"Master volume", "Mixer"},
    Control{"Track 3 send to FX 1", "RACK"},
    Control{"FX 1 Delay Repeats", "FX Shelf"},
    Control{"Sound Tune", "Instrument Edit"},
    Control{"Envelope Attack", "Instrument Edit"},
    Control{"Filter Type", "Instrument Edit"},
};

struct DragPage : PageWithButtons {
    explicit DragPage(const char* panel = "") : hasPanel(*panel != 0)
    {
        REQUIRE(app.editor.apply(setMasterVolume(Volume{50})).ok()); // So that there is room above.
        if (juce::String{panel} == "RACK")
            clickButton("Mixer");
        for (auto* button : all<juce::Button>())
            if (hasPanel && (button->getTitle() == panel || button->getButtonText() == panel))
                clickAt(*button, button->getLocalBounds().toFloat().getCentre());
        if (juce::String{panel} == "Instrument Edit")
            clickPickerEdit();
        deliverChanges();
        song = now();
        REQUIRE(isPanelOpen() == hasPanel);
    }

    void press(const juce::String& title, int later = 5000)
    {
        if (title == "Velocity" || title == "Tempo" || title == "Shuffle %") {
            held = &find<juce::Slider>(page, title);
            if (!held->isShowing())
                clickButton(title);
            REQUIRE(held->isShowing());
        } else {
            held = &find<juce::Component>(page, title);
        }
        window.press(*held, time += later);
        deliverMessages();
    }
    /// To the right and up, or the other way. Counted from the press.
    void moveTo(int distance)
    {
        at = {distance, -distance};
        window.dragTo(*held, held->getLocalBounds().toFloat().getCentre() + at.toFloat(), time += 20);
        deliverMessages();
    }
    void drag(const juce::String& title)
    {
        press(title);
        for (const int distance : {10, 20, 30})
            moveTo(distance);
    }
    void release()
    {
        window.release(*held, time += 20, std::exchange(at, {}));
        held = nullptr;
        deliverMessages();
    }
    void escape() { type(juce::KeyPress::escapeKey); }

    const Song& now() const { return app.editor.song(); }
    Velocity velocityAt(SlotPosition slot) const { return noteAt(slot.track, slot.step)->velocity; }

    const bool hasPanel;
    juce::Component* held = nullptr;
    juce::Point<int> at;
};

// The mixer with this effect in FX 4. An EQ has its large view open.
struct EffectPage : DragPage {
    explicit EffectPage(const Effect& effect) : DragPage("Mixer")
    {
        clickButton("FX Shelf");
        REQUIRE(workspace.change(setEffect(3, effect)));
        deliverChanges();
        if (std::holds_alternative<Eq>(effect))
            find(page, "Edit FX 4").onClick();
        deliverMessages();
    }

    // Which band the sliders of the pedal are for, counted from 1.
    void choose(int band) { find<juce::Slider>(page, "FX 4 EQ Band").setValue(band, juce::sendNotificationSync); }

    Eq eq() const { return std::get<Eq>(now().effects[3]); }
    mixer::EqCurve& curve() { return find<mixer::EqCurve>(page, "Curve of the EQ"); }
    bool isOpen() { return !all<mixer::EqCurve>().empty(); }
};

void changeTempoTo(DragPage& rig, int tempo)
{
    REQUIRE(rig.workspace.change(setTempo(Tempo{tempo})));
    rig.deliverChanges();
}

} // namespace

TEST_CASE("Escape takes back the drag of every slider, fader and synth control, and does nothing else")
{
    for (const auto& [title, panel] : controls) {
        CAPTURE(juce::String{title});
        CAPTURE(juce::String{panel});
        DragPage rig{panel};
        changeTempoTo(rig, 99);
        rig.workspace.undo(); // So that there is something to redo.
        rig.deliverChanges();
        const auto before = rig.now();
        const auto undoStep = rig.app.editor.undoStepNumber();
        const auto checkThatNothingChanged = [&] {
            CHECK(rig.now() == before);
            CHECK(rig.app.editor.undoStepNumber() == undoStep);
            CHECK(rig.app.editor.canRedo());
            CHECK(rig.isPanelOpen() == rig.hasPanel);
        };

        rig.drag(title);
        REQUIRE(rig.now() != before);
        rig.escape();
        checkThatNothingChanged();
        rig.moveTo(-20);
        checkThatNothingChanged();
        rig.release();
        checkThatNothingChanged();

        rig.drag(title);
        rig.release();
        const auto after = rig.now();
        CHECK(after != before);
        rig.workspace.undo();
        CHECK(rig.now() == before);
        CHECK(rig.app.editor.undoStepNumber() == undoStep);
    }
}

TEST_CASE("Escape takes out of an armed automation note what the drag has put there")
{
    for (const auto& [title, panel] : controls) {
        const juce::String name{title};
        if (name == "Tempo" || name == "Shuffle %" || name == "Velocity" || name.contains("FX 1"))
            continue; // An automation note has none of them.
        CAPTURE(name);
        CAPTURE(juce::String{panel});
        DragPage rig{panel};
        rig.workspace.showSide(PatternSide::automation);
        rig.workspace.putAutomationNote({2, 2});
        rig.workspace.setArmed(true);
        rig.deliverChanges();
        const auto before = rig.now();
        rig.drag(name);
        CHECK(rig.workspace.shownAutomation().at({2, 2}).changes.size() == 1);
        rig.escape();
        rig.release();
        CHECK(rig.now() == before);
        CHECK(rig.workspace.isArmed());

        rig.drag(name);
        rig.release();
        const auto kept = rig.now();
        rig.drag(name);
        rig.moveTo(-20);
        REQUIRE(rig.now() != kept);
        rig.escape();
        rig.release();
        CHECK(rig.now() == kept); // The note goes back to what it had, and does not lose it.
    }
}

TEST_CASE(
    "Escape takes back the drag of a point of an EQ, and after that leaves its large view before the mixer closes")
{
    DragPage rig{"Mixer"};
    rig.clickButton("FX Shelf");
    REQUIRE(rig.workspace.change(setEffect(3, Eq{})));
    rig.deliverChanges();
    find(rig.page, "Edit FX 4").onClick();
    const auto before = rig.now();
    auto& curve = find<mixer::EqCurve>(rig.page, "Curve of the EQ");
    const auto point = curve.placeOf(1000, 0);
    rig.window.pressAt(curve, point, rig.time += 5000);
    for (const float distance : {10.0f, 20.0f, 30.0f})
        rig.window.dragTo(curve, point.translated(distance, -distance), rig.time += 20);
    deliverMessages();
    REQUIRE(rig.now() != before);
    rig.escape();
    CHECK(rig.now() == before);
    rig.window.dragTo(curve, point.translated(-20.0f, 20.0f), rig.time += 20);
    rig.window.releaseAt(curve, point.translated(-20.0f, 20.0f), rig.time += 20);
    deliverMessages();
    CHECK(rig.now() == before);
    CHECK(curve.isShowing());

    rig.escape();
    CHECK_FALSE(curve.isShowing());
    CHECK(rig.isPanelOpen());
    rig.escape();
    deliverMessages();
    CHECK_FALSE(rig.isPanelOpen());
}

TEST_CASE("Escape brings back a setting of an effect exactly, also from between two steps of its slider")
{
    Eq eq;
    eq.bands[1] = {.frequency = EqFrequency{441}, .gain = EqGain{-1}, .q = EqQ{17}};
    const Reverb reverb{.length = ReverbLength{2345}, .lowCut = LowCut{123}, .highCut = HighCut{4321}};
    const Compressor compressor{CompressorThreshold{-23}, CompressorRatio{7}, CompressorAttack{43},
                                CompressorRelease{678}, CompressorGain{15},     CompressorMix{43},
                                CompressorSidechain{5}};
    const TubeDrive drive{TubeDriveAmount{23}, TubeDriveTone{34}, TubeDriveVolume{-5}};
    const Amp amp{AmpGain{23}, AmpBass{34}, AmpMid{45}, AmpTreble{56}, AmpVolume{-5}, AmpSweetSpot{1234}};
    const Fuzz fuzz{FuzzDrive{23}, FuzzAmount{34}, FuzzTone{45}, FuzzVolume{-5}};
    const Crusher crusher{.bits = CrusherBits{6},
                          .rate = CrusherRate{7777},
                          .jitter = CrusherJitter{23},
                          .tone = CrusherTone{34},
                          .cleanBass = CrusherBass{123},
                          .volume = CrusherVolume{-5}};
    const Gate gate{
        GateThreshold{-23}, GateAttack{43}, GateHold{123}, GateRelease{678}, GateRange{34}, Sidechain{5}};
    const Tremolo tremolo{.sync = false, // Two boxes are called Speed, and the rig finds the one in hertz.
                          .speed = TremoloSpeed{65},
                          .depth = TremoloDepth{23},
                          .shape = TremoloShape{34},
                          .stereo = TremoloStereo{45}};
    const std::vector<std::pair<const char*, Effect>> boxes{
        {"FX 4 EQ Band 2 Freq", eq},
        {"FX 4 EQ Band 2 Gain", eq},
        {"FX 4 EQ Band 2 Q", eq},
        {"FX 4 Reverb Length", reverb},
        {"FX 4 Reverb Low cut", reverb},
        {"FX 4 Reverb High cut", reverb},
        {"FX 4 Compressor Threshold", compressor},
        {"FX 4 Compressor Ratio", compressor},
        {"FX 4 Compressor Attack", compressor},
        {"FX 4 Compressor Release", compressor},
        {"FX 4 Compressor Gain", compressor},
        {"Mix number", compressor},
        {"FX 4 Compressor Sidechain", compressor},
        {"FX 4 Tube drive Drive", drive},
        {"FX 4 Tube drive Tone", drive},
        {"FX 4 Tube drive Volume", drive},
        {"FX 4 Amp Gain", amp},
        {"FX 4 Amp Bass", amp},
        {"FX 4 Amp Mid", amp},
        {"FX 4 Amp Sweet spot", amp},
        {"FX 4 Amp Treble", amp},
        {"FX 4 Amp Volume", amp},
        {"FX 4 Fuzz Drive", fuzz},
        {"FX 4 Fuzz Fuzz", fuzz},
        {"FX 4 Fuzz Tone", fuzz},
        {"FX 4 Fuzz Volume", fuzz},
        {"FX 4 Crusher Bits", crusher},
        {"FX 4 Crusher Rate", crusher},
        {"FX 4 Crusher Jitter", crusher},
        {"FX 4 Crusher Tone", crusher},
        {"FX 4 Crusher Clean bass", crusher},
        {"FX 4 Crusher Volume", crusher},
        {"FX 4 Gate Threshold", gate},
        {"FX 4 Gate Attack", gate},
        {"FX 4 Gate Hold", gate},
        {"FX 4 Gate Release", gate},
        {"FX 4 Gate Range", gate},
        {"FX 4 Gate Sidechain", gate},
        {"FX 4 Tremolo Speed", tremolo},
        {"FX 4 Tremolo Depth", tremolo},
        {"FX 4 Tremolo Shape", tremolo},
        {"FX 4 Tremolo Stereo", tremolo},
    };
    for (const auto& [name, effect] : boxes)
        for (const bool comesBack : {false, true}) {
            CAPTURE(juce::String{name});
            CAPTURE(comesBack);
            EffectPage rig{effect};
            if (std::holds_alternative<Eq>(effect))
                rig.choose(2);
            const auto before = rig.now();
            const auto undoStep = rig.app.editor.undoStepNumber();
            rig.drag(name);
            REQUIRE(rig.now() != before);
            if (comesBack)
                rig.moveTo(0);
            rig.escape();
            CHECK(rig.now() == before);
            CHECK(rig.app.editor.undoStepNumber() == undoStep);
            rig.release();
            CHECK(rig.now() == before);
        }
}

TEST_CASE("Escape writes nothing into a song that came during the drag of an EQ, and that nobody has shown yet")
{
    for (const bool isPoint : {true, false}) {
        CAPTURE(isPoint);
        EffectPage rig{Eq{}};
        const auto point = rig.curve().placeOf(1000, 0);
        if (isPoint) {
            rig.window.pressAt(rig.curve(), point, rig.time += 5000);
            rig.window.dragTo(rig.curve(), point.translated(30.0f, -30.0f), rig.time += 20);
        } else {
            rig.choose(3);
            rig.drag("FX 4 EQ Band 3 Freq");
        }
        REQUIRE(rig.eq() != Eq{});
        Song other = makeNewSong();
        Eq another;
        another.bands[4].gain = EqGain{9};
        other.effects[3] = another;
        REQUIRE(rig.workspace.openSong(other).ok());
        rig.escape();
        CHECK(rig.eq() == another);
        rig.window.releaseAt(rig.page, {1.0f, 1.0f}, rig.time += 20);
        deliverMessages();
        CHECK(rig.eq() == another);
    }
}

TEST_CASE("after Escape has closed the large view of an EQ, the keyboard is at Edit")
{
    EffectPage rig{Eq{}};
    rig.clickAt(rig.curve(), rig.curve().placeOf(1000, 0));
    REQUIRE(rig.curve().hasKeyboardFocus(false));
    rig.escape();
    REQUIRE_FALSE(rig.isOpen());
    CHECK(find(rig.page, "Edit FX 4").hasKeyboardFocus(false));
    rig.type(juce::KeyPress::returnKey);
    CHECK(rig.eq().isOn);
    CHECK(rig.isOpen());
}

TEST_CASE("after Escape, the slider and its number show the value from before the drag")
{
    DragPage rig;
    changeTempoTo(rig, 99);
    rig.drag("Tempo");
    auto& number = find<juce::Label>(rig.page, "Tempo number");
    REQUIRE(number.getText() != "99");
    rig.escape();
    CHECK(number.getText() == "99");
    CHECK(find<juce::Slider>(rig.page, "Tempo").getValue() == 99);
    rig.release();
    CHECK(number.getText() == "99");
}

TEST_CASE("Escape ends no Clone and closes no panel during a drag, however long the key is held")
{
    static bool isDown = false;
    const juce::ScopedValueSetter key{EscapeWhileHeld::isEscapeDown, +[] { return isDown; }};
    // Clone is off while the mixer covers the notes, and the Synth panel covers Tempo.
    for (const auto& [title, panel] :
         {std::pair{"Playback Volume", "Instrument Edit"}, {"Tempo", "Mixer"}, {"Master volume", "Mixer"}}) {
        CAPTURE(juce::String{title});
        DragPage rig{panel};
        const bool isCloning = juce::String{panel} == "Instrument Edit";
        if (isCloning)
            rig.workspace.pressClone();
        const auto before = rig.now();
        const auto volume = rig.app.listeningVolume.now();
        const auto checkThatAllIsOpen = [&] {
            CHECK(rig.now() == before);
            CHECK(rig.app.listeningVolume.now() == volume);
            CHECK(rig.workspace.isCloning() == isCloning);
            CHECK(rig.isPanelOpen());
        };

        rig.drag(title);
        isDown = true;
        rig.escape();
        rig.escape(); // The key repeats.
        checkThatAllIsOpen();
        rig.release();
        rig.escape();
        checkThatAllIsOpen();

        isDown = false;
        rig.window.getPeer()->handleKeyUpOrDown(false);
        if (juce::String{title} == "Tempo") {
            rig.escape();
            CHECK_FALSE(find<juce::Slider>(rig.page, title).isShowing());
            CHECK(rig.isPanelOpen());
        }
        if (isCloning) {
            rig.escape();
            CHECK_FALSE(rig.workspace.isCloning());
            CHECK(rig.isPanelOpen());
        }
        rig.escape();
        CHECK_FALSE(rig.isPanelOpen());
    }
}

TEST_CASE("Escape gives every selected note the velocity it had before the drag")
{
    DragPage rig;
    const SlotPosition other{4, 9};
    rig.put(rig.start.track, rig.start.step, Note{.pitch = Pitch{60}, .velocity = Velocity{40}});
    rig.put(other.track, other.step, Note{.pitch = Pitch{67}, .velocity = Velocity{90}});
    rig.workspace.tapSlot(rig.start); // Velocity shows this note from now on.
    rig.app.toggles.set(Toggle::velocityChangesSelection, true);
    rig.workspace.selectAll();
    const auto shown = rig.workspace.velocity();
    const auto before = rig.now();

    rig.drag("Velocity");
    REQUIRE(rig.velocityAt(rig.start) == rig.velocityAt(other));
    REQUIRE(rig.now() != before);
    rig.escape();
    CHECK(rig.now() == before);
    CHECK(rig.workspace.velocity() == shown);
    rig.release();
    CHECK(rig.now() == before);
}

TEST_CASE("Escape restores the next velocity with a selected note and an empty cursor slot")
{
    DragPage rig;
    rig.workspace.tapSlot({3, 3});
    const auto before = rig.workspace.velocity();
    CHECK_FALSE(find(rig.page, "Velocity").isEnabled());
    rig.workspace.select(SlotRect::spanning({3, 3}, {4, 9})); // A selected note, but an empty cursor slot.
    rig.drag("Velocity");
    REQUIRE(rig.workspace.velocity() != before);
    rig.escape();
    CHECK(rig.workspace.velocity() == before);
    rig.release();
    CHECK(rig.workspace.velocity() == before);
    CHECK(rig.now() == rig.song);
}

TEST_CASE("Escape during the second press of a double click leaves the value from before that press")
{
    const DoubleClickTime doubleClickTime{500};
    for (const auto& [title, panel] : controls) {
        CAPTURE(juce::String{title});
        CAPTURE(juce::String{panel});
        DragPage rig{panel};
        rig.drag(title); // Else it can be at its usual value.
        rig.release();
        rig.press(title);
        rig.release();
        const auto before = rig.now();
        rig.press(title, 60);
        rig.escape();
        rig.release();
        rig.waitForTimers(300); // A tap on a synth control waits this long.
        rig.deliverChanges();
        CHECK(rig.now() == before);
        if (const auto* tile = dynamic_cast<ControlTile*>(&find<juce::Component>(rig.page, title)))
            CHECK_FALSE(tile->isTyping());
        CHECK(rig.isPanelOpen() == rig.hasPanel);
    }
}

TEST_CASE("what Undo or another song has brought during a drag stays after Escape")
{
    for (const auto& [title, panel] : controls)
        for (const bool isUndo : {true, false}) {
            CAPTURE(juce::String{title});
            CAPTURE(juce::String{panel});
            CAPTURE(isUndo);
            DragPage rig{panel};
            rig.drag(title);
            Song other = makeNewSong();
            other.tempo = Tempo{77};
            other.masterVolume = Volume{33};
            if (isUndo)
                rig.workspace.undo();
            else
                REQUIRE(rig.workspace.openSong(other).ok());
            rig.deliverChanges();
            deliverMessages();
            const auto before = rig.now();
            rig.escape();
            CHECK(rig.now() == before);
            rig.release();
            CHECK(rig.now() == before);
            CHECK(rig.isPanelOpen() == rig.hasPanel);
        }
}

TEST_CASE("a note that a key writes during a drag stays, and the value goes back all the same")
{
    DragPage rig;
    rig.workspace.tapSlot({3, 3});
    rig.workspace.setWriting(true);
    const auto tempo = rig.now().tempo;
    rig.drag("Tempo");
    rig.workspace.letGo(rig.workspace.pressKey(Pitch{64}));
    REQUIRE(rig.noteAt(3, 3) != nullptr);
    rig.escape();
    CHECK(rig.now().tempo == tempo);
    CHECK(rig.noteAt(3, 3) != nullptr);
    rig.release();
    CHECK(rig.now().tempo == tempo);
}

TEST_CASE("while the mouse holds a slider, a fader or a synth control, a finger or a pen does nothing to it")
{
    using Source = juce::MouseInputSource::InputSourceType;
    std::vector others{Source::pen};
#if !JUCE_MAC
    others.push_back(Source::touch); // A Mac has no touch mouse source.
#endif
    for (const int endDistance : {25, 35}) {
        CAPTURE(endDistance);
        for (const auto other : others)
            for (const auto& [title, panel] : controls) {
                CAPTURE(static_cast<int>(other));
                CAPTURE(juce::String{title});
                CAPTURE(juce::String{panel});
                DragPage rig{panel};
                rig.drag(title);
                rig.moveTo(endDistance);
                rig.release();
                const auto alone = rig.now();
                REQUIRE(alone != rig.song);
                rig.workspace.undo();
                rig.deliverChanges();
                REQUIRE(rig.now() != alone);

                auto& control = find<juce::Component>(rig.page, title);
                rig.window.release(control, rig.time += 1000, {}, other); // JUCE drops the first event of a pen.
                rig.drag(title);
                const auto before = rig.now();
                const auto middle = control.getLocalBounds().toFloat().getCentre();
                const auto beside = middle.translated(-std::min(15.0f, middle.x / 2), std::min(5.0f, middle.y / 2));
                const auto* touched = rig.page.getComponentAt(rig.page.getLocalPoint(&control, beside));
                REQUIRE((touched == &control || control.isParentOf(touched))); // And not what is next to it.
                for (int tap = 0; tap < 2; ++tap) {
                    rig.window.pressAt(control, beside, rig.time += 20, other);
                    rig.window.releaseAt(control, beside, rig.time += 20, other);
                }
                rig.window.pressAt(control, beside, rig.time += 20, other);
                rig.window.dragTo(control, middle.translated(-40, 30), rig.time += 20, other);
                deliverMessages();
                CHECK(rig.now() == before);

                rig.moveTo(endDistance);
                rig.release();
                CHECK(rig.now() == alone);
                rig.window.dragTo(control, middle.translated(-60, 50), rig.time += 20, other); // It is still down.
                rig.window.releaseAt(control, middle.translated(-60, 50), rig.time += 20, other);
                rig.waitForTimers(300); // A tap on a synth control waits this long.
                rig.deliverChanges();
                CHECK(rig.now() == alone);

                rig.workspace.undo();
                CHECK(rig.now() == rig.song); // The drag is one step, as without the other one.
            }
    }
}

TEST_CASE("Escape goes to whatever is there when the panel has closed during the drag")
{
    DragPage rig{"Mixer"};
    rig.drag("Track 3 volume");
    rig.touchButton("Mixer");
    REQUIRE_FALSE(rig.isPanelOpen());
    rig.touchButton(cloneTitle);
    REQUIRE(rig.workspace.isCloning());
    rig.escape();
    CHECK_FALSE(rig.workspace.isCloning());
    rig.window.releaseAt(rig.page, {1.0f, 1.0f}, rig.time += 20); // Or the next test begins with the button down.
}
