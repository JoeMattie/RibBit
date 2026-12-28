// The switch for Instrument Track Lock Mode in Options, and the question before it.

#include "PageRig.h"
#include "core/edit/TrackLockCommands.h"
#include "shell/Drawer.h"
#include "tests/support/Songs.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr auto trackLock = "Instrument Track Lock Mode";

// Three notes with instrument 2, one of them on track 2, and a pattern that stands in rows 1 and 3.
Song sketch()
{
    Song song = songWithFourPatterns();
    song.instruments.push_back({.name = "Bass", .controls = {}});
    auto& pattern = song.patterns.front();
    for (const SlotPosition slot : {SlotPosition{0, 0}, {1, 0}, {3, 4}})
        pattern.at(slot) = Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{2}};
    song.order.front().at(2) = pattern.id;
    return song;
}

struct SwitchRig : PageRig {
    explicit SwitchRig(const Song& song)
    {
        REQUIRE(app.workspace.openSong(song).ok());
        settle();
    }

    juce::Button& openOptions()
    {
        if (partOf<Drawer>(page()) == nullptr)
            press(page(), "Options");
        return button(page(), trackLock);
    }
    void pressSwitch()
    {
        openOptions();
        press(page(), trackLock);
    }
    bool isOn() const { return app.editor.song().trackLock; }
};

} // namespace

TEST_CASE("in a song without notes, Track Lock is on at once, with 16 instruments and one step for Undo")
{
    SwitchRig rig{songWithFourPatterns()};
    CHECK_FALSE(rig.openOptions().getToggleState());
    rig.pressSwitch();
    CHECK(rig.asked().isEmpty());
    CHECK(rig.isOn());
    CHECK(rig.app.editor.song().instruments.size() == static_cast<size_t>(trackCount));
    CHECK(rig.openOptions().getToggleState());
    rig.app.workspace.undo();
    rig.settle();
    CHECK_FALSE(rig.isOn());
    CHECK_FALSE(rig.app.editor.canUndo());
    CHECK_FALSE(rig.openOptions().getToggleState());
}

TEST_CASE("in a song with notes, Track Lock asks first and says how many notes change")
{
    SwitchRig rig{sketch()};
    const auto before = rig.app.editor.snapshot();
    rig.pressSwitch();
    CHECK(rig.asked() == "Switch on Instrument Track Lock Mode?");
    CHECK(rig.askedText() == "Track 1 will play instrument 1, track 2 instrument 2, and so on up to 16. The "
                             "instruments that your notes have now will be lost. This changes 3 notes.");
    CHECK(partOf<Drawer>(rig.page()) == nullptr);
    CHECK(rig.app.editor.snapshot() == before);
    SUBCASE("Cancel changes nothing")
    {
        rig.answer("Cancel");
        CHECK(rig.app.editor.snapshot() == before);
    }
    SUBCASE("Escape changes nothing")
    {
        rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
        CHECK(rig.asked().isEmpty());
        CHECK(rig.app.editor.snapshot() == before);
    }
    SUBCASE("Switch on does it, and Undo brings the instruments of the notes back")
    {
        rig.answer("Switch on");
        CHECK(rig.isOn());
        CHECK(rig.openOptions().getToggleState());
        rig.app.workspace.undo();
        CHECK(rig.app.editor.song() == *before);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("one note in a pattern that stands nowhere is enough for the question about Track Lock")
{
    Song song = songWithFourPatterns();
    Pattern spare{.id = patternWithNumber(40)};
    spare.at({0, 0}) = Note{.pitch = Pitch{60}};
    song.patterns.push_back(spare);
    SwitchRig rig{song};
    rig.pressSwitch();
    CHECK(rig.asked() == "Switch on Instrument Track Lock Mode?");
    CHECK(rig.askedText().endsWith("No note in the song changes its instrument."));
}

TEST_CASE("Track Lock goes off without a question, and says when a pattern was copied for another row")
{
    SwitchRig rig{sketch()};
    rig.pressSwitch();
    rig.answer("Switch on");
    const auto heard = slotsOf(rig.app.editor.song(), rig.app.editor.song().order.front());
    rig.pressSwitch();
    CHECK(rig.asked().isEmpty());
    CHECK_FALSE(rig.isOn());
    CHECK(slotsOf(rig.app.editor.song(), rig.app.editor.song().order.front()) == heard);
    CHECK(rig.ear.message == "1 pattern was copied, so that each row keeps its instruments.");
}

TEST_CASE("the switch for Track Lock does nothing while a finger holds the grid")
{
    SwitchRig rig{makeNewSong()};
    rig.openOptions();
    rig.app.workspace.setDragging(true);
    rig.press(rig.page(), trackLock);
    CHECK_FALSE(rig.isOn());
    rig.app.workspace.setDragging(false);
    rig.press(rig.page(), trackLock);
    CHECK(rig.isOn());
}

TEST_CASE("the message about the kept song is also true when Save as has replaced another song")
{
    SaveEnd end;
    end.saved = true;
    end.file = "/Songs/Rain.rib";
    end.oldSong = "/Songs/Rain (before lock mode).rib";
    end.oldSongReason = OldSongReason::beforeTrackLock;
    const auto message = questions::keptOldSong(end);
    CHECK(message.title == questions::quoted("Rain.rib") + " is saved, and the old song is kept.");
    CHECK(message.text == "Instrument Track Lock Mode changes the instruments of notes. The song that was in this file "
                          "before is beside it as " +
                              questions::quoted("Rain (before lock mode).rib") +
                              ", with the instruments that its notes had.");
}
