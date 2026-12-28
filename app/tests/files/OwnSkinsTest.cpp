// The skins that somebody has made, as files in the folder Skins and as cards in the settings.

#include "OwnSkinRig.h"

using namespace iconsequence;
using test::OwnSkinRig;
using test::skinCalled;

TEST_CASE("a skin file in the folder is a card, and a click on it gives the app its colours, also after the next start")
{
    OwnSkinRig rig;
    rig.put("Night", skinCalled("Night"));
    rig.put("Tram", skinCalled("Tram", juce::Colours::darkred));
    rig.openSection();
    CHECK(rig.ownCards() == juce::StringArray{"Night", "Tram"});

    rig.click(rig.placeOf(rig.card("Tram")));
    CHECK(look::colour::panel == juce::Colours::darkred);
    CHECK(rig.card("Tram").getToggleState());
    CHECK_FALSE(rig.card("RibBit").getToggleState());

    look::changeSkin({});
    const auto again = rig.file("Tram"), away = rig.disk.folder.getChildFile("away");
    REQUIRE(again.moveFileTo(away)); // The app begins with it before it has read a file, and also without that.
    const AppModel restarted{std::make_unique<juce::PropertySet>(rig.app.settings)};
    restarted.useChosenSkin();
    CHECK(look::colour::panel == juce::Colours::darkred);

    rig.click(rig.placeOf(rig.card("RibBit")));
    CHECK(look::colour::panel == look::Skin{}.panel);
    CHECK_FALSE(rig.card("Tram").getToggleState());
}

TEST_CASE("without own skins, nobody finds a new folder")
{
    OwnSkinRig rig;
    rig.openSection();
    CHECK(rig.ownCards().isEmpty());
    CHECK_FALSE(rig.folders.skins.exists());
    CHECK(rig.note().startsWith("Pictures of songs"));
}

TEST_CASE("a file that cannot be opened is named with the reason, stays as it is, and the others are there")
{
    OwnSkinRig rig;
    const auto text = juce::String{skinToText(skinCalled("Night"))};
    rig.put("Tram", skinCalled("Tram"));
    test::DeskRig::putOnDisk(rig.file("Night"), text.substring(0, text.length() / 2));
    const auto half = rig.textOf("Night");
    rig.openSection();
    CHECK(rig.ownCards() == juce::StringArray{"Tram"});
    CHECK(rig.note() == "Night.skin was not opened. This skin file is damaged and cannot be opened.");
    test::DeskRig::putOnDisk(rig.file("Zebra"), "GIF89a");
    rig.button("Sound").onClick();
    rig.button("Skins").onClick();
    rig.settle();
    CHECK(rig.note() == "2 files in the folder Skins were not opened.");
    CHECK(rig.textOf("Night") == half);
}

TEST_CASE("two skins with one name are both there, and none takes the name of a skin of the app")
{
    OwnSkinRig rig;
    rig.put("a", skinCalled("Night"));
    rig.put("b", skinCalled("night", juce::Colours::darkred));
    rig.put("c", skinCalled("Candy"));
    rig.openSection();
    CHECK(rig.ownCards() == juce::StringArray{"Night", "night 2", "Candy 2"});
    rig.card("night 2").triggerClick();
    rig.settle();
    CHECK(look::colour::panel == juce::Colours::darkred);
    CHECK(look::chosenSkin(rig.app.settings).name == "night 2");
}

TEST_CASE("with more skins than fit, the row scrolls to the chosen one, to the focus and with the wheel")
{
    OwnSkinRig rig;
    for (int number = 10; number < 22; ++number)
        rig.put("Skin " + juce::String{number}, skinCalled("Skin " + juce::String{number}));
    rig.openSection();
    CHECK(rig.ownCards().size() == 12);
    CHECK(rig.isInView("RibBit"));
    CHECK_FALSE(rig.isInView("Skin 21"));

    rig.card("Skin 21").grabKeyboardFocus();
    CHECK(rig.isInView("Skin 21"));
    CHECK_FALSE(rig.isInView("RibBit"));
    rig.type(juce::KeyPress{juce::KeyPress::returnKey});
    CHECK(look::chosenSkin(rig.app.settings).name == "Skin 21");

    rig.button("Sound").onClick();
    rig.button("Skins").onClick();
    rig.settle();
    CHECK(rig.isInView("Skin 21"));
    rig.card("RibBit").grabKeyboardFocus();
    CHECK(rig.isInView("RibBit"));
}

TEST_CASE("the section shows the skin of the app also when its file has gone")
{
    OwnSkinRig rig;
    rig.put("Night", skinCalled("Night"));
    rig.openSection();
    rig.card("Night").triggerClick();
    rig.settle();
    REQUIRE(rig.file("Night").deleteFile());
    rig.button("Sound").onClick();
    rig.button("Skins").onClick();
    rig.settle();
    CHECK(rig.ownCards() == juce::StringArray{"Night"});
    CHECK(rig.card("Night").getToggleState());
}

TEST_CASE("a new skin gets a file of its own, and the folder comes with the first one")
{
    OwnSkinRig rig;
    CHECK(rig.save(skinCalled("Night")) == "Night");
    CHECK(rig.save(skinCalled("Tram / 7", juce::Colours::darkred)) == "Tram / 7");
    CHECK(rig.files().size() == 2);
    CHECK(rig.inFile("Night") == skinCalled("Night"));
    CHECK(rig.app.ownSkins.isSaved(skinCalled("Tram / 7", juce::Colours::darkred)));
    CHECK_FALSE(rig.app.ownSkins.isSaved(skinCalled("Night", juce::Colours::darkred)));
    CHECK(rig.asked().isEmpty());

    rig.openSection();
    CHECK(rig.ownCards() == juce::StringArray{"Night", "Tram / 7"});
}

TEST_CASE("saving a skin again replaces its own file and no other")
{
    OwnSkinRig rig;
    rig.put("a", skinCalled("Night"));
    rig.put("Night", skinCalled("Tram"));
    rig.read();
    CHECK(rig.save(skinCalled("Night", juce::Colours::darkred)) == "Night");
    CHECK(rig.files() == juce::StringArray{"a.skin", "Night.skin"});
    CHECK(rig.inFile("a") == skinCalled("Night", juce::Colours::darkred));
    CHECK(rig.inFile("Night") == skinCalled("Tram"));

    CHECK(rig.save(skinCalled("Night", juce::Colours::teal)) == "Night"); // Also right after the first time.
    CHECK(rig.inFile("a") == skinCalled("Night", juce::Colours::teal));
    CHECK(rig.asked().isEmpty());
}

TEST_CASE("a skin file that is not as the app has read it stays, and the skin is saved under another name")
{
    OwnSkinRig rig;
    const auto text = juce::String{skinToText(skinCalled("Night"))};
    juce::String now;
    SUBCASE("something else has changed it since")
    {
        rig.put("Night", skinCalled("Night"));
        rig.read();
        now = juce::String{skinToText(skinCalled("Night", juce::Colours::orange))};
        rig.putOnDisk(rig.file("Night"), now);
    }
    SUBCASE("it comes from a newer version")
    {
        now = text.replace("\"panels\"", "\"knobs\": \"#102030\", \"panels\"");
        REQUIRE(now != text);
        rig.putOnDisk(rig.file("Night"), now);
        rig.read();
    }
    REQUIRE(now.isNotEmpty());
    now = rig.textOf("Night"); // With the line ends of the disk
    CHECK(rig.save(skinCalled("Night", juce::Colours::darkred)) == "Night 2");
    CHECK(rig.asked() == juce::String::fromUTF8("The skin is saved as “Night 2”."));
    CHECK(rig.textOf("Night") == now);
    CHECK(rig.inFile("Night 2") == skinCalled("Night 2", juce::Colours::darkred));
}

TEST_CASE("a damaged file with the same name stays, too")
{
    OwnSkinRig rig;
    const auto damaged = rig.putOnDisk(rig.file("Night"), "GIF89a");
    rig.read();
    CHECK(rig.save(skinCalled("Night")) == "Night");
    CHECK(checksumOf(rig.file("Night").loadFileAsString().toStdString()) == damaged);
    CHECK(rig.inFile("Night 2") == skinCalled("Night"));
}

TEST_CASE("when a skin cannot be saved, the person hears why, and nothing else happens")
{
    OwnSkinRig rig;
    REQUIRE(rig.folders.skins.replaceWithText("A file is where the folder should be."));
    CHECK(rig.save(skinCalled("Night")).isEmpty());
    CHECK(rig.asked() == juce::String::fromUTF8("The skin “Night” was not saved."));
    CHECK(rig.app.ownSkins.all().empty());
    CHECK(rig.folders.skins.loadFileAsString() == "A file is where the folder should be.");
}

TEST_CASE("renaming a skin gives its file the new name too, and changes nothing else in it")
{
    OwnSkinRig rig;
    rig.put("Night", skinCalled("Night"));
    rig.put("Tram", skinCalled("Tram"));
    rig.read();
    auto wasRenamed = false;
    rig.app.ownSkins.rename("Night", "Late / night", [&] { wasRenamed = true; });
    rig.settle();
    CHECK(wasRenamed);
    CHECK(rig.files().size() == 2);
    CHECK_FALSE(rig.file("Night").exists());
    CHECK(rig.app.ownSkins.isSaved(skinCalled("Late / night")));
    CHECK(rig.app.ownSkins.find("Night") == nullptr);
    CHECK(rig.inFile("Tram") == skinCalled("Tram"));
    CHECK(rig.asked().isEmpty());
}

TEST_CASE("a skin file that something else has changed is neither deleted nor lost by a new name")
{
    OwnSkinRig rig;
    rig.put("Night", skinCalled("Night"));
    rig.read();
    const auto now = rig.putOnDisk(rig.file("Night"), "Somebody else needs this.");
    const auto isStillThere = [&] { return checksumOf(rig.file("Night").loadFileAsString().toStdString()) == now; };
    auto wasRemoved = false;
    rig.app.ownSkins.remove("Night", [&] { wasRemoved = true; });
    rig.settle();
    CHECK_FALSE(wasRemoved);
    CHECK(rig.asked() == juce::String::fromUTF8("The skin “Night” was not deleted."));
    CHECK(isStillThere());
    rig.answer("OK");

    rig.app.ownSkins.rename("Night", "Tram", [] {});
    rig.settle();
    CHECK(rig.asked() == juce::String::fromUTF8("The file of “Night” stays."));
    CHECK(isStillThere());
    CHECK(rig.inFile("Tram") == skinCalled("Tram"));
}
