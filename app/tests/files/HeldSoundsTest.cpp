#include "QuickPage.h"
#include "files/Paths.h"
#include "keyboard/ComputerKeyboard.h"
#include "keyboard/KeyRange.h"
#include "keyboard/Piano.h"

using namespace iconsequence;
using test::DeskRig;

namespace {
constexpr float silent = 0.0001f;

// Something sounds while the song is stopped, and nothing is written.
struct Sounding : DeskRig {
    Sounding()
    {
        REQUIRE(app.workspace.openSong(makeNewSong()).ok());
        addSong("Tram");
        saveOpenSongAs("Bus");
        app.workspace.setWriting(false);
        hear(0.01);
    }

    void pressKey(int pitch)
    {
        press = app.workspace.pressKey(Pitch{pitch});
        REQUIRE(hear(0.5) > silent);
        REQUIRE_FALSE(desk.hasUnsavedChanges());
    }

    // Whether anything sounds once everything that was let go has faded.
    bool soundsOn()
    {
        hear(3);
        return hear(0.5) > silent;
    }

    Press press = Press::none;
};
} // namespace

TEST_CASE("nothing that is held sounds on into another song")
{
    Sounding rig;
    auto& workspace = rig.app.workspace;
    SUBCASE("a piano key")
    {
        rig.pressKey(60);
    }
    SUBCASE("two keys, on two tracks")
    {
        rig.pressKey(60);
        workspace.select(SlotRect::single({1, 0}));
        rig.pressKey(64);
    }
    SUBCASE("a sound that is tried out")
    {
        rig.press = workspace.pressNote(workspace.nextNote(Pitch{60}));
    }
    REQUIRE(rig.soundsOn());
    rig.desk.open(rig.song("Tram"));
    rig.settle();
    REQUIRE(rig.app.editor.song().name == "Tram");
    CHECK_FALSE(rig.soundsOn());

    // The finger is still down. When it comes up, that ends nothing in the new song.
    const auto next = workspace.pressKey(Pitch{67});
    workspace.letGo(rig.press);
    CHECK(rig.soundsOn());
    workspace.letGo(next);
    CHECK_FALSE(rig.soundsOn());
}

TEST_CASE("a song that could not be opened ends nothing that is held")
{
    Sounding rig;
    rig.pressKey(60);
    SUBCASE("the file is not there")
    {
        rig.desk.open(rig.song("Not there"));
    }
    SUBCASE("the song has a fault")
    {
        auto broken = test::songCalled("Broken");
        broken.order.clear();
        rig.keeper->files.insert_or_assign(pathTo(rig.song("Broken")), ReadSong{broken, {}, {}});
        rig.desk.open(rig.song("Broken"));
    }
    rig.settle();
    CHECK(rig.asked().contains("was not opened"));
    CHECK(rig.soundsOn());
}

TEST_CASE("the Song window that opens while keys are held leaves no note behind")
{
    test::QuickPage rig;
    REQUIRE(rig.app.workspace.openSong(makeNewSong()).ok());
    rig.app.toggles.setComputerKeysPlayNotes(true);
    rig.app.workspace.setWriting(false);
    const auto isHeard = [&rig] {
        rig.hear(3);
        return rig.hear(0.5) > silent;
    };
    auto& keys = *test::partOf<Piano>(rig.page);
    const juce::Point<int> lowOnKey{0, keys.getHeight() / 2 - 5};
    rig.window.press(keys, rig.time += 5000, lowOnKey);
    const auto letters = computerKeysLikeAPiano(Pitch{48}, [](char place) { return systemLetterAt(place); });
    rig.window.getPeer()->handleKeyPress(juce::KeyPress{letters.front().keyCode});
    REQUIRE(isHeard());

    rig.button("Song").onClick();
    rig.settle();
    REQUIRE(test::partOf<SongWindow>(rig.page) != nullptr);
    const auto view = test::partOf<KeyRange>(rig.page)->getDescription();
    rig.window.getPeer()->handleKeyPress(juce::KeyPress{letters.back().keyCode}); // An octave higher.
    CHECK(test::partOf<KeyRange>(rig.page)->getDescription() == view);
    rig.window.release(keys, rig.time += 1000, lowOnKey);
    CHECK(isHeard()); // The letter.
    rig.window.getPeer()->handleKeyUpOrDown(false);
    CHECK_FALSE(isHeard());
}

TEST_CASE("right after the start, a key that the mouse or a finger holds ends when another window comes in front")
{
    using Source = juce::MouseInputSource::InputSourceType;
    std::vector<Source> sources{Source::mouse};
#if !JUCE_MAC
    sources.push_back(Source::touch); // A Mac has no touch mouse source.
#endif
    for (const auto source : sources) {
        CAPTURE(source);
        test::QuickPage rig;
        REQUIRE(rig.app.workspace.openSong(makeNewSong()).ok());
        rig.app.workspace.setWriting(false);
        const auto isHeard = [&rig] {
            rig.hear(3);
            return rig.hear(0.5) > silent;
        };
        juce::Component::unfocusAllComponents();
        rig.window.getPeer()->handleFocusGain(); // As the system says when the window appears.
        auto& keys = *test::partOf<Piano>(rig.page);
        const juce::Point<int> lowOnKey{0, keys.getHeight() / 2 - 5};
        rig.window.press(keys, rig.time += 5000, lowOnKey, source);
        rig.settle();
        CHECK(rig.window.hasKeyboardFocus(false)); // No part of the page has it.
        REQUIRE(isHeard());

        rig.window.loseFocus();
        rig.settle();
        CHECK_FALSE(isHeard());
        rig.window.release(keys, rig.time += 1000, lowOnKey, source);
    }
}
