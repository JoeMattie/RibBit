#include "SynthRig.h"

using namespace iconsequence;
using test::SynthRig;

namespace {
// The list of sounds on "Plain" from Defaults, with an empty folder called Drums.
struct NewFolderRig : SynthRig {
    NewFolderRig()
    {
        REQUIRE(own.makeFolder("Drums").ok());
        openPage(SynthPage::Shows::sounds);
        settle();
    }

    void press(const juce::String& name)
    {
        test::press(*page, name);
        settle();
    }
    void pressInTitle(const juce::String& name)
    {
        test::press(page->titleRow(), name);
        settle();
    }

    juce::TextEditor& folderName() { return test::find<juce::TextEditor>(page->titleRow(), "Name of the folder"); }
    juce::TextEditor& soundName() { return test::find<juce::TextEditor>(page->titleRow(), "Name of the sound"); }
    static bool isOpen(const juce::TextEditor& name) { return name.getParentComponent()->isVisible(); }
    void type(juce::TextEditor& field, const juce::String& text)
    {
        field.setText(text);
        settle();
    }
    juce::Button& create() { return test::buttonNamed(*folderName().getParentComponent(), "Create"); }

    bool isMarked(const juce::String& folder) { return test::buttonNamed(*page, folder).getToggleState(); }
    juce::String folders() const
    {
        juce::StringArray names;
        for (const auto& folder : presets.folders())
            names.add(folder.shownName());
        return names.joinIntoString(", ");
    }
};
} // namespace

TEST_CASE("New folder asks for a name, and opens the folder")
{
    NewFolderRig rig;
    rig.press("New folder");
    REQUIRE(rig.isOpen(rig.folderName()));
    CHECK(rig.folderName().getText() == "Custom 2");
    SUBCASE("with the button")
    {
        rig.type(rig.folderName(), " Bass ");
        rig.create().onClick();
        rig.settle();
        CHECK(rig.folders() == "This song, Defaults, Custom 1, Bass, Drums");
        CHECK(rig.isMarked("Bass"));
    }
    SUBCASE("with Return")
    {
        rig.folderName().keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        rig.settle();
        CHECK(rig.folders() == "This song, Defaults, Custom 1, Custom 2, Drums");
        CHECK(rig.isMarked("Custom 2"));
    }
    SUBCASE("and Escape makes none")
    {
        CHECK(test::typeKey(rig.folderName(), juce::KeyPress{juce::KeyPress::escapeKey}));
        rig.settle();
        CHECK(rig.folders() == "This song, Defaults, Custom 1, Drums");
        CHECK(rig.isMarked("Defaults"));
    }
    CHECK_FALSE(rig.isOpen(rig.folderName()));
    CHECK_FALSE(rig.isOpen(rig.soundName()));
    CHECK(rig.inTitle("Save as").isVisible());
}

TEST_CASE("another press on New folder leaves the name that somebody is typing")
{
    NewFolderRig rig;
    rig.press("New folder");
    rig.type(rig.folderName(), "Kicks");
    rig.press("New folder");
    CHECK(rig.folderName().getText() == "Kicks");
}

TEST_CASE("a folder only gets a name that works on every computer and that no other has")
{
    NewFolderRig rig;
    rig.press("New folder");
    for (const auto* name :
         {"", "  ", "drums", "Defaults", "CUSTOM 1", "waves", "Kick/Snare", "a:b", ".hidden", "Dot.", "nul"}) {
        CAPTURE(name);
        rig.type(rig.folderName(), name);
        CHECK_FALSE(rig.create().isEnabled());
        rig.folderName().keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        rig.settle();
        CHECK(rig.folders() == "This song, Defaults, Custom 1, Drums");
    }
    rig.type(rig.folderName(), "Kick & Snare");
    CHECK(rig.create().isEnabled());
}

TEST_CASE("a folder has one name, in whatever way its letters are written")
{
    NewFolderRig rig;
    REQUIRE(rig.own.makeFolder("B\xc3\xa4sse").ok());
    rig.press("New folder");
    // The last one has the dots as a sign of their own, as a Mac may write it.
    for (const auto* name : {"b\xc3\xa4sse", "B\xc3\x84SSE", "Ba\xcc\x88sse"}) {
        CAPTURE(name);
        rig.type(rig.folderName(), juce::String::fromUTF8(name));
        CHECK_FALSE(rig.create().isEnabled());
        CHECK(rig.own.putFolder(name) == "B\xc3\xa4sse");
    }
    rig.type(rig.folderName(), "Basse");
    CHECK(rig.create().isEnabled());
}

TEST_CASE("New folder while a sound is being saved is for that sound, and its typed name stays")
{
    NewFolderRig rig;
    rig.pressInTitle("Save as");
    rig.type(rig.soundName(), "My kick");
    rig.press("New folder");
    CHECK_FALSE(rig.isOpen(rig.soundName()));
    rig.type(rig.folderName(), "Kicks");
    SUBCASE("in the new folder")
    {
        rig.create().onClick();
        rig.settle();
        REQUIRE(rig.isOpen(rig.soundName()));
        CHECK(rig.isMarked("Kicks"));
        CHECK(rig.soundName().getText() == "My kick");
        rig.pressInTitle("Save");
        REQUIRE(rig.own.all().size() == 1);
        CHECK(isSamePreset(rig.own.all().front().id(), {"My kick", "Kicks"}));
    }
    SUBCASE("or in the one before when nobody makes it")
    {
        test::typeKey(rig.folderName(), juce::KeyPress{juce::KeyPress::escapeKey});
        rig.settle();
        REQUIRE(rig.isOpen(rig.soundName()));
        CHECK(rig.isMarked("This song"));
        CHECK(rig.soundName().getText() == "My kick");
        CHECK(rig.own.all().empty());
    }
}

TEST_CASE("a sound that is being saved goes to This song when its new folder could not be made")
{
    NewFolderRig rig;
    rig.pressInTitle("Save as");
    rig.press("Drums");
    REQUIRE(rig.isMarked("Drums"));
    rig.own.removeFolderIfEmpty("Drums"); // As when the disk has refused it.
    rig.own.changes.sendChangeMessage();
    rig.settle();
    CHECK(rig.isMarked("This song"));
    rig.pressInTitle("Save");
    CHECK(rig.own.all().empty());
    CHECK(rig.app.editor.song().savedSounds.size() == 1);
}

TEST_CASE("Rename cannot open behind the name of a new folder")
{
    NewFolderRig rig;
    rig.pressInTitle("Save as");
    rig.pressInTitle("Save");
    rig.press("New folder");
    REQUIRE(rig.isOpen(rig.folderName()));
    rig.press("Rename");
    CHECK_FALSE(rig.isOpen(rig.folderName()));
    CHECK(rig.isOpen(rig.soundName()));
}
