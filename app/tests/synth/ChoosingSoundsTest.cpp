#include "../HiddenWindow.h"
#include "SynthRig.h"
#include "controls/ControlsArea.h"
#include "tests/support/Songs.h"

using namespace iconsequence;
using test::Pointer;
using test::SynthRig;

namespace {
using Recording = std::vector<float>;

// A song whose notes sound on the cursor's track and on another one. The page has instrument 1 open and shows
// all sounds, with one of the person's own among them.
struct ChoosingRig : SynthRig {
    // The limiter at the end of the mixer leaves the sum of a few such notes as it is.
    static constexpr Velocity quiet{40};

    explicit ChoosingRig(InstrumentNumber songPlays = InstrumentNumber{2}) : SynthRig(controlTable(), builtInPresets())
    {
        auto song = songWithFourPatterns();
        song.instruments = {soundCalled("Buzz Bass"), soundCalled("Major Pad")};
        const auto put = [&](int track, int step, int pitch) {
            const SlotPosition place{track, step};
            song.patterns.at(static_cast<size_t>(rowOf(track))).at(inPattern(place)) =
                Note{.pitch = Pitch{pitch}, .instrument = songPlays, .velocity = quiet};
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

    void clearNotes()
    {
        REQUIRE(app.editor.apply(clearSlots(app.workspace.shownPlace(), SlotRect::wholeGrid())));
        settle();
    }
};

float loudest(const Recording& recording)
{
    float level = 0;
    for (const float sample : recording)
        level = std::max(level, std::abs(sample));
    return level;
}

Recording minus(Recording one, const Recording& other)
{
    REQUIRE(one.size() == other.size());
    std::ranges::transform(one, other, one.begin(), std::minus{});
    return one;
}

void append(Recording& to, const Recording& from)
{
    to.insert(to.end(), from.begin(), from.end());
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
         [](ChoosingRig& rig) { CHECK(rig.waveforms().keyPressed(juce::KeyPress{juce::KeyPress::rightKey})); }}};
    return all;
}

const std::vector<NamedChoice>& everyArrowChoice()
{
    static const std::vector<NamedChoice> all{
        {"the next sound", [](ChoosingRig& rig) { test::press(rig.page->titleRow(), "Next sound"); }},
        {"the previous sound", [](ChoosingRig& rig) { test::press(rig.page->titleRow(), "Previous sound"); }}};
    return all;
}

const std::vector<NamedChoice>& everyListChoice()
{
    static const std::vector<NamedChoice> all{
        {"a built-in sound in the list", [](ChoosingRig& rig) { test::press(*rig.page, "Kick"); }},
        {"an own sound in the list", [](ChoosingRig& rig) { rig.pressInList("Mine"); }},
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
    auto all = everyArrowChoice();
    all.insert(all.end(), everyListChoice().begin(), everyListChoice().end());
    all.insert(all.end(), everyWaveformChoice().begin(), everyWaveformChoice().end());
    return all;
}

// Another sound for instrument 1.
std::vector<NamedChoice> everyOtherSound()
{
    auto all = everyArrowChoice();
    all.insert(all.end(), {everyListChoice().at(0), everyListChoice().at(1)});
    return all;
}

// What the page does with the song for a choice, but without the page. So only what the page adds can differ.
Choice changeOf(const Choice& choice)
{
    ChoosingRig rig;
    choice(rig);
    return [sound = rig.sound()](ChoosingRig& other) {
        REQUIRE(other.app.workspace.change(replaceInstrument(InstrumentNumber{1}, sound)));
    };
}

// The same, written out for one sound and one waveform.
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

TEST_CASE("choosing a waveform while the song plays leaves the recording exactly the song")
{
    const auto song = songWith([](ChoosingRig&) {});
    REQUIRE(loudest(song) > 0.01f);
    for (const auto& choice : everyWaveformChoice()) {
        CAPTURE(choice.name);
        CHECK((songWith(choice.make) == song));
    }
}

TEST_CASE("while the song plays, another sound is left to its audible notes, and a chosen one is heard each time")
{
    struct Column {
        std::string name;
        Choice arrange;
        bool letsSoundBeHeard; // With notes of instrument 1, so another sound for that is silent.
    };
    const auto one = InstrumentNumber{1}, two = InstrumentNumber{2};
    const auto changeAll = [](ChoosingRig& rig, std::vector<Command> commands) {
        for (const auto& command : commands)
            REQUIRE(rig.app.workspace.change(command));
    };
    const SlotRect firstTrack{.track = 0, .step = 0, .tracks = 1, .steps = stepCount};
    const SlotRect topRow{.track = 0, .step = 0, .tracks = tracksInPattern, .steps = stepCount};
    const Note below{.pitch = Pitch{48}, .instrument = one, .velocity = ChoosingRig::quiet};
    const std::vector<Column> columns{
        {"notes of the instrument", [](ChoosingRig&) {}, true},
        {"notes of another one",
         [&](ChoosingRig& rig) { changeAll(rig, {setInstrumentOfNotes(0, SlotRect::wholeGrid(), two)}); }, false},
        {"notes of the instrument on a muted track",
         [&](ChoosingRig& rig) { changeAll(rig, {setInstrumentOfNotes(0, firstTrack, two), setMuted(3, true)}); },
         false},
        {"notes of the instrument on four tracks that are muted together",
         [&](ChoosingRig& rig) {
             changeAll(rig, {setSlot(0, {5, 1}, below), setInstrumentOfNotes(0, topRow, two),
                             setTrackGroupMuted(1, true)});
         },
         false},
        {"notes of the instrument, and SOLO on another track",
         [&](ChoosingRig& rig) { changeAll(rig, {setInstrumentOfNotes(0, firstTrack, two), setSolo(0, true)}); },
         false}};
    const auto recordingWith = [&](const Column& column, const Choice& choice, bool hasNotes) {
        ChoosingRig rig{one};
        column.arrange(rig);
        rig.app.workspace.tapSlot({0, 1}); // An empty slot, so that the choice plays C-2 with and without the notes.
        if (!hasNotes)
            rig.clearNotes();
        return songIn(rig, choice);
    };
    const auto check = [&](const Column& column, const Choice& choice, const Choice& change, bool isHeard) {
        const auto song = recordingWith(column, change, true), both = recordingWith(column, choice, true);
        REQUIRE(loudest(song) > 0.01f);
        if (!isHeard) {
            CHECK((both == song));
            return;
        }
        const auto alone = recordingWith(column, choice, false);
        CHECK(loudest(alone) > 0.01f);
        CHECK(loudest(minus(minus(both, song), alone)) < 0.0001f);
    };
    for (const auto& column : columns) {
        CAPTURE(column.name);
        for (const auto& choice : everyOtherSound()) {
            CAPTURE(choice.name);
            check(column, choice.make, changeOf(choice.make), !column.letsSoundBeHeard);
        }
        const auto again = [](ChoosingRig& rig) { rig.pressInList("Buzz Bass"); };
        check(column, again, [](ChoosingRig&) {}, true);
    }
}

TEST_CASE("a silent choice right after the chosen sound ends it, leaving the song exactly")
{
    constexpr int quickGap = 4800; // 100 ms, well under half a second.
    constexpr int releaseFrames = 4800; // Longer than the 60 ms release of this sound.
    const auto recording = [&](const NamedChoice& second, bool movesCursor, bool firstClick) {
        ChoosingRig rig{InstrumentNumber{1}};
        rig.play();
        Recording all = rig.record(middleOfAStep);
        append(all, rig.record(quickGap));
        if (firstClick) {
            rig.pressInList("Buzz Bass"); // Already chosen, so heard each time.
            rig.settle();
        }
        append(all, rig.record(quickGap));
        if (movesCursor)
            rig.app.workspace.select(SlotRect::single({5, 3}));
        second.make(rig); // Silent, because the column has notes of instrument 1.
        rig.settle();
        append(all, rig.record(6 * stepFrames));
        return all;
    };
    for (const auto& choice : everyOtherSound()) {
        CAPTURE(choice.name);
        for (const bool movesCursor : {false, true}) {
            CAPTURE(movesCursor);
            const auto song = recording(choice, movesCursor, false);
            const auto both = recording(choice, movesCursor, true);
            REQUIRE(both.size() == song.size());
            const auto extra = minus(both, song);
            const auto secondChoice = 2 * (middleOfAStep + 2 * quickGap);
            const auto firstPart = Recording(extra.begin(), extra.begin() + secondChoice);
            REQUIRE(loudest(firstPart) > 0.001f);
            const auto window = 2 * 240; // 5 ms, stereo.
            const Recording before(extra.begin() + secondChoice - window, extra.begin() + secondChoice);
            const Recording after(extra.begin() + secondChoice, extra.begin() + secondChoice + window);
            REQUIRE(loudest(before) > 0.001f);
            CHECK(loudest(after) > 0.25f * loudest(before)); // Fades for its release, without a jump.
            const auto afterRelease = static_cast<std::ptrdiff_t>(secondChoice + 2 * releaseFrames);
            const Recording tailBoth(both.begin() + afterRelease, both.end());
            const Recording tailSong(song.begin() + afterRelease, song.end());
            CHECK(loudest(minus(tailBoth, tailSong)) < 0.00001f);
        }
    }
}

TEST_CASE("three quick choices through the list and both arrows are heard, silent and heard again")
{
    constexpr int quickGap = 4800;
    constexpr int releaseFrames = 4800;
    const auto recording = [&](const NamedChoice& second, bool firstAndThird) {
        ChoosingRig rig{InstrumentNumber{1}};
        rig.play();
        Recording all = rig.record(middleOfAStep);
        append(all, rig.record(quickGap));
        if (firstAndThird) {
            rig.pressInList("Buzz Bass");
            rig.settle();
        }
        append(all, rig.record(quickGap));
        second.make(rig); // Silent.
        rig.settle();
        append(all, rig.record(2 * quickGap));
        if (firstAndThird) {
            const juce::String chosenName = rig.sound().name;
            rig.pressInList(chosenName); // The sound that is chosen again is heard.
            rig.settle();
        }
        append(all, rig.record(quickGap));
        append(all, rig.record(3 * stepFrames));
        return all;
    };
    for (const auto& choice : everyOtherSound()) {
        CAPTURE(choice.name);
        const auto song = recording(choice, false), both = recording(choice, true);
        REQUIRE(both.size() == song.size());
        const auto firstChoice = 2 * (middleOfAStep + quickGap);
        const auto secondChoice = 2 * (middleOfAStep + 2 * quickGap);
        const auto thirdChoice = secondChoice + 2 * 2 * quickGap;
        const auto from = [](int frame) { return static_cast<std::ptrdiff_t>(frame); };
        const Recording firstExtra(both.begin() + from(firstChoice), both.begin() + from(secondChoice));
        const Recording firstSong(song.begin() + from(firstChoice), song.begin() + from(secondChoice));
        CHECK(loudest(minus(firstExtra, firstSong)) > 0.001f);
        const auto afterRelease = from(secondChoice + 2 * releaseFrames);
        const Recording tailBoth(both.begin() + afterRelease, both.begin() + from(thirdChoice));
        const Recording tailSong(song.begin() + afterRelease, song.begin() + from(thirdChoice));
        CHECK(loudest(minus(tailBoth, tailSong)) < 0.00001f);
        const Recording thirdExtra(both.begin() + from(thirdChoice), both.end());
        const Recording thirdSong(song.begin() + from(thirdChoice), song.end());
        CHECK(loudest(minus(thirdExtra, thirdSong)) > 0.001f);
    }
}

TEST_CASE("each click on the sound that is chosen already plays it, and changes nothing")
{
    for (const auto songPlays : {false, true}) {
        CAPTURE(songPlays);
        ChoosingRig rig{InstrumentNumber{1}};
        rig.put(0, 5, Stop{});
        rig.put(3, 5, Stop{});
        if (songPlays)
            rig.play();
        rig.record(12 * stepFrames); // The notes are over. They count all the same until the column ends.
        const auto song = rig.app.editor.song();
        const auto steps = test::undoStepsIn(rig.app.editor);
        for (int click = 0; click < 3; ++click) {
            REQUIRE(loudest(rig.record(4800)) < 0.0001f);
            rig.pressInList("Buzz Bass");
            CHECK(loudest(rig.record(4800)) > 0.01f);
            test::letTimeGoBy(600);
            rig.record(4 * stepFrames);
        }
        CHECK(rig.app.editor.song() == song);
        CHECK(test::undoStepsIn(rig.app.editor) == steps);
    }
}

TEST_CASE("of a double click on another sound, the song keeps the first one silent, and the second one is heard")
{
    constexpr int framesBetweenClicks = 5760; // 120 ms
    const auto afterClicks = [](int clicks, InstrumentNumber songPlays) {
        ChoosingRig rig{songPlays};
        test::HiddenWindow window{*rig.page};
        rig.play();
        const auto stepsBefore = test::undoStepsIn(rig.app.editor);
        auto recording = rig.record(middleOfAStep);
        for (int click = 0; click < clicks; ++click) {
            window.click(test::buttonNamed(*rig.page, "Kick"), 1'000'000 + 120 * click);
            rig.settle();
            const auto part = rig.record(framesBetweenClicks);
            recording.insert(recording.end(), part.begin(), part.end());
        }
        CHECK(test::undoStepsIn(rig.app.editor) == stepsBefore + 1);
        CHECK(rig.sound() == ChoosingRig::soundCalled("Kick"));
        const auto rest = rig.record(4 * stepFrames - framesBetweenClicks * clicks);
        recording.insert(recording.end(), rest.begin(), rest.end());
        return recording;
    };
    const auto kick = changeOf([](ChoosingRig& rig) { test::press(*rig.page, "Kick"); });
    for (const auto songPlays : {InstrumentNumber{1}, InstrumentNumber{2}}) {
        CAPTURE(songPlays.value());
        ChoosingRig rig{songPlays};
        rig.play();
        auto song = rig.record(middleOfAStep);
        kick(rig);
        const auto rest = rig.record(4 * stepFrames);
        song.insert(song.end(), rest.begin(), rest.end());
        const auto first = minus(afterClicks(1, songPlays), song), both = minus(afterClicks(2, songPlays), song);
        const auto secondClick = both.begin() + 2 * (middleOfAStep + framesBetweenClicks);
        const Recording untilSecond{both.begin(), secondClick}, fromSecond{secondClick, both.end()};
        CHECK((loudest(first) > 0.01f) == (songPlays == InstrumentNumber{2}));
        CHECK((loudest(untilSecond) > 0.01f) == (songPlays == InstrumentNumber{2}));
        CHECK(loudest(fromSecond) > 0.01f);
    }
}

TEST_CASE("a click in the list on a sound that was changed by hand brings it back, and counts as another sound")
{
    struct Case {
        InstrumentNumber songPlays;
        Control control;
        double value;
    };
    const auto one = InstrumentNumber{1}, two = InstrumentNumber{2};
    for (const auto& [songPlays, control, value] : {Case{one, Control::cutoff, 2000}, Case{two, Control::cutoff, 2000},
             Case{one, Control::width, 20}, Case{two, Control::width, 20}}) { // The sound has Saw.
        CAPTURE(songPlays.value());
        CAPTURE(value);
        const Choice turn = [&info = controlInfo(control), to = value](ChoosingRig& rig) { rig.instrument.set(info, to); };
        const Choice click = [](ChoosingRig& rig) { rig.pressInList("Buzz Bass"); };
        ChoosingRig rig{songPlays};
        turn(rig);
        rig.settle();
        REQUIRE(rig.instrument.differsFromPreset());
        CHECK(test::buttonNamed(*rig.page, "Buzz Bass").getToggleState()); // The list still marks it.
        const auto song = songIn(rig, click);
        CHECK(rig.sound() == ChoosingRig::soundCalled("Buzz Bass"));
        CHECK(test::undoStepsIn(rig.app.editor) == 2);

        ChoosingRig without{songPlays};
        turn(without);
        const auto expected = songIn(without, [](ChoosingRig& other) {
            const auto buzz = ChoosingRig::soundCalled("Buzz Bass");
            REQUIRE(other.app.workspace.change(replaceInstrument(InstrumentNumber{1}, buzz)));
        });
        CHECK((song == expected) == (songPlays == InstrumentNumber{1}));
    }
}

TEST_CASE("going quickly through the list lets each sound be heard, and none of them rings on")
{
    for (const auto songPlays : {false, true}) {
        CAPTURE(songPlays);
        ChoosingRig rig;
        rig.clearNotes();
        if (songPlays)
            rig.play();
        test::HiddenWindow window{*rig.page};
        juce::int64 time = 1'000'000;
        std::vector<std::string> names;
        for (const auto& preset : builtInPresets())
            names.push_back(preset.sound.name);
        names.push_back("Major Pad"); // The last one is a sound that would ring on.
        for (const auto& name : names) {
            CAPTURE(name);
            auto& button = test::buttonNamed(*rig.page, name);
            window.press(button, time += 120);
            rig.record(3360); // The one before fades out for 60 ms.
            CHECK(loudest(rig.record(1440)) > 0.001f);
            window.release(button, time + 100);
            rig.settle();
            REQUIRE(rig.sound().name == name);
        }
        test::letTimeGoBy(700);
        rig.record(longestFadeOut);
        CHECK_FALSE(rig.isStillSounding());
        CHECK(rig.app.workspace.isPlaying() == songPlays);
    }
}

TEST_CASE("choosing an instrument by its number is silent, while the song is stopped and while it plays")
{
    const std::vector<NamedChoice> ways{
        {"the arrow", [](ChoosingRig& rig) { test::press(rig.page->titleRow(), "Next instrument"); }},
        {"the list of instruments", [](ChoosingRig& rig) { rig.instrument.open(2); }}, // What an entry does.
        {"the arrow there and back", [](ChoosingRig& rig) {
             test::press(rig.page->titleRow(), "Next instrument");
             rig.settle();
             test::press(rig.page->titleRow(), "Previous instrument");
         }}};
    const auto song = songWith([](ChoosingRig&) {});
    for (const auto& way : ways) {
        CAPTURE(way.name);
        CHECK((songWith(way.make) == song));
        ChoosingRig rig;
        way.make(rig);
        rig.settle();
        CHECK(loudest(rig.record(4800)) == 0.0f);
    }
}

TEST_CASE("choosing any sound or waveform while the song is stopped plays it for a moment")
{
    auto choices = everyChoice();
    choices.push_back(
        {"the sound that is chosen already", [](ChoosingRig& rig) { rig.pressInList("Buzz Bass"); }});
    for (const auto& choice : choices) {
        CAPTURE(choice.name);
        ChoosingRig rig{InstrumentNumber{1}}; // Its notes do not matter while the song is stopped.
        CHECK(loudest(rig.record(4800)) == 0.0f);
        choice.make(rig);
        rig.settle();
        CHECK(loudest(rig.record(4800)) > 0.01f);
        test::letTimeGoBy(700);
        CHECK_FALSE(rig.isStillSounding());
    }
}

TEST_CASE("a waveform for the notes of the song itself changes those notes and adds nothing")
{
    const auto one = InstrumentNumber{1};
    const auto unchanged = songWith([](ChoosingRig&) {}, one);
    const auto& [choice, change] = choicesAndChanges().back();
    const auto expected = songWith(change, one);
    REQUIRE((expected != unchanged));
    CHECK((songWith(choice.make, one) == expected));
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
    rig.clearNotes();
    rig.play();
    test::press(*rig.page, "Major Pad");
    rig.settle();
    CHECK(loudest(rig.record(4800)) > 0.01f);
    test::letTimeGoBy(700);
    rig.record(longestFadeOut);
    REQUIRE_FALSE(rig.isStillSounding());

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
        test::letTimeGoBy(700);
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
        // The last digits may differ, because the oscillators of two notes on a track are added up in another order.
        CHECK(loudest(minus(playAfter(choice.make), playAfter(change))) < 0.000001f);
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
            rig.app.workspace.tapSlot({0, 2});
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
        CHECK((heardAfter([](ChoosingRig& rig) { rig.pressInList("Buzz with Stair Saw"); }) == expected));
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
        test::letTimeGoBy(700);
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
        test::letTimeGoBy(700);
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
        {"another oscillator", [](ChoosingRig& rig) { test::press(*rig.page, "Oscillator 2, off"); }},
        {"a knob", [](ChoosingRig& rig) { Pointer{*rig.tile("cutoff")}.turnWheel(3); }},
        {"an arrow key at the last waveform",
         [](ChoosingRig& rig) {
             rig.instrument.set(controlInfo(Control::waveform), static_cast<double>(Waveform::clap)); // It has no drawn one.
             CHECK(rig.waveforms().keyPressed(juce::KeyPress{juce::KeyPress::rightKey}));
         }},
        {"the wheel over the waveforms", [](ChoosingRig& rig) { Pointer{rig.waveforms()}.turnWheel(1); }},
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

TEST_CASE("Set Instrument while the song plays changes only the notes that start later")
{
    const auto one = InstrumentNumber{1}, two = InstrumentNumber{2};
    const auto unchanged = songWith([](ChoosingRig&) {}, one);
    const auto afterSetNotes = songWith(
        [&](ChoosingRig& rig) {
            rig.app.workspace.selectAll();
            rig.app.workspace.setInstrument(two);
            ControlsArea controls{rig.app};
            test::press(controls, "Set Instrument");
        },
        one);

    ChoosingRig changedBefore{two};
    REQUIRE(changedBefore.app.workspace.change(setInstrumentOfNotes(0, SlotRect::single({}), one)));
    const auto expected = songIn(changedBefore, [](ChoosingRig&) {});
    REQUIRE((expected != unchanged));
    CHECK((afterSetNotes == expected));
}

namespace {
struct PadRig : ChoosingRig {
    explicit PadRig(bool oneShot = false)
    {
        Instrument pad{.name = "Held pad", .controls = {{"sustain", 100.0}, {"release", 300.0}}};
        if (oneShot)
            pad.controls["length_ms"] = 200.0;
        REQUIRE(app.workspace.change(replaceInstrument(InstrumentNumber{2}, pad)));
        REQUIRE(own.save({pad}).ok());
        settle();
    }

    juce::Button& padButton(bool inUse)
    {
        test::press(*page, inUse ? "This song" : "Custom 1");
        settle();
        return test::buttonNamed(*page, inUse ? "Instrument 2: Held pad" : "Held pad");
    }

    Recording oneRelease(int frames)
    {
        const auto press = app.workspace.pressNote(app.workspace.noteAtCursor().value());
        auto heard = record(frames);
        app.workspace.letGo(press);
        append(heard, record(33600));
        return heard;
    }
};
} // namespace

TEST_CASE("list preview holds a pad until release or cancellation")
{
    for (const int frames : {0, 960, 144000}) {
        CAPTURE(frames);
        const auto expected = PadRig{}.oneRelease(frames);
        for (const bool inUse : {false, true}) {
            CAPTURE(inUse);
            for (const bool cancel : {false, true}) {
                if (cancel && frames == 0)
                    continue;
                CAPTURE(cancel);
                PadRig rig;
                auto& button = rig.padButton(inUse);
                test::HiddenWindow window{*rig.page};
                window.press(button, 1000);
                auto heard = rig.record(frames);
                if (frames > 0) {
                    CHECK(loudest({heard.begin(), heard.begin() + 960}) > 0.001f);
                    CHECK(loudest({heard.end() - 960, heard.end()}) > 0.01f);
                }
                window.release(button, 1000 + frames / 48, {cancel ? -2000 : 0, 0});
                const auto tail = rig.record(33600);
                CHECK(loudest({tail.begin(), tail.begin() + 960}) > 0.001f);
                CHECK(loudest({tail.begin() + 9600, tail.begin() + 10560}) < 0.01f);
                CHECK(loudest({tail.end() - 9600, tail.end()}) == 0.0f);
                append(heard, tail);
                CHECK(loudest(minus(heard, expected)) == 0.0f);
                CHECK(rig.sound().name == (cancel ? "Buzz Bass" : "Held pad"));
            }
        }
    }
}

TEST_CASE("list preview lets go when the release is lost and ignores a late release")
{
    for (const bool inUse : {false, true}) {
        CAPTURE(inUse);
        PadRig rig;
        auto& button = rig.padButton(inUse);
        test::HiddenWindow window{*rig.page};
        window.press(button, 1000);
        auto heard = rig.record(4800);
        test::letTimeGoBy(300); // The real mouse is up.
        append(heard, rig.record(4800));
        window.release(button, 1400);
        append(heard, rig.record(28800));
        CHECK(loudest(minus(heard, PadRig{}.oneRelease(4800))) == 0.0f);
        CHECK(rig.sound().name == "Buzz Bass");
    }
}

TEST_CASE("list preview respects the length of a one-shot sound even when held longer")
{
    for (const bool inUse : {false, true}) {
        CAPTURE(inUse);
        PadRig rig{true};
        auto& button = rig.padButton(inUse);
        test::HiddenWindow window{*rig.page};
        window.press(button, 1000);
        CHECK(loudest(rig.record(4800)) > 0.01f);
        rig.record(43200);
        CHECK(loudest(rig.record(4800)) == 0.0f);
        window.release(button, 2100);
        CHECK(loudest(rig.record(4800)) == 0.0f);
        CHECK(rig.sound().name == "Held pad");
    }
}

TEST_CASE("editor sound arrows preview a pad on press and choose it only on release inside")
{
    for (const int direction : {-1, 1}) {
        for (const bool cancel : {false, true}) {
            CAPTURE(direction);
            CAPTURE(cancel);
            PadRig rig;
            const auto pad = rig.presets.allNamed("Held pad").front();
            rig.instrument.load(*pad.sound, pad.id);
            rig.instrument.loadNext(-direction);
            rig.settle();
            const auto before = rig.sound();
            REQUIRE(before.name != "Held pad");
            auto& button = rig.inTitle(direction > 0 ? "Next sound" : "Previous sound");
            test::HiddenWindow window{rig.page->titleRow()};
            window.press(button, 1000);
            auto heard = rig.record(144000);
            CHECK(rig.sound() == before);
            CHECK(loudest({heard.begin(), heard.begin() + 960}) > 0.001f);
            CHECK(loudest({heard.end() - 960, heard.end()}) > 0.01f);
            window.release(button, 4000, {cancel ? -2000 : 0, 0});
            const auto tail = rig.record(33600);
            CHECK(loudest({tail.begin(), tail.begin() + 960}) > 0.001f);
            append(heard, tail);
            CHECK(loudest(minus(heard, PadRig{}.oneRelease(144000))) == 0.0f);
            CHECK(rig.sound().name == (cancel ? before.name : "Held pad"));
        }
    }
}
