#include "SynthRig.h"

// Two folders may each have a sound with the same name.

using namespace iconsequence;
using test::SynthRig;

namespace {
Instrument bass(double tune)
{
    return {.name = "Bass", .isDrum = false, .controls = {{"tune", tune}}};
}

OwnPresetNumber numberIn(const OwnPresetsInMemory& own, const std::string& folder)
{
    for (const auto& preset : own.all())
        if (preset.folder == folder)
            return preset.number;
    FAIL("no sound in this folder");
    return 0;
}

// The list of sounds, with a "Bass" in the folder Soft (tune 1) and another one in the folder Hard (tune 2).
struct TwoBasses : SynthRig {
    TwoBasses()
    {
        REQUIRE(own.save({bass(1), "Soft"}).ok());
        REQUIRE(own.save({bass(2), "Hard"}).ok());
        openPage(SynthPage::Shows::sounds);
        settle();
    }

    juce::Button& inList(const std::string& folder)
    {
        test::press(*page, folder);
        return test::buttonNamed(*page, "Bass");
    }

    void choose(const std::string& folder)
    {
        inList(folder).onClick();
        settle();
    }

    // As a song that was just opened would have it.
    void putIntoSong(const Instrument& sound)
    {
        REQUIRE(app.editor.apply(replaceInstrument(instrument.number(), sound)).ok());
        settle();
    }

    void turnTuneTo(double value)
    {
        instrument.set(test::smallTableControl("tune"), value);
        settle();
    }

    void undo()
    {
        REQUIRE(app.editor.undo());
        settle();
    }

    std::string folderInUse() const
    {
        const auto preset = instrument.preset();
        return preset ? preset->folder.name : "none";
    }

    // Such as "Bass in Soft 1, Bass in Hard 2".
    std::string kept() const
    {
        juce::StringArray all;
        for (const auto& preset : own.all()) {
            const auto tune = juce::roundToInt(std::get<double>(preset.sound.controls.at("tune")));
            all.add(preset.sound.name + " in " + preset.folder + " " + std::to_string(tune));
        }
        return all.joinIntoString(", ").toStdString();
    }

    juce::TextEditor& nameField() { return test::find<juce::TextEditor>(page->titleRow(), "Name of the sound"); }
};
} // namespace

TEST_CASE("a name belongs to one sound within its folder only")
{
    OwnPresetsInMemory own;
    REQUIRE(own.save({bass(1), "Soft"}).ok());
    REQUIRE(own.save({bass(2), "Hard"}).ok());
    CHECK_FALSE(own.save({bass(3), "Hard"}).ok());
    REQUIRE(own.replace(numberIn(own, "Hard"), {bass(3), "Hard"}).ok());
    REQUIRE(own.all().size() == 2);
    CHECK(own.all()[0].sound == bass(1));
    CHECK(own.all()[1].sound == bass(3));

    REQUIRE(own.rename({"bass", "Hard"}, "Lead").ok());
    CHECK_FALSE(own.remove({"Bass", "Hard"}).ok());
    REQUIRE(own.remove({"Bass", "Soft"}).ok());
    REQUIRE(own.all().size() == 1);
    CHECK(own.all()[0].sound.name == "Lead");
}

TEST_CASE("of two sounds with one name, the page loads and replaces the one that was chosen")
{
    TwoBasses rig;
    std::string chosen, other, afterwards;
    SUBCASE("the first")
    {
        chosen = "Soft";
        other = "Hard";
        afterwards = "Bass in Soft 7, Bass in Hard 2";
    }
    SUBCASE("the second")
    {
        chosen = "Hard";
        other = "Soft";
        afterwards = "Bass in Soft 1, Bass in Hard 7";
    }
    rig.choose(chosen);
    CHECK(rig.valueOf("tune") == (chosen == "Soft" ? 1 : 2));
    CHECK(rig.shownSoundName() == "Bass");
    CHECK(rig.inList(chosen).getToggleState());
    CHECK_FALSE(rig.inList(other).getToggleState());

    rig.turnTuneTo(7);
    CHECK(rig.shownSoundName() == "Bass (changed)");
    CHECK(rig.inList(chosen).getToggleState());

    rig.pressSaveAs(chosen);
    CHECK(rig.nameField().getText() == "Bass 2");
    rig.nameField().setText("Bass");
    rig.settle();
    test::letTimeGoBy(600);
    test::press(rig.page->titleRow(), "Replace");
    rig.settle();
    CHECK(rig.kept() == afterwards);
    CHECK(rig.shownSoundName() == "Bass");
}

TEST_CASE("of two sounds with one name, the page renames and deletes the one that was chosen")
{
    TwoBasses rig;
    rig.choose("Hard");
    SUBCASE("renaming")
    {
        test::press(*rig.page, "Rename");
        rig.nameField().setText("Lead");
        rig.settle();
        test::press(rig.page->titleRow(), "Rename");
        CHECK(rig.kept() == "Bass in Soft 1, Lead in Hard 2");
        CHECK(rig.folderInUse() == "Hard");
    }
    SUBCASE("deleting")
    {
        test::press(*rig.page, "Delete");
        test::letTimeGoBy(600);
        test::press(*rig.page, test::reallyDelete("Bass", "Hard"));
        CHECK(rig.kept() == "Bass in Soft 1");
        CHECK(rig.folderInUse() == "none"); // The other one is another sound.
    }
    SUBCASE("agreeing to delete, after the other one was chosen")
    {
        test::press(*rig.page, "Delete");
        test::letTimeGoBy(600);
        rig.instrument.load(bass(1), numberIn(rig.own, "Soft")); // The page hears of it a moment later.
        test::press(*rig.page, test::reallyDelete("Bass", "Hard"));
        CHECK(rig.kept() == "Bass in Soft 1, Bass in Hard 2");
    }
    SUBCASE("a name that was typed, after the other one was chosen")
    {
        test::press(*rig.page, "Rename");
        rig.nameField().setText("Lead");
        rig.settle();
        rig.inList("Soft").onClick();
        test::press(rig.page->titleRow(), "Rename");
        CHECK(rig.kept() == "Bass in Soft 1, Bass in Hard 2");
    }
}

TEST_CASE("Delete and Rename say in which folder the sound is, also while Defaults is open")
{
    TwoBasses rig;
    rig.choose("Hard");
    test::press(*rig.page, "Defaults");
    SUBCASE("deleting")
    {
        auto& remove = test::buttonNamed(*rig.page, "Delete");
        test::press(*rig.page, "Delete");
        CHECK(test::nameOf(remove) == juce::String::fromUTF8("Really delete “Bass” in Hard?"));
        CHECK(remove.getTooltip() == juce::String::fromUTF8("Tap again to delete “Bass” in Hard"));
        test::letTimeGoBy(600);
        remove.onClick();
        rig.settle();
        CHECK(rig.kept() == "Bass in Soft 1");
    }
    SUBCASE("renaming")
    {
        REQUIRE(rig.own.save({{.name = "Lead", .controls = {{"tune", 3.0}}}, "Hard"}).ok());
        test::press(*rig.page, "Rename");
        const auto& message = test::find<juce::Label>(*rig.nameField().getParentComponent(), "");
        rig.nameField().setText("Lead");
        rig.settle();
        CHECK(message.getText() == "Hard already has a sound with this name.");
        CHECK_FALSE(test::buttonNamed(rig.page->titleRow(), "Rename").isEnabled());
        CHECK(rig.kept() == "Bass in Soft 1, Bass in Hard 2, Lead in Hard 3");
    }
}

TEST_CASE("the arrows visit both sounds with one name, also when they are the same")
{
    TwoBasses rig;
    REQUIRE(rig.own.replace(numberIn(rig.own, "Hard"), {bass(1), "Hard"}).ok());
    rig.instrument.load(test::smallPresets().back().sound);
    for (const auto* folder : {"Hard", "Soft"}) { // As the folders stand in the list.
        rig.instrument.loadNext(1);
        CHECK(rig.sound().name == "Bass");
        CHECK(rig.folderInUse() == folder);
    }
    rig.instrument.loadNext(1);
    CHECK(rig.sound().name == "Plain");
}

TEST_CASE("a sound in an opened song belongs to the one with the same settings, also when it changes then")
{
    TwoBasses rig;
    rig.putIntoSong(bass(2));
    CHECK(rig.folderInUse() == "Hard");
    CHECK(rig.shownSoundName() == "Bass");
    rig.turnTuneTo(7);
    CHECK(rig.folderInUse() == "Hard");
    REQUIRE(rig.instrument.saveAs("Bass", {SoundFolder::Kind::own, "Hard"}, numberIn(rig.own, "Hard")).ok());
    CHECK(rig.kept() == "Bass in Soft 1, Bass in Hard 7");
}

TEST_CASE("a sound in an opened song that is like neither counts as changed and never replaces one of them")
{
    TwoBasses rig;
    rig.putIntoSong(bass(5));
    CHECK(rig.folderInUse() == "none");
    CHECK(rig.shownSoundName() == "Bass (changed)");
    CHECK_FALSE(rig.inList("Soft").getToggleState());
    CHECK_FALSE(rig.inList("Hard").getToggleState());
    test::press(*rig.page, "Defaults"); // With one of the person's folders, there would be a button for that.
    CHECK_FALSE(test::buttonNamed(*rig.page, "Delete").isVisible());

    rig.pressSaveAs("Hard");
    CHECK(rig.nameField().getText() == "Bass 2");
    test::press(*rig.page, "Custom 1");
    CHECK(rig.nameField().getText() == "Bass");
    test::press(*rig.page, "Hard");
    test::press(rig.page->titleRow(), "Save");
    CHECK(rig.kept() == "Bass in Soft 1, Bass in Hard 2, Bass 2 in Hard 5");
    CHECK(rig.sound().name == "Bass 2");
}

TEST_CASE("saving a sound replaces the one with its name in the marked folder, and no other")
{
    TwoBasses rig;
    rig.choose("Hard");
    rig.turnTuneTo(7);
    rig.pressSaveAs("Hard");
    CHECK(rig.nameField().getText() == "Bass 2");
    SUBCASE("in its own folder, once somebody has typed it")
    {
        rig.nameField().setText("Bass");
        rig.settle();
        test::letTimeGoBy(600);
        test::press(rig.page->titleRow(), "Replace");
        CHECK(rig.kept() == "Bass in Soft 1, Bass in Hard 7");
    }
    SUBCASE("in a folder without that name")
    {
        test::press(*rig.page, "Custom 1");
        CHECK(rig.nameField().getText() == "Bass");
        test::press(rig.page->titleRow(), "Save");
        CHECK(rig.own.all().size() == 3);
        CHECK(rig.own.all().back().folder.empty());
    }
    SUBCASE("in a folder where another one has it, once somebody has typed it")
    {
        test::press(*rig.page, "Soft");
        CHECK(rig.nameField().getText() == "Bass 2");
        rig.nameField().setText("Bass");
        rig.settle();
        test::letTimeGoBy(600);
        test::press(rig.page->titleRow(), "Replace");
        CHECK(rig.kept() == "Bass in Soft 7, Bass in Hard 2");
    }
    rig.settle();
    CHECK(rig.valueOf("tune") == 7);
    CHECK_FALSE(rig.instrument.differsFromPreset());
}

TEST_CASE("a copy of an instrument belongs to the same one of two sounds with one name")
{
    TwoBasses rig;
    rig.choose("Hard");
    rig.turnTuneTo(7);
    rig.instrument.addCopy();
    rig.settle();
    CHECK(rig.instrument.number().value() == 2);
    CHECK(rig.folderInUse() == "Hard");
    rig.instrument.open(1);
    CHECK(rig.folderInUse() == "Hard");
}

TEST_CASE("undo brings back which of two sounds with one name it was")
{
    TwoBasses rig;
    rig.choose("Soft");
    rig.turnTuneTo(5);
    rig.choose("Hard");
    SUBCASE("before another one was chosen")
    {
        rig.undo();
        CHECK(rig.valueOf("tune") == 5);
        CHECK(rig.folderInUse() == "Soft");
    }
    SUBCASE("before a control was turned")
    {
        rig.turnTuneTo(7);
        rig.turnTuneTo(8);
        rig.undo();
        CHECK(rig.valueOf("tune") == 7);
        CHECK(rig.folderInUse() == "Hard");
    }
    SUBCASE("before it was saved under another name")
    {
        rig.turnTuneTo(7);
        REQUIRE(rig.instrument.saveAs("Lead").ok());
        CHECK(rig.folderInUse().empty());
        rig.undo();
        CHECK(rig.sound().name == "Bass");
        CHECK(rig.folderInUse() == "Hard");
    }
}

TEST_CASE("the colour of an instrument does not hide which of two sounds with one name it is")
{
    TwoBasses rig;
    auto coloured = bass(2);
    coloured.colour = OwnColour{55, 201, 113};
    Song song = rig.app.editor.song();
    song.instruments.front() = coloured;
    REQUIRE(rig.app.workspace.openSong(song).ok());
    rig.settle();
    CHECK(rig.folderInUse() == "Hard");
}
