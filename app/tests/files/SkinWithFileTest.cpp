// Which file the chosen skin has. Files with skins of the same name come and go, and none of them may be lost.

#include "OwnSkinRig.h"
#include "shell/Drawer.h"

using namespace iconsequence;
using test::OwnSkinRig;
using test::skinCalled;

namespace {
juce::String quoted(const juce::String& before, const juce::String& name, const juce::String& after)
{
    return before + juce::String::fromUTF8(" “") + name + juce::String::fromUTF8("”") + after;
}
juce::String savedAs(const juce::String& name)
{
    return quoted("The skin is saved as", name, ".");
}

struct SkinsWithOneName : OwnSkinRig {
    using OwnSkinRig::OwnSkinRig;

    // What is in each file of the folder.
    std::map<juce::String, juce::String> contents() const
    {
        std::map<juce::String, juce::String> all;
        for (const auto& name : files())
            all[name] = folders.skins.getChildFile(name).loadFileAsString();
        return all;
    }

    void drop(const look::OwnSkin& skin)
    {
        const auto outside = disk.folder.getChildFile("From a friend.skin");
        putOnDisk(outside, juce::String{skinToText(skin)});
        page.filesDropped({outside.getFullPathName()}, 5, 5);
        settle();
    }

    // Three files, each with a skin that is called "Candy 2" in it. The second one is chosen and changed.
    void chooseSecondAndChangeIt()
    {
        makeOwnFrom("Candy");
        clickInTitle("Save");
        drop(skinCalled("Candy 2", juce::Colours::darkred));
        drop(skinCalled("Candy 2", juce::Colours::teal));
        goBack();
        REQUIRE(files() == juce::StringArray{"Candy 2.skin", "Candy 3.skin", "Candy 4.skin"});
        REQUIRE(ownCards() == juce::StringArray{"Candy 2", "Candy 3", "Candy 4"});
        click(placeOf(card("Candy 3")));
        openPage();
        change();
        REQUIRE(shownName() == "Candy 3 (changed)");
        goBack();
    }
    void openPage() { click(placeOf(button("Change this skin..."))); }
    void change(int saturation = 30)
    {
        slider("Saturation of the notes").setValue(saturation, juce::sendNotificationSync);
    }
    void chooseNight()
    {
        put("Night", skinCalled("Night"));
        openSection();
        click(placeOf(card("Night")));
        openPage();
    }
    void lookAgain()
    {
        goBack();
        openPage();
    }

    void agreeTo(const juce::String& label, const juce::String& question)
    {
        clickInTitle(label);
        wait(1500);
        clickInTitle(question);
    }
    void renameTo(const juce::String& name)
    {
        clickInTitle("Rename");
        type(name);
        type(juce::KeyPress{juce::KeyPress::returnKey});
    }
};
} // namespace

TEST_CASE("Save, Rename and Delete stay with the file of the chosen skin when others with its name come or go")
{
    for (const juce::String what : {"one goes", "one comes", "one goes, and the app starts again"})
        for (const juce::String action : {"Save", "Save in the question", "Rename", "Delete"}) {
            CAPTURE(what);
            CAPTURE(action);
            SkinsWithOneName first;
            first.chooseSecondAndChangeIt();
            if (what == "one comes")
                first.put("A", skinCalled("Candy 2", juce::Colours::orange));
            else
                REQUIRE(first.file("Candy 2").deleteFile());
            std::optional<SkinsWithOneName> second;
            if (what.endsWith("again"))
                second.emplace(first.folders, first.app.settings);
            auto& rig = second ? *second : first;
            if (second)
                rig.openSection();
            else
                rig.openPage();

            auto expected = rig.contents();
            const auto old = expected.at("Candy 3.skin");
            if (action == "Save in the question") {
                if (!second)
                    rig.goBack();
                rig.card("RibBit").triggerClick(); // The row has moved on to the chosen one.
                rig.settle();
                REQUIRE(rig.asked() == quoted("Save changes to", "Candy 3", "?"));
                rig.answer("Save");
                rig.settle();
                CHECK(look::chosenSkin(rig.app.settings).name == "RibBit");
            } else {
                if (second)
                    rig.openPage();
                else
                    rig.lookAgain();
                CHECK(rig.shownName() == "Candy 3 (changed)");
                if (action == "Save")
                    rig.agreeTo("Save", "Really replace?");
                else if (action == "Delete")
                    rig.agreeTo("Delete", "Really delete?");
                else
                    rig.renameTo("Frog");
            }
            CHECK(rig.asked().isEmpty());
            auto now = rig.contents();
            if (action.startsWith("Save")) {
                CHECK(rig.inFile("Candy 3").saturation == 30);
                expected["Candy 3.skin"] = now["Candy 3.skin"];
            } else {
                expected.erase("Candy 3.skin");
            }
            if (action == "Rename") {
                CHECK(rig.inFile("Frog") == skinCalled("Frog", juce::Colours::darkred));
                CHECK(rig.shownName() == "Frog (changed)");
                expected["Frog.skin"] = now["Frog.skin"];
            }
            CHECK(old != now["Candy 3.skin"]);
            now = rig.contents();
            CHECK(now == expected);
        }
}

TEST_CASE("the chosen skin and its card keep their name when others with the same one come or go")
{
    SkinsWithOneName rig;
    rig.chooseSecondAndChangeIt();
    REQUIRE(rig.file("Candy 2").deleteFile());
    rig.put("A", skinCalled("Candy 2", juce::Colours::orange));
    rig.openPage();
    rig.goBack();
    CHECK(rig.ownCards() == juce::StringArray{"Candy 2", "Candy 3", "Candy 4"});
    CHECK(rig.card("Candy 3").getToggleState());
    CHECK(rig.chosen().panels == juce::Colours::darkred);

    SkinsWithOneName again{rig.folders, rig.app.settings};
    again.openSection();
    CHECK(again.ownCards() == juce::StringArray{"Candy 2", "Candy 3", "Candy 4"});
    CHECK(again.card("Candy 3").getToggleState());
    again.click(again.placeOf(again.card("Candy 4")));
    again.answer("Don't save");
    CHECK(look::colour::panel == juce::Colours::teal);
}

TEST_CASE("when a skin goes, the others keep their numbers until the app closes, and the chosen one keeps it longer")
{
    SkinsWithOneName rig;
    rig.chooseSecondAndChangeIt();
    REQUIRE(rig.file("Candy 2").deleteFile());
    rig.openPage();
    rig.goBack();
    CHECK(rig.ownCards() == juce::StringArray{"Candy 3", "Candy 4"});
    CHECK(rig.card("Candy 3").getToggleState());

    SkinsWithOneName again{rig.folders, rig.app.settings};
    again.openSection();
    CHECK(again.ownCards() == juce::StringArray{"Candy 3", "Candy 2"});
    CHECK(again.card("Candy 3").getToggleState());
}

TEST_CASE("a skin whose file is gone or changed gets a new one, and somebody else's stays as it is")
{
    for (const bool isGone : {true, false})
        for (const bool wasReadAgain : {true, false}) {
            CAPTURE(isGone);
            CAPTURE(wasReadAgain);
            SkinsWithOneName rig;
            rig.chooseNight();
            rig.change();
            if (isGone)
                REQUIRE(rig.file("Night").deleteFile());
            else
                rig.put("Night", skinCalled("Night", juce::Colours::orange));
            const auto before = rig.contents();
            if (wasReadAgain) {
                rig.lookAgain();
                CHECK(rig.shownName() == "Night (not saved)");
                rig.clickInTitle("Save");
            } else {
                rig.agreeTo("Save", "Really replace?");
            }
            const juce::String name = isGone ? "Night" : "Night 2";
            CHECK(rig.asked() == savedAs(name));
            rig.answer("OK");
            CHECK(rig.shownName() == name);
            CHECK(rig.inFile(name).saturation == 30);
            CHECK(rig.files().size() == (isGone ? 1 : 2));
            for (const auto& [file, text] : before)
                CHECK(rig.contents()[file] == text);
        }
}

TEST_CASE("when somebody else has changed the file of a skin, Rename and Delete leave it alone")
{
    SkinsWithOneName rig;
    rig.chooseNight();
    rig.put("Night", skinCalled("Night", juce::Colours::orange));
    const auto before = rig.contents();
    SUBCASE("the app has not read it again, so it says so and does nothing")
    {
        SUBCASE("Rename")
        {
            rig.renameTo("Frog");
            CHECK(rig.asked() == quoted("The skin", "Night", " was not renamed."));
        }
        SUBCASE("Delete")
        {
            rig.agreeTo("Delete", "Really delete?");
            CHECK(rig.asked() == quoted("The skin", "Night", " was not deleted."));
        }
        rig.answer("OK");
        CHECK(rig.chosen() == skinCalled("Night"));
        CHECK(rig.shownName() == "Night (not saved)");
    }
    SUBCASE("the app shows both, and the one without a file can have another name or go")
    {
        rig.goBack();
        CHECK(rig.ownCards() == juce::StringArray{"Night", "Night (not saved)"});
        CHECK(rig.card("Night (not saved)").getToggleState());
        rig.openPage();
        SUBCASE("Rename")
        {
            rig.renameTo("Frog");
            CHECK(rig.shownName() == "Frog (not saved)");
        }
        SUBCASE("Delete")
        {
            rig.agreeTo("Delete", "Really delete?");
            CHECK(rig.ownCards() == juce::StringArray{"Night"});
            CHECK(look::chosenSkin(rig.app.settings).name == "Candy");
        }
        CHECK(rig.asked().isEmpty());
    }
    CHECK(rig.contents() == before);
}

TEST_CASE("a skin from settings that name no file has none yet")
{
    SkinsWithOneName rig;
    rig.chooseNight();
    rig.change();
    const auto before = rig.textOf("Night");
    auto settings = rig.app.settings;
    settings.removeValue("look.ownSkinFile");
    SkinsWithOneName again{rig.folders, settings};
    again.openSection();
    again.openPage();
    CHECK(again.shownName() == "Night (not saved)");
    again.clickInTitle("Save");
    CHECK(again.asked() == savedAs("Night 2"));
    CHECK(again.textOf("Night") == before);
    CHECK(again.inFile("Night 2").saturation == 30);
}

TEST_CASE("a dropped skin with the name of an unsaved own skin leaves the other file as it is")
{
    for (const auto* otherName : {"Candy 2", "candy 2"}) {
        CAPTURE(otherName);
        SkinsWithOneName rig;
        rig.makeOwnFrom("Candy");
        rig.change();
        rig.drop(skinCalled(otherName, juce::Colours::darkred));
        REQUIRE(rig.asked() == quoted("Save changes to", "Candy 2", "?"));
        REQUIRE(rig.files() == juce::StringArray{juce::String{otherName}.replace("2", "3") + ".skin"});
        const auto dropped = rig.contents();
        rig.answer("Save");
        rig.settle();
        CHECK(rig.asked().isEmpty());
        CHECK(rig.files().size() == 2);
        CHECK(rig.contents()[dropped.begin()->first] == dropped.begin()->second);
        CHECK(rig.inFile("Candy 2").saturation == 30);
        CHECK(rig.chosen().name.equalsIgnoreCase("Candy 3"));
        CHECK(look::colour::panel == juce::Colours::darkred);
    }
}

TEST_CASE("after a new start, a dropped skin brings the question only when the one before has changes")
{
    for (const auto isChanged : {false, true}) {
        CAPTURE(isChanged);
        SkinsWithOneName first;
        first.chooseNight();
        if (isChanged)
            first.change();
        SkinsWithOneName rig{first.folders, first.app.settings}; // Nobody has opened the settings in it.
        const auto before = rig.textOf("Night");
        rig.drop(skinCalled("Tram", juce::Colours::darkred));
        if (isChanged) {
            CHECK(rig.asked() == quoted("Save changes to", "Night", "?"));
            rig.answer("Don't save");
            rig.settle();
        }
        CHECK(rig.asked().isEmpty());
        CHECK(rig.chosen() == skinCalled("Tram", juce::Colours::darkred));
        CHECK(rig.textOf("Night") == before);
        CHECK(rig.files() == juce::StringArray{"Night.skin", "Tram.skin"});
    }
}

TEST_CASE("Save in the question gives an unsaved skin another name when a file has a skin with its name")
{
    struct Other {
        const char *skinName, *fileName;
    };
    for (const auto& other :
         {Other{"Candy 2", "Candy 2"}, Other{"candy 2", "candy 2"}, Other{"candy 2", "From somebody"}}) {
        CAPTURE(other.skinName);
        CAPTURE(other.fileName);
        SkinsWithOneName rig;
        rig.makeOwnFrom("Candy");
        rig.change();
        rig.put(other.fileName, skinCalled(other.skinName, juce::Colours::darkred));
        const auto before = rig.textOf(other.fileName);
        rig.goBack();
        rig.settle();
        rig.click(rig.placeOf(rig.card("RibBit")));
        REQUIRE(rig.asked() == quoted("Save changes to", "Candy 2", "?"));
        rig.answer("Save");
        rig.settle();
        CHECK(rig.asked() == savedAs("Candy 3"));
        rig.answer("OK");
        CHECK(rig.textOf(other.fileName) == before);
        CHECK(rig.files().contains(juce::String{other.fileName} + ".skin"));
        CHECK(rig.inFile("Candy 3").saturation == 30);
    }
}

TEST_CASE("a skin that is dropped while its own file is changed has the values that are in the file afterwards")
{
    for (const auto* from : {"Night", "a copy"})
        for (const auto* answer : {"Save", "Don't save"}) {
            CAPTURE(from);
            CAPTURE(answer);
            SkinsWithOneName rig;
            rig.chooseNight();
            rig.change();
            const auto changed = rig.chosen();
            if (juce::String{from} == "Night") {
                rig.page.filesDropped({rig.file("Night").getFullPathName()}, 5, 5);
                rig.settle();
            } else {
                rig.drop(skinCalled("Night"));
            }
            REQUIRE(rig.asked() == quoted("Save changes to", "Night", "?"));
            rig.answer(answer);
            rig.settle();
            CHECK(rig.inFile("Night") == (juce::String{answer} == "Save" ? changed : skinCalled("Night")));
            CHECK(rig.chosen() == rig.inFile("Night"));
            CHECK(rig.shownName() == "Night");
            CHECK(rig.files() == juce::StringArray{"Night.skin"});
        }
}

TEST_CASE("what was begun with the old skin does not go on with the file of a dropped one")
{
    SkinsWithOneName rig;
    rig.chooseNight();
    SUBCASE("the way back")
    {
        rig.change();
        rig.agreeTo("Save", "Really replace?");
        rig.clickInTitle("Back to Candy"); // What it had is in the file, so nothing asks.
    }
    SUBCASE("the picker")
    {
        rig.click(rig.placeOf(rig.button("Panels")));
        REQUIRE(test::partOf<Drawer>(rig.page) != nullptr);
    }
    SUBCASE("Delete")
    {
        rig.clickInTitle("Delete");
    }
    rig.drop(skinCalled("Frog", juce::Colours::darkred));
    REQUIRE(rig.asked().isEmpty());
    CHECK(rig.shownName() == "Frog");
    CHECK(test::partOf<Drawer>(rig.page) == nullptr);
    CHECK(rig.inTitle("Back to Candy").isEnabled());
    CHECK(rig.inTitle("Delete").isEnabled());
    CHECK(rig.chosen() == skinCalled("Frog", juce::Colours::darkred));
}
