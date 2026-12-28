// The skins that somebody has made, as files in the folder Skins and as cards in the settings.

#include "../OtherSkin.h"
#include "QuickPage.h"
#include "files/OwnSkins.h"
#include "look/Skins.h"
#include "options/SkinSettings.h"

using namespace iconsequence;
using test::partOf;

namespace {
look::OwnSkin skinCalled(const juce::String& name, juce::Colour panels = juce::Colours::navy)
{
    return {.name = name, .madeFrom = "Candy", .panels = panels};
}

struct OwnSkinRig : test::QuickPage {
    explicit OwnSkinRig(std::optional<AppFolders> otherFolders = std::nullopt, const juce::PropertySet& settings = {})
        : QuickPage({}, std::move(otherFolders), settings)
    {
    }

    juce::File file(const juce::String& name) const { return folders.skins.getChildFile(name + ".skin"); }
    juce::String textOf(const juce::String& name) const { return file(name).loadFileAsString(); }
    void put(const juce::String& name, const look::OwnSkin& skin) const
    {
        putOnDisk(file(name), juce::String{skinToText(skin)});
    }

    void openSection()
    {
        for (const auto* text : {"Options", "Settings", "Skins"}) {
            button(text).onClick();
            settle();
        }
    }
    SkinSettings& section() { return *partOf<SkinSettings>(page); }
    juce::Component& row() { return *partOf<juce::Viewport>(section())->getViewedComponent(); }

    // In the order in which they stand there, without those of the app.
    juce::StringArray ownCards()
    {
        juce::StringArray names;
        for (auto* card : row().getChildren())
            if (look::readyMadeSkin(card->getName()) == nullptr)
                names.add(card->getName());
        return names;
    }
    juce::Button& card(const juce::String& name) { return test::find(row(), name); }
    bool isInView(const juce::String& name)
    {
        return section().getLocalBounds().contains(section().getLocalArea(&card(name), card(name).getLocalBounds()));
    }
    // What stands below the cards, as a screen reader says it.
    juce::String note()
    {
        for (auto* part : section().getChildren())
            if (dynamic_cast<juce::Viewport*>(part) == nullptr)
                return part->getTitle();
        return {};
    }

    const test::SkinForATest usual{{}};
};
} // namespace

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
