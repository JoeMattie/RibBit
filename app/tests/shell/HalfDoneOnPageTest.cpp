// What works on the whole page while Clone or Select waits, and what waits with them.

#include "PageWithButtons.h"

#include <ranges>
#include <string>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
constexpr SlotPosition start = PageWithButtons::start, target{4, 12};

void play(PageWithButtons& rig)
{
    rig.workspace.togglePlay();
    rig.runSteps(1);
}

// What must not change while Clone or Select waits.
struct Waiting {
    explicit Waiting(const PageWithButtons& page)
        : rig(page),
          isCloning(rig.workspace.isCloning()),
          isPlaying(rig.workspace.isPlaying()),
          selection(rig.workspace.selection())
    {
        REQUIRE(rig.workspace.isHalfDone());
    }

    void check() const
    {
        CHECK(rig.workspace.isHalfDone());
        CHECK(rig.workspace.isCloning() == isCloning);
        CHECK(rig.workspace.isPlaying() == isPlaying);
        CHECK(rig.workspace.selection() == selection);
    }

    const PageWithButtons& rig;
    const bool isCloning, isPlaying;
    const SlotRect selection;
};

// JUCE hides this function in its buttons.
std::unique_ptr<juce::AccessibilityHandler> screenReaderViewOf(juce::Component& part)
{
    return part.createAccessibilityHandler();
}

void pressByScreenReader(PageWithButtons& rig, const juce::String& title)
{
    REQUIRE(screenReaderViewOf(find(rig.page, title))->getActions().invoke(juce::AccessibilityActionType::toggle));
    deliverMessages();
}

// Buttons of the mixer.

enum class Way { mouse, key, screenReader };

struct MixerPress {
    juce::String title;
    std::size_t track; // From 0.
    bool TrackSettings::* setting;
};
const std::vector mixerPresses{MixerPress{"Track 3 mute", 2, &TrackSettings::mute},
                               MixerPress{"Track 5 solo", 4, &TrackSettings::solo},
                               MixerPress{"Track 3 mute", 2, &TrackSettings::mute}};

void pressBy(Way way, PageWithButtons& rig, const juce::String& title)
{
    if (way == Way::mouse) {
        rig.clickButton(title);
    } else if (way == Way::key) {
        rig.pressWithReturn(title);
    } else {
        pressByScreenReader(rig, title);
    }
}

// Makes all presses, and returns the song before the first one and after each.
std::vector<Song> pressInMixer(Way way, PageWithButtons& rig)
{
    const Waiting waiting{rig};
    std::vector<Song> songs{rig.app.editor.song()};
    for (const auto& [title, track, setting] : mixerPresses) {
        CAPTURE(title);
        Song expected = songs.back();
        bool& isOn = expected.tracks[track].*setting;
        isOn = !isOn;
        pressBy(way, rig, title);
        CHECK(rig.app.editor.song() == expected);
        CHECK(find(rig.page, title).getToggleState() == isOn);
        CHECK_FALSE(find(rig.page, "Undo").isEnabled());
        waiting.check();
        songs.push_back(expected);
    }
    return songs;
}

void checkUndoGoesBackThrough(const std::vector<Song>& songs, PageWithButtons& rig)
{
    for (const auto& earlier : songs | std::views::reverse) {
        CHECK(find(rig.page, "Undo").isEnabled());
        rig.clickButton("Undo");
        CHECK(rig.app.editor.song() == earlier);
    }
}

// Velocity.

struct VelocityPage : PageWithButtons {
    explicit VelocityPage(bool isPlaying = false)
    {
        put(start.track, start.step, noteWith(60, usual));
        workspace.tapSlot(start);
        song = app.editor.song();
        if (isPlaying)
            play(*this);
        checkThatItSays(usual);
    }

    static constexpr int usual = 90;

    juce::Slider& slider() { return find<juce::Slider>(page, "Velocity"); }
    juce::Label& number() { return find<juce::Label>(page, "Velocity number"); }
    juce::Point<float> placeOf(int velocity)
    {
        return {static_cast<float>(slider().getPositionOfValue(velocity)),
                static_cast<float>(slider().getHeight()) / 2};
    }

    void openNumberByScreenReader()
    {
        screenReaderViewOf(number())->getActions().invoke(juce::AccessibilityActionType::press);
        deliverMessages();
    }
    void typeDigits(const std::string& digits)
    {
        for (const char digit : digits)
            type(juce::KeyPress{digit, {}, static_cast<juce::juce_wchar>(digit)});
    }

    void checkThatItSays(int velocity)
    {
        deliverChanges();
        CHECK(workspace.velocity() == Velocity(velocity));
        CHECK(juce::roundToInt(slider().getValue()) == velocity);
        CHECK(number().getText() == juce::String(velocity));
        CHECK(noteAt(start.track, start.step)->velocity == Velocity(velocity));
    }
    void checkCanUse(bool canUse)
    {
        CHECK(slider().isEnabled() == canUse);
        CHECK(number().isEnabled() == canUse);
    }
};

struct VelocityChange {
    std::string name;
    std::function<void(VelocityPage&)> happens;
    bool isArrow = false; // It places the copy of Clone when Velocity does not take it.
};
const std::vector<VelocityChange> velocityChanges{
    {"a turn of the wheel",
     [](auto& rig) {
         rig.window.turnWheelAt(rig.slider(), rig.placeOf(60), {0.0f, -0.5f, false, false, false}, rig.time += 1000);
     }},
    {"a click", [](auto& rig) { rig.clickAt(rig.slider(), rig.placeOf(40)); }},
    {"a drag",
     [](auto& rig) {
         rig.window.pressAt(rig.slider(), rig.placeOf(rig.usual), rig.time += 1000);
         rig.window.dragTo(rig.slider(), rig.placeOf(70), rig.time += 10);
         rig.window.dragTo(rig.slider(), rig.placeOf(50), rig.time += 10);
         rig.window.releaseAt(rig.slider(), rig.placeOf(50), rig.time += 10);
     }},
    {"a double click",
     [](auto& rig) {
         rig.window.clickAt(rig.slider(), rig.placeOf(40), rig.time += 1000);
         rig.window.clickAt(rig.slider(), rig.placeOf(40), rig.time += 100);
     }},
    {"an arrow key",
     [](auto& rig) {
         rig.slider().setWantsKeyboardFocus(true); // Tab does not stop there, but a screen reader can.
         rig.slider().grabKeyboardFocus();
         rig.type(juce::KeyPress::leftKey);
         rig.slider().giveAwayKeyboardFocus();
         rig.slider().setWantsKeyboardFocus(false);
     },
     true},
    {"a typed number",
     [](auto& rig) {
         rig.clickAt(rig.number(), rig.number().getLocalBounds().toFloat().getCentre());
         rig.typeDigits("41");
         rig.type(juce::KeyPress::returnKey);
     }},
    {"a screen reader on the slider",
     [](auto& rig) { screenReaderViewOf(rig.slider())->getValueInterface()->setValue(42); }},
    {"a number typed after a screen reader opened the field", [](auto& rig) {
         rig.openNumberByScreenReader();
         rig.typeDigits("41");
         rig.type(juce::KeyPress::returnKey);
     }}};

struct Button {
    std::string name;
    juce::String title;
};
const std::vector buttons{Button{"Clone", cloneTitle}, Button{"Select", selectTitle}};
} // namespace

TEST_CASE("MUTE and SOLO work while Clone waits, and then the copy lands and Undo goes back in order")
{
    for (const Way way : {Way::mouse, Way::key, Way::screenReader})
        for (const bool isPlaying : {false, true})
            for (const bool closesMixerFirst : {false, true}) {
                CAPTURE(static_cast<int>(way));
                CAPTURE(isPlaying);
                CAPTURE(closesMixerFirst);
                PageWithButtons rig;
                rig.clickButton("Mixer");
                if (isPlaying)
                    play(rig);
                rig.clickButton(cloneTitle);
                REQUIRE(rig.workspace.isCloning());
                const auto songs = pressInMixer(way, rig);
                if (closesMixerFirst)
                    rig.clickButton("Mixer");
                CHECK(rig.isPanelOpen() != closesMixerFirst);
                CHECK(rig.workspace.isCloning());

                rig.clickSlot(target);
                CHECK_FALSE(rig.workspace.isHalfDone());
                CHECK(rig.at(target.track, target.step) == rig.at(start.track, start.step));
                CHECK(rig.app.editor.song().tracks == songs.back().tracks);
                checkUndoGoesBackThrough(songs, rig);
                CHECK(rig.app.editor.song() == rig.song);
                CHECK(rig.workspace.isPlaying() == isPlaying);
            }
}

TEST_CASE("MUTE and SOLO work while Select waits, which then selects between its two corners")
{
    for (const Way way : {Way::mouse, Way::key, Way::screenReader})
        for (const bool isPlaying : {false, true}) {
            CAPTURE(static_cast<int>(way));
            CAPTURE(isPlaying);
            PageWithButtons rig;
            rig.clickButton("Mixer");
            if (isPlaying)
                play(rig);
            rig.workspace.pressSelect(); // The mixer covers its button.
            auto songs = pressInMixer(way, rig);
            rig.clickSlot(target);
            rig.clickButton("Mixer");
            REQUIRE(rig.workspace.isSelecting());
            rig.clickButton(selectTitle);
            CHECK_FALSE(rig.workspace.isHalfDone());
            CHECK(rig.workspace.selection() == SlotRect::spanning(start, target));
            CHECK(rig.app.editor.song() == songs.back());
            songs.pop_back();
            checkUndoGoesBackThrough(songs, rig);
            CHECK(rig.app.editor.song() == rig.song);
        }
}

TEST_CASE("MUTE and SOLO do nothing while the mouse holds the copy of Clone on the grid, as in any drag")
{
    PageWithButtons rig;
    rig.clickButton("Mixer");
    rig.clickButton(cloneTitle);
    rig.pressSlot(target);
    for (const auto& press : mixerPresses) {
        rig.touchButton(press.title);
        CHECK(rig.app.editor.song() == rig.song);
        CHECK_FALSE(find(rig.page, press.title).getToggleState());
    }
    rig.releaseSlot(target);
    CHECK(rig.at(target.track, target.step) == rig.at(start.track, start.step));
}

TEST_CASE("Velocity is grey while Clone or Select waits, and nothing changes it until they end")
{
    for (const auto& button : buttons)
        for (const bool isPlaying : {false, true}) {
            CAPTURE(button.name);
            CAPTURE(isPlaying);
            VelocityPage rig{isPlaying};
            rig.checkCanUse(true);
            const auto stepNow = [&rig] { return rig.app.editor.undoStepNumber(); };
            const auto undoStep = stepNow();
            rig.clickButton(button.title);
            const Waiting waiting{rig};
            rig.checkCanUse(false);
            rig.openNumberByScreenReader();
            CHECK_FALSE(rig.number().isBeingEdited());
            juce::Component::unfocusAllComponents(); // Return would press the button that has just been clicked.
            for (const auto& change : velocityChanges) {
                CAPTURE(change.name);
                if (change.isArrow && rig.workspace.isCloning())
                    continue;
                change.happens(rig);
                CHECK_FALSE(rig.number().isBeingEdited());
                CHECK(rig.app.editor.song() == rig.song);
                CHECK(stepNow() == undoStep);
                rig.checkThatItSays(rig.usual);
                rig.checkCanUse(false);
                waiting.check();
            }

            rig.type(juce::KeyPress::escapeKey);
            CHECK_FALSE(rig.workspace.isHalfDone());
            rig.checkThatItSays(rig.usual);
            rig.checkCanUse(true);
            for (const auto& change : velocityChanges) {
                CAPTURE(change.name);
                change.happens(rig);
                CHECK(rig.app.editor.song() != rig.song);
                for (auto step = stepNow(); step != undoStep; step = stepNow()) {
                    rig.workspace.undo();
                    REQUIRE(stepNow() != step);
                }
                CHECK(rig.app.editor.song() == rig.song);
                rig.checkThatItSays(rig.usual);
            }
        }
}

TEST_CASE("Velocity shows the note at the cursor when the end of Select moves the cursor to another one")
{
    VelocityPage rig;
    constexpr SlotPosition other{0, 1};
    rig.put(other.track, other.step, noteWith(64, 40));
    rig.clickButton(selectTitle);
    rig.clickSlot(other);
    CHECK(rig.number().getText() == "90");
    rig.clickButton(selectTitle);
    CHECK(rig.workspace.cursor() == other);
    CHECK(rig.number().getText() == "40");
    CHECK(rig.number().isEnabled());
}

TEST_CASE("MUTE also works while a number is typed in the mixer and Clone waits, and the number counts")
{
    PageWithButtons rig;
    rig.clickButton("Mixer");
    rig.clickButton(cloneTitle);
    auto& number = find<juce::Label>(rig.page, "Track 3 volume number");
    rig.clickAt(number, number.getLocalBounds().toFloat().getCentre());
    REQUIRE(number.isBeingEdited());
    rig.type(juce::KeyPress{'4', {}, '4'});
    rig.clickButton("Track 5 mute");
    CHECK_FALSE(number.isBeingEdited());
    CHECK(rig.app.editor.song().tracks[2].volume == Volume{4});
    CHECK(rig.app.editor.song().tracks[4].mute);
    CHECK(rig.workspace.isCloning());
}

TEST_CASE("an arrow places the copy of Clone, but not while a number is typed or a fader of the mixer is chosen")
{
    constexpr SlotPosition beside{start.track, start.step + 1};
    const auto check = [&](PageWithButtons& rig, bool isPlaced) {
        const auto slots = rig.workspace.shownSlots();
        CHECK((slots.at(beside) == slots.at(start)) == isPlaced);
        CHECK(rig.workspace.isCloning() != isPlaced);
        CHECK(rig.workspace.selection() == SlotRect::single(isPlaced ? beside : start));
    };
    SUBCASE("after a click on Clone")
    {
        PageWithButtons rig;
        rig.clickButton(cloneTitle);
        rig.type(juce::KeyPress::rightKey);
        check(rig, true);
    }
    SUBCASE("after Return on Clone")
    {
        PageWithButtons rig;
        rig.pressWithReturn(cloneTitle);
        rig.type(juce::KeyPress::rightKey);
        check(rig, true);
    }
    SUBCASE("on Velocity, which is grey and does not take the key")
    {
        VelocityPage rig;
        rig.clickButton(cloneTitle);
        rig.slider().setWantsKeyboardFocus(true);
        rig.slider().grabKeyboardFocus();
        rig.type(juce::KeyPress::rightKey);
        check(rig, true);
        rig.checkThatItSays(rig.usual);
    }
    SUBCASE("while the Mixer is open")
    {
        PageWithButtons rig;
        rig.clickButton("Mixer");
        rig.clickButton(cloneTitle);
        rig.type(juce::KeyPress::rightKey);
        check(rig, true);
        CHECK(rig.isPanelOpen());
    }
    SUBCASE("with a fader chosen, which moves instead")
    {
        PageWithButtons rig;
        rig.clickButton("Mixer");
        rig.clickButton(cloneTitle);
        auto& fader = find<juce::Slider>(rig.page, "Track 3 volume");
        fader.grabKeyboardFocus();
        REQUIRE(fader.hasKeyboardFocus(false));
        const auto before = fader.getValue();
        rig.type(juce::KeyPress::rightKey);
        CHECK(fader.getValue() > before);
        check(rig, false);
    }
    SUBCASE("with a number being typed, where the arrow goes through the digits")
    {
        PageWithButtons rig;
        rig.clickButton("Mixer");
        rig.clickButton(cloneTitle);
        auto& number = find<juce::Label>(rig.page, "Track 3 volume number");
        rig.clickAt(number, number.getLocalBounds().toFloat().getCentre());
        REQUIRE(number.isBeingEdited());
        for (const int key :
             {juce::KeyPress::rightKey, juce::KeyPress::leftKey, juce::KeyPress::upKey, juce::KeyPress::downKey})
            rig.type(key);
        CHECK(number.isBeingEdited());
        check(rig, false);
    }
}

TEST_CASE("Tab passes Velocity while Clone or Select waits")
{
    for (const auto& button : buttons) {
        CAPTURE(button.name);
        VelocityPage rig;
        // The titles of all places where Tab stops, once round the page.
        const auto stops = [&rig] {
            juce::StringArray titles;
            rig.grid.grabKeyboardFocus();
            for (int most = 500; most > 0; --most) {
                rig.type(juce::KeyPress::tabKey);
                const auto* focused = juce::Component::getCurrentlyFocusedComponent();
                REQUIRE(focused != nullptr);
                if (focused == &rig.grid)
                    return titles;
                const auto* field = dynamic_cast<const juce::TextEditor*>(focused);
                titles.add((field ? field->getParentComponent() : focused)->getTitle());
            }
            FAIL("Tab does not come round.");
            return titles;
        };
        CHECK(stops().contains("Velocity number"));
        rig.clickButton(button.title);
        const auto stopsNow = stops();
        CHECK_FALSE(stopsNow.contains("Velocity number"));
        CHECK_FALSE(stopsNow.contains("Undo"));
        CHECK(stopsNow.contains("Tempo number"));
        CHECK(rig.workspace.isHalfDone());
        rig.type(juce::KeyPress::escapeKey);
        CHECK(stops().contains("Velocity number"));
        CHECK(rig.app.editor.song() == rig.song);
    }
}

TEST_CASE("a click on Clone enters a half typed number for Velocity as a step of its own, and then Clone waits")
{
    VelocityPage rig;
    const auto undoStep = rig.app.editor.undoStepNumber();
    rig.clickAt(rig.number(), rig.number().getLocalBounds().toFloat().getCentre());
    rig.typeDigits("41");
    REQUIRE(rig.number().isBeingEdited());
    CHECK(rig.app.editor.song() == rig.song);
    rig.clickButton(cloneTitle);
    CHECK_FALSE(rig.number().isBeingEdited());
    CHECK(rig.workspace.isCloning());
    rig.checkThatItSays(41);
    rig.checkCanUse(false);

    rig.type(juce::KeyPress::escapeKey);
    CHECK_FALSE(rig.workspace.isHalfDone());
    rig.clickButton("Undo");
    CHECK(rig.app.editor.song() == rig.song);
    CHECK(rig.app.editor.undoStepNumber() == undoStep);
    rig.checkThatItSays(rig.usual);
}

TEST_CASE("a number that somebody is typing for Velocity is dropped when a screen reader presses Clone or Select")
{
    for (const auto& button : buttons) {
        CAPTURE(button.name);
        VelocityPage rig;
        rig.openNumberByScreenReader();
        rig.typeDigits("41");
        REQUIRE(rig.number().isBeingEdited());
        pressByScreenReader(rig, button.title);
        const Waiting waiting{rig};
        CHECK_FALSE(rig.number().isBeingEdited());
        rig.type(juce::KeyPress::returnKey);
        waiting.check();
        rig.type(juce::KeyPress::escapeKey);
        CHECK_FALSE(rig.workspace.isHalfDone());
        CHECK(rig.app.editor.song() == rig.song);
        rig.checkThatItSays(rig.usual);
    }
}

TEST_CASE("a second finger on Clone or Select stops a drag of Velocity, and the next drag is a step of its own")
{
    for (const auto& button : buttons) {
        CAPTURE(button.name);
        VelocityPage rig;
        rig.window.pressAt(rig.slider(), rig.placeOf(rig.usual), rig.time += 1000);
        rig.window.dragTo(rig.slider(), rig.placeOf(70), rig.time += 10);
        const Song dragged = rig.app.editor.song();
        REQUIRE(dragged != rig.song);
        rig.touchButton(button.title);
        const Waiting waiting{rig};
        rig.window.dragTo(rig.slider(), rig.placeOf(50), rig.time += 10);
        rig.window.releaseAt(rig.slider(), rig.placeOf(50), rig.time += 10);
        CHECK(rig.app.editor.song() == dragged);
        waiting.check();
        rig.type(juce::KeyPress::escapeKey);
        CHECK(rig.app.editor.song() == dragged);

        rig.window.pressAt(rig.slider(), rig.placeOf(40), rig.time += 1000);
        rig.window.releaseAt(rig.slider(), rig.placeOf(30), rig.time += 10);
        CHECK(rig.app.editor.song() != dragged);
        rig.workspace.undo();
        CHECK(rig.app.editor.song() == dragged);
        rig.workspace.undo();
        CHECK(rig.app.editor.song() == rig.song);
    }
}
