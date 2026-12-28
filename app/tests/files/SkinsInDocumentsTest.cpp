// On Windows, each release has a folder of its own, but all of them have the same own skins: those in Documents.

#include "OwnSkinRig.h"
#include "TwoCopies.h"
#include "shell/OtherPrograms.h"

using namespace iconsequence;
using test::OwnSkinRig;
using test::skinCalled;

namespace {
struct OnWindows {
    AppFolders in(const juce::File& home) const
    {
        auto folders = copies.in(home);
        folders.skins = home.getChildFile("Skins");
        return folders;
    }
    juce::File inDocuments(const juce::String& name) const
    {
        return in(copies.newer).homeInDocuments.getChildFile("Skins").getChildFile(name + ".skin");
    }
    void putInDocuments(const juce::String& name, const look::OwnSkin& skin) const
    {
        test::DeskRig::putOnDisk(inDocuments(name), juce::String{skinToText(skin)});
    }

    test::TwoCopies copies;
};

// Of what the app has read, and not of the cards.
juce::StringArray namesOf(const OwnSkins& skins)
{
    juce::StringArray names;
    for (const auto& kept : skins.all())
        names.add(kept.skin.name);
    return names;
}
} // namespace

TEST_CASE("on Windows, a new skin goes into Documents, and is still there when the old release is deleted")
{
    const OnWindows windows;
    {
        OwnSkinRig older{windows.in(windows.copies.older)};
        CHECK(older.save(skinCalled("Night")) == "Night");
        const auto sent = older.disk.folder.getChildFile("sent.skin");
        older.putOnDisk(sent, juce::String{skinToText(skinCalled("Tram"))});
        older.app.ownSkins.bring(sent, [](const auto&) {});
        older.settle();
        CHECK(windows.inDocuments("Night").existsAsFile());
        CHECK(windows.inDocuments("Tram").existsAsFile());
        CHECK_FALSE(older.folders.skins.exists());
    }
    windows.copies.deleteOlder();
    OwnSkinRig newer{windows.in(windows.copies.newer)};
    newer.openSection();
    CHECK(newer.ownCards() == juce::StringArray{"Night", "Tram"});
    newer.desk.start(); // It looks for songs in Documents, too.
    newer.settle();
    CHECK(newer.asked().isEmpty());
}

TEST_CASE("an administrator whom somebody has borrowed for one start leaves new skins beside the app")
{
    const OnWindows windows;
    auto folders = windows.in(windows.copies.newer);
    folders.found.isOnOtherAccount = true;
    SUBCASE("where the next usual start finds them")
    {
        OwnSkinRig rig{folders};
        CHECK(rig.save(skinCalled("Night")) == "Night");
        CHECK(rig.file("Night").existsAsFile());
        CHECK_FALSE(windows.inDocuments("Night").exists());
    }
    SUBCASE("but not when the app may not write there")
    {
        folders.homeTakesFiles = false;
        OwnSkinRig rig{folders};
        CHECK(rig.save(skinCalled("Night")) == "Night");
        CHECK(windows.inDocuments("Night").existsAsFile());
        CHECK_FALSE(rig.file("Night").exists());
    }
}

TEST_CASE("a skin beside the app is in the list too, and a change of it stays there")
{
    const OnWindows windows;
    OwnSkinRig rig{windows.in(windows.copies.newer)};
    windows.putInDocuments("Tram", skinCalled("Tram"));
    rig.put("Night", skinCalled("Night"));
    rig.read();
    CHECK(namesOf(rig.app.ownSkins) == juce::StringArray{"Tram", "Night"});

    CHECK(rig.save(skinCalled("Night", juce::Colours::darkred)) == "Night");
    CHECK(rig.inFile("Night") == skinCalled("Night", juce::Colours::darkred));
    rig.app.ownSkins.rename(rig.withFile(skinCalled("Night")), "Late", [](const auto&) {});
    rig.settle();
    CHECK(rig.files() == juce::StringArray{"Late.skin"});
    rig.app.ownSkins.remove(rig.withFile(skinCalled("Late")), [] {});
    rig.settle();
    CHECK(rig.files().isEmpty());
    CHECK(namesOf(rig.app.ownSkins) == juce::StringArray{"Tram"});
    CHECK(windows.inDocuments("Tram").getParentDirectory().getNumberOfChildFiles(juce::File::findFiles) == 1);
    CHECK(rig.asked().isEmpty());
}

TEST_CASE("the same skin file in both folders is one card, and Delete takes only the file in Documents")
{
    const OnWindows windows;
    OwnSkinRig rig{windows.in(windows.copies.newer)};
    windows.putInDocuments("Night", skinCalled("Night"));
    rig.put("Night", skinCalled("Night"));
    rig.openSection();
    CHECK(rig.ownCards() == juce::StringArray{"Night"});
    CHECK(rig.card("Night").getTooltip().contains(windows.inDocuments("Night").getFullPathName()));

    SUBCASE("Delete")
    {
        rig.app.ownSkins.remove(rig.withFile(skinCalled("Night")), [] {});
        rig.settle();
        CHECK(rig.ownCards() == juce::StringArray{"Night"});
    }
    SUBCASE("a new name")
    {
        rig.app.ownSkins.rename(rig.withFile(skinCalled("Night")), "Late", [](const auto&) {});
        rig.settle();
        CHECK(rig.ownCards() == juce::StringArray{"Late", "Night"});
        CHECK(windows.inDocuments("Late").existsAsFile());
    }
    CHECK_FALSE(windows.inDocuments("Night").exists());
    CHECK(rig.inFile("Night") == skinCalled("Night"));
    CHECK(rig.asked() == juce::String::fromUTF8("The skin “Night” is in another folder too."));
    CHECK(rig.askedText().contains(rig.folders.skins.getFullPathName()));
    rig.answer("OK");
    CHECK(rig.card("Night").getTooltip().contains(rig.file("Night").getFullPathName()));

    rig.app.ownSkins.remove(rig.withFile(skinCalled("Night")), [] {});
    rig.settle();
    CHECK_FALSE(rig.file("Night").exists());
    CHECK_FALSE(namesOf(rig.app.ownSkins).contains("Night"));
    CHECK(rig.asked().isEmpty());
}

TEST_CASE("Save, Rename and Delete stay with the folder in which the chosen skin is")
{
    for (const auto* action : {"Save", "Rename", "Delete"}) {
        CAPTURE(action);
        const OnWindows windows;
        OwnSkinRig rig{windows.in(windows.copies.newer)};
        rig.put("Night", skinCalled("Night"));
        rig.openSection();
        rig.click(rig.placeOf(rig.card("Night")));
        windows.putInDocuments("Night", skinCalled("Night", juce::Colours::darkred));
        const auto other = windows.inDocuments("Night").loadFileAsString();
        rig.button("Sound").onClick();
        rig.button("Skins").onClick();
        rig.settle();
        CHECK(rig.ownCards() == juce::StringArray{"Night 2", "Night"});
        CHECK(rig.card("Night").getToggleState());

        const juce::String name = action;
        auto own = rig.withFile(skinCalled("Night"));
        own.skin.saturation = 30;
        if (name == "Save")
            rig.app.ownSkins.save(own, [](const auto&) {});
        else if (name == "Rename")
            rig.app.ownSkins.rename(own, "Late", [](const auto&) {});
        else
            rig.app.ownSkins.remove(own, [] {});
        rig.settle();
        CHECK(rig.asked().isEmpty());
        CHECK(windows.inDocuments("Night").loadFileAsString() == other);
        CHECK(windows.inDocuments("Night").getParentDirectory().getNumberOfChildFiles(juce::File::findFiles) == 1);
        CHECK(rig.files() == (name == "Save"     ? juce::StringArray{"Night.skin"}
                              : name == "Rename" ? juce::StringArray{"Late.skin"}
                                                 : juce::StringArray{}));
        if (name == "Save")
            CHECK(rig.inFile("Night").saturation == 30);
    }
}

TEST_CASE("two skins with one name in the two folders are two cards that tell where they are")
{
    const OnWindows windows;
    OwnSkinRig rig{windows.in(windows.copies.newer)};
    windows.putInDocuments("Night", skinCalled("Night"));
    rig.put("Night", skinCalled("Night", juce::Colours::darkred));
    rig.openSection();
    CHECK(rig.ownCards() == juce::StringArray{"Night", "Night 2"});
    CHECK(rig.card("Night").getTooltip().contains(windows.inDocuments("Night").getFullPathName()));
    CHECK(rig.card("Night 2").getTooltip().contains(rig.file("Night").getFullPathName()));

    rig.app.ownSkins.remove(rig.withFile(skinCalled("Night 2")), [] {});
    rig.settle();
    CHECK(rig.ownCards() == juce::StringArray{"Night"});
    CHECK_FALSE(rig.file("Night").exists());
    CHECK(windows.inDocuments("Night").existsAsFile());
    CHECK(rig.asked().isEmpty());
}

TEST_CASE("an app in its own folder in Documents shows each skin once")
{
    const OnWindows windows;
    auto folders = windows.in(windows.copies.newer);
    SUBCASE("which has one name")
    {
        folders.homeInDocuments = folders.home;
    }
#if !JUCE_WINDOWS // Only an administrator can make links there.
    SUBCASE("which has a second name")
    {
        const auto link = windows.copies.disk.folder.getChildFile("link");
        REQUIRE(folders.home.createDirectory().wasOk());
        REQUIRE(folders.home.createSymbolicLink(link, false));
        folders.homeInDocuments = link;
    }
#endif
    OwnSkinRig rig{folders};
    CHECK(rig.save(skinCalled("Night")) == "Night");
    rig.read();
    CHECK(namesOf(rig.app.ownSkins) == juce::StringArray{"Night"});
    rig.app.ownSkins.remove(rig.withFile(skinCalled("Night")), [] {});
    rig.settle();
    CHECK(rig.files().isEmpty());
    CHECK(rig.asked().isEmpty());
}

TEST_CASE("Show in folder leads to the file of the chosen skin, and is there only for one that has a file")
{
    juce::StringArray shown;
    const juce::ScopedValueSetter<std::function<void(const juce::File&)>> explorer{
        OtherPrograms::showInFolder, [&shown](const juce::File& file) { shown.add(file.getFullPathName()); }};
    const OnWindows windows;
    OwnSkinRig rig{windows.in(windows.copies.newer)};
    windows.putInDocuments("Night", skinCalled("Night"));
    rig.put("Tram", skinCalled("Tram"));
    rig.openSection();
    juce::Button* button = nullptr;
    for (auto* part : rig.section().getChildren())
        if (auto* match = dynamic_cast<juce::TextButton*>(part);
            match != nullptr && match->getButtonText() == "Show in folder")
            button = match;
    REQUIRE(button != nullptr);
    CHECK_FALSE(button->isVisible());
    for (const auto* name : {"Night", "Tram"}) {
        rig.click(rig.placeOf(rig.card(name)));
        REQUIRE(button->isVisible());
        rig.click(rig.placeOf(*button));
    }
    CHECK(shown ==
          juce::StringArray{windows.inDocuments("Night").getFullPathName(), rig.file("Tram").getFullPathName()});
    rig.click(rig.placeOf(rig.card("RibBit")));
    CHECK_FALSE(button->isVisible());
}
