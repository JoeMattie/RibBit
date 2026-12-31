#include "PageWithButtons.h"
#include "controls/ButtonKey.h"
#include "controls/ControlsArea.h"
#include "controls/KeysField.h"
#include "controls/ToolButton.h"
#include "keyboard/ComputerKeyboard.h"
#include "keyboard/ComputerKeys.h"
#include "shell/KeyGuide.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr int onShelf = 23, inRowsOfPiano = 8;
constexpr int elsewhere = 7; // Song, X or Y, Cut, Copy, All and the two Octaves.

struct GuidePage : PageWithButtons {
    /// The pointer goes there without a button. The field is directly left of Cut.
    void pointAtField() { movePointer(find(page, "Cut"), besideCut); }
    /// The one in the row of the open mixer.
    void pointAtFieldInRow()
    {
        auto fields = all<KeysField>();
        std::erase_if(fields, [](const auto* field) { return !isInReach(*field); });
        REQUIRE(fields.size() == 2);
        for (auto* field : fields)
            if (all<LargePanel>().front()->isParentOf(field))
                return movePointer(*field, field->getLocalBounds().toFloat().getCentre());
        FAIL("No key guide in the Mixer");
    }
    void pointAtButton(const char* name)
    {
        auto& target = find(page, name);
        movePointer(target, target.getLocalBounds().toFloat().getCentre());
    }
    void pointAtNotes() { movePointer(grid, centreOf({8, 8})); }
    void movePointer(juce::Component& target, juce::Point<float> place)
    {
        window.releaseAt(target, place, time += 1000);
        deliverMessages();
    }

    bool isGuideShown() { return !all<KeyGuide>().empty(); }
    std::vector<KeyGuide::Cap> caps()
    {
        const auto guides = all<KeyGuide>();
        REQUIRE(guides.size() == 1);
        return guides.front()->shownCaps();
    }
    /// The one with this name for screen readers, or with these words on it.
    juce::Button& button(const juce::String& name)
    {
        const auto buttons = all<juce::Button>();
        const auto found = std::ranges::find_if(buttons, [&name](const auto* one) {
            return one->getTitle() == name || (one->getTitle().isEmpty() && one->getButtonText() == name);
        });
        REQUIRE_MESSAGE(found != buttons.end(), "No button is called ", name);
        return **found;
    }
    /// What the cap on the corner of this button says, or nothing.
    juce::String capOn(const juce::String& name)
    {
        const auto& target = button(name);
        const auto* tool = dynamic_cast<const ToolButton*>(&target);
        const auto drawn = tool != nullptr ? tool->drawnBounds() : target.getLocalBounds();
        const auto corner = all<KeyGuide>().front()->getLocalArea(&target, drawn).getPosition();
        for (const auto& cap : caps())
            if (cap.place.contains(corner))
                return cap.key;
        return {};
    }

    static constexpr juce::Point<float> besideCut{-14.0f, 22.0f};
};

} // namespace

TEST_CASE("hovering over the RibBit logo shows shortcuts and points to Help without changing the edit target")
{
    GuidePage rig;
    auto& logo = find<juce::Component>(rig.page, "RibBit");
    auto& target = find<juce::Label>(rig.page, "Edit target");
    for (const int width : {960, 1280}) {
        CAPTURE(width);
        rig.page.setSize(width, width * 5 / 8);
        rig.window.setSize(width, width * 5 / 8);
        rig.clickAt(find<juce::Component>(rig.page, "Song"), {42.0f, 22.0f});
        REQUIRE(target.getText() == "Patterns");
        auto* focus = juce::Component::getCurrentlyFocusedComponent();
        rig.movePointer(logo, logo.getLocalBounds().toFloat().getCentre());
        REQUIRE(rig.isGuideShown());
        CHECK(rig.capOn("Play") == "F1");
        auto* tip = dynamic_cast<juce::TooltipClient*>(&logo);
        REQUIRE(tip != nullptr);
        CHECK(tip->getTooltip().contains("Options"));
        CHECK(tip->getTooltip().contains("Help"));
        CHECK(target.getText() == "Patterns");
        CHECK(juce::Component::getCurrentlyFocusedComponent() == focus);
        rig.pointAtNotes();
        CHECK_FALSE(rig.isGuideShown());
    }
}

TEST_CASE("the keys show only while the pointer is on the field beside Cut")
{
    GuidePage rig;
    CHECK_FALSE(rig.isGuideShown());
    for (int times = 0; times < 2; ++times) {
        rig.pointAtField();
        CHECK(rig.isGuideShown());
        rig.pointAtNotes();
        CHECK_FALSE(rig.isGuideShown());
    }
}

TEST_CASE("the whole free width beside Cut counts, and Cut itself does not")
{
    GuidePage rig;
    auto& cut = find(rig.page, "Cut");
    for (const float x : {-28.0f, -1.0f}) {
        CAPTURE(x);
        rig.movePointer(cut, {x, 22.0f});
        CHECK(rig.isGuideShown());
    }
    rig.movePointer(cut, {1.0f, 22.0f});
    CHECK_FALSE(rig.isGuideShown());
}

TEST_CASE("a click on the field does not keep the keys there")
{
    GuidePage rig;
    rig.clickAt(find(rig.page, "Cut"), GuidePage::besideCut);
    CHECK(rig.isGuideShown());
    rig.pointAtNotes();
    CHECK_FALSE(rig.isGuideShown());
    CHECK(rig.app.editor.song() == rig.song);
}

TEST_CASE("a finger that is held on the field shows the keys until it goes up, and the mouse can click meanwhile")
{
    GuidePage rig;
    auto& cut = find(rig.page, "Cut");
    rig.window.pressAt(cut, GuidePage::besideCut, rig.time += 1000, PageWithButtons::pen);
    deliverMessages();
    REQUIRE(rig.isGuideShown());
    rig.clickSlot({6, 12});
    CHECK(rig.workspace.cursor() == SlotPosition{6, 12});
    CHECK(rig.isGuideShown());
    // A finger is nowhere once it is up.
    rig.window.releaseAt(cut, GuidePage::besideCut, rig.time += 1000, PageWithButtons::pen);
    rig.window.releaseAt(rig.page, {-1000.0f, -1000.0f}, rig.time += 10, PageWithButtons::pen);
    deliverMessages();
    CHECK_FALSE(rig.isGuideShown());
}

TEST_CASE("every button that has a key gets one cap, on the page and beside all others")
{
    GuidePage rig;
    rig.pointAtField();
    const auto caps = rig.caps();
    CHECK(caps.size() == onShelf + elsewhere);
    const juce::Rectangle<int> page{layout::pageWidth, layout::pageHeight};
    for (const auto& cap : caps) {
        CAPTURE(cap.key);
        CHECK(page.contains(cap.place));
        for (const auto& other : caps)
            CHECK((&cap == &other || !cap.place.intersects(other.place)));
    }

    CHECK(rig.capOn("Play") == "F1");
    CHECK(rig.capOn("Redo") == "F4");
    CHECK(rig.capOn("Clear") == "1");
    CHECK(rig.capOn("Step forward") == "5");
    CHECK(rig.capOn("Song") == "Esc");
    CHECK(rig.capOn("Cut") == withCommandKey("X"));
    CHECK(rig.capOn("Copy") == withCommandKey("C"));
    CHECK(rig.capOn("Paste").isEmpty());
    CHECK(rig.capOn("Select all") == withCommandKey("A"));
    CHECK(rig.capOn("Select track").isEmpty());
    CHECK(rig.capOn("Glide").isEmpty());
}

TEST_CASE("of X and Y, the one that is not in view shows the key beside ], also right after a switch with that key")
{
    GuidePage rig;
    const auto letterAt = [](char place) { return systemLetterAt(place); };
    const auto key = keyAtPlace('\\', letterAt);
    rig.pointAtField();
    for (const bool isAInView : {true, false, true}) {
        CAPTURE(isAInView);
        CHECK(rig.capOn("Song X") == (isAInView ? juce::String{} : key.label));
        CHECK(rig.capOn("Song Y") == (isAInView ? key.label : juce::String{}));
        CHECK(rig.capOn("Copy").isNotEmpty() == isAInView);
        CHECK(rig.caps().size() == onShelf + elsewhere - (isAInView ? 0 : 1));
        rig.type({key.keyCode, 0, static_cast<juce::juce_wchar>(letterAt('\\'))});
    }
}

TEST_CASE("no cap covers the triangle or the dot on X and Y, and no cap covers another")
{
    GuidePage rig;
    rig.pointAtField();
    const auto caps = rig.caps();
    for (const auto& cap : caps)
        for (const auto& other : caps)
            CHECK((&cap == &other || !cap.place.intersects(other.place)));
    for (const char* name : {"Song X", "Song Y"}) {
        const auto& target = rig.button(name);
        const auto place = rig.all<KeyGuide>().front()->getLocalArea(&target, target.getLocalBounds()).toFloat();
        const auto letter = place.getCentre();
        const auto triangle = juce::Rectangle{6.5f, 9.0f}.withCentre(letter.translated(-9.25f, 0));
        const auto dot = juce::Rectangle{5.0f, 5.0f}.withCentre(letter.translated(9, -7));
        for (const auto& cap : caps) {
            CHECK_FALSE(cap.place.toFloat().intersects(triangle));
            CHECK_FALSE(cap.place.toFloat().intersects(dot.expanded(1))); // Nor touch it.
        }
    }
}

TEST_CASE("while Computer is on, the keys of the piano are no hotkeys and have no cap")
{
    GuidePage rig;
    rig.app.toggles.setComputerKeysPlayNotes(true);
    rig.pointAtField();
    CHECK(rig.caps().size() == onShelf - inRowsOfPiano + elsewhere);
    CHECK(rig.capOn("Transpose up a semitone").isEmpty());
    CHECK(rig.capOn("Transpose down an octave").isEmpty());
    CHECK(rig.capOn("Rotate left").isNotEmpty());
}

TEST_CASE("only buttons that can be seen get a cap")
{
    GuidePage rig;
    rig.workspace.copy();
    rig.clickAt(find(rig.page, "Mixer"), {20.0f, 20.0f});
    REQUIRE(rig.isPanelOpen());
    rig.clickButton("FX Shelf");
    rig.pointAtFieldInRow();
    // Transport and Back to start, Song and X or Y, five edits, Cut, All, two rotates and Select.
    CHECK(rig.caps().size() == 7 + 2 + 5 + 5);
    CHECK(rig.capOn("Clear") == "1");
    CHECK(rig.capOn("Paste") == withCommandKey("V"));
    CHECK(rig.capOn("Play") == "F1");
    for (const char* visible : {"Rotate left", "Cut", "Select all"})
        CHECK(rig.capOn(visible).isNotEmpty());
    for (const char* covered : {"Stop note", "Pattern break", "Transpose up a semitone"})
        CHECK(rig.capOn(covered).isEmpty());
}

TEST_CASE("the row of the open mixer keeps its own field below the one beside Cut")
{
    GuidePage rig;
    rig.button("Mixer").onClick();
    rig.clickButton("FX Shelf");
    deliverMessages();
    REQUIRE(rig.isPanelOpen());
    for (int times = 0; times < 2; ++times) {
        rig.pointAtFieldInRow();
        CHECK(rig.isGuideShown());
        rig.pointAtButton("Next effect");
        CHECK_FALSE(rig.isGuideShown());
    }
    rig.pointAtFieldInRow();
    rig.type(juce::KeyPress::escapeKey);
    REQUIRE_FALSE(rig.isPanelOpen());
    CHECK_FALSE(rig.isGuideShown());
}

TEST_CASE("the keys go when something opens over the page while the pointer stays")
{
    GuidePage rig;
    rig.pointAtField();
    REQUIRE(rig.isGuideShown());
    rig.button("Mixer").onClick();
    deliverMessages();
    REQUIRE(rig.isPanelOpen());
    CHECK_FALSE(rig.isGuideShown());
}

TEST_CASE("a key does the same while the guide is there")
{
    GuidePage rig;
    rig.clickSlot(PageWithButtons::start);
    rig.pointAtField();
    REQUIRE(rig.isGuideShown());
    rig.type(keyAtPlace('1', [](char place) { return systemLetterAt(place); }).keyCode);
    CHECK(rig.app.editor.song() != rig.song);
    CHECK(rig.isGuideShown());
}

TEST_CASE("Tab does not stop at the field, and screen readers find neither it nor the guide")
{
    GuidePage rig;
    rig.pointAtField();
    auto& controls = *find(rig.page, "Cut").getParentComponent();
    const auto field = controls.getLocalPoint(&find(rig.page, "Cut"), GuidePage::besideCut);
    for (const auto* part : juce::KeyboardFocusTraverser{}.getAllComponents(&controls))
        CHECK_FALSE(controls.getLocalArea(part, part->getLocalBounds()).toFloat().contains(field));
    int fields = 0;
    for (const auto* child : controls.getChildren()) {
        if (!child->getBounds().toFloat().contains(field))
            continue;
        CHECK_FALSE(child->isAccessible());
        ++fields;
    }
    CHECK(fields == 1);
    CHECK_FALSE(rig.all<KeyGuide>().front()->isAccessible());
}

TEST_CASE("the tooltip of a button ends with its key, also for screen readers")
{
    GuidePage rig;
    const auto textOf = [&rig](const juce::String& name) {
        auto& button = rig.button(name);
        const auto handler = static_cast<juce::Component&>(button).createAccessibilityHandler();
        CHECK(handler->getHelp() == button.getTooltip());
        return button.getTooltip();
    };
    CHECK(textOf("Play").endsWith(" (F1)"));
    CHECK(textOf("Clear").endsWith(" (1)"));
    CHECK(textOf("Cut") == "Cut (" + withCommandKey("X") + ")");
    CHECK_FALSE(textOf("Glide").endsWith(")"));

    const auto up = find(rig.page, "Transpose up a semitone").getTooltip();
    rig.app.toggles.setComputerKeysPlayNotes(true);
    const auto withPiano = find(rig.page, "Transpose up a semitone").getTooltip();
    CHECK(up.startsWith(withPiano + " ("));
}
