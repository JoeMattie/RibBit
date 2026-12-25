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

// Everything on the page that puts a sound into an instrument.
const std::vector<NamedChoice>& everyChoice()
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

// What the page does with the song when "Kick" is chosen for instrument 1, but without the page.
void putKickIntoInstrumentOne(ChoosingRig& rig)
{
    REQUIRE(rig.app.workspace.change(replaceInstrument(InstrumentNumber{1}, ChoosingRig::soundCalled("Kick"))));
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

TEST_CASE("choosing any sound while the song plays leaves the recording exactly the song")
{
    const auto song = songWith([](ChoosingRig&) {});
    REQUIRE(loudest(song) > 0.01f);
    for (const auto& choice : everyChoice()) {
        CAPTURE(choice.name);
        CHECK((songWith(choice.make) == song));
    }
}

TEST_CASE("choosing any sound while the song is stopped plays it for a moment")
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

TEST_CASE("a sound that is chosen for the notes of the song itself changes only the notes that start later")
{
    const auto one = InstrumentNumber{1};
    const auto unchanged = songWith([](ChoosingRig&) {}, one);
    const auto expected = songWith(putKickIntoInstrumentOne, one);
    REQUIRE((expected != unchanged));
    CHECK((songWith([](ChoosingRig& rig) { test::press(*rig.page, "Kick"); }, one) == expected));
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
    // Compared with the same change of the song without the page, so that only what the page adds can differ.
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
        const auto expected = heldWhile(songPlays, putKickIntoInstrumentOne);
        REQUIRE(loudest(expected) > 0.01f);
        CHECK((heldWhile(songPlays, [](ChoosingRig& rig) { test::press(*rig.page, "Kick"); }) == expected));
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
    CHECK((playAfter([](ChoosingRig& rig) { test::press(*rig.page, "Kick"); }) == playAfter(putKickIntoInstrumentOne)));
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
