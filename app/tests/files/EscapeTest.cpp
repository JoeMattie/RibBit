// Escape opens the SONG window when there is nothing else for it to end.

#include "QuickPage.h"
#include "files/SongGallery.h"
#include "shell/Drawer.h"
#include "shell/LastInput.h"

using namespace iconsequence;
using test::partOf;

namespace {
const juce::KeyPress escape{juce::KeyPress::escapeKey};

struct EscapePage : test::QuickPage {
    ~EscapePage() { LastInput::isRepeatForSystem = isRepeatOfHeldKey; }

    static juce::Component* focused() { return juce::Component::getCurrentlyFocusedComponent(); }
    bool isSongOpen() { return partOf<SongWindow>(page) != nullptr; }
    bool isInList() { return isSongOpen() && partOf<juce::ListBox>(*partOf<SongWindow>(page))->hasKeyboardFocus(true); }

    // The systems send a key that is held again and again.
    void hold()
    {
        for (int time = 0; time < 4; ++time) {
            window.getPeer()->handleKeyPress(escape);
            settle();
        }
    }
    void letGo()
    {
        window.getPeer()->handleKeyUpOrDown(false);
        settle();
    }
};
} // namespace

TEST_CASE("Escape opens the SONG window with the keyboard in the list, and the next one closes it")
{
    EscapePage rig;
    rig.put(1, 4, Note{Pitch{60}, InstrumentNumber{1}, Velocity{100}});
    rig.app.workspace.select(SlotRect::spanning({1, 4}, {2, 8}));
    rig.app.workspace.togglePlay();
    rig.settle();
    SUBCASE("in the grid")
    {
        partOf<GridArea>(rig.page)->grabKeyboardFocus();
    }
    SUBCASE("on a button")
    {
        rig.button("Mixer").grabKeyboardFocus();
    }
    SUBCASE("while nothing has the keyboard")
    {
        juce::Component::unfocusAllComponents();
    }
    SUBCASE("right after the start")
    {
        rig.window.grabKeyboardFocus();
    }
    rig.settle();
    const auto before = rig.app.editor.song();
    const auto* focusedBefore = rig.focused();

    for (int times = 0; times < 2; ++times) {
        rig.type(escape);
        CHECK(rig.panel() == "Song");
        CHECK(rig.isInList());
        rig.type(escape);
        CHECK(rig.panel().isEmpty());
        CHECK(rig.focused() == focusedBefore);
    }
    CHECK(rig.app.workspace.selection() == SlotRect::spanning({1, 4}, {2, 8}));
    CHECK(rig.app.workspace.isPlaying());
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("a click on Song puts the keyboard where the songs are as well, in the list and in the gallery")
{
    for (const bool isByMouse : {true, false}) {
        CAPTURE(isByMouse);
        EscapePage rig;
        const auto open = [&] { isByMouse ? rig.click(rig.placeOf(rig.button("Song"))) : rig.type(escape); };
        rig.app.settings.setValue(SongWindow::asListSetting, true);
        open();
        CHECK(rig.isInList());
        rig.type(escape);
        REQUIRE_FALSE(rig.isSongOpen());
        rig.app.settings.setValue(SongWindow::asListSetting, false);
        open();
        REQUIRE(rig.isSongOpen());
        CHECK(partOf<SongGallery>(*partOf<SongWindow>(rig.page))->hasKeyboardFocus(true));
    }
}

TEST_CASE("Escape ends whatever is open or under way first, one thing for each press")
{
    EscapePage rig;
    std::function<bool()> isThere;
    SUBCASE("a panel")
    {
        rig.click(rig.placeOf(rig.button("Mixer")));
        isThere = [&rig] { return rig.panel() == "Mixer"; };
    }
    SUBCASE("Options")
    {
        rig.click(rig.placeOf(test::find<juce::Button>(rig.page, "Options")));
        isThere = [&rig] { return partOf<Drawer>(rig.page) != nullptr; };
    }
    SUBCASE("a question")
    {
        rig.desk.ask(questions::saveChanges("Bus"), {[] {}, [] {}, [] {}});
        rig.settle();
        isThere = [&rig] { return rig.desk.question() != nullptr; };
    }
    SUBCASE("Clone, which waits for its place")
    {
        rig.put(0, 0, Note{Pitch{60}, InstrumentNumber{1}, Velocity{100}});
        rig.app.workspace.pressClone();
        rig.settle();
        isThere = [&rig] { return rig.app.workspace.isHalfDone(); };
    }
    SUBCASE("Select, which waits for its second corner")
    {
        rig.app.workspace.pressSelect();
        rig.settle();
        isThere = [&rig] { return rig.app.workspace.isHalfDone(); };
    }
    SUBCASE("a number that somebody types")
    {
        test::click(rig.page, "Tempo");
        auto& tempo = test::find<juce::Label>(rig.page, "Tempo number");
        rig.click(rig.placeOf(tempo));
        isThere = [&tempo] { return tempo.isBeingEdited(); };
    }
    REQUIRE(isThere());
    rig.type(escape);
    CHECK_FALSE(isThere());
    CHECK_FALSE(rig.isSongOpen());
    rig.type(escape);
    CHECK(rig.isSongOpen());
}

TEST_CASE("an Escape that is held counts once")
{
    for (const bool hasFocus : {true, false}) {
        CAPTURE(hasFocus);
        EscapePage rig;
        const auto leaveFocus = [&] {
            if (!hasFocus)
                juce::Component::unfocusAllComponents();
            rig.settle();
        };
        partOf<GridArea>(rig.page)->grabKeyboardFocus();
        leaveFocus();
        rig.hold();
        CHECK(rig.isSongOpen());
        rig.letGo();

        leaveFocus();
        rig.hold();
        CHECK(rig.panel().isEmpty());
        rig.letGo();

        rig.click(rig.placeOf(rig.button("Mixer")));
        leaveFocus();
        rig.hold();
        CHECK(rig.panel().isEmpty());
        rig.letGo();

        rig.type(escape);
        CHECK(rig.isSongOpen());
    }
}

TEST_CASE("an Escape that has closed a list or a window of the system opens nothing while it is still held")
{
    EscapePage rig;
    partOf<GridArea>(rig.page)->grabKeyboardFocus();
    const auto hold = [&rig] {
        LastInput::isRepeatForSystem = [] { return std::optional{true}; };
        rig.hold();
        CHECK_FALSE(rig.isSongOpen());
    };
    SUBCASE("after JUCE has told of the focus")
    {
        rig.settle();
        hold();
        SUBCASE("the page hears that it goes up")
        {
            rig.letGo();
        }
        SUBCASE("the page does not, and the system knows of the new press") {}
    }
    SUBCASE("before that")
    {
        hold();
        SUBCASE("the page hears that it goes up")
        {
            rig.letGo();
        }
        SUBCASE("another window has the keyboard when it goes up")
        {
            rig.window.loseFocus();
            rig.wait(100); // The page looks many times a second whether it has the keyboard.
            rig.window.regainFocus();
            rig.settle();
        }
    }
    LastInput::isRepeatForSystem = [] { return std::optional{false}; };
    rig.type(escape);
    CHECK(rig.isSongOpen());
}

TEST_CASE("an Escape that is held does not close what it has opened, also before JUCE has told of the new focus")
{
    EscapePage rig;
    partOf<GridArea>(rig.page)->grabKeyboardFocus();
    rig.settle();
    rig.window.getPeer()->handleKeyPress(escape);
    REQUIRE(rig.isSongOpen());
    LastInput::isRepeatForSystem = [] { return std::optional{true}; };
    rig.window.getPeer()->handleKeyPress(escape);
    rig.settle(); // A window closes a moment after the key.
    CHECK(rig.isSongOpen());
}

TEST_CASE("Escape opens nothing while a mouse button or a finger is down")
{
    using Source = juce::MouseInputSource::InputSourceType;
    std::vector sources{Source::mouse, Source::pen};
#if !JUCE_MAC
    sources.push_back(Source::touch); // A Mac has no touch mouse source.
#endif
    for (const auto source : sources) {
        CAPTURE(static_cast<int>(source));
        EscapePage rig;
        auto& grid = *partOf<GridArea>(rig.page);
        const auto slot = [&grid](SlotPosition place) { return grid.slotPlaces().slot(place).getCentre(); };
        rig.window.releaseAt(grid, slot({1, 2}), rig.time += 1000, source); // JUCE drops the first event of a pen.
        rig.window.pressAt(grid, slot({1, 2}), rig.time += 1000, source);
        REQUIRE(rig.app.workspace.isDragging());
        rig.window.dragTo(grid, slot({3, 6}), rig.time += 100, source);
        for (int press = 0; press < 3; ++press) // The first one ends the drag.
            rig.type(escape);
        CHECK_FALSE(rig.isSongOpen());
        rig.window.releaseAt(grid, slot({3, 6}), rig.time += 100, source);
        rig.settle();
        CHECK_FALSE(rig.isSongOpen());
        rig.type(escape);
        CHECK(rig.isSongOpen());
    }
}

TEST_CASE("Ctrl+O and Cmd+O do nothing any more")
{
    EscapePage rig;
    rig.type(juce::KeyPress{'o', juce::ModifierKeys::commandModifier, 0});
    CHECK(rig.panel().isEmpty());
    CHECK_FALSE(rig.windows->isOpen());
}

TEST_CASE("the Song button closes its own window in place and leaves unsaved edits alone")
{
    EscapePage rig;
    rig.edit(133);
    auto& song = rig.button("Song");
    const auto place = rig.placeOf(song);
    rig.click(place);
    REQUIRE(rig.isSongOpen());
    CHECK(song.getButtonText() == "Close");
    CHECK(song.getName() == "Close");
    CHECK(rig.placeOf(song) == place);
    CHECK_FALSE(test::PageRig::button(*partOf<SongWindow>(rig.page), "Cancel").isVisible());
    rig.click(place);
    CHECK_FALSE(rig.isSongOpen());
    CHECK(song.getButtonText() == "Song");
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK(rig.app.editor.song().tempo == Tempo{133});
}

TEST_CASE("the header offers Cancel only while a selection is waiting for its other corner")
{
    EscapePage rig;
    auto& header = *partOf<FilesArea>(rig.page);
    auto& cancel = test::PageRig::button(header, "Cancel");
    CHECK_FALSE(cancel.isVisible());
    const auto before = rig.app.workspace.selection();
    rig.app.workspace.pressSelect();
    REQUIRE(cancel.isVisible());
    rig.click(rig.placeOf(cancel));
    CHECK_FALSE(rig.app.workspace.isHalfDone());
    CHECK_FALSE(cancel.isVisible());
    CHECK(rig.app.workspace.selection() == before);
}
