#include "../HiddenWindow.h"
#include "KeyboardRig.h"

#include "controls/ShortMessage.h"
#include "core/edit/TrackLockCommands.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// The message in its place on the page, without the rest of the page.
struct MessageRig : Rig {
    MessageRig()
    {
        message.setBounds(layout::areaBounds().message.withZeroOrigin());
        message.setVisible(false); // As the page adds it.
    }

    void say(const juce::String& newText)
    {
        text = newText;
        app.workspace.say(text);
        REQUIRE(message.isVisible());
        REQUIRE(message.getDescription() == text);
    }

    juce::Image picture() { return message.createComponentSnapshot(message.getLocalBounds()); }

    // As it is painted. A text that is cut has dots in place of its last letters, so it looks the same with another one
    // at the end. A comma is as wide as a full stop.
    bool isWhole()
    {
        REQUIRE(text.endsWithChar('.'));
        const auto whole = text;
        const auto before = picture();
        say(whole.dropLastCharacters(1) + ",");
        const auto other = picture();
        say(whole);
        return !isSame(before, other, before.getBounds().toFloat());
    }

    // The rows of the picture that have something of the words in them.
    juce::Range<int> rowsWithWords()
    {
        const auto image = picture();
        const auto inside = image.getBounds().reduced(4); // Without the frame.
        juce::Range<int> rows;
        for (int y = inside.getY(); y < inside.getBottom(); ++y)
            for (int x = inside.getX(); x < inside.getRight(); ++x)
                if (image.getPixelAt(x, y) != look::colour::panel) {
                    const juce::Range row{y, y + 1};
                    rows = rows.isEmpty() ? row : rows.getUnionWith(row);
                }
        return rows;
    }

    ShortMessage message{app.workspace};
    juce::String text;
};

const juce::String longName = // 100 letters, the most that a song can have.
    "NIGHT TRAIN TO THE CITY BY THE SEA IN EARLY DECEMBER RAIN, THE LONG VERSION FOR THE BAND, TAKE THREE";
const juce::String longWord = // The same, but no line can end in it.
    "Night_train_to_the_city_by_the_sea_in_early_December_rain,_the_long_version_for_the_band,_take_three";
const juce::String longText =
    "This sound was made with a newer version. Some of it will be missing, or it will sound different.";
const juce::String notInFolder =
    "Saved Pond at midnight (new version 2).rib, but not in the Songs folder beside the app. It is in ";
} // namespace

TEST_CASE("a message is whole, also with the longest name of a song and with the path to a folder")
{
    REQUIRE(longName.length() == 100);
    REQUIRE(longWord.length() == 100);
    MessageRig rig;
    for (const juce::String& text :
         {juce::String{"Saved Night bus.rib."}, juce::String{"Choose a sound first."}, longText,
          notInFolder + "C:\\Users\\Someone\\Documents\\Music\\Projects 2026\\Album\\Songs."}) {
        CAPTURE(text);
        rig.say(text);
        CHECK(rig.isWhole());
    }
    for (const auto& name : {longName, longWord})
        for (int length = 1; length <= name.length(); ++length) {
            rig.say("Saved " + name.substring(0, length) + ".rib.");
            CAPTURE(rig.text);
            CHECK(rig.isWhole());
        }
}

TEST_CASE("a message has large letters while it is short, and stays inside its frame when it is long")
{
    MessageRig rig;
    rig.say("Saved Night bus.rib.");
    const auto oneLine = rig.rowsWithWords();
    CHECK(oneLine.getLength() >= 11); // As high as a capital letter of the text in the windows.
    CHECK(oneLine.getLength() <= 18);
    CHECK(std::abs(oneLine.getStart() + oneLine.getEnd() - rig.message.getHeight()) <= 6); // In the middle.

    for (const auto& text : {longText, "Saved " + longName + ".rib.", "Saved " + longWord + ".rib."}) {
        CAPTURE(text);
        rig.say(text);
        const auto rows = rig.rowsWithWords();
        CHECK(rows.getLength() > 2 * oneLine.getLength());
        CHECK(rows.getStart() > 4);
        CHECK(rows.getEnd() < rig.message.getHeight() - 4);
    }
}

TEST_CASE("a path that is too long for the message begins as it should and ends in dots")
{
    MessageRig rig;
    // Far too long, because the letters are narrower on some computers.
    const auto path = juce::String::repeatedString("/One folder in another one", 40);
    rig.say(notInFolder + path + ".");
    CHECK_FALSE(rig.isWhole());
    const auto picture = rig.picture();
    rig.say(notInFolder.replace("Pond", "Lake") + path + ".");
    CHECK_FALSE(isSame(picture, rig.picture(), picture.getBounds().toFloat()));
}

TEST_CASE("a message goes after five seconds, a long one after more, and any one at a press")
{
    MessageRig rig;
    rig.say("Saved Night bus.rib.");
    constexpr int room = 1000; // On a busy computer, some real time goes by as well.
    letTimeGoBy(5000 - room);
    CHECK(rig.message.isVisible());
    letTimeGoBy(2 * room);
    CHECK_FALSE(rig.message.isVisible());

    rig.say(longText);
    letTimeGoBy(80 * longText.length() - room);
    CHECK(rig.message.isVisible());
    letTimeGoBy(2 * room);
    CHECK_FALSE(rig.message.isVisible());

    rig.say(longText);
    HiddenWindow window{rig.message};
    window.press(rig.message, 1000);
    CHECK_FALSE(rig.message.isVisible());
}

TEST_CASE("the message to choose a sound goes as soon as the next key has one")
{
    MessageRig rig;
    auto& workspace = rig.app.workspace;
    const InstrumentNumber empty{static_cast<int>(rig.app.editor.song().instruments.size()) + 1};
    workspace.setInstrument(empty);
    workspace.pressKey(Pitch{60});
    REQUIRE(rig.message.isVisible());
    REQUIRE(rig.message.getDescription() == "Choose a sound first.");
    REQUIRE(workspace.change(setTempo(Tempo{133})));
    CHECK(rig.message.isVisible());
    SUBCASE("a sound for this instrument")
    {
        REQUIRE(workspace.change(addInstrument({.name = "Second"})));
        CHECK_FALSE(rig.message.isVisible());
    }
    SUBCASE("another instrument")
    {
        workspace.setInstrument(InstrumentNumber{1});
        CHECK_FALSE(rig.message.isVisible());
    }
    SUBCASE("another instrument that has none either, and then a sound for it")
    {
        workspace.setInstrument(InstrumentNumber{empty.value() + 1});
        CHECK(rig.message.isVisible());
        REQUIRE(workspace.change(addInstrument({.name = "Second"})));
        CHECK(rig.message.isVisible());
        REQUIRE(workspace.change(addInstrument({.name = "Third"})));
        CHECK_FALSE(rig.message.isVisible());
    }
    SUBCASE("a song that is opened, because its first instrument has one")
    {
        REQUIRE(workspace.openSong(songWithFourPatterns()).ok());
        REQUIRE(workspace.instrument() == InstrumentNumber{1});
        CHECK_FALSE(rig.message.isVisible());
    }
    SUBCASE("the other one of two songs, and then this one again")
    {
        SongAside other;
        workspace.swapSong(other);
        CHECK_FALSE(rig.message.isVisible());
        workspace.swapSong(other);
        CHECK_FALSE(rig.message.isVisible());
    }
    SUBCASE("Track Lock, with which the track of the cursor chooses the instrument")
    {
        workspace.setInstrument(InstrumentNumber{trackCount + 1});
        REQUIRE(rig.message.isVisible());
        REQUIRE(workspace.change(switchTrackLockOn(makeNewSong().instruments.front())));
        REQUIRE(workspace.instrument() == InstrumentNumber{1});
        CHECK_FALSE(rig.message.isVisible());
    }
}
