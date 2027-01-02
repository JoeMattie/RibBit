// The buttons X and Y on the whole page. Clicks and keys go the whole way through JUCE.

#include "../Contrast.h"
#include "../OtherSkin.h"
#include "PageWithButtons.h"
#include "controls/ControlsArea.h"
#include "controls/TypedNumber.h"
#include "files/FilesArea.h"
#include "keyboard/ComputerKeys.h"
#include "look/Skins.h"
#include "mixer/VolumeSlider.h"

#include <array>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr auto a = WhichSong::a, b = WhichSong::b;

juce::KeyPress switchKey(int modifiers = 0)
{
    const auto code = keyAtPlace('\\', [](char place) { return systemLetterAt(place); }).keyCode;
    return {code, modifiers, static_cast<juce::juce_wchar>(systemLetterAt('\\'))};
}

struct SwitchPage : PageWithButtons {
    // Whether the key has gone to the other song and back.
    bool canSwitch()
    {
        REQUIRE(desk.songInView() == a);
        type(switchKey());
        const auto isThere = desk.songInView() == b;
        if (isThere)
            type(switchKey());
        CHECK(desk.songInView() == a);
        return isThere;
    }
    bool doesNothing()
    {
        const auto before = desk.songInView();
        type(switchKey());
        return desk.songInView() == before;
    }
    void clickText(const juce::String& text)
    {
        for (auto* button : all<juce::Button>())
            if (button->getButtonText() == text)
                return clickAt(*button, button->getLocalBounds().toFloat().getCentre());
        FAIL("No button says ", text);
    }

    SongDesk& desk = model.songDesk();
    FilesArea& files = *all<FilesArea>().front();
};

// The buttons without a page and without songs.
struct ButtonsAlone {
    explicit ButtonsAlone(char32_t sign = U'\\') : buttons([sign](char place) { return place == '\\' ? sign : U'\0'; })
    {
        buttons.setVisible(true);
        buttons.setSize(62, 26);
        buttons.onSwitch = [this](WhichSong song) { asked.push_back(song); };
    }

    SongSwitch buttons;
    std::vector<WhichSong> asked;
};

} // namespace

TEST_CASE("a click on X or Y shows that song, and the one in view is lit")
{
    SwitchPage rig;
    auto& buttonA = find(rig.page, "Song X");
    auto& buttonB = find(rig.page, "Song Y");
    CHECK(buttonA.getToggleState());
    CHECK_FALSE(buttonB.getToggleState());

    rig.clickButton("Song Y");
    CHECK(rig.desk.songInView() == b);
    CHECK(buttonB.getToggleState());
    CHECK_FALSE(buttonA.getToggleState());
    CHECK(rig.app.editor.song() != rig.song);
    rig.clickButton("Song X");
    CHECK(rig.desk.songInView() == a);
    CHECK(rig.app.editor.song() == rig.song);
}

TEST_CASE("a click on X or Y leaves the Song window, the Edit panel and the Mixer open")
{
    SwitchPage rig;
    juce::Component::SafePointer<LargePanel> editor;
    for (const char* text : {"Edit", "Mixer", "Song"}) {
        CAPTURE(juce::String{text});
        rig.clickText(text);
        const auto opened = rig.all<LargePanel>();
        if (juce::String{text} == "Mixer") {
            REQUIRE(opened.size() == 2);
            CHECK(std::ranges::find(opened, editor.getComponent()) != opened.end());
            CHECK(std::ranges::count_if(opened, &LargePanel::showsBoard) == 1);
        } else {
            REQUIRE(opened.size() == 1);
            if (juce::String{text} == "Edit")
                editor = opened.front();
            else
                CHECK(editor == nullptr);
        }
        for (const auto& [letter, song] : {std::pair{"Song Y", b}, {"Song X", a}}) {
            rig.clickButton(letter);
            CHECK(rig.desk.songInView() == song);
            CHECK(rig.all<LargePanel>() == opened);
        }
    }
}

TEST_CASE("a finger on Y ends what the mouse still holds in X")
{
    SwitchPage rig;
    rig.clickButton("Tempo");
    auto& faster = find(rig.page, "Tempo up");
    const auto middle = faster.getLocalBounds().toFloat().getCentre();
    rig.window.pressAt(faster, middle, rig.time += 1000);
    deliverMessages();
    const Song left = rig.app.editor.song();
    rig.touchButton("Song Y");
    REQUIRE(rig.desk.songInView() == b);
    const Song untouched = rig.app.editor.song();
    rig.window.releaseAt(faster, middle, rig.time += 1000);
    deliverMessages();
    CHECK(rig.app.editor.song() == untouched);
    rig.clickButton("Song X");
    CHECK(rig.app.editor.song() == left);
}

TEST_CASE("the signs have words too, and each button says what it does")
{
    ButtonsAlone alone;
    auto& buttons = alone.buttons;
    const juce::String triangle = "\nThe triangle means that you hear this song.";
    const juce::String dot = "\nThe dot means that there are changes to save.";
    CHECK(find(buttons, "Song X").getTooltip() == "This is song X");
    CHECK(find(buttons, "Song Y").getTooltip() == "Shows song Y (\\)");

    buttons.show({.inView = b, .playing = a, .isAUnsaved = true});
    CHECK(find(buttons, "Song X, playing, not saved").getTooltip() == "Shows song X (\\)" + triangle + dot);
    CHECK(find(buttons, "Song Y").getTooltip() == "This is song Y");
    buttons.show({.inView = b, .playing = b, .isBUnsaved = true});
    CHECK(find(buttons, "Song X").getTooltip() == "Shows song X (\\)");
    CHECK(find(buttons, "Song Y, playing, not saved").getTooltip() == "This is song Y" + triangle + dot);
}

TEST_CASE("in every skin, the triangle and the dot can be seen on both buttons, and neither covers the other")
{
    for (const auto& skin : look::readyMadeSkins()) {
        CAPTURE(skin.name);
        const SkinForATest chosen{skin.skin};
        look::AppLookAndFeel look;
        ButtonsAlone alone;
        auto& buttons = alone.buttons;
        buttons.setLookAndFeel(&look);
        const auto drawn = [&buttons](const SongSwitch::Songs& songs) {
            buttons.show(songs);
            constexpr float enlarged = 4; // So that a small sign fills whole pixels.
            return buttons.createComponentSnapshot(buttons.getLocalBounds(), true, enlarged);
        };
        for (const auto inView : {a, b})
            for (const auto song : {a, b}) {
                CAPTURE((inView == a));
                CAPTURE((song == a));
                const auto plain = drawn({.inView = inView});
                const auto playing = drawn({.inView = inView, .playing = song});
                const auto unsaved =
                    drawn({.inView = inView, .isAUnsaved = song == a, .isBUnsaved = song == b});
                double triangle = 0, dot = 0;
                int both = 0;
                for (int y = 0; y < plain.getHeight(); ++y)
                    for (int x = 0; x < plain.getWidth(); ++x) {
                        const auto before = plain.getPixelAt(x, y);
                        const auto withTriangle = playing.getPixelAt(x, y), withDot = unsaved.getPixelAt(x, y);
                        triangle = std::max(triangle, contrast(withTriangle, before));
                        dot = std::max(dot, contrast(withDot, before));
                        both += withTriangle != before && withDot != before ? 1 : 0;
                    }
                CHECK(triangle >= 3);
                CHECK(dot >= 3);
                CHECK(both == 0);
            }
        buttons.setLookAndFeel(nullptr);
    }
}

TEST_CASE("Song, Options, X and Y stand beside each other, and their words have room")
{
    SwitchPage rig;
    const auto withText = [&rig](const juce::String& text) {
        const auto buttons = rig.all<juce::Button>();
        const auto found = std::ranges::find(buttons, text, &juce::Button::getButtonText);
        REQUIRE(found != buttons.end());
        return *found;
    };
    const std::array row{withText("Song"), withText("Options"), &find(rig.page, "Song X"), &find(rig.page, "Song Y")};
    auto right = 0;
    for (const auto* button : row) {
        CAPTURE(button->getButtonText());
        const auto place = rig.files.getLocalArea(button, button->getLocalBounds());
        CHECK(rig.files.getLocalBounds().contains(place));
        CHECK(place.getX() >= right);
        CHECK(place.getHeight() == row.front()->getHeight());
        CHECK(place.getY() == rig.files.getLocalArea(row.front(), row.front()->getLocalBounds()).getY());
        constexpr int besideWords = 6;
        const auto width = juce::GlyphArrangement::getStringWidthInt(look::font::body(), button->getButtonText());
        CHECK(place.getWidth() >= width + 2 * besideWords);
        right = place.getRight();
    }
}

TEST_CASE("the key beside ] goes to the other song, whatever is open beside the buttons")
{
    SwitchPage rig;
    CHECK(rig.canSwitch());
    for (const char* text : {"Edit", "Mixer", "Song"}) {
        CAPTURE(juce::String{text});
        rig.clickText(text);
        REQUIRE(rig.isPanelOpen());
        CHECK(rig.canSwitch());
    }
    rig.type(juce::KeyPress::escapeKey);
    REQUIRE_FALSE(rig.isPanelOpen());
    rig.app.toggles.setComputerKeysPlayNotes(true);
    CHECK(rig.canSwitch());
    CHECK(rig.app.editor.song() == rig.song);
}

TEST_CASE("the key does nothing while the buttons cannot be pressed")
{
    SwitchPage rig;
    SUBCASE("a question is open")
    {
        rig.desk.ask(questions::saveChanges("Bus"), {});
        deliverMessages();
        REQUIRE(rig.desk.question() != nullptr);
        CHECK_FALSE(find(rig.page, "Song Y").isEnabled());
        CHECK(rig.doesNothing());
        rig.desk.answer(0, rig.desk.questionNumber());
        deliverMessages();
    }
    SUBCASE("Options is open")
    {
        rig.clickText("Options");
        CHECK(rig.doesNothing());
        rig.type(juce::KeyPress::escapeKey);
    }
    CHECK(find(rig.page, "Song Y").isEnabled());
    CHECK(rig.canSwitch());
}

TEST_CASE("the key does nothing while the buttons are grey")
{
    ButtonsAlone alone;
    alone.buttons.show({.canChange = false});
    CHECK_FALSE(find(alone.buttons, "Song Y").isEnabled());
    CHECK(alone.buttons.press(juce::KeyPress{'\\'})); // Or a Mac would beep.
    CHECK(alone.asked.empty());
    alone.buttons.show({});
    CHECK(alone.buttons.press(juce::KeyPress{'\\'}));
    CHECK(alone.asked == std::vector{b});
}

TEST_CASE("the key does nothing with Shift, Ctrl, Alt or Cmd")
{
    SwitchPage rig;
    using Keys = juce::ModifierKeys;
    for (const int modifier : {Keys::shiftModifier, Keys::ctrlModifier, Keys::altModifier, Keys::commandModifier}) {
        CAPTURE(modifier);
        rig.type(switchKey(modifier));
        CHECK(rig.desk.songInView() == a);
    }
}

TEST_CASE("a key that is held goes to the other song once")
{
    SwitchPage rig;
    for (int time = 0; time < 4; ++time) // An even number, or a switch at each of them would end there too.
        rig.window.getPeer()->handleKeyPress(switchKey());
    CHECK(rig.desk.songInView() == b);
    rig.window.getPeer()->handleKeyUpOrDown(false);
    rig.type(switchKey());
    CHECK(rig.desk.songInView() == a);
}

TEST_CASE("while somebody types, the key belongs to the text or the number")
{
    SwitchPage rig;
    SUBCASE("a text")
    {
        rig.clickText("Song");
        auto& author = find<juce::TextEditor>(rig.page, "Author");
        author.grabKeyboardFocus();
        CHECK(rig.doesNothing());
        CHECK(author.getText() == juce::String::charToString(switchKey().getTextCharacter()));
    }
    SUBCASE("an accent that waits for its letter, which the text leaves to others")
    {
        rig.clickText("Song");
        find<juce::TextEditor>(rig.page, "Author").grabKeyboardFocus();
        const auto before = rig.desk.songInView();
        rig.type(juce::KeyPress{switchKey().getKeyCode()});
        CHECK(rig.desk.songInView() == before);
    }
    SUBCASE("a title, which cannot have every sign")
    {
        rig.clickText("Song");
        find<juce::TextEditor>(rig.page, "Title").grabKeyboardFocus();
        CHECK(rig.doesNothing());
    }
    SUBCASE("a number")
    {
        rig.clickButton("Tempo");
        auto& number = find<TypedNumber>(rig.page, "Tempo number");
        rig.clickAt(number, number.getLocalBounds().toFloat().getCentre());
        REQUIRE(number.isBeingEdited());
        CHECK(rig.doesNothing());
    }
}

TEST_CASE("during a drag the key does nothing, and after it, it counts again")
{
    SwitchPage rig;
    SUBCASE("a note")
    {
        rig.pressSlot(PageWithButtons::start);
        rig.window.dragTo(rig.grid, rig.centreOf({6, 12}), rig.time += 1000);
        deliverMessages();
        CHECK(rig.doesNothing());
        rig.releaseSlot({6, 12});
    }
    SUBCASE("a slider")
    {
        auto& slider = find<mixer::VolumeSlider>(rig.page, "Playback Volume");
        const auto middle = slider.getLocalBounds().toFloat().getCentre();
        rig.window.pressAt(slider, middle, rig.time += 1000);
        rig.window.dragTo(slider, middle.translated(20, 0), rig.time += 50);
        deliverMessages();
        CHECK(rig.doesNothing());
        rig.window.releaseAt(slider, middle.translated(20, 0), rig.time += 50);
        deliverMessages();
    }
    CHECK(rig.canSwitch());
}

TEST_CASE("on every keyboard the key beside ] counts, with the sign that it has there")
{
    for (const char32_t sign : {U'\\', U'#', U'*'}) { // US, German and French.
        CAPTURE(static_cast<int>(sign));
        ButtonsAlone alone{sign};
        CHECK(alone.buttons.press(juce::KeyPress{static_cast<int>(sign)}));
        CHECK(alone.asked == std::vector{b});
        CHECK(alone.buttons.press(juce::KeyPress{'\\'}) == (sign == U'\\'));
        const auto shownOn = [&alone](const char* title) {
            return dynamic_cast<HasKey&>(find(alone.buttons, title)).keyNow();
        };
        const auto text = juce::String::charToString(static_cast<juce::juce_wchar>(sign));
        CHECK(shownOn("Song X").isEmpty());
        CHECK(shownOn("Song Y") == text);
        alone.buttons.show({.inView = b});
        CHECK(shownOn("Song X") == text);
        CHECK(shownOn("Song Y").isEmpty());
    }
}
