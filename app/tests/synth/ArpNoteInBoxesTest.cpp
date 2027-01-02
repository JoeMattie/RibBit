#include "SynthRig.h"
#include "core/edit/SlotCommands.h"
#include "synth/SongSounds.h"
#include "synth/ToText.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
constexpr std::array pitches{"arpeggio_2", "arpeggio_3", "arpeggio_4", "arpeggio_5"}; // Pitch 1 to 4.
constexpr SlotPosition arpSlot{1, 4}, otherArpSlot{1, 8}, plainSlot{1, 12}, emptySlot{1, 16};
using Chord = std::array<std::optional<int>, ArpPitches::count>;
constexpr Chord majorChord{0, 4, 7, std::nullopt, std::nullopt};
constexpr Chord wideChord{0, 12, 31, std::nullopt, std::nullopt}; // The highest key is further away than a box turns.

ArpPitches arpOf(const Chord& chord)
{
    ArpPitches arp;
    for (size_t which = 0; which < chord.size(); ++which)
        arp.set(which, chord[which]);
    return arp;
}

/// The Synth panel with all controls, and a song with two arp notes and a plain one. The sound has pitches of its own.
struct BoxesRig : SynthRig {
    BoxesRig() : SynthRig(controlTable())
    {
        write(arpSlot, {.pitch = Pitch{67}, .arp = arpOf(majorChord)});
        write(otherArpSlot, {.pitch = Pitch{60}, .arp = arpOf(wideChord)});
        write(plainSlot, {.pitch = Pitch{64}});
        instrument.set(controlInfo(Control::arpeggio2), 5);
        openPage();
        click(emptySlot);
        soundBefore = sound();
    }

    void write(SlotPosition slot, const Note& note) { REQUIRE(app.editor.apply(setSlot(0, slot, note)).ok()); }
    void click(SlotPosition slot)
    {
        app.workspace.tapSlot(slot);
        settle();
    }
    juce::String shown(std::string_view id)
    {
        return tile(id)->createAccessibilityHandler()->getValueInterface()->getCurrentValueAsString();
    }
    juce::StringArray shownPitches()
    {
        juce::StringArray all;
        for (const auto* id : pitches)
            all.add(shown(id));
        return all;
    }
    void typeInto(std::string_view id, const juce::String& text)
    {
        tile(id)->createAccessibilityHandler()->getValueInterface()->setValueAsString(text);
        settle();
    }
    void drag(std::string_view id, float down)
    {
        Pointer pointer{*tile(id)};
        pointer.press();
        pointer.moveBy(0, down);
        pointer.release();
        settle();
    }
    Note noteAt(SlotPosition slot) { return std::get<Note>(app.workspace.shownSlots().at(slot)); }
    ArpPitches chordAt(SlotPosition slot) { return noteAt(slot).arp.value(); }
    void checkSoundIsAsBefore() { CHECK(sound() == soundBefore); }

    Instrument soundBefore;
};

const juce::StringArray pitchesOfSound{"+5 st", "Off", "Off", "Off"};
const juce::StringArray pitchesOfMajor{"+4 st", "+7 st", "Off", "Off"};
} // namespace

TEST_CASE("a click on an arp note shows its chord in the four boxes, and any other slot shows the pitches of the sound")
{
    BoxesRig rig;
    CHECK(rig.shownPitches() == pitchesOfSound);
    rig.click(arpSlot);
    CHECK(rig.shownPitches() == pitchesOfMajor);
    rig.click(plainSlot);
    CHECK(rig.shownPitches() == pitchesOfSound);
    rig.click(otherArpSlot);
    CHECK(rig.shownPitches() == juce::StringArray{"+12 st", "+31 st", "Off", "Off"});
    rig.app.workspace.showSide(PatternSide::automation);
    rig.settle();
    CHECK(rig.shownPitches() == pitchesOfSound);
    rig.checkSoundIsAsBefore();
}

TEST_CASE("with Arp off, the boxes are grey, but not while they show a note")
{
    BoxesRig rig;
    REQUIRE_FALSE(rig.instrument.isArpeggiatorOn());
    for (const auto slot : {emptySlot, plainSlot, arpSlot, emptySlot}) {
        CAPTURE(slot.step);
        rig.click(slot);
        for (const auto* id : pitches)
            CHECK(rig.tile(id)->isEnabled() == (slot == arpSlot));
        CHECK(rig.tile("arpeggio_speed")->isEnabled());
    }
}

TEST_CASE("a box that is turned while it shows a note changes only that note, in one undo step")
{
    BoxesRig rig;
    rig.click(arpSlot);
    const auto before = rig.app.editor.song();
    const auto steps = undoStepsIn(rig.app.editor);
    Pointer pointer{*rig.tile("arpeggio_2")};
    pointer.press();
    for (int move = 0; move < 6; ++move)
        pointer.moveBy(0, -10);
    pointer.release();
    rig.settle();

    const auto changed = rig.chordAt(arpSlot);
    CHECK(changed.at(1).value() > 4);
    CHECK(rig.shown("arpeggio_2") == "+" + juce::String{changed.at(1).value()} + " st");
    CHECK(undoStepsIn(rig.app.editor) == steps + 1);
    CHECK(rig.chordAt(otherArpSlot) == arpOf(wideChord));
    CHECK_FALSE(rig.noteAt(plainSlot).arp);
    rig.checkSoundIsAsBefore();

    rig.click(emptySlot);
    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.app.editor.song() == before);
    rig.click(arpSlot);
    CHECK(rig.shownPitches() == pitchesOfMajor);
}

TEST_CASE("Speed belongs to the sound, also while the boxes show a note")
{
    BoxesRig rig;
    rig.click(arpSlot);
    const auto note = rig.noteAt(arpSlot);
    rig.drag("arpeggio_speed", -500);
    CHECK(rig.sound().controls.at("arpeggio_speed") == ControlValue("all_at_once"));
    CHECK(rig.noteAt(arpSlot) == note);
}

TEST_CASE("a pitch of a note can be typed as far as the keyboard goes, and turned off")
{
    BoxesRig rig;
    rig.click(arpSlot);
    for (const auto& [typed, semitones, shown] : {std::tuple{"25", 25, "+25 st"}, {"-25", -25, "-25 st"},
                                                  {"84", 84, "+84 st"}, {"-84", -84, "-84 st"}, {"99", 84, "+84 st"}}) {
        CAPTURE(typed);
        rig.typeInto("arpeggio_4", typed);
        CHECK(rig.chordAt(arpSlot).at(3) == semitones);
        CHECK(rig.shown("arpeggio_4") == shown);
    }
    rig.typeInto("arpeggio_4", "off");
    CHECK(rig.chordAt(arpSlot) == arpOf(majorChord));
    for (const auto* id : pitches)
        rig.typeInto(id, "off");
    CHECK(rig.chordAt(arpSlot) == ArpPitches{}); // It stays an arp note.
    CHECK(rig.tile("arpeggio_2")->isEnabled());
    rig.checkSoundIsAsBefore();
}

TEST_CASE("a pitch further away than the box turns stays until somebody turns it")
{
    BoxesRig rig;
    rig.click(otherArpSlot);
    rig.drag("arpeggio_3", -200); // The box is at its end already.
    CHECK(rig.chordAt(otherArpSlot) == arpOf(wideChord));
    Pointer{*rig.tile("arpeggio_3")}.doubleTap(); // A note has no preset to go back to.
    rig.settle();
    CHECK(rig.chordAt(otherArpSlot) == arpOf(wideChord));
    CHECK(rig.tile("arpeggio_3")->keyPressed(juce::KeyPress{juce::KeyPress::downKey}));
    CHECK(rig.chordAt(otherArpSlot).at(2) == 23);
}

TEST_CASE("Escape restores an arp pitch in another column during recording")
{
    BoxesRig rig;
    rig.openTwoColumns();
    REQUIRE(rig.app.editor.apply(setSlot(1, arpSlot, Note{.pitch = Pitch{67}, .arp = arpOf(majorChord)})).ok());
    REQUIRE(rig.app.editor.apply(setSlot(1, otherArpSlot, Note{.pitch = Pitch{60}, .arp = arpOf(wideChord)})).ok());
    rig.app.toggles.set(Toggle::velocityChangesSelection, true);
    auto& workspace = rig.app.workspace;
    workspace.setWriting(true);
    workspace.setRecordOn(true);
    workspace.togglePlay();
    rig.run(2400);
    workspace.hearSteps();
    workspace.turnTo(1);
    workspace.select(SlotRect::spanning(arpSlot, otherArpSlot));
    rig.settle();
    REQUIRE(workspace.isRecording());
    REQUIRE(workspace.chosenArpNote());
    ControlTurn turn{rig.instrument, controlInfo(Control::arpeggio2)};
    turn.dragBy(0.2);
    REQUIRE(rig.chordAt(arpSlot) != arpOf(majorChord));
    REQUIRE(rig.chordAt(otherArpSlot).at(1) == rig.chordAt(arpSlot).at(1));
    turn.takeBack();
    CHECK(workspace.isRecording());
    CHECK(rig.chordAt(otherArpSlot) == arpOf(wideChord));
    CHECK(rig.chordAt(arpSlot) == arpOf(majorChord));
}

TEST_CASE("selected arp notes change together when the toggle for velocity says so, and Escape brings each back")
{
    BoxesRig rig;
    const auto select = [&] {
        rig.app.workspace.select(SlotRect::spanning(arpSlot, plainSlot));
        rig.settle();
    };
    select();
    rig.typeInto("arpeggio_3", "9");
    CHECK(rig.chordAt(arpSlot).at(2) == 9);
    CHECK(rig.chordAt(otherArpSlot) == arpOf(wideChord));

    rig.app.toggles.set(Toggle::velocityChangesSelection, true);
    rig.typeInto("arpeggio_3", "10");
    CHECK(rig.chordAt(arpSlot).at(2) == 10);
    CHECK(rig.chordAt(otherArpSlot).at(2) == 10);
    CHECK_FALSE(rig.noteAt(plainSlot).arp);

    const auto before = rig.app.editor.song();
    const auto steps = undoStepsIn(rig.app.editor);
    REQUIRE(rig.chordAt(arpSlot).at(1) != rig.chordAt(otherArpSlot).at(1));
    select();
    ControlTurn turn{rig.instrument, controlInfo(Control::arpeggio2)};
    turn.dragBy(0.2);
    REQUIRE(rig.chordAt(arpSlot).at(1) == rig.chordAt(otherArpSlot).at(1));
    turn.takeBack();
    CHECK(rig.app.editor.song() == before);
    CHECK(undoStepsIn(rig.app.editor) == steps);
}

TEST_CASE("the rest of a drag goes nowhere after another slot is selected, from a note to the sound and back")
{
    BoxesRig rig;
    rig.instrument.setArpeggiator(true);
    rig.settle();
    for (const auto& [first, second] : {std::pair{arpSlot, emptySlot}, {emptySlot, arpSlot}, {arpSlot, otherArpSlot}}) {
        CAPTURE(first.step);
        CAPTURE(second.step);
        rig.click(first);
        Pointer pointer{*rig.tile("arpeggio_2")};
        pointer.press();
        pointer.moveBy(0, -20);
        rig.app.workspace.tapSlot(second);
        const auto now = rig.app.editor.song();
        pointer.moveBy(0, -20);
        pointer.release();
        rig.settle();
        CHECK(rig.app.editor.song() == now);
    }
}

TEST_CASE("a number that somebody is typing for a note goes nowhere after another slot is selected")
{
    BoxesRig rig;
    rig.click(arpSlot);
    const auto before = rig.app.editor.song();
    rig.tile("arpeggio_2")->startTyping("9");
    REQUIRE(rig.tile("arpeggio_2")->isTyping());
    rig.click(otherArpSlot);
    CHECK_FALSE(rig.tile("arpeggio_2")->isTyping());
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("Escape cancels the held arp pitch and keeps the released cutoff")
{
    BoxesRig rig;
    rig.app.toggles.set(Toggle::velocityChangesSelection, true);
    rig.app.workspace.select(SlotRect::spanning(arpSlot, otherArpSlot));
    rig.settle();
    REQUIRE_FALSE(rig.app.workspace.isArmed());
    REQUIRE_FALSE(rig.app.workspace.isRecording());
    const auto before = rig.app.editor.song();
    ControlTurn cutoff{rig.instrument, controlInfo(Control::cutoff)};
    ControlTurn pitch{rig.instrument, controlInfo(Control::arpeggio2)};
    cutoff.dragBy(-0.1);
    REQUIRE(rig.sound() != rig.soundBefore);
    const auto cutoffOnly = rig.app.editor.song();
    pitch.dragBy(2 * pitch.stepDistance());
    REQUIRE(rig.chordAt(arpSlot).at(1) == 6);
    REQUIRE(rig.chordAt(otherArpSlot).at(1) == 6);
    cutoff.end();
    pitch.takeBack();
    CHECK(rig.app.editor.song() == cutoffOnly);
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == before);
    rig.app.workspace.redo();
    CHECK(rig.app.editor.song() == cutoffOnly);
}

TEST_CASE("two fingers on an arp pitch and a sound control share one Undo step")
{
    BoxesRig rig;
    rig.click(arpSlot);
    const auto before = rig.app.editor.song();
    const auto steps = undoStepsIn(rig.app.editor);
    Pointer pitch{*rig.tile("arpeggio_2")};
    Pointer sound{*rig.tile("cutoff")};
    pitch.press();
    sound.press();
    for (int i = 0; i < 3; ++i) {
        pitch.moveBy(0, -10);
        sound.moveBy(0, 10);
    }
    pitch.release();
    sound.release();
    rig.settle();
    REQUIRE(rig.chordAt(arpSlot) != arpOf(majorChord));
    REQUIRE(rig.sound() != rig.soundBefore);
    CHECK(undoStepsIn(rig.app.editor) == steps + 1);
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("a drag of another control goes on while an arp note is selected, and stays one undo step")
{
    BoxesRig rig;
    const auto steps = undoStepsIn(rig.app.editor);
    Pointer pointer{*rig.tile("cutoff")};
    pointer.press();
    pointer.moveBy(0, 20);
    rig.app.workspace.tapSlot(arpSlot);
    const auto before = rig.valueOf("cutoff");
    pointer.moveBy(0, 20);
    pointer.release();
    rig.settle();
    CHECK(rig.valueOf("cutoff") < before);
    CHECK(undoStepsIn(rig.app.editor) == steps + 1);
}

TEST_CASE("what a note shows in the boxes never gets into a sound: Save as")
{
    BoxesRig rig;
    rig.click(arpSlot);
    REQUIRE(rig.shownPitches() == pitchesOfMajor);
    REQUIRE(rig.instrument.saveAs("Mine").ok());
    rig.settle();
    REQUIRE(rig.own.all().size() == 1);
    CHECK(rig.own.all().front().sound.controls == rig.soundBefore.controls);
    CHECK(rig.sound().controls == rig.soundBefore.controls);
}

TEST_CASE("what a note shows in the boxes never gets into a sound: Copy")
{
    BoxesRig rig;
    rig.click(arpSlot);
    REQUIRE(rig.shownPitches() == pitchesOfMajor);
    press(rig.page->titleRow(), "Copy");
    rig.settle();
    REQUIRE(rig.app.editor.song().instruments.size() == 2);
    for (const auto& instrument : rig.app.editor.song().instruments)
        CHECK(instrument.controls == rig.soundBefore.controls);
}

TEST_CASE("what a note shows in the boxes never gets into a sound: Copy from")
{
    BoxesRig rig;
    rig.instrument.switchOscillator(1, true);
    rig.instrument.openOscillator(1);
    rig.instrument.set(controlInfo(Control::tune), 5);
    rig.click(arpSlot);
    REQUIRE(rig.shownPitches() == pitchesOfMajor);
    rig.instrument.copyFromOscillator(0);
    rig.settle();
    CHECK(rig.sound().controls == rig.soundBefore.controls);
    for (const auto& oscillator : rig.sound().otherOscillators)
        for (const auto* id : pitches)
            CHECK_FALSE(oscillator.contains(id));
}

TEST_CASE("what a note shows in the boxes never gets into a sound: a sound of the song")
{
    BoxesRig rig;
    rig.click(arpSlot);
    REQUIRE(rig.shownPitches() == pitchesOfMajor);
    SongSounds songSounds{rig.app};
    REQUIRE(songSounds.save(rig.instrument.number(), "With a note").ok());
    rig.settle();
    CHECK(songSounds.all().back().controls == rig.soundBefore.controls);
    CHECK(rig.sound().controls == rig.soundBefore.controls);
    CHECK(rig.chordAt(arpSlot) == arpOf(majorChord));
}

TEST_CASE("what a note shows in the boxes never gets into a sound: another sound comes, and Undo")
{
    BoxesRig rig;
    rig.click(arpSlot);
    REQUIRE(rig.shownPitches() == pitchesOfMajor);
    rig.instrument.loadNext(1);
    rig.settle();
    CHECK(rig.shownPitches() == pitchesOfMajor);
    CHECK(rig.sound().controls == smallPresets()[1].sound.controls);
    rig.app.workspace.undo();
    rig.settle();
    rig.checkSoundIsAsBefore();
}

TEST_CASE("the heading names the note whose chord is in view, and is whole with the letters of this system")
{
    BoxesRig rig;
    auto& controls = find<juce::Component>(*rig.page, "Controls");
    const auto pictureOfHeading = [&] {
        const auto& first = *rig.tile("arpeggio_2");
        const auto& second = *rig.tile("arpeggio_3");
        const auto area = first.getBounds().withRight(second.getRight()).withHeight(15).translated(0, -15);
        return controls.createComponentSnapshot(area.withTop(std::max(0, area.getY())));
    };
    const auto isSame = [](const juce::Image& one, const juce::Image& other) {
        for (int y = 0; y < one.getHeight(); ++y)
            for (int x = 0; x < one.getWidth(); ++x)
                if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                    return false;
        return true;
    };
    const auto ofSound = pictureOfHeading();
    rig.click(arpSlot);
    CHECK(rig.instrument.arpNoteName() == "G-2");
    CHECK_FALSE(isSame(pictureOfHeading(), ofSound));
    CHECK(rig.tile("arpeggio_2")->getTitle() == "Arpeggiator Pitch 1 of G-2");
    rig.click(plainSlot);
    CHECK(isSame(pictureOfHeading(), ofSound));
    CHECK(rig.tile("arpeggio_2")->getTitle() == "Arpeggiator Pitch 1");

    const auto room = static_cast<float>(rig.tile("arpeggio_3")->getRight() - rig.tile("arpeggio_2")->getX());
    for (const auto* name : {"ARPEGGIATOR: G-2", "ARPEGGIATOR: G#6"})
        CHECK(juce::GlyphArrangement::getStringWidth(look::font::label(), name) <= room);
}

namespace {
/// Keys on the piano, all of the same moment, with Arp on.
struct HeldKeysRig : BoxesRig {
    HeldKeysRig()
    {
        instrument.setArpeggiator(true);
        app.workspace.keyClock = [] { return LiveEngine::Clock::time_point{std::chrono::seconds{1}}; };
        settle();
        soundBefore = sound();
    }

    void press(int pitch)
    {
        keys.push_back(app.workspace.pressKey(Pitch{pitch}));
        settle();
    }
    void letGo()
    {
        for (const auto key : keys)
            app.workspace.letGo(key);
        keys.clear();
        settle();
    }

    std::vector<Press> keys;
};
} // namespace

TEST_CASE("while a chord is held with Arp on, the boxes show it, also with an arp note at the cursor")
{
    const auto& second = controlInfo(Control::arpeggio2);
    HeldKeysRig rig;
    rig.app.workspace.setWriting(false);
    for (const auto slot : {emptySlot, otherArpSlot}) {
        CAPTURE(slot.step);
        rig.click(slot);
        const auto before = rig.shownPitches();
        rig.press(59);
        CHECK(rig.shownPitches() == before); // One key is no chord.
        rig.press(55);
        CHECK(rig.shown("arpeggio_2") == "+4 st");
        CHECK(rig.shown("arpeggio_3") == "Off");
        CHECK(rig.tile("arpeggio_2")->getTitle() == toText(second.group) + " " + toText(second.name) + " of G-1");
        rig.press(62);
        CHECK(rig.shownPitches() == pitchesOfMajor);
        rig.letGo();
        CHECK(rig.shownPitches() == before);
    }
    rig.checkSoundIsAsBefore();
}

TEST_CASE("nothing but the keys changes a chord while it is held")
{
    HeldKeysRig rig;
    rig.app.workspace.setWriting(false);
    rig.click(otherArpSlot);
    const auto before = rig.app.editor.song();
    for (const int pitch : {55, 59, 62})
        rig.press(pitch);
    rig.drag("arpeggio_2", -60);
    rig.typeInto("arpeggio_3", "9");
    CHECK(rig.shownPitches() == pitchesOfMajor);
    CHECK(rig.app.editor.song() == before);
    rig.letGo();
    rig.drag("arpeggio_2", 60);
    CHECK(rig.chordAt(otherArpSlot).at(1).value() < 12);
    rig.checkSoundIsAsBefore();
}

TEST_CASE("a turn that has begun ends when keys make a chord, whether it went into the sound or into a note")
{
    for (const auto slot : {emptySlot, otherArpSlot}) {
        CAPTURE(slot.step);
        HeldKeysRig rig;
        rig.app.workspace.setWriting(false);
        rig.click(slot);
        const auto before = rig.app.editor.song();
        Pointer pointer{*rig.tile("arpeggio_2")};
        pointer.press();
        pointer.moveBy(0, -30);
        rig.settle();
        const auto turned = rig.app.editor.song();
        CHECK(turned != before);
        rig.press(55);
        rig.press(59);
        pointer.moveBy(0, -30);
        rig.settle();
        CHECK(rig.shown("arpeggio_2") == "+4 st");
        rig.letGo();
        pointer.moveBy(0, -30);
        pointer.release();
        rig.settle();
        CHECK(rig.app.editor.song() == turned);
    }
}

TEST_CASE("the boxes of another instrument show its own pitches while a chord is held on the first one")
{
    HeldKeysRig rig;
    rig.app.workspace.setWriting(false);
    rig.instrument.addCopy();
    const auto open = [&](int number) {
        rig.instrument.open(number);
        rig.settle();
    };
    open(1);
    rig.press(55);
    rig.press(59);
    REQUIRE(rig.shown("arpeggio_2") == "+4 st");

    open(2);
    CHECK(rig.shownPitches() == pitchesOfSound);
    CHECK(rig.tile("arpeggio_2")->getTitle() == "Arpeggiator Pitch 1");
    rig.typeInto("arpeggio_2", "9");
    CHECK(rig.shown("arpeggio_2") == "+9 st");
    rig.instrument.setArpeggiator(false);
    rig.settle();
    CHECK_FALSE(rig.tile("arpeggio_2")->isEnabled());

    open(1);
    CHECK(rig.shown("arpeggio_2") == "+4 st"); // The keys are still down.
    rig.letGo();
    CHECK(rig.shownPitches() == pitchesOfSound);
    rig.checkSoundIsAsBefore();
}

TEST_CASE("nobody can type into a box while it shows a chord that is held")
{
    HeldKeysRig rig;
    rig.app.workspace.setWriting(false);
    auto& box = *rig.tile("arpeggio_2");
    typeKey(box, juce::KeyPress{juce::KeyPress::returnKey});
    REQUIRE(box.isTyping());
    rig.press(55);
    CHECK(box.isTyping()); // One key is no chord.
    rig.press(59);
    CHECK_FALSE(box.isTyping());
    for (const int key : {juce::KeyPress::returnKey, static_cast<int>('9')}) {
        typeKey(box, juce::KeyPress{key, {}, static_cast<juce::juce_wchar>(key)});
        CHECK_FALSE(box.isTyping());
    }
    rig.letGo();
    typeKey(box, juce::KeyPress{juce::KeyPress::returnKey});
    CHECK(box.isTyping());
    rig.checkSoundIsAsBefore();
}

TEST_CASE("typing the displayed arp pitch applies it to the other selected notes")
{
    BoxesRig rig;
    rig.app.toggles.set(Toggle::velocityChangesSelection, true);
    rig.app.workspace.select(SlotRect::spanning(arpSlot, plainSlot));
    rig.settle();
    const auto before = rig.app.editor.song();
    rig.typeInto("arpeggio_2", "4");
    CHECK(rig.chordAt(otherArpSlot).at(1) == 4);
    CHECK(rig.chordAt(arpSlot) == arpOf(majorChord));
    CHECK_FALSE(rig.noteAt(plainSlot).arp);
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("Return applies a retyped formatted arp pitch to the selection")
{
    BoxesRig rig;
    rig.app.toggles.set(Toggle::velocityChangesSelection, true);
    rig.app.workspace.select(SlotRect::spanning(arpSlot, plainSlot));
    rig.settle();
    const auto before = rig.app.editor.song();
    const auto steps = undoStepsIn(rig.app.editor);
    auto& tile = *rig.tile("arpeggio_2");
    tile.startTyping();
    auto& field = test::find<juce::TextEditor>(tile, tile.getTitle());
    REQUIRE(field.getText() == "+4 st");

    SUBCASE("retype the selected text")
    {
        field.insertTextAtCaret("+4 st");
        field.keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        rig.settle();
        CHECK(rig.chordAt(arpSlot).at(1) == 4);
        CHECK(rig.chordAt(otherArpSlot).at(1) == 4);
        REQUIRE(undoStepsIn(rig.app.editor) == steps + 1);
        rig.app.workspace.undo();
    }
    SUBCASE("leave the text untouched")
    {
        field.keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        rig.settle();
    }
    SUBCASE("lose focus without typing")
    {
        field.focusLost(juce::Component::focusChangedDirectly);
        rig.settle();
    }
    SUBCASE("cancel the retyped text")
    {
        field.insertTextAtCaret("+4 st");
        field.keyPressed(juce::KeyPress{juce::KeyPress::escapeKey});
        rig.settle();
    }
    CHECK_FALSE(tile.isTyping());
    CHECK(rig.app.editor.song() == before);
    CHECK(undoStepsIn(rig.app.editor) == steps);
}
