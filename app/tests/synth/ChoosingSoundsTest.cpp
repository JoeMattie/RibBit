#include "HiddenWindow.h"
#include "SynthRig.h"

using namespace iconsequence;
using test::Pointer;
using test::SynthRig;

namespace {
using Recording = std::vector<float>;

// A song whose notes sound on the cursor's track and on another one. The page has instrument 1 open and shows
// all sounds, with one of the person's own among them.
struct ChoosingRig : SynthRig {
    explicit ChoosingRig(InstrumentNumber songPlays = InstrumentNumber{2}) : SynthRig(controlTable(), builtInPresets())
    {
        auto song = makeNewSong();
        song.instruments = {soundCalled("Buzz Bass"), soundCalled("Major Pad")};
        const auto put = [&](int track, int step, int pitch) {
            const SlotPosition place{track, step};
            song.patterns.at(static_cast<size_t>(rowOf(track))).at(inPattern(place)) =
                Note{.pitch = Pitch{pitch}, .instrument = songPlays};
        };
        put(0, 0, 60);
        put(0, 2, 64);
        put(0, 3, 67);
        put(3, 1, 48);
        put(3, 4, 50);
        REQUIRE(app.workspace.openSong(song).ok());

        auto mine = soundCalled("Buzz Bass");
        mine.name = "Mine";
        REQUIRE(own.save({mine}).ok());
        openPage(SynthPage::Shows::sounds);
        settle();
    }

    static Instrument soundCalled(std::string_view name)
    {
        const auto& all = builtInPresets();
        const auto found = std::ranges::find(all, name, [](const Preset& preset) { return preset.sound.name; });
        REQUIRE(found != all.end());
        return found->sound;
    }

    Recording record(int frames)
    {
        constexpr int blockFrames = 480;
        Recording both;
        for (int done = 0; done < frames; done += blockFrames) {
            std::vector<float> left(blockFrames), right(blockFrames);
            app.engine.process(left.data(), right.data(), blockFrames);
            model.refreshHeardPlayhead();
            both.insert(both.end(), left.begin(), left.end());
            both.insert(both.end(), right.begin(), right.end());
        }
        return both;
    }

    ChoiceButtons& waveforms()
    {
        page->show(SynthPage::Shows::controls);
        return *choices("waveform");
    }

    void play()
    {
        app.workspace.togglePlay();
        REQUIRE(app.workspace.isPlaying());
    }
};

float loudest(const Recording& recording)
{
    float level = 0;
    for (const float sample : recording)
        level = std::max(level, std::abs(sample));
    return level;
}

using Choice = std::function<void(ChoosingRig&)>;

struct NamedChoice {
    std::string name;
    Choice make;
};

// Everything on the page that chooses a waveform. Instrument 1 has Saw, and each of these goes on to Stair Saw.
const std::vector<NamedChoice>& everyWaveformChoice()
{
    static const std::vector<NamedChoice> all{
        {"a click on a waveform", [](ChoosingRig& rig) { test::press(rig.waveforms(), "Wave Stair Saw"); }},
        {"an arrow key on the waveforms",
         [](ChoosingRig& rig) { CHECK(rig.waveforms().keyPressed(juce::KeyPress{juce::KeyPress::rightKey})); }},
        {"the mouse wheel over the waveforms", [](ChoosingRig& rig) { Pointer{rig.waveforms()}.turnWheel(1); }}};
    return all;
}

// Everything on the page that puts a sound into an instrument.
const std::vector<NamedChoice>& everySoundChoice()
{
    static const std::vector<NamedChoice> all{
        {"the next sound", [](ChoosingRig& rig) { test::press(rig.page->titleRow(), "Next sound"); }},
        {"the previous sound", [](ChoosingRig& rig) { test::press(rig.page->titleRow(), "Previous sound"); }},
        {"a built-in sound in the list", [](ChoosingRig& rig) { test::press(*rig.page, "Kick"); }},
        {"an own sound in the list", [](ChoosingRig& rig) { test::press(*rig.page, "Mine"); }},
        {"the first sound of a new instrument", [](ChoosingRig& rig) {
             rig.instrument.open(3);
             rig.settle();
             REQUIRE(rig.instrument.isEmptySlot());
             test::press(*rig.page, "Kick");
         }}};
    return all;
}

std::vector<NamedChoice> everyChoice()
{
    auto all = everySoundChoice();
    all.insert(all.end(), everyWaveformChoice().begin(), everyWaveformChoice().end());
    return all;
}

// A choice for instrument 1, and what the page does with the song then, but without the page. So only what the page
// adds can differ.
struct ChoiceAndChange {
    NamedChoice choice;
    Choice change;
};

const std::vector<ChoiceAndChange>& choicesAndChanges()
{
    static const auto one = InstrumentNumber{1};
    static const std::vector<ChoiceAndChange> all{
        {{"a sound", [](ChoosingRig& rig) { test::press(*rig.page, "Kick"); }},
         [](ChoosingRig& rig) {
             REQUIRE(rig.app.workspace.change(replaceInstrument(one, ChoosingRig::soundCalled("Kick"))));
         }},
        {everyWaveformChoice().front(), [](ChoosingRig& rig) {
             REQUIRE(rig.app.workspace.change(setInstrumentControl(one, "waveform", "stair_saw")));
         }}};
    return all;
}

constexpr int stepFrames = ChoosingRig::framesPerStep;
constexpr int middleOfAStep = stepFrames / 2;
constexpr int longestFadeOut = 4 * 48000; // Of the sounds that these tests play.

// Starts the song, makes the choice while its first note sounds, and records to the end of the notes.
Recording songIn(ChoosingRig& rig, const Choice& choice)
{
    rig.play();
    auto recording = rig.record(middleOfAStep);
    choice(rig);
    rig.settle();
    const auto rest = rig.record(6 * stepFrames);
    recording.insert(recording.end(), rest.begin(), rest.end());
    return recording;
}

Recording songWith(const Choice& choice, InstrumentNumber songPlays = InstrumentNumber{2})
{
    ChoosingRig rig{songPlays};
    return songIn(rig, choice);
}
} // namespace

TEST_CASE("choosing any sound or waveform while the song plays leaves the recording exactly the song")
{
    const auto song = songWith([](ChoosingRig&) {});
    REQUIRE(loudest(song) > 0.01f);
    for (const auto& choice : everyChoice()) {
        CAPTURE(choice.name);
        CHECK((songWith(choice.make) == song));
    }
}

TEST_CASE("choosing any sound or waveform while the song is stopped plays it for a moment")
{
    for (const auto& choice : everyChoice()) {
        CAPTURE(choice.name);
        ChoosingRig rig;
        CHECK(loudest(rig.record(4800)) == 0.0f);
        choice.make(rig);
        rig.settle();
        CHECK(loudest(rig.record(4800)) > 0.01f);
        test::wait(700);
        CHECK_FALSE(rig.isStillSounding());
    }
}

TEST_CASE("a choice for the notes of the song itself changes those notes and adds nothing")
{
    const auto one = InstrumentNumber{1};
    const auto unchanged = songWith([](ChoosingRig&) {}, one);
    for (const auto& [choice, change] : choicesAndChanges()) {
        CAPTURE(choice.name);
        const auto expected = songWith(change, one);
        REQUIRE((expected != unchanged));
        CHECK((songWith(choice.make, one) == expected));
    }
}

TEST_CASE("choices are heard again once the song was stopped")
{
    ChoosingRig rig;
    rig.play();
    rig.record(stepFrames);
    rig.app.workspace.togglePlay();
    rig.record(longestFadeOut);
    REQUIRE_FALSE(rig.isStillSounding());
    test::press(*rig.page, "Kick");
    CHECK(loudest(rig.record(4800)) > 0.01f);
}

TEST_CASE("hold to hear and the piano keys sound while the song plays, also after a choice")
{
    ChoosingRig rig;
    REQUIRE(rig.app.editor.apply(clearSlots(rig.app.workspace.shownPlace(), SlotRect::wholeGrid())));
    rig.play();
    test::press(*rig.page, "Major Pad");
    rig.settle();
    REQUIRE(loudest(rig.record(4800)) == 0.0f);

    SUBCASE("hold to hear")
    {
        Pointer pointer{rig.inTitle("Hold to hear")};
        pointer.press();
        CHECK(loudest(rig.record(4800)) > 0.01f);
        pointer.release();
    }
    SUBCASE("hold to hear with a screen reader")
    {
        auto& button = dynamic_cast<HoldToHearButton&>(rig.inTitle("Hold to hear"));
        REQUIRE(button.createAccessibilityHandler()->getActions().invoke(juce::AccessibilityActionType::press));
        CHECK(loudest(rig.record(4800)) > 0.01f);
        test::wait(700);
    }
    SUBCASE("a piano key")
    {
        rig.app.workspace.setWriting(false);
        const auto key = rig.app.workspace.pressKey(Pitch{64});
        CHECK(loudest(rig.record(4800)) > 0.01f);
        rig.app.workspace.letGo(key);
    }
    rig.record(longestFadeOut);
    CHECK_FALSE(rig.isStillSounding());
}

TEST_CASE("a choice leaves a note alone that a person holds")
{
    const auto heldWhile = [](bool songPlays, const Choice& choice) {
        ChoosingRig rig;
        rig.app.workspace.setWriting(false);
        if (songPlays)
            rig.play();
        const auto key = rig.app.workspace.pressKey(Pitch{64});
        auto recording = rig.record(middleOfAStep);
        choice(rig);
        const auto rest = rig.record(stepFrames);
        recording.insert(recording.end(), rest.begin(), rest.end());
        rig.app.workspace.letGo(key);
        return recording;
    };
    for (const bool songPlays : {true, false}) {
        CAPTURE(songPlays);
        for (const auto& [choice, change] : choicesAndChanges()) {
            CAPTURE(choice.name);
            const auto expected = heldWhile(songPlays, change);
            REQUIRE(loudest(expected) > 0.01f);
            CHECK((heldWhile(songPlays, choice.make) == expected));
        }
    }
}

TEST_CASE("play ends the sound of a choice that was made just before")
{
    const auto playAfter = [](const Choice& choice) {
        ChoosingRig rig;
        choice(rig);
        rig.record(4800);
        rig.play();
        rig.record(480); // What still rings is cut off within 5 ms.
        return rig.record(3 * stepFrames);
    };
    for (const auto& [choice, change] : choicesAndChanges()) {
        CAPTURE(choice.name);
        CHECK((playAfter(choice.make) == playAfter(change)));
    }
}

TEST_CASE("a chosen waveform plays the note under the cursor, or C-2, exactly like the same sound from the list")
{
    const auto one = InstrumentNumber{1};
    const Note atCursor{.pitch = Pitch{64}, .instrument = InstrumentNumber{2}, .velocity = Velocity{40}};
    for (const auto hasNote : {true, false}) {
        CAPTURE(hasNote);
        const auto heardAfter = [&](const Choice& choice) {
            ChoosingRig rig;
            auto stairSaw = ChoosingRig::soundCalled("Buzz Bass");
            stairSaw.name = "Buzz with Stair Saw";
            stairSaw.controls["waveform"] = "stair_saw";
            REQUIRE(rig.own.save({stairSaw}).ok());
            rig.put(0, 2, hasNote ? Slot{atCursor} : Slot{});
            rig.app.workspace.tapSlot({0, 2}); // Also opens the instrument of the note.
            rig.app.workspace.setInstrument(one);
            rig.settle();
            choice(rig);
            return rig.record(4800);
        };
        const auto note = hasNote ? Note{.pitch = Pitch{64}, .instrument = one, .velocity = Velocity{40}}
                                  : Note{.pitch = Pitch{60}, .instrument = one};
        const auto expected = heardAfter([&](ChoosingRig& rig) {
            REQUIRE(rig.app.workspace.change(setInstrumentControl(one, "waveform", "stair_saw")));
            rig.app.workspace.pressNote(note);
        });
        REQUIRE(loudest(expected) > 0.01f);
        REQUIRE((heardAfter([&](ChoosingRig& rig) { rig.app.workspace.pressNote(note); }) != expected)); // With Saw.
        CHECK((heardAfter([](ChoosingRig& rig) { test::press(*rig.page, "Buzz with Stair Saw"); }) == expected));
        for (const auto& choice : everyWaveformChoice()) {
            CAPTURE(choice.name);
            CHECK((heardAfter(choice.make) == expected));
        }
    }
}

TEST_CASE("of two quick clicks on waveforms, the second ends the sound of the first")
{
    constexpr int frames = 4800;
    const auto secondClick = [](const std::function<void(ChoosingRig&, test::HiddenWindow&)>& first) {
        ChoosingRig rig;
        auto& waveforms = rig.waveforms();
        test::HiddenWindow window{*rig.page};
        first(rig, window);
        rig.record(frames);
        window.click(test::buttonNamed(waveforms, "Wave Stair Saw"), 1'000'120);
        rig.record(frames); // The first one fades out for 60 ms.
        const auto heard = rig.record(frames);
        test::wait(700);
        CHECK_FALSE(rig.isStillSounding());
        return heard;
    };
    const auto afterAClick = secondClick([](ChoosingRig& rig, test::HiddenWindow& window) {
        window.click(test::buttonNamed(rig.waveforms(), "Wave Sine"), 1'000'000);
        CHECK(loudest(rig.record(480)) > 0.0f);
    });
    const auto alone = secondClick([](ChoosingRig& rig, test::HiddenWindow&) { rig.record(480); });
    REQUIRE(loudest(alone) > 0.01f);
    CHECK((afterAClick == alone));
}

TEST_CASE("a click on the waveform that is chosen already plays it again and changes nothing")
{
    ChoosingRig rig;
    const auto before = rig.sound();
    test::press(rig.waveforms(), "Wave Saw");
    CHECK(loudest(rig.record(4800)) > 0.01f);
    CHECK(rig.sound() == before);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("each choice of a waveform is one undo step, and undo and redo make no sound")
{
    for (const auto& choice : everyWaveformChoice()) {
        CAPTURE(choice.name);
        ChoosingRig rig;
        const auto before = rig.sound();
        choice.make(rig);
        const auto after = rig.sound();
        REQUIRE((after != before));
        CHECK(test::undoStepsIn(rig.app.editor) == 1);
        test::wait(700);
        REQUIRE_FALSE(rig.isStillSounding());

        rig.app.workspace.undo();
        rig.settle();
        CHECK(rig.sound() == before);
        CHECK(loudest(rig.record(4800)) == 0.0f);
        rig.app.workspace.redo();
        rig.settle();
        CHECK(rig.sound() == after);
        CHECK(loudest(rig.record(4800)) == 0.0f);
    }
}

TEST_CASE("nothing sounds when somebody does not choose a waveform")
{
    const std::vector<NamedChoice> others{
        {"another instrument", [](ChoosingRig& rig) { rig.instrument.open(2); }},
        {"another song",
         [](ChoosingRig& rig) {
             auto song = makeNewSong();
             song.instruments = {ChoosingRig::soundCalled("Toy Bell")};
             REQUIRE(rig.app.workspace.openSong(song).ok());
         }},
        {"a chord", [](ChoosingRig& rig) { test::press(*rig.page, "Chord Major"); }},
        {"a knob", [](ChoosingRig& rig) { Pointer{*rig.tile("cutoff")}.turnWheel(3); }},
        {"an arrow key at the last waveform",
         [](ChoosingRig& rig) {
             rig.instrument.set(controlInfo(Control::waveform), controlInfo(Control::waveform).highest);
             CHECK(rig.waveforms().keyPressed(juce::KeyPress{juce::KeyPress::rightKey}));
         }},
        {"less than a notch of the wheel", [](ChoosingRig& rig) { Pointer{rig.waveforms()}.turnWheel(0.3f); }},
        {"a click that began on another sound", [](ChoosingRig& rig) {
             test::HiddenWindow window{*rig.page};
             const auto& button = test::buttonNamed(rig.waveforms(), "Wave Organ");
             window.press(button, 1'000'000);
             rig.instrument.load(ChoosingRig::soundCalled("Toy Bell"));
             window.release(button, 1'000'100);
             CHECK(rig.sound() == ChoosingRig::soundCalled("Toy Bell"));
         }}};
    for (const auto& other : others) {
        CAPTURE(other.name);
        ChoosingRig rig;
        rig.waveforms();
        other.make(rig);
        rig.settle();
        CHECK(loudest(rig.record(4800)) == 0.0f);
    }
}

TEST_CASE("a choice makes no sound on a muted track, or while only another one is on solo")
{
    for (const auto byMute : {true, false})
        for (const auto& choice : everyChoice()) {
            CAPTURE(byMute);
            CAPTURE(choice.name);
            const auto silence = [&](bool isSilent) { return byMute ? setMuted(0, isSilent) : setSolo(4, isSilent); };
            ChoosingRig rig;
            REQUIRE(rig.app.workspace.change(silence(true)));
            rig.record(4800);
            choice.make(rig);
            CHECK(loudest(rig.record(4800)) == 0.0f);
            REQUIRE(rig.app.workspace.change(silence(false)));
            CHECK(loudest(rig.record(4800)) > 0.01f);
        }
}

TEST_CASE("Set notes while the song plays changes only the notes that start later")
{
    const auto one = InstrumentNumber{1}, two = InstrumentNumber{2};
    const auto unchanged = songWith([](ChoosingRig&) {}, one);
    const auto afterSetNotes = songWith(
        [&](ChoosingRig& rig) {
            rig.app.workspace.selectAll();
            rig.app.workspace.setInstrument(two);
            test::press(rig.page->titleRow(), "Set notes");
        },
        one);

    ChoosingRig changedBefore{two};
    REQUIRE(changedBefore.app.workspace.change(setInstrumentOfNotes(0, SlotRect::single({}), one)));
    const auto expected = songIn(changedBefore, [](ChoosingRig&) {});
    REQUIRE((expected != unchanged));
    CHECK((afterSetNotes == expected));
}
