#include "PageWithButtons.h"
#include "controls/ControlsArea.h"
#include "controls/LeftShelf.h"
#include "keyboard/KeyboardArea.h"
#include "shell/KeyGuide.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr int onShelf = 25, inRowsOfPiano = 10;
constexpr int elsewhere = 8; // Song, Save, Cut, Copy, Paste, All and the two Octaves.

struct GuidePage : PageWithButtons {
    /// The pointer goes there without a button. The field is directly left of Cut.
    void pointAtField() { movePointer(find(page, "Cut"), besideCut); }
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
    /// What the cap on this button says, or nothing.
    juce::String capOn(const juce::String& title)
    {
        const auto& button = find(page, title);
        const auto* parent = all<KeyGuide>().front()->getParentComponent();
        const auto place = parent->getLocalArea(&button, button.getLocalBounds());
        for (const auto& cap : caps())
            if (place.expanded(1).contains(cap.place.getCentre()))
                return cap.key;
        return {};
    }

    static constexpr juce::Point<float> besideCut{-14.0f, 22.0f};
};

} // namespace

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
    CHECK(rig.capOn("Save") == withCommandKey("S"));
    CHECK(rig.capOn("Cut") == withCommandKey("X"));
    CHECK(rig.capOn("Copy") == withCommandKey("C"));
    CHECK(rig.capOn("Paste") == withCommandKey("V"));
    CHECK(rig.capOn("Select all") == withCommandKey("A"));
    CHECK(rig.capOn("Select track").isEmpty());
    CHECK(rig.capOn("Glide").isEmpty());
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
    rig.clickAt(find(rig.page, "Mixer"), {20.0f, 20.0f});
    REQUIRE(rig.isPanelOpen());
    rig.pointAtField();
    // The first two rows of the shelf, and all others but the two Octaves.
    CHECK(rig.caps().size() == 10 + elsewhere - 2);
    CHECK(rig.capOn("Clear") == "1");
    CHECK(rig.capOn("Rotate left").isEmpty());
}

TEST_CASE("the keys go when something opens over the page while the pointer stays")
{
    GuidePage rig;
    rig.pointAtField();
    REQUIRE(rig.isGuideShown());
    find(rig.page, "Mixer").triggerClick();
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
    rig.type(juce::KeyPress{'1', {}, '1'});
    CHECK(rig.app.editor.song() != rig.song);
    CHECK(rig.isGuideShown());
}

TEST_CASE("Tab does not stop at the field, and screen readers find neither it nor the guide")
{
    GuidePage rig;
    rig.pointAtField();
    auto& controls = *rig.all<ControlsArea>().front();
    for (const auto* part : juce::KeyboardFocusTraverser{}.getAllComponents(&controls))
        CHECK(part->getTitle().isNotEmpty());
    for (const auto* child : controls.getChildren())
        if (child->isAccessible())
            CHECK((child->getTitle().isNotEmpty() || dynamic_cast<const NumberControl*>(child) != nullptr));
    CHECK_FALSE(rig.all<KeyGuide>().front()->isAccessible());
}

TEST_CASE("the tooltip of a button ends with its key, also for screen readers")
{
    GuidePage rig;
    const auto textOf = [&rig](const juce::String& title) {
        auto& button = find(rig.page, title);
        const auto handler = static_cast<juce::Component&>(button).createAccessibilityHandler();
        CHECK(handler->getHelp() == button.getTooltip());
        return button.getTooltip();
    };
    CHECK(textOf("Play").endsWith(" (F1)"));
    CHECK(textOf("Clear").endsWith(" (1)"));
    CHECK(textOf("Cut") == "Cut (" + withCommandKey("X") + ")");
    CHECK(textOf("Save").endsWith("(" + withCommandKey("S") + ")"));
    CHECK_FALSE(textOf("Glide").endsWith(")"));

    const auto up = find(rig.page, "Transpose up a semitone").getTooltip();
    rig.app.toggles.setComputerKeysPlayNotes(true);
    const auto withPiano = find(rig.page, "Transpose up a semitone").getTooltip();
    CHECK(up.startsWith(withPiano + " ("));
}
