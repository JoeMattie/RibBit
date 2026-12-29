// The panel in which somebody makes a skin of their own.

#include "OwnSkinRig.h"
#include "options/SkinColourPicker.h"
#include "options/SkinNameEntry.h"
#include "shell/Drawer.h"
#include "shell/Picture.h"

using namespace iconsequence;
using test::OwnSkinRig;
using test::PageRig;
using test::skinCalled;

namespace {
bool shows(juce::Component& part, juce::Colour colour)
{
    const auto picture = part.createComponentSnapshot(part.getLocalBounds());
    for (int y = 0; y < picture.getHeight(); ++y)
        for (int x = 0; x < picture.getWidth(); ++x)
            if (picture.getPixelAt(x, y) == colour)
                return true;
    return false;
}
} // namespace

TEST_CASE("an own skin begins as a copy of the chosen one, and the app has every change at once and after a new start")
{
    OwnSkinRig rig;
    rig.makeOwnFrom("Candy");
    CHECK(rig.chosen() == look::OwnSkin{.name = "Candy 2", .madeFrom = "Candy"});
    CHECK(rig.shownName() == "Candy 2 (not saved)");
    CHECK(look::colour::panel == look::readyMadeSkin("Candy")->skin.panel);

    rig.click(rig.placeOf(rig.button("Panels")));
    const auto before = rig.page.createComponentSnapshot(rig.page.getLocalBounds());
    rig.slider("Brightness").setValue(80, juce::sendNotificationSync);
    rig.settle();
    const auto panels = *rig.chosen().panels;
    CHECK(panels.getBrightness() == doctest::Approx(0.8).epsilon(0.01));
    CHECK(look::colour::panel == panels);
    const auto after = rig.page.createComponentSnapshot(rig.page.getLocalBounds());
    CHECK(after.getPixelAt(970, 8) != before.getPixelAt(970, 8)); // Behind the buttons for patterns.

    look::changeSkin({});
    const AppModel restarted{std::make_unique<juce::PropertySet>(rig.app.settings)};
    restarted.useChosenSkin();
    CHECK(look::colour::panel == panels);
    CHECK_FALSE(rig.folders.skins.exists()); // Nobody has saved it.
}

TEST_CASE("the picker brings back the colour of the first skin, and Escape the one before the drag")
{
    OwnSkinRig rig;
    rig.makeOwnFrom("RibBit");
    rig.click(rig.placeOf(rig.button("Words")));
    CHECK_FALSE(rig.button("Reset to default").isEnabled());
    rig.click(rig.placeOf(rig.button("Randomize")));
    REQUIRE(rig.chosen().words);
    // It takes any colour, also a grey or one that already has the hue of the drag.
    for (const auto& [name, value] : {std::pair{"Hue", 100}, {"Saturation", 80}, {"Brightness", 80}})
        rig.slider(name).setValue(value, juce::sendNotificationSync);
    rig.settle();
    const auto picked = rig.chosen().words;

    rig.drag("Hue", 100, 300);
    CHECK(rig.chosen().words != picked);
    rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
    rig.release("Hue", 200);
    CHECK(rig.chosen().words == picked);
    REQUIRE(test::partOf<Drawer>(rig.page) != nullptr);

    rig.click(rig.placeOf(rig.button("Reset to default")));
    CHECK(rig.chosen() == look::OwnSkin{.name = "RibBit 2", .madeFrom = "RibBit"});
    CHECK(look::colour::text == look::Skin{}.text);
}

TEST_CASE("another automation page shows at once, also while the song plays, and Automation leaves it as it is")
{
    OwnSkinRig rig;
    rig.app.workspace.showSide(PatternSide::automation);
    rig.makeOwnFrom("RibBit");
    rig.app.workspace.togglePlay();
    REQUIRE(rig.app.workspace.isPlaying());
    auto& grid = *test::partOf<GridArea>(rig.page);
    auto& automation = PageRig::button(rig.skinPage(), "Automation");
    const auto before = look::Skin{};
    REQUIRE(shows(grid, before.backBright));

    rig.click(rig.placeOf(automation));
    rig.click(rig.placeOf(rig.button("Randomize")));
    REQUIRE(rig.chosen().automation);
    CHECK(look::colour::automation == *rig.chosen().automation);
    CHECK(shows(grid, before.backBright));
    rig.click(rig.placeOf(rig.button("Reset to default")));
    CHECK(look::colour::automation == before.automation);
    rig.click(rig.placeOf(automation)); // Closes the picker.

    rig.click(rig.placeOf(rig.button("Automation page")));
    CHECK_FALSE(rig.button("Reset to default").isEnabled());
    rig.click(rig.placeOf(rig.button("Randomize")));
    REQUIRE(rig.chosen().automationPage);
    CHECK(shows(grid, *rig.chosen().automationPage));
    rig.click(rig.placeOf(rig.button("Reset to default")));
    CHECK(rig.chosen() == look::OwnSkin{.name = "RibBit 2", .madeFrom = "RibBit"});
    CHECK(shows(grid, before.backBright));
    CHECK(rig.app.workspace.isPlaying());
}

TEST_CASE("one of the colours for automation goes along when somebody saves, renames and copies a skin")
{
    for (const auto& [button, value] : {std::pair{"Automation", &look::OwnSkin::automation},
                                        {"Automation page", &look::OwnSkin::automationPage}}) {
        CAPTURE(button);
        OwnSkinRig rig;
        rig.makeOwnFrom("Candy");
        rig.click(rig.placeOf(PageRig::button(rig.skinPage(), button)));
        rig.click(rig.placeOf(rig.button("Randomize")));
        const auto picked = rig.chosen().*value;
        REQUIRE(picked);
        rig.drag("Hue", 100, 300);
        rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
        rig.release("Hue", 200);
        CHECK(rig.chosen().*value == picked);
        rig.click(rig.placeOf(PageRig::button(rig.skinPage(), button))); // Closes the picker.

        auto expected = look::OwnSkin{.name = "Candy 2", .madeFrom = "Candy"};
        expected.*value = picked;
        rig.clickInTitle("Back to Candy");
        CHECK_FALSE(rig.chosen().*value);
        rig.clickInTitle("Take that back");
        CHECK(rig.chosen() == expected);

        rig.clickInTitle("Save");
        CHECK(rig.inFile("Candy 2") == expected);
        rig.clickInTitle("Rename");
        rig.type("Night");
        rig.type(juce::KeyPress{juce::KeyPress::returnKey});
        expected.name = "Night";
        CHECK(rig.inFile("Night") == expected);
        rig.goBack();
        rig.click(rig.placeOf(rig.card(OwnSkinRig::makeOwn)));
        expected.name = "Night 2";
        CHECK(rig.chosen() == expected);
    }
}

TEST_CASE("the button for the colour of automation has another name for a screen reader than the one beside the grid")
{
    OwnSkinRig rig;
    rig.makeOwnFrom("RibBit");
    auto& colour = PageRig::button(rig.skinPage(), "Automation");
    CHECK(colour.getTitle() == "Colour: Automation");
    CHECK(&test::find(rig.page, "Automation") != &colour);
}

TEST_CASE("the picker lies beside its button and inside the page, whichever colour it is for")
{
    OwnSkinRig rig;
    rig.makeOwnFrom("RibBit");
    for (const auto* name : {"Background", "Panels", "Buttons", "Words", "On and chosen", "Record, Clear", "Automation",
                             "Automation page"}) {
        CAPTURE(name);
        auto& field = PageRig::button(rig.skinPage(), name);
        rig.click(rig.placeOf(field));
        auto* picker = test::partOf<SkinColourPicker>(rig.page);
        REQUIRE(picker != nullptr);
        const auto place = rig.page.getLocalArea(picker, picker->getLocalBounds());
        CHECK_FALSE(place.intersects(rig.page.getLocalArea(&field, field.getLocalBounds())));
        CHECK(rig.page.getLocalBounds().contains(place));
        rig.click(rig.placeOf(field)); // Closes it.
        CHECK(test::partOf<SkinColourPicker>(rig.page) == nullptr);
    }
}

TEST_CASE("a drag on a bar moves the nearer end, a double click brings back the first skin, and Escape the last value")
{
    OwnSkinRig rig;
    rig.makeOwnFrom("Candy"); // Its hues go from 190 to 50.
    const auto noteBefore = look::noteFill(Pitch{Pitch::lowest});
    rig.drag("First hue", 200, 300);
    rig.release("First hue", 300);
    CHECK(rig.chosen().firstHue.value_or(0) == doctest::Approx(300).epsilon(0.02));
    CHECK_FALSE(rig.chosen().lastHue);
    CHECK(look::noteFill(Pitch{Pitch::lowest}) != noteBefore);
    rig.drag("First hue", 60, 100);
    rig.release("First hue", 100);
    CHECK(rig.chosen().lastHue.value_or(0) == doctest::Approx(100).epsilon(0.03));

    const auto before = rig.chosen();
    rig.drag("Last hue", 100, 20);
    CHECK(rig.chosen() != before);
    rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
    rig.release("Last hue", 0);
    CHECK(rig.chosen() == before);

    rig.clickTimes(2, rig.placeOf(rig.slider("First hue")));
    CHECK(look::skinToText(rig.chosen()) == look::skinToText({.name = "Candy 2", .madeFrom = "Candy"}));
    CHECK(look::noteFill(Pitch{Pitch::lowest}) == noteBefore);
}

TEST_CASE("while the mouse holds one end of a bar, a pen moves neither of them")
{
    constexpr auto pen = juce::MouseInputSource::InputSourceType::pen;
    OwnSkinRig rig;
    rig.makeOwnFrom("Candy"); // Its hues go from 190 to 50.
    auto& last = rig.slider("Last hue");
    rig.window.releaseAt(last, rig.placeOn(last, 60), rig.time += 20, pen); // JUCE drops the first event of a pen.
    rig.drag("First hue", 200, 300);
    const auto before = rig.chosen();
    for (int tap = 0; tap < 2; ++tap)
        rig.window.clickAt(last, rig.placeOn(last, 60), rig.time += 100, pen);
    rig.window.pressAt(last, rig.placeOn(last, 60), rig.time += 100, pen);
    rig.window.dragTo(last, rig.placeOn(last, 100), rig.time += 20, pen);
    rig.settle();
    CHECK(rig.chosen() == before);

    rig.release("First hue", 320);
    CHECK(rig.chosen().firstHue.value_or(0) == doctest::Approx(320).epsilon(0.02));
    CHECK_FALSE(rig.chosen().lastHue);
}

TEST_CASE("the ends of the brightness meet but never pass, and each can leave the other again")
{
    OwnSkinRig rig;
    rig.makeOwnFrom("RibBit"); // From 35 to 90.
    rig.drag("Brightness of the lowest notes", 40, 100);
    rig.release("Brightness of the lowest notes", 100);
    CHECK(rig.chosen().darkest == 90);
    CHECK(rig.slider("Brightness of the lowest notes").getValue() == 90);
    rig.drag("Brightness of the lowest notes", 80, 20);
    rig.release("Brightness of the lowest notes", 20);
    CHECK(rig.chosen().darkest.value_or(100) < 25);
    rig.slider("Brightness of the highest notes").setValue(0, juce::sendNotificationSync);
    CHECK(rig.chosen().brightest == rig.chosen().darkest);
}

TEST_CASE("each end can be moved with the keys")
{
    OwnSkinRig rig;
    rig.makeOwnFrom("RibBit");
    for (const auto& [name, value] : {std::pair{"Last hue", &look::OwnSkin::lastHue},
                                      {"Saturation of the notes", &look::OwnSkin::saturation},
                                      {"Strength of the instrument colours", &look::OwnSkin::strength}}) {
        CAPTURE(name);
        rig.slider(name).grabKeyboardFocus();
        const auto before = *(look::filledIn(rig.chosen()).*value);
        rig.type(juce::KeyPress{juce::KeyPress::leftKey});
        CHECK(rig.chosen().*value == before - 1);
    }
}

TEST_CASE("Save makes a file, and the next Save has to be pressed again before it replaces that")
{
    OwnSkinRig rig;
    rig.makeOwnFrom("Candy");
    rig.clickInTitle("Save");
    CHECK(rig.shownName() == "Candy 2");
    CHECK(rig.inFile("Candy 2") == rig.chosen());
    CHECK_FALSE(rig.inTitle("Save").isEnabled());

    const auto first = rig.chosen();
    rig.slider("Saturation of the notes").setValue(30, juce::sendNotificationSync);
    CHECK(rig.shownName() == "Candy 2 (changed)");
    rig.clickInTitle("Save");
    CHECK(rig.inFile("Candy 2") == first);
    CHECK(look::hasWarning(rig.inTitle("Really replace?")));
    rig.wait(5000); // Then the question goes by itself.
    CHECK(rig.inFile("Candy 2") == first);

    rig.clickTimes(2, rig.placeOf(rig.inTitle("Save"))); // A double click is no answer.
    CHECK(rig.inFile("Candy 2") == first);
    rig.slider("Saturation of the notes").setValue(40, juce::sendNotificationSync);
    rig.clickInTitle("Save"); // The question was about another state.
    CHECK(rig.inFile("Candy 2") == first);
    rig.wait(1500);
    rig.clickInTitle("Really replace?");
    CHECK(rig.inFile("Candy 2") == rig.chosen());
    CHECK(rig.chosen().saturation == 40);
    CHECK(rig.files() == juce::StringArray{"Candy 2.skin"});
}

TEST_CASE("the way back to the first skin takes everything back, and can be taken back itself")
{
    OwnSkinRig rig;
    rig.makeOwnFrom("Gunmetal");
    CHECK_FALSE(rig.inTitle("Back to Gunmetal").isEnabled());
    rig.slider("Saturation of the notes").setValue(90, juce::sendNotificationSync);
    rig.slider("Last hue").setValue(10, juce::sendNotificationSync);
    const auto changed = rig.chosen();
    rig.clickInTitle("Back to Gunmetal");
    CHECK(rig.chosen() == look::OwnSkin{.name = "Gunmetal 2", .madeFrom = "Gunmetal"});
    rig.clickInTitle("Take that back");
    CHECK(rig.chosen() == changed);
    CHECK(rig.inTitle("Back to Gunmetal").isEnabled());
}

TEST_CASE("the page leads back to the cards, and from there to the same skin again")
{
    OwnSkinRig rig;
    rig.makeOwnFrom("Lavender");
    rig.slider("Saturation of the notes").setValue(90, juce::sendNotificationSync);
    rig.goBack();
    CHECK(rig.panel() == "Settings");
    CHECK(rig.ownCards() == juce::StringArray{"Lavender 2"});
    CHECK(rig.card("Lavender 2").getToggleState());
    CHECK(rig.note() == "The changes in Lavender 2 are not saved as a file yet.");
    rig.click(rig.placeOf(rig.button("Change this skin...")));
    CHECK(rig.shownName() == "Lavender 2 (not saved)");
    CHECK(rig.slider("Saturation of the notes").getValue() == 90);
}

TEST_CASE("the notes on the page look as in the grid, with the chosen instrument when that shows in them")
{
    OwnSkinRig rig;
    const auto pageShows = [&](juce::Colour fill) { return shows(*rig.skinPage().getChildren().getLast(), fill); };
    const auto giveColour = [&](const OwnColour& colour) {
        REQUIRE(rig.app.editor.apply(setInstrumentColour(InstrumentNumber{1}, colour)).ok());
        rig.settle();
    };
    const auto mixedWith = [](juce::Colour colour) { return look::noteFill(Pitch{50}, colour); };
    const juce::Colour orange{255, 160, 0}, blue{0, 60, 255};
    auto song = makeNewSong();
    song.instruments.push_back(song.instruments.front());
    song.instruments.back().sound = Identity{};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    rig.makeOwnFrom("RibBit");
    giveColour({255, 160, 0});
    CHECK(pageShows(look::noteFill(Pitch{50})));

    rig.goBack();
    rig.click(rig.placeOf(rig.button("Instrument colour in the notes")));
    rig.click(rig.placeOf(rig.button("Change this skin...")));
    CHECK_FALSE(pageShows(look::noteFill(Pitch{50})));
    CHECK(pageShows(mixedWith(orange)));
    giveColour({0, 60, 255});
    CHECK(pageShows(mixedWith(blue)));
    rig.app.workspace.undo();
    rig.settle();
    CHECK(pageShows(mixedWith(orange)));
    rig.app.workspace.setInstrument(InstrumentNumber{2});
    rig.settle();
    CHECK(pageShows(mixedWith(look::instrumentColour(2))));
    CHECK_FALSE(pageShows(mixedWith(orange)));
}

TEST_CASE("nobody loses changes by choosing another skin")
{
    OwnSkinRig rig;
    rig.makeOwnFrom("Candy");
    rig.slider("Saturation of the notes").setValue(30, juce::sendNotificationSync);
    const auto changed = rig.chosen();
    rig.goBack();

    rig.click(rig.placeOf(rig.card("RibBit")));
    CHECK(rig.asked() == juce::String::fromUTF8("Save changes to “Candy 2”?"));
    rig.answer("Cancel");
    CHECK(rig.chosen() == changed);
    CHECK(rig.card("Candy 2").getToggleState());
    CHECK_FALSE(rig.card("RibBit").getToggleState());

    rig.wait(1500); // After an answer, the page takes no clicks for a moment.
    rig.click(rig.placeOf(rig.card("RibBit")));
    SUBCASE("Save")
    {
        rig.answer("Save");
        CHECK(rig.inFile("Candy 2") == changed);
        CHECK(rig.ownCards() == juce::StringArray{"Candy 2"});
    }
    SUBCASE("Don't save")
    {
        rig.answer("Don't save");
        CHECK(rig.ownCards().isEmpty());
        CHECK_FALSE(rig.folders.skins.exists());
    }
    CHECK(look::chosenSkin(rig.app.settings).name == "RibBit");
    CHECK(rig.card("RibBit").getToggleState());
    CHECK(look::colour::panel == look::Skin{}.panel);
}

TEST_CASE("Make your own... copies the changes of the skin before only when they are saved")
{
    OwnSkinRig rig;
    const auto changeAndMakeOwn = [&](const juce::String& question) {
        rig.slider("Saturation of the notes").setValue(30, juce::sendNotificationSync);
        rig.goBack();
        rig.card(OwnSkinRig::makeOwn).triggerClick();
        rig.settle();
        REQUIRE(rig.asked() == question);
    };
    SUBCASE("a skin without a file begins again")
    {
        rig.makeOwnFrom("Candy");
        changeAndMakeOwn(juce::String::fromUTF8("Save changes to “Candy 2”?"));
        SUBCASE("Don't save")
        {
            rig.answer("Don't save");
            CHECK(rig.chosen() == look::OwnSkin{.name = "Candy 2", .madeFrom = "Candy"});
            CHECK(rig.slider("Saturation of the notes").getValue() != 30);
            CHECK_FALSE(rig.folders.skins.exists());
        }
        SUBCASE("Save")
        {
            rig.answer("Save");
            CHECK(rig.chosen() == look::OwnSkin{.name = "Candy 3", .madeFrom = "Candy", .saturation = 30});
            CHECK(rig.files() == juce::StringArray{"Candy 2.skin"});
        }
    }
    SUBCASE("a skin with a file is copied as it is there")
    {
        rig.put("Night", skinCalled("Night"));
        rig.openSection();
        rig.card("Night").triggerClick();
        rig.settle();
        rig.click(rig.placeOf(rig.button("Change this skin...")));
        changeAndMakeOwn(juce::String::fromUTF8("Save changes to “Night”?"));
        rig.answer("Don't save");
        CHECK(rig.chosen() == skinCalled("Night 2"));
        CHECK(rig.inFile("Night") == skinCalled("Night"));
    }
}

TEST_CASE("a skin that nobody has changed goes without a question")
{
    OwnSkinRig rig;
    rig.put("Night", skinCalled("Night"));
    rig.makeOwnFrom("RibBit");
    rig.goBack();
    CHECK(rig.ownCards() == juce::StringArray{"Night", "RibBit 2"});
    rig.click(rig.placeOf(rig.card("Night")));
    CHECK(rig.asked().isEmpty());
    CHECK(rig.ownCards() == juce::StringArray{"Night"});

    rig.click(rig.placeOf(rig.card(OwnSkinRig::makeOwn))); // Now a copy of a file that is still there.
    CHECK(rig.chosen() == skinCalled("Night 2"));
    CHECK_FALSE(rig.app.ownSkins.wouldLose(rig.chosen()));
}

TEST_CASE("everything on the page is large enough to tap, and nothing lies over something else")
{
    OwnSkinRig rig;
    rig.makeOwnFrom("Daylight");
    const auto checkPartsOf = [](const juce::Component& parent) {
        std::vector<const juce::Component*> parts;
        for (const auto* part : parent.getChildren())
            if (part->isVisible())
                parts.push_back(part);
        for (const auto* part : parts) {
            CAPTURE(part->getTitle());
            CHECK(parent.getLocalBounds().contains(part->getBounds()));
            CHECK(std::min(part->getWidth(), part->getHeight()) >= look::size::touchTarget);
            for (const auto* other : parts)
                CHECK((other == part || !other->getBounds().intersects(part->getBounds())));
        }
    };
    for (const auto size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
        rig.page.setSize(size.x, size.y);
        checkPartsOf(rig.skinPage());
        checkPartsOf(rig.skinPage().titleRow());
    }
    rig.clickInTitle("Rename");
    checkPartsOf(rig.skinPage().titleRow());
    checkPartsOf(*test::partOf<SkinNameEntry>(rig.page));
}

TEST_CASE("Rename gives the skin and its file another name, but never that of another skin")
{
    OwnSkinRig rig;
    rig.put("Night", skinCalled("Night"));
    rig.makeOwnFrom("Candy");
    rig.clickInTitle("Save");
    rig.slider("Saturation of the notes").setValue(30, juce::sendNotificationSync);

    rig.clickInTitle("Rename");
    rig.type("Night"); // In place of the old name, which is selected.
    CHECK_FALSE(rig.inTitle("Rename").isEnabled());
    rig.type(juce::KeyPress{juce::KeyPress::returnKey});
    CHECK(rig.chosen().name == "Candy 2");
    rig.type("s");
    rig.type(juce::KeyPress{juce::KeyPress::returnKey});
    CHECK(rig.chosen().name == "Nights");
    CHECK(rig.chosen().saturation == 30);
    CHECK(rig.files() == juce::StringArray{"Night.skin", "Nights.skin"});
    CHECK_FALSE(rig.inFile("Nights").saturation); // That is not saved yet.
    CHECK(rig.shownName() == "Nights (changed)");

    rig.clickInTitle("Rename");
    rig.type("X");
    rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
    CHECK(rig.shownName() == "Nights (changed)");
    CHECK(rig.chosen().name == "Nights");
}

TEST_CASE("a skin without a file can have another name too")
{
    OwnSkinRig rig;
    rig.makeOwnFrom("Candy");
    rig.clickInTitle("Rename");
    rig.type("Night");
    rig.type(juce::KeyPress{juce::KeyPress::returnKey});
    CHECK(rig.shownName() == "Night (not saved)");
    CHECK_FALSE(rig.folders.skins.exists());
}

TEST_CASE("Delete asks first, and then the app has the skin from which that one was made")
{
    OwnSkinRig rig;
    rig.makeOwnFrom("Candy");
    rig.slider("Saturation of the notes").setValue(30, juce::sendNotificationSync);
    rig.clickInTitle("Save");
    rig.clickTimes(2, rig.placeOf(rig.inTitle("Delete"))); // A double click is no answer.
    CHECK(look::hasWarning(rig.inTitle("Really delete?")));
    CHECK(rig.file("Candy 2").exists());
    rig.wait(1500);
    rig.clickInTitle("Really delete?");
    CHECK_FALSE(rig.file("Candy 2").exists());
    CHECK(rig.panel() == "Settings");
    CHECK(rig.ownCards().isEmpty());
    CHECK(rig.card("Candy").getToggleState());
    CHECK(look::chosenSkin(rig.app.settings).name == "Candy");
}

TEST_CASE("a skin file that is dropped on the window goes into the folder, and the app gets its colours")
{
    OwnSkinRig rig;
    rig.put("Night", skinCalled("Night"));
    const auto outside = rig.disk.folder.getChildFile("From a friend.skin");
    rig.putOnDisk(outside, juce::String{skinToText(skinCalled("Night", juce::Colours::darkred))});
    REQUIRE(rig.page.isInterestedInFileDrag({outside.getFullPathName()}));
    const auto drop = [&](const juce::File& file) {
        rig.page.filesDropped({file.getFullPathName()}, 5, 5);
        rig.settle();
    };
    drop(outside);
    CHECK(rig.chosen() == skinCalled("Night 2", juce::Colours::darkred)); // One with this name is there already.
    CHECK(look::colour::panel == juce::Colours::darkred);
    CHECK(rig.file("Night 2").loadFileAsString() == outside.loadFileAsString());

    drop(rig.file("Night"));
    CHECK(rig.chosen() == skinCalled("Night"));
    drop(outside);
    CHECK(rig.chosen().name == "Night 2");
    CHECK(rig.files() == juce::StringArray{"Night 2.skin", "Night.skin"}); // No copy of a copy.

    rig.putOnDisk(outside, "GIF89a");
    drop(outside);
    CHECK(rig.asked() == juce::String::fromUTF8("“From a friend.skin” was not opened."));
    CHECK(rig.chosen().name == "Night 2");
    CHECK(rig.files().size() == 2);
}

TEST_CASE("a dropped skin asks about changes, and an open page goes on with the new one")
{
    OwnSkinRig rig;
    rig.makeOwnFrom("Candy");
    rig.slider("Saturation of the notes").setValue(30, juce::sendNotificationSync);
    const auto outside = rig.disk.folder.getChildFile("Night.skin");
    rig.putOnDisk(outside, juce::String{skinToText(skinCalled("Night"))});
    rig.page.filesDropped({outside.getFullPathName()}, 5, 5);
    rig.settle();
    CHECK(rig.asked() == juce::String::fromUTF8("Save changes to “Candy 2”?"));
    CHECK(rig.chosen().name == "Candy 2");
    rig.answer("Save");
    CHECK(rig.chosen() == skinCalled("Night"));
    CHECK(rig.shownName() == "Night");
    CHECK(rig.inFile("Candy 2").saturation == 30);
}

// ICONSEQUENCE_PICTURES=/tmp/pictures app_files_tests -tc="pictures of an own skin with orange automation*"
TEST_CASE("pictures of an own skin with orange automation notes on a blue page")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    const juce::ScopeGuard usualStyle{[] { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }};
    for (const juce::String madeFrom : {"RibBit", "Daylight"}) {
        OwnSkinRig rig;
        const auto save = [&](const juce::String& name) {
            rig.settle();
            for (const auto size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
                rig.page.setSize(size.x, size.y);
                const auto file = "orange-" + name + "-" + madeFrom + "-" + juce::String(size.x) + ".png";
                CHECK(savePicture(rig.page, juce::File{folder}.getChildFile(file)).wasOk());
            }
        };
        const juce::Colour orange{0xffff8c00}, lightPanels{0xfff1efe8}, onLightPanels{0xffe5d1eb};
        rig.put("Orange", {.name = "Orange",
                           .madeFrom = madeFrom,
                           .automation = orange,
                           .automationPage = juce::Colour{0xff1e3a8a}});
        rig.openSection();
        rig.card("Orange").triggerClick();
        rig.settle();
        rig.button("Change this skin...").onClick();
        save("own-page");
        auto& field = PageRig::button(rig.skinPage(), "Automation page");
        field.onClick();
        save("own-picker");
        field.onClick(); // Closes the picker.
        rig.button("Close").onClick();

        auto& workspace = rig.app.workspace;
        workspace.showSide(PatternSide::automation);
        const auto putNote = [&](SlotPosition place, double cutoff) {
            workspace.putAutomationNote(place);
            workspace.setArmed(true);
            workspace.moveControl(*ControlName::from("instrument.1.cutoff"), cutoff);
            workspace.moveControl(*ControlName::from("track.2.volume"), 30.0);
            workspace.setArmed(false);
        };
        putNote({3, 8}, 40.0);
        putNote({3, 20}, 80.0);
        workspace.setGlideAtCursor(true); // So there is a line from the first note to this one.
        workspace.tapSlot({3, 8});
        save("back");
        rig.button("Edit").onClick();
        save("edit");
        rig.button("Mixer").onClick();
        save("mixer");
        rig.button("Mixer").onClick();

        const std::vector<std::pair<juce::String, look::OwnSkin>> pages{
            {"back-black", {.madeFrom = madeFrom, .automation = orange, .automationPage = juce::Colours::black}},
            {"back-light", {.madeFrom = madeFrom, .automation = orange, .automationPage = juce::Colour{0xfff4f1ea}}},
            {"back-light-panels", {.madeFrom = madeFrom, .panels = lightPanels, .automation = orange}},
            {"back-light-panels-picked",
             {.madeFrom = madeFrom, .panels = lightPanels, .automation = orange, .automationPage = onLightPanels}}};
        for (const auto& [name, own] : pages) {
            look::changeSkin(skinOf(own), rig.window);
            save(name);
        }
    }
}
