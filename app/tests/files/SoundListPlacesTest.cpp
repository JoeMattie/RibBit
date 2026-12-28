#include "QuickPage.h"
#include "shell/LargePanel.h"
#include "synth/SynthArea.h"
#include "synth/SynthPage.h"

using namespace iconsequence;
using test::partOf;

namespace {
// The song uses the own sound Bass, so that the list has all of its buttons.
struct ListPage : test::QuickPage {
    explicit ListPage(juce::Point<int> size)
    {
        page.setSize(size.x, size.y);
        window.setSize(size.x, size.y);
        juce::MouseEvent::setDoubleClickTimeout(0); // So that every click counts, unless a test wants fast ones.
        REQUIRE(app.ownPresets.save({{.name = "Bass", .isDrum = false, .controls = {}}, "Low"}).ok());
        app.ownPresets.changes.sendChangeMessage();
        settle();
        openList();
        clickInList("Low");
        clickInList("Bass");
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

    juce::Button& editInRow() { return test::PageRig::button(*partOf<SynthArea>(page), "Edit"); }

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
        const auto folder = rig.areaOf("Defaults"), sound = rig.areaOf("Bass");
        const auto edit = rig.areaOf("Edit"), newFolder = rig.areaOf("New folder");
        const auto rename = rig.areaOf("Rename"), remove = rig.areaOf("Delete");
        CHECK(rig.areaOf("This song").getX() < size.x / 20);
        CHECK(folder.getRight() < sound.getX());
        for (const auto& button : {edit, newFolder, rename, remove}) {
            CHECK(button.getX() > size.x * 3 / 4);
            CHECK(rig.page.getLocalBounds().contains(button));
        }

        CHECK(std::abs(edit.getY() - folder.getY()) <= 1); // In line with the first row of the lists.
        CHECK(newFolder.getY() > edit.getBottom());
        CHECK(rename.getY() > newFolder.getBottom());
        CHECK(remove.getY() == rename.getY());
        CHECK(remove.getX() > rename.getRight());
        CHECK(newFolder.getX() == edit.getX());
        CHECK(rename.getX() == edit.getX());
        CHECK(newFolder.getRight() == edit.getRight());
        CHECK(std::abs(remove.getRight() - edit.getRight()) <= 1);
    }
}

TEST_CASE("Tab goes through the folders, then the sounds, then the buttons beside them")
{
    for (const auto size : sizes) {
        CAPTURE(size.x);
        ListPage rig{size};
        rig.inList("This song").grabKeyboardFocus();
        juce::StringArray way;
        for (int times = 0; times < 20 && way[way.size() - 1] != "Delete"; ++times) {
            // Each list takes the keyboard before its first button does.
            if (const auto* button = dynamic_cast<juce::Button*>(juce::Component::getCurrentlyFocusedComponent()))
                way.add(button->getButtonText());
            rig.type(juce::KeyPress{juce::KeyPress::tabKey});
        }
        CHECK(way.joinIntoString(", ") == "This song, Defaults, Custom 1, Low, Bass, Edit, New folder, Rename, Delete");
    }
}

TEST_CASE("a click anywhere where Edit is in the row of the instrument leads from the list to the controls")
{
    for (const auto size : sizes)
        for (const auto part : {0.0, 0.2, 0.5, 1.0}) { // From the top edge to the bottom edge.
            CAPTURE(size.x);
            CAPTURE(part);
            ListPage rig{size};
            const auto& edit = rig.editInRow();
            const auto y = juce::roundToInt(part * (edit.getHeight() - 1));
            REQUIRE(rig.isListOpen());
            rig.click(rig.page.getLocalPoint(&edit, juce::Point{edit.getWidth() / 2, y}));
            CHECK(rig.areControlsOpen());
            CHECK_FALSE(rig.isListOpen());
        }
}

TEST_CASE("the line above Edit does nothing while Edit is not there")
{
    ListPage rig{sizes.front()};
    const auto& edit = rig.editInRow();
    const auto top = rig.page.getLocalPoint(&edit, juce::Point{edit.getWidth() / 2, 0});
    rig.click(rig.placeOf(rig.button("Save as")));
    REQUIRE_FALSE(rig.inList("Edit").isVisible());
    rig.click(top);
    CHECK(rig.isListOpen());
    CHECK(rig.button("Cancel").isShowing());
}

TEST_CASE("two fast clicks on Edit open the controls and change nothing in them")
{
    for (const auto size : sizes)
        for (const bool isFromList : {false, true}) {
            CAPTURE(size.x);
            CAPTURE(isFromList);
            ListPage rig{size};
            const auto place = rig.placeOf(rig.editInRow());
            if (!isFromList) {
                rig.click(rig.placeOf(rig.button("Close")));
                REQUIRE(rig.panel().isEmpty());
            }
            const auto song = rig.app.editor.song();
            juce::MouseEvent::setDoubleClickTimeout(1000);
            rig.clickTimes(2, place);
            CHECK(rig.areControlsOpen());
            CHECK(rig.wasLost());
            CHECK(rig.app.editor.song() == song);
        }
}
