#include "PageWithButtons.h"
#include "../TimeGoesBy.h"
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

constexpr int onShelf = 19, inRowsOfPiano = 8;
constexpr int elsewhere = 5; // Song, X or Y, All and the two Octaves.

struct GuidePage : PageWithButtons {
    juce::Component& logo() { return find<juce::Component>(page, "RibBit"); }
    void enterLogo() { movePointer(logo(), logo().getLocalBounds().toFloat().getCentre()); }
    void pointAtLogo()
    {
        enterLogo();
        letTimeGoBy(1050);
    }
    void clickLogo() { clickAt(logo(), logo().getLocalBounds().toFloat().getCentre()); }
    /// The one in the row of the open mixer.
    void pointAtFieldInRow()
    {
        auto fields = all<KeysField>();
        std::erase_if(fields, [](const auto* field) { return !isInReach(*field); });
        REQUIRE(fields.size() == 1);
        for (auto* field : fields)
            if (all<LargePanel>().front()->isParentOf(field))
                return movePointer(*field, field->getLocalBounds().toFloat().getCentre());
        FAIL("No key guide in the Mixer");
    }
    void pointAtButton(const char* name)
    {
        auto& target = button(name);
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
        if (!target.isShowing())
            return {};
        const auto* tool = dynamic_cast<const ToolButton*>(&target);
        const auto drawn = tool != nullptr ? tool->drawnBounds() : target.getLocalBounds();
        REQUIRE(isGuideShown());
        const auto corner = all<KeyGuide>().front()->getLocalArea(&target, drawn).getPosition();
        for (const auto& cap : caps())
            if (cap.place.contains(corner))
                return cap.key;
        return {};
    }
};

} // namespace

TEST_CASE("hovering over the RibBit logo shows shortcuts and points to Help without changing the edit target")
{
    GuidePage rig;
    auto& logo = find<juce::Component>(rig.page, "RibBit");
    auto& target = find<juce::Component>(rig.page, "Edit target");
    for (const int width : {960, 1280}) {
        CAPTURE(width);
        rig.page.setSize(width, width * 5 / 8);
        rig.window.setSize(width, width * 5 / 8);
        rig.clickAt(find<juce::Component>(rig.page, "Song"), {42.0f, 22.0f});
        REQUIRE(target.getDescription() == "Patterns");
        auto* focus = juce::Component::getCurrentlyFocusedComponent();
        rig.pointAtLogo();
        REQUIRE(rig.isGuideShown());
        CHECK(rig.capOn("Play") == "F1");
        auto* tip = dynamic_cast<juce::TooltipClient*>(&logo);
        REQUIRE(tip != nullptr);
        CHECK(tip->getTooltip().contains("Options"));
        CHECK(tip->getTooltip().contains("Help"));
        CHECK(target.getDescription() == "Patterns");
        CHECK(juce::Component::getCurrentlyFocusedComponent() == focus);
        rig.pointAtNotes();
        CHECK_FALSE(rig.isGuideShown());
    }
}

TEST_CASE("crossing the logo to Song cancels the guide and a fresh hover gets a full second")
{
    GuidePage rig;
    rig.enterLogo();
    CHECK_FALSE(rig.isGuideShown());
    letTimeGoBy(400);
    CHECK_FALSE(rig.isGuideShown());
    rig.pointAtButton("Song");
    letTimeGoBy(1100);
    CHECK_FALSE(rig.isGuideShown());

    const auto start = juce::Time::getMillisecondCounter();
    rig.enterLogo();
    while (!rig.isGuideShown() && juce::Time::getMillisecondCounter() - start < 1500)
        waitInRealTime(5);
    REQUIRE(rig.isGuideShown());
    CHECK(juce::Time::getMillisecondCounter() - start >= 1000);
    rig.pointAtNotes();
    CHECK_FALSE(rig.isGuideShown());
}

TEST_CASE("clicking twice during the logo delay leaves no timer to reopen the guide")
{
    GuidePage rig;
    rig.enterLogo();
    letTimeGoBy(200);
    rig.clickLogo();
    REQUIRE(rig.isGuideShown());
    rig.clickLogo();
    CHECK_FALSE(rig.isGuideShown());
    letTimeGoBy(1100);
    CHECK_FALSE(rig.isGuideShown());
    rig.pointAtNotes();
    rig.pointAtLogo();
    CHECK(rig.isGuideShown());
}

TEST_CASE("the logo pins the guide across exit and receives the next click through it")
{
    GuidePage rig;
    SUBCASE("click immediately") { rig.clickLogo(); }
    SUBCASE("click through the hover guide")
    {
        rig.pointAtLogo();
        REQUIRE(rig.isGuideShown());
        rig.clickLogo();
    }
    REQUIRE(rig.isGuideShown());
    rig.pointAtNotes();
    REQUIRE(rig.isGuideShown());
    rig.clickSlot({6, 12});
    CHECK(rig.workspace.cursor() == SlotPosition{6, 12});
    letTimeGoBy(1100);
    REQUIRE(rig.isGuideShown());
    rig.enterLogo();
    const auto centre = rig.page.getLocalPoint(&rig.logo(), rig.logo().getLocalBounds().getCentre());
    CHECK(rig.page.getComponentAt(centre) == &rig.logo());
    rig.clickLogo();
    CHECK_FALSE(rig.isGuideShown());
    letTimeGoBy(1100);
    CHECK_FALSE(rig.isGuideShown());
    CHECK(rig.app.editor.song() == rig.song);
}

TEST_CASE("a finger that is held on the logo shows the keys until it goes up, and the mouse can click meanwhile")
{
    GuidePage rig;
    const auto centre = rig.logo().getLocalBounds().toFloat().getCentre();
    rig.window.pressAt(rig.logo(), centre, rig.time += 1000, PageWithButtons::pen);
    deliverMessages();
    REQUIRE(rig.isGuideShown());
    rig.clickSlot({6, 12});
    CHECK(rig.workspace.cursor() == SlotPosition{6, 12});
    CHECK(rig.isGuideShown());
    // A finger is nowhere once it is up.
    rig.window.releaseAt(rig.logo(), centre, rig.time += 1000, PageWithButtons::pen);
    rig.window.releaseAt(rig.page, {-1000.0f, -1000.0f}, rig.time += 10, PageWithButtons::pen);
    deliverMessages();
    CHECK_FALSE(rig.isGuideShown());
}

TEST_CASE("every button that has a key gets one cap, on the page and beside all others")
{
    GuidePage rig;
    rig.pointAtLogo();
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
    CHECK(rig.capOn("Delete notes") == "1");
    CHECK(rig.capOn("Step back").isEmpty());
    CHECK(rig.capOn("Step forward").isEmpty());
    for (const auto& cap : caps) {
        CHECK(cap.key != "4");
        CHECK(cap.key != "5");
    }
    CHECK(rig.capOn("Song") == "Esc");
    CHECK(rig.capOn("Cut").isEmpty());
    CHECK(rig.capOn("Copy").isEmpty());
    CHECK(rig.capOn("Paste").isEmpty());
    CHECK(rig.capOn("Select all") == withCommandKey("A"));
    CHECK(rig.capOn("Glide").isEmpty());
}

TEST_CASE("of X and Y, the one that is not in view shows the key beside ], also right after a switch with that key")
{
    GuidePage rig;
    rig.clickButton("Edit");
    const auto letterAt = [](char place) { return systemLetterAt(place); };
    const auto key = keyAtPlace('\\', letterAt);
    rig.pointAtLogo();
    for (const bool isAInView : {true, false, true}) {
        CAPTURE(isAInView);
        CHECK(rig.capOn("Song X") == (isAInView ? juce::String{} : key.label));
        CHECK(rig.capOn("Song Y") == (isAInView ? key.label : juce::String{}));
        CHECK(rig.capOn("Copy").isNotEmpty() == isAInView);
        CHECK(rig.caps().size() == onShelf + elsewhere - (isAInView ? 0 : 3));
        rig.type({key.keyCode, 0, static_cast<juce::juce_wchar>(letterAt('\\'))});
    }
}

TEST_CASE("no cap covers the triangle or the dot on X and Y, and no cap covers another")
{
    GuidePage rig;
    rig.pointAtLogo();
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
    rig.pointAtLogo();
    CHECK(rig.caps().size() == onShelf - inRowsOfPiano + elsewhere);
    CHECK(rig.capOn("Transpose up a semitone").isEmpty());
    CHECK(rig.capOn("Transpose down an octave").isEmpty());
    CHECK(rig.capOn("Rotate").isEmpty());
}

TEST_CASE("only buttons that can be seen get a cap")
{
    GuidePage rig;
    rig.clickButton("Edit");
    rig.workspace.select(SlotRect::spanning(GuidePage::start, {1, 5}));
    rig.workspace.copy();
    rig.clickAt(find(rig.page, "Mixer"), {20.0f, 20.0f});
    REQUIRE(rig.isPanelOpen());
    rig.clickButton("FX Shelf");
    rig.pointAtFieldInRow();
    // Transport and Back to start, Song and X or Y, Delete, Cut, Copy, Paste, All, Rotate and Select.
    CHECK(rig.caps().size() == 5 + 2 + 4 + 3);
    CHECK(rig.capOn("Delete notes") == "1");
    CHECK(rig.capOn("Paste") == withCommandKey("V"));
    CHECK(rig.capOn("Play") == "F1");
    for (const char* visible : {"Rotate", "Cut", "Select all"})
        CHECK(rig.capOn(visible).isNotEmpty());
    for (const char* covered : {"Stop note", "Pattern break", "Transpose up a semitone"})
        CHECK(rig.capOn(covered).isEmpty());
}

TEST_CASE("the row of the open mixer keeps its own hotkey field")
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
    rig.pointAtLogo();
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
    rig.pointAtLogo();
    REQUIRE(rig.isGuideShown());
    rig.type(keyAtPlace('1', [](char place) { return systemLetterAt(place); }).keyCode);
    CHECK(rig.app.editor.song() != rig.song);
    CHECK(rig.isGuideShown());
}

TEST_CASE("Tab skips the logo and the guide adds no screen reader stop")
{
    GuidePage rig;
    rig.pointAtLogo();
    const auto order = juce::KeyboardFocusTraverser{}.getAllComponents(rig.logo().getParentComponent());
    CHECK(std::ranges::find(order, &rig.logo()) == order.end());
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
    CHECK(textOf("Delete notes").endsWith(" (1)"));
    CHECK(textOf("Cut") == "Cut (" + withCommandKey("X") + ")");
    CHECK_FALSE(textOf("Glide").endsWith(")"));

    const auto up = find(rig.page, "Transpose up a semitone").getTooltip();
    rig.app.toggles.setComputerKeysPlayNotes(true);
    const auto withPiano = find(rig.page, "Transpose up a semitone").getTooltip();
    CHECK(up.startsWith(withPiano + " ("));
}

namespace {

void checkEveryCapMatchesLiveVisibleControl(GuidePage& rig)
{
    REQUIRE(rig.isGuideShown());
    const auto* guide = rig.all<KeyGuide>().front();
    const auto caps = guide->shownCaps();
    const juce::Rectangle<int> pageBounds{layout::pageWidth, layout::pageHeight};

    auto& stepBack = rig.button("Step back");
    auto& stepForward = rig.button("Step forward");
    const auto padArea = guide->getLocalArea(&stepBack, stepBack.getLocalBounds())
                             .getUnion(guide->getLocalArea(&stepForward, stepForward.getLocalBounds()));

    std::vector<const juce::Component*> liveControls;
    const std::function<void(const juce::Component&)> collect = [&](const juce::Component& parent) {
        for (const auto* child : parent.getChildren()) {
            if (!child->isVisible())
                continue;
            collect(*child);
            const auto* keyed = dynamic_cast<const HasKey*>(child);
            if (keyed == nullptr || keyed->keyNow().isEmpty() || !isInReach(*child))
                continue;
            if (child == &stepBack || child == &stepForward)
                continue;
            liveControls.push_back(child);
        }
    };
    collect(*guide->getParentComponent());

    CHECK(caps.size() == liveControls.size());
    std::vector<bool> matched(liveControls.size(), false);
    for (const auto& cap : caps) {
        CAPTURE(cap.key);
        CHECK(pageBounds.contains(cap.place));
        CHECK(cap.key != "4");
        CHECK(cap.key != "5");
        CHECK_FALSE(cap.place.intersects(padArea.expanded(0, 6)));
        for (const auto& other : caps)
            CHECK((&cap == &other || !cap.place.intersects(other.place)));

        int hits = 0;
        for (std::size_t i = 0; i < liveControls.size(); ++i) {
            const auto* control = liveControls[i];
            const auto* keyed = dynamic_cast<const HasKey*>(control);
            if (keyed->keyNow() != cap.key)
                continue;
            const auto* tool = dynamic_cast<const ToolButton*>(control);
            const auto drawn = tool != nullptr ? tool->drawnBounds() : control->getLocalBounds();
            const auto corner = guide->getLocalArea(control, drawn).getPosition();
            if (cap.place.contains(corner)) {
                matched[i] = true;
                ++hits;
            }
        }
        CHECK(hits == 1);
    }
    for (std::size_t i = 0; i < liveControls.size(); ++i) {
        CAPTURE(liveControls[i]->getTitle());
        CHECK(matched[i]);
    }
}

} // namespace

TEST_CASE("every hotkey badge matches a live visible control with no stray 4 or 5 across modes at 1280x800 and 960x600")
{
    for (const auto& [width, height] : {std::pair{1280, 800}, {960, 600}}) {
        CAPTURE(width);
        CAPTURE(height);
        GuidePage rig;
        rig.page.setSize(width, height);
        rig.window.setSize(width, height);

        rig.pointAtLogo();
        checkEveryCapMatchesLiveVisibleControl(rig);
        CHECK(rig.capOn("Write notes").isEmpty());
        CHECK(rig.capOn("Metronome").isEmpty());
        CHECK(rig.capOn("Octave down") == "[");
        CHECK(rig.capOn("Octave up") == "]");
        rig.pointAtNotes();

        rig.clickButton("Sound: " + juce::String(rig.app.editor.song().instruments.front().name));
        REQUIRE(rig.button("Set Instrument").isShowing());
        rig.pointAtLogo();
        checkEveryCapMatchesLiveVisibleControl(rig);
        CHECK(rig.capOn("Octave down") == "[");
        CHECK(rig.capOn("Octave up") == "]");
        rig.pointAtNotes();
        rig.clickButton("Close");

        rig.clickButton("Edit");
        rig.workspace.select(SlotRect::spanning(GuidePage::start, {1, 6}));
        rig.workspace.copy();
        deliverMessages();
        rig.pointAtLogo();
        checkEveryCapMatchesLiveVisibleControl(rig);
        CHECK(rig.capOn("Cut") == withCommandKey("X"));
        CHECK(rig.capOn("Copy") == withCommandKey("C"));
        CHECK(rig.capOn("Paste") == withCommandKey("V"));
        CHECK(rig.capOn("Rotate") == "Q");
        rig.pointAtNotes();

        rig.clickButton("Select between two slots");
        rig.pointAtLogo();
        checkEveryCapMatchesLiveVisibleControl(rig);
        CHECK(rig.capOn("Cancel") == "Esc");
        CHECK(rig.capOn("Song").isEmpty());
        rig.pointAtNotes();
        auto& cancelButton = rig.button("Cancel");
        rig.clickAt(cancelButton, cancelButton.getLocalBounds().toFloat().getCentre());

        rig.clickAt(find<juce::Component>(rig.page, "Song"), {42.0f, 22.0f});
        REQUIRE(find<juce::Component>(rig.page, "Edit target").getDescription() == "Patterns");
        rig.pointAtLogo();
        checkEveryCapMatchesLiveVisibleControl(rig);
        CHECK(rig.capOn("Delete notes").isEmpty());
        CHECK(rig.capOn("Cut").isEmpty());
        CHECK(rig.capOn("Back to start") == "~");
        CHECK(rig.capOn("Select between two slots") == "E");
        rig.pointAtNotes();
        rig.clickSlot(GuidePage::start);

        rig.clickButton("Automation");
        rig.pointAtLogo();
        checkEveryCapMatchesLiveVisibleControl(rig);
        CHECK(rig.capOn("Pattern break") == "R");
        CHECK(rig.capOn("New automation event").isEmpty());
        CHECK(rig.capOn("Transpose up a semitone").isEmpty());
        CHECK(rig.capOn("Metronome").isEmpty());
        CHECK(rig.capOn("Write automation controls").isEmpty());
        rig.pointAtNotes();
        rig.clickButton("Automation");

        rig.clickButton("Mixer");
        REQUIRE(rig.isPanelOpen());
        rig.pointAtLogo();
        checkEveryCapMatchesLiveVisibleControl(rig);
        CHECK(rig.capOn("Octave down") == "[");
        CHECK(rig.capOn("Stop note") == "T");
        rig.pointAtNotes();

        rig.clickButton("RACK");
        REQUIRE(rig.workspace.isGridCovered());
        rig.pointAtLogo();
        checkEveryCapMatchesLiveVisibleControl(rig);
        CHECK(rig.capOn("Delete notes").isEmpty());
        CHECK(rig.capOn("Back to start") == "~");
        rig.pointAtNotes();

        rig.clickButton("FX Shelf");
        rig.pointAtFieldInRow();
        checkEveryCapMatchesLiveVisibleControl(rig);
        CHECK(rig.capOn("Stop note").isEmpty());
        CHECK(rig.capOn("Octave down").isEmpty());
        rig.pointAtButton("Next effect");
        rig.clickButton("RACK");
        rig.clickButton("FX Shelf");
        rig.clickButton("Mixer");
        REQUIRE_FALSE(rig.isPanelOpen());

        rig.clickButton("Instrument Edit");
        REQUIRE(rig.isPanelOpen());
        rig.pointAtLogo();
        checkEveryCapMatchesLiveVisibleControl(rig);
        CHECK(rig.capOn("Stop note").isEmpty());
        CHECK(rig.capOn("Octave down") == "[");
        CHECK(rig.capOn("Octave up") == "]");
        rig.pointAtNotes();
        rig.clickButton("Instrument Edit");
        REQUIRE_FALSE(rig.isPanelOpen());
    }
}

TEST_CASE("the hotkey guide refreshes its badges when edits or clicks move controls while it is open")
{
    GuidePage rig;
    rig.clickSlot(GuidePage::start);
    rig.pointAtLogo();
    REQUIRE(rig.capOn("Delete notes") == "1");
    checkEveryCapMatchesLiveVisibleControl(rig);

    rig.type(keyAtPlace('1', [](char place) { return systemLetterAt(place); }).keyCode);
    CHECK(rig.isGuideShown());
    CHECK(rig.capOn("Delete notes").isEmpty());
    checkEveryCapMatchesLiveVisibleControl(rig);

    rig.pointAtNotes();
    const auto centre = rig.logo().getLocalBounds().toFloat().getCentre();
    rig.window.pressAt(rig.logo(), centre, rig.time += 1000, PageWithButtons::pen);
    deliverMessages();
    checkEveryCapMatchesLiveVisibleControl(rig);
    rig.clickButton("Automation");
    CHECK(rig.isGuideShown());
    CHECK(rig.capOn("New automation event").isEmpty());
    CHECK(rig.capOn("Pattern break") == "R");
    checkEveryCapMatchesLiveVisibleControl(rig);
    rig.window.releaseAt(rig.logo(), centre, rig.time += 1000, PageWithButtons::pen);
    rig.window.releaseAt(rig.page, {-1000.0f, -1000.0f}, rig.time += 10, PageWithButtons::pen);
    deliverMessages();
    CHECK_FALSE(rig.isGuideShown());
}

TEST_CASE("the hotkey guide refreshes after non-songChanges actions while it stays open")
{
    const auto typeAt = [](GuidePage& rig, char place) {
        const auto letter = systemLetterAt(place);
        const auto key = keyAtPlace(place, [](char at) { return systemLetterAt(at); });
        rig.type(juce::KeyPress{key.keyCode, {}, static_cast<juce::juce_wchar>(letter)});
    };

    GuidePage rig;
    rig.clickSlot(GuidePage::start);
    rig.pointAtLogo();
    REQUIRE(rig.capOn("Delete notes") == "1");
    REQUIRE(rig.capOn("Paste").isEmpty());
    checkEveryCapMatchesLiveVisibleControl(rig);

    rig.type(juce::KeyPress::rightKey);
    CHECK(rig.isGuideShown());
    CHECK(rig.capOn("Delete notes").isEmpty());
    checkEveryCapMatchesLiveVisibleControl(rig);

    rig.type(juce::KeyPress::leftKey);
    CHECK(rig.isGuideShown());
    CHECK(rig.capOn("Delete notes") == "1");
    checkEveryCapMatchesLiveVisibleControl(rig);

    rig.button("Edit").onClick();
    deliverMessages();
    REQUIRE(rig.isGuideShown());
    rig.type(juce::KeyPress{'c', juce::ModifierKeys::commandModifier, 0});
    CHECK(rig.isGuideShown());
    CHECK(rig.capOn("Paste") == withCommandKey("V"));
    checkEveryCapMatchesLiveVisibleControl(rig);

    typeAt(rig, 'E');
    CHECK(rig.isGuideShown());
    CHECK(rig.workspace.isSelecting());
    CHECK(rig.capOn("Cancel") == "Esc");
    CHECK(rig.capOn("Song").isEmpty());
    checkEveryCapMatchesLiveVisibleControl(rig);
    typeAt(rig, 'E');
    CHECK(rig.isGuideShown());
    CHECK(rig.capOn("Song") == "Esc");
    checkEveryCapMatchesLiveVisibleControl(rig);

    rig.button("Edit").onClick();
    deliverMessages();
    REQUIRE(rig.isGuideShown());
    typeAt(rig, '2');
    CHECK(rig.isGuideShown());
    CHECK(rig.workspace.isCloning());
    CHECK(rig.capOn("Cancel") == "Esc");
    CHECK(rig.capOn("Song").isEmpty());
    checkEveryCapMatchesLiveVisibleControl(rig);
    typeAt(rig, '2');
    CHECK(rig.isGuideShown());
    CHECK(rig.capOn("Song") == "Esc");
    checkEveryCapMatchesLiveVisibleControl(rig);

    rig.pointAtNotes();
    rig.workspace.setWriting(false);
    deliverMessages();
    REQUIRE_FALSE(rig.workspace.isWriting());
    const auto centre = rig.logo().getLocalBounds().toFloat().getCentre();
    rig.window.pressAt(rig.logo(), centre, rig.time += 1000, PageWithButtons::pen);
    deliverMessages();
    checkEveryCapMatchesLiveVisibleControl(rig);
    rig.clickButton("Automation");
    CHECK(rig.isGuideShown());
    CHECK(rig.workspace.side() == PatternSide::automation);
    CHECK(rig.capOn("New automation event").isEmpty());
    CHECK(rig.capOn("Pattern break") == "R");
    checkEveryCapMatchesLiveVisibleControl(rig);
    rig.window.releaseAt(rig.logo(), centre, rig.time += 1000, PageWithButtons::pen);
    rig.window.releaseAt(rig.page, {-1000.0f, -1000.0f}, rig.time += 10, PageWithButtons::pen);
    deliverMessages();
    CHECK_FALSE(rig.isGuideShown());

    // Jumping back to column 1 via ~ (shownPlaceChanged) enables Delete, Clone and Repeat.
    rig.clickButton("Automation");
    rig.openTwoColumns();
    rig.put(GuidePage::start.track, GuidePage::start.step, noteWith(60));
    rig.workspace.goToPlace(1);
    rig.workspace.tapSlot(GuidePage::start);
    deliverMessages();
    rig.pointAtLogo();
    REQUIRE(rig.capOn("Delete notes").isEmpty());
    checkEveryCapMatchesLiveVisibleControl(rig);
    typeAt(rig, '`');
    CHECK(rig.isGuideShown());
    CHECK(rig.workspace.shownPlace() == 0);
    CHECK(rig.capOn("Delete notes") == "1");
    checkEveryCapMatchesLiveVisibleControl(rig);
}

TEST_CASE("hovering the logo while the Song window is open does not show blocked page hotkeys")
{
    GuidePage rig;
    auto& songButton = rig.button("Song");
    rig.clickAt(songButton, songButton.getLocalBounds().toFloat().getCentre());
    REQUIRE(rig.isPanelOpen());
    rig.pointAtLogo();
    CHECK_FALSE(rig.isGuideShown());
    rig.pointAtNotes();
    rig.type(juce::KeyPress::escapeKey);
    REQUIRE_FALSE(rig.isPanelOpen());
    rig.pointAtLogo();
    CHECK(rig.isGuideShown());
    checkEveryCapMatchesLiveVisibleControl(rig);
}
