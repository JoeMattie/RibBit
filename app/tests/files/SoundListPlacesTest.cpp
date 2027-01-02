#include "QuickPage.h"
#include "shell/LargePanel.h"
#include "synth/SynthArea.h"
#include "synth/SynthPage.h"

using namespace iconsequence;
using test::partOf;

namespace {
// The song uses the own sound My Bass, so that the list has all of its buttons.
struct ListPage : test::QuickPage {
    explicit ListPage(juce::Point<int> size)
    {
        page.setSize(size.x, size.y);
        window.setSize(size.x, size.y);
        juce::MouseEvent::setDoubleClickTimeout(0); // So that every click counts, unless a test wants fast ones.
        REQUIRE(app.ownPresets.save({{.name = "My Bass", .isDrum = false, .controls = {}}, "Low"}).ok());
        app.ownPresets.changes.sendChangeMessage();
        settle();
        openList();
        auto& low = inList("Low");
        auto* folders = low.findParentComponentOfClass<juce::Viewport>();
        REQUIRE(folders != nullptr);
        folders->setViewPosition(0, low.getY());
        clickInList("Low");
        REQUIRE(low.getToggleState());
        clickInList("My Bass");
        REQUIRE(inList("My Bass").getToggleState());
        folders->setViewPosition(0, 0);
    }

    void openList() { click(placeOf(*partOf<SoundNameButton>(*partOf<SynthArea>(page)))); }
    bool isListOpen() { return isInPanel<SoundList>(); }
    bool areControlsOpen() { return isInPanel<ControlsView>(); }

    juce::Button& inList(const juce::String& text) { return test::PageRig::button(*partOf<SoundList>(page), text); }
    void clickInList(const juce::String& text) { click(placeOf(inList(text))); }
    juce::Rectangle<int> areaOf(const juce::String& textInList)
    {
        const auto& button = inList(textInList);
        CAPTURE(textInList);
        REQUIRE(button.isShowing());
        return page.getLocalArea(&button, button.getLocalBounds());
    }

    juce::Point<int> lineAboveEdit()
    {
        auto* line = partOf<juce::Label>(*inList("Edit").getParentComponent());
        REQUIRE(line != nullptr);
        return placeOf(*line);
    }
    void openListAgain()
    {
        click(placeOf(button("Piano")));
        openList();
    }

private:
    template <typename Part>
    bool isInPanel()
    {
        auto* panel = partOf<LargePanel>(page);
        return panel != nullptr && partOf<Part>(*panel)->isShowing();
    }
};

constexpr std::array sizes{juce::Point{1280, 800}, juce::Point{960, 600}};
} // namespace

TEST_CASE("the list of sounds has the folders on the left, the sounds beside them, and the buttons on the right")
{
    for (const auto size : sizes) {
        CAPTURE(size.x);
        ListPage rig{size};
        const auto folder = rig.areaOf("Kick"), sound = rig.areaOf("My Bass");
        const auto edit = rig.areaOf("Edit"), newFolder = rig.areaOf("New folder");
        const auto set = rig.areaOf("Set Instrument");
        const auto rename = rig.areaOf("Rename"), remove = rig.areaOf("Delete");
        CHECK(rig.areaOf("This song").getX() < size.x / 20);
        CHECK(folder.getRight() < sound.getX());
        for (const auto& button : {edit, newFolder, set, rename, remove}) {
            CHECK(button.getX() > size.x * 3 / 4);
            CHECK(rig.page.getLocalBounds().contains(button));
        }

        CHECK(std::abs(edit.getY() - folder.getY()) <= 1); // In line with the first row of the lists.
        CHECK(newFolder.getY() == edit.getY());
        CHECK(newFolder.getX() > edit.getRight());
        CHECK(set.getY() > newFolder.getBottom());
        CHECK(set.getX() == edit.getX());
        CHECK(set.getRight() == newFolder.getRight());
        CHECK(rename.getY() > set.getBottom());
        CHECK(remove.getY() == rename.getY());
        CHECK(remove.getX() > rename.getRight());
        CHECK(rename.getX() == edit.getX());
        CHECK(remove.getRight() == newFolder.getRight());
    }
}

TEST_CASE("the factory sound picker lines up its three actions with the preset rows")
{
    for (const auto size : sizes) {
        CAPTURE(size.x);
        ListPage rig{size};
        rig.clickInList("Kick");
        rig.clickInList("Soft Pillow");
        REQUIRE(rig.inList("Soft Pillow").getToggleState());
        const auto edit = rig.areaOf("Edit");
        const auto custom = rig.areaOf("Custom");
        CHECK(rig.inList("Set Instrument").getWidth() < ButtonShelf::sideWidth);
        CHECK(rig.inList("Custom").getWidth() > 74);
        CHECK(rig.inList("Soft Pillow").getWidth() > 101);
        CHECK(rig.areaOf("Soft Pillow").getY() == edit.getY());
        CHECK(rig.areaOf("Soft Pillow").getHeight() == edit.getHeight());
        CHECK(custom.getRight() < edit.getX());
        for (const auto& [action, mode] :
             {std::pair{"Edit", "Custom"}, {"New folder", "Sound"}, {"Set Instrument", "A-Z"}}) {
            const auto button = rig.areaOf(action);
            const auto sort = rig.areaOf(mode);
            CHECK(button.getX() == edit.getX());
            CHECK(button.getWidth() == edit.getWidth());
            CHECK(button.getY() == sort.getY());
            CHECK(button.getBottom() == sort.getBottom());
            CHECK(rig.inList(action).getHeight() >= look::size::touchTarget);
            CHECK(rig.page.getLocalBounds().contains(button));
        }
    }
}

TEST_CASE("Set Instrument leaves a New folder draft in place until the name is finished")
{
    for (const auto size : sizes) {
        CAPTURE(size.x);
        ListPage rig{size};
        const auto set = rig.placeOf(rig.inList("Set Instrument"));
        rig.clickInList("New folder");
        auto* field = dynamic_cast<juce::TextEditor*>(juce::Component::getCurrentlyFocusedComponent());
        REQUIRE(field != nullptr);
        rig.type("Kicks");
        REQUIRE(field->getText() == "Kicks");
        CHECK_FALSE(rig.inList("Set Instrument").isEnabled());
        rig.click(set);
        REQUIRE(rig.isListOpen());
        REQUIRE(field->isShowing());
        CHECK(field->getText() == "Kicks");
        rig.click(rig.placeOf(rig.button("Cancel")));
        REQUIRE(rig.inList("Set Instrument").isEnabled());
        rig.clickInList("Set Instrument");
        CHECK(rig.panel().isEmpty());
    }
}

TEST_CASE("Tab goes through the folders, then the sounds, then the buttons beside them")
{
    for (const auto size : sizes) {
        CAPTURE(size.x);
        ListPage rig{size};
        rig.inList("This song").grabKeyboardFocus();
        juce::StringArray way;
        for (int times = 0; times < 22 && way[way.size() - 1] != "Delete"; ++times) {
            // Each list takes the keyboard before its first button does.
            if (const auto* button = dynamic_cast<juce::Button*>(juce::Component::getCurrentlyFocusedComponent()))
                way.add(button->getButtonText());
            rig.type(juce::KeyPress{juce::KeyPress::tabKey});
        }
        CHECK(way.joinIntoString(", ") == "This song, Kick, Snare, Hat, Crash, Bass, Lead, Pad, Arp, Custom 1, "
                                          "Low, My Bass, Edit, New folder, Set Instrument, Rename, Delete");
    }
}

TEST_CASE("Tab and Shift+Tab bring sound folders into view without opening them until Return")
{
    const juce::KeyPress tab{juce::KeyPress::tabKey}, back{juce::KeyPress::tabKey, juce::ModifierKeys::shiftModifier, 0};
    for (const auto size : sizes) {
        CAPTURE(size.x);
        ListPage rig{size};
        rig.clickInList("Bass");
        rig.clickInList("Pure Sub");
        REQUIRE(rig.inList("Pure Sub").getToggleState());
        REQUIRE(rig.inList("Bass").getToggleState());
        CHECK_FALSE(rig.inList("Rename").isShowing());
        CHECK_FALSE(rig.inList("Delete").isShowing());

        auto& low = rig.inList("Low");
        auto* folders = low.findParentComponentOfClass<juce::Viewport>();
        REQUIRE(folders != nullptr);
        rig.inList("Custom 1").grabKeyboardFocus();
        rig.type(tab);
        REQUIRE(low.hasKeyboardFocus(false));
        CHECK(folders->getViewArea().contains(low.getBounds()));
        CHECK(rig.inList("Bass").getToggleState());

        rig.type(tab);
        folders->setViewPosition(0, 0);
        rig.type(back);
        REQUIRE(low.hasKeyboardFocus(false));
        CHECK(folders->getViewArea().contains(low.getBounds()));
        rig.type(juce::KeyPress{juce::KeyPress::returnKey});
        CHECK(low.getToggleState());
        CHECK(rig.inList("My Bass").isShowing());
        CHECK(rig.inList("Rename folder").isShowing());
        CHECK(rig.inList("Delete folder").isShowing());

        auto& first = rig.inList("This song");
        for (int i = 0; i < 12 && !first.hasKeyboardFocus(false); ++i)
            rig.type(back);
        REQUIRE(first.hasKeyboardFocus(false));
        CHECK(folders->getViewArea().contains(first.getBounds()));
    }
}

TEST_CASE("a click on Edit or the line above it leads from the list to the controls")
{
    for (const auto size : sizes) {
        CAPTURE(size.x);
        ListPage rig{size};
        const auto edit = rig.areaOf("Edit");
        REQUIRE(edit.getHeight() > 30);
        const auto middle = edit.getCentre();
        for (const auto place : {rig.lineAboveEdit(), middle.withY(edit.getY() + 1), middle,
                                 middle.withY(edit.getBottom() - 2)}) {
            CAPTURE(place.y);
            REQUIRE(rig.isListOpen());
            rig.click(place);
            CHECK(rig.areControlsOpen());
            CHECK_FALSE(rig.isListOpen());
            rig.openListAgain();
        }
    }
}

TEST_CASE("the line above Edit does nothing while Edit is not there")
{
    ListPage rig{sizes.front()};
    const auto top = rig.lineAboveEdit();
    rig.click(rig.placeOf(rig.button("Save as")));
    REQUIRE_FALSE(rig.inList("Edit").isVisible());
    rig.click(top);
    CHECK(rig.isListOpen());
    CHECK(rig.button("Cancel").isShowing());
}

TEST_CASE("a second click on Edit counts only when the button stays in place")
{
    for (const auto size : sizes)
        for (const bool isFromList : {false, true}) {
            CAPTURE(size.x);
            CAPTURE(isFromList);
            ListPage rig{size};
            if (!isFromList) {
                rig.click(rig.placeOf(rig.button("Piano")));
                REQUIRE(rig.panel().isEmpty());
            }
            const auto place = rig.placeOf(isFromList ? rig.inList("Edit") : rig.button("Edit"));
            const auto song = rig.app.editor.song();
            juce::MouseEvent::setDoubleClickTimeout(1000);
            rig.clickTimes(2, place);
            if (isFromList)
                CHECK(rig.areControlsOpen());
            else
                CHECK(rig.panel().isEmpty());
            CHECK(rig.wasLost() == isFromList);
            CHECK(rig.app.editor.song() == song);
        }
}
