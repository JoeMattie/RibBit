#include "SynthRig.h"
#include "files/SynthRules.h"
#include "songfile/format/SongText.h"

// A person renames a sound and saves another one with the old name. As long as the page knows where an instrument came
// from, it never takes one for the other. In an opened song only the name tells, and the page says which sound it
// means.

using namespace iconsequence;
using test::SynthRig;

namespace {
Instrument alfa(double tune)
{
    return {.name = "Alfa", .isDrum = false, .controls = {{"tune", tune}}};
}

// The person's own sound Alfa (tune 1), and an instrument that has it.
struct AlfaRig : SynthRig {
    explicit AlfaRig(bool isInOpenedSong = false)
    {
        REQUIRE(own.save({alfa(1)}).ok());
        openPage(SynthPage::Shows::sounds);
        if (isInOpenedSong)
            openSongWith({alfa(1)});
        else
            choose("Alfa");
        REQUIRE(presetName() == "Alfa");
    }

    void choose(const char* name)
    {
        pressInList(name);
        settle();
    }

    void openSongWith(std::vector<Instrument> instruments)
    {
        auto song = makeNewSong();
        song.instruments = std::move(instruments);
        REQUIRE(app.workspace.openSong(std::move(song)).ok());
        settle();
    }

    void turnTuneTo(double value)
    {
        instrument.set(test::smallTableControl("tune"), value);
        settle();
    }

    void renameToBetaAndUseNameAgain()
    {
        REQUIRE(instrument.renamePreset("Beta").ok());
        turnTuneTo(2);
        REQUIRE(instrument.saveAs("Alfa").ok());
        settle();
        REQUIRE(kept() == "Alfa: 2, Beta: 1");
    }

    void undo(int steps)
    {
        for (int step = 0; step < steps; ++step)
            app.workspace.undo();
        settle();
    }

    void closeAndOpenSong()
    {
        const auto rules = soundRulesOf(test::smallTable());
        const auto text = songToText(app.editor.song(), rules);
        REQUIRE(text.ok());
        REQUIRE(app.workspace.openSong(songFromText(text.value(), rules).value().song).ok());
        settle();
    }

    std::string presetName() const
    {
        const auto preset = instrument.preset();
        return preset ? preset->sound->name : "none";
    }

    // Such as "Alfa: 2, Beta: 1".
    std::string kept() const
    {
        juce::StringArray all;
        for (const auto& preset : own.all())
            all.add(preset.sound.name + ": " +
                    std::to_string(juce::roundToInt(std::get<double>(preset.sound.controls.at("tune")))));
        return all.joinIntoString(", ").toStdString();
    }

    bool offers(const char* button) { return test::buttonNamed(*page, button).isVisible(); }

    // The page has to name the one that goes.
    void deleteSound(const char* name)
    {
        test::press(*page, "Delete");
        test::letTimeGoBy(600);
        test::press(*page, test::reallyDelete(name));
        settle();
    }

    juce::TextEditor& nameField() { return test::find<juce::TextEditor>(page->titleRow(), "Name of the sound"); }
};

// The question before Delete stands there.
juce::Image aboveRenameAndDelete(SynthRig& rig)
{
    const auto& rename = test::buttonNamed(*rig.page, "Rename");
    const auto& edit = test::buttonNamed(*rig.page, "Edit"); // As wide as both.
    return rename.getParentComponent()->createComponentSnapshot(
        edit.getBounds().withTop(0).withBottom(rename.getY()));
}

bool looksTheSame(const juce::Image& one, const juce::Image& other)
{
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return one.getBounds() == other.getBounds();
}
} // namespace

TEST_CASE("Undo goes back to the sound that an instrument had, and every button works on that one")
{
    for (const auto isInOpenedSong : {false, true}) {
        CAPTURE(isInOpenedSong);
        AlfaRig rig{isInOpenedSong};
        rig.renameToBetaAndUseNameAgain();
        rig.undo(3);
        REQUIRE(rig.sound().name == "Alfa");
        CHECK(rig.valueOf("tune") == 1);
        CHECK(rig.presetName() == "Beta");
        CHECK(rig.shownSoundName() == "Beta");

        SUBCASE("Delete")
        {
            rig.deleteSound("Beta");
            CHECK(rig.kept() == "Alfa: 2");
            CHECK(rig.presetName() == "none");
            CHECK(rig.shownSoundName() == "Alfa (changed)");
        }
        SUBCASE("Rename")
        {
            test::press(*rig.page, "Rename");
            CHECK(rig.nameField().getText() == "Beta");
            rig.nameField().setText("Gamma");
            rig.settle();
            test::press(rig.page->titleRow(), "Rename");
            CHECK(rig.kept() == "Alfa: 2, Gamma: 1");
        }
        SUBCASE("Save as")
        {
            rig.turnTuneTo(5);
            rig.pressSaveAs();
            CHECK(rig.nameField().getText() == "Beta 2");
            rig.nameField().setText("Beta");
            rig.settle();
            test::letTimeGoBy(600);
            test::press(rig.page->titleRow(), "Replace");
            CHECK(rig.kept() == "Alfa: 2, Beta: 5");
        }
        SUBCASE("Delete after Redo")
        {
            for (int step = 0; step < 3; ++step)
                rig.app.workspace.redo();
            rig.settle();
            CHECK(rig.presetName() == "Alfa");
            rig.deleteSound("Alfa");
            CHECK(rig.kept() == "Beta: 1");
        }
    }
}

// Every button works on the sound that the list marks, so nothing on the screen may say another name.
TEST_CASE("the page and the strip call an instrument what the list calls its sound")
{
    AppModel model{std::make_unique<juce::PropertySet>()};
    PageView view{model};
    test::Rig::NoPanels panels;
    const auto app = model.contextWith(panels);
    const auto press = [&](juce::Component& parent, const juce::String& name) {
        test::press(parent, name);
        test::deliverMessages();
    };
    press(view, "Instrument Edit");
    auto& page = test::find<SynthPage>(view, "Edit instrument");
    auto& field = test::find<juce::TextEditor>(page.titleRow(), "Name of the sound");
    press(page.titleRow(), "Save as");
    press(page, "Custom 1");
    field.setText("Alfa");
    press(page.titleRow(), "Save");
    const auto listChangesByItself = [&](const char* from, const char* to) { // The drive has refused a name, say.
        REQUIRE(app.ownPresets.rename({from}, to));
        app.ownPresets.changes.sendChangeMessage();
        test::deliverMessages();
    };
    listChangesByItself("Alfa", "Beta");
    REQUIRE(app.editor.song().instruments.front().name == "Alfa");

    test::buttonNamed(page.titleRow(), "Sound: Beta");
    test::buttonNamed(page.titleRow(), "Instrument 1, Beta");
    press(view, "Piano");
    test::buttonNamed(view, "Sound: Beta");
    test::buttonNamed(view, "Instrument 1, Beta");

    listChangesByItself("Beta", "Gamma");
    test::buttonNamed(view, "Sound: Gamma");
    test::buttonNamed(view, "Instrument 1, Gamma");

    press(view, "Sound: Gamma");
    auto& list = test::find<SynthPage>(view, "Edit instrument");
    press(list, "Delete");
    test::letTimeGoBy(600);
    press(list, test::reallyDelete("Gamma"));
    test::buttonNamed(list.titleRow(), "Sound: Alfa"); // What the song calls it, once the list has none for it.
    press(view, "Piano");
    test::buttonNamed(view, "Sound: Alfa");
}

TEST_CASE("in an opened song the name decides, and the question before Delete names the sound that goes")
{
    AlfaRig rig;
    const char* keptAfterDelete = nullptr;
    SUBCASE("a copy of the older settings has another name")
    {
        rig.turnTuneTo(2);
        REQUIRE(rig.instrument.saveAs("Alfa", {SoundFolder::Kind::own}, rig.presets.ownNumber({"Alfa"})).ok());
        REQUIRE(rig.own.save({{.name = "Alfa old", .isDrum = false, .controls = alfa(1).controls}}).ok());
        rig.openSongWith({alfa(1)});
        keptAfterDelete = "Alfa old: 1";
    }
    SUBCASE("the name was used again, and that was undone")
    {
        rig.renameToBetaAndUseNameAgain();
        rig.undo(3);
        rig.closeAndOpenSong();
        keptAfterDelete = "Beta: 1";
    }
    SUBCASE("no sound has its settings")
    {
        rig.turnTuneTo(5);
        rig.closeAndOpenSong();
        keptAfterDelete = "";
    }
    CHECK(rig.sound().name == "Alfa");
    CHECK(rig.presetName() == "Alfa");
    CHECK(rig.shownSoundName() == "Alfa (changed)");
    CHECK(rig.offers("Rename"));
    rig.pressSaveAs();
    CHECK(rig.nameField().getText() == "Alfa 2");
    test::press(rig.page->titleRow(), "Cancel");
    rig.deleteSound("Alfa");
    CHECK(rig.kept() == keptAfterDelete);
}

TEST_CASE("the other instruments of an opened song that have the same sound stay with it")
{
    AlfaRig rig;
    rig.openSongWith({alfa(1), alfa(1)});
    SUBCASE("they are looked at after the name was used again")
    {
        rig.renameToBetaAndUseNameAgain();
        rig.instrument.open(2);
        CHECK(rig.presetName() == "Beta");
    }
    SUBCASE("one of them is saved with the name")
    {
        rig.instrument.open(2);
        REQUIRE(rig.instrument.renamePreset("Beta").ok());
        rig.instrument.open(1);
        rig.turnTuneTo(2);
        REQUIRE(rig.instrument.saveAs("Alfa").ok());
        CHECK(rig.presetName() == "Alfa");
        rig.undo(2);
        CHECK(rig.valueOf("tune") == 1);
        CHECK(rig.presetName() == "Beta");
    }
    SUBCASE("one of them had got another sound, and that is undone")
    {
        rig.instrument.open(2);
        rig.choose("Low");
        rig.instrument.open(1);
        rig.renameToBetaAndUseNameAgain();
        rig.undo(4);
        rig.instrument.open(2);
        CHECK(rig.valueOf("tune") == 1);
        CHECK(rig.presetName() == "Beta");
    }
}

// The second one can come from another sound with this name, and nobody knows.
TEST_CASE("an instrument of an opened song that only has the name does not follow a sound to its new name")
{
    AlfaRig rig;
    rig.openSongWith({alfa(1), alfa(7)});
    rig.instrument.open(2);
    rig.settle();
    REQUIRE(rig.presetName() == "Alfa");
    int undoSteps = 0;
    SUBCASE("as it was opened") {}
    SUBCASE("after a control was turned")
    {
        rig.turnTuneTo(8);
    }
    SUBCASE("in a copy")
    {
        rig.instrument.addCopy();
        rig.settle();
    }
    SUBCASE("after it got another sound, and Undo")
    {
        rig.choose("Low");
        undoSteps = 2;
    }
    const auto slot = rig.instrument.number().value();
    rig.instrument.open(1);
    REQUIRE(rig.instrument.renamePreset("Gamma").ok());
    rig.undo(undoSteps);
    rig.instrument.open(slot);
    rig.settle();
    REQUIRE(rig.sound().name == "Alfa");
    CHECK(rig.presetName() == "none");
    CHECK_FALSE(rig.offers("Delete"));
    CHECK_FALSE(rig.offers("Rename"));
    CHECK(rig.kept() == "Gamma: 1");
}

TEST_CASE("after Rename and Undo, an instrument that only had the name still has the sound that was renamed")
{
    AlfaRig rig;
    rig.openSongWith({alfa(7)});
    REQUIRE(rig.instrument.renamePreset("Gamma").ok());
    rig.undo(1);
    CHECK(rig.sound().name == "Alfa");
    CHECK(rig.presetName() == "Gamma");
    rig.deleteSound("Gamma");
    CHECK(rig.kept().empty());
}

TEST_CASE("the question before Delete says the whole name to a screen reader, and goes away for another sound")
{
    AlfaRig rig;
    const juce::String name = "A long name that a person gave a bass 12"; // As long as it may be.
    REQUIRE(name.length() == PresetList::longestName);
    REQUIRE(rig.instrument.renamePreset(name).ok());
    rig.settle();
    auto& button = test::buttonNamed(*rig.page, "Delete");
    const auto usual = aboveRenameAndDelete(rig);
    test::press(*rig.page, "Delete");
    CHECK(test::nameOf(button) == test::reallyDelete(name));
    CHECK(button.getTooltip().contains(name));
    CHECK_FALSE(looksTheSame(aboveRenameAndDelete(rig), usual));

    rig.choose("Low");
    rig.choose(name.toRawUTF8());
    CHECK(test::nameOf(button) == "Delete");
    CHECK(test::buttonNamed(*rig.page, "Rename").isEnabled());
    CHECK(looksTheSame(aboveRenameAndDelete(rig), usual));
}

// So that nobody takes "Bass 12" for "Bass 13", however long the name is.
TEST_CASE("the question before Delete shows every part of the name")
{
    const auto questionAbout = [](const juce::String& name) {
        AlfaRig rig;
        REQUIRE(rig.instrument.renamePreset(name).ok());
        rig.settle();
        test::press(*rig.page, "Delete");
        return aboveRenameAndDelete(rig);
    };
    for (const auto& name : {juce::String{"A long name that a person gave a bass 12"},
                             juce::String{"ELECTROMECHANICAL INSTRUMENTATION PADS 1"},
                             juce::String{"Donaudampfschifffahrtsgesellschaft12"},
                             juce::String::repeatedString("W", PresetList::longestName)}) {
        CAPTURE(name);
        const auto question = questionAbout(name);
        CHECK(looksTheSame(question, questionAbout(name)));
        for (const auto place : {0, name.length() / 2, name.length() - 1}) {
            CAPTURE(place);
            CHECK_FALSE(looksTheSame(question, questionAbout(name.replaceSection(place, 1, "3"))));
        }
    }
}

TEST_CASE("the question before Delete shows the folder too, and shortens only the name of that")
{
    const auto questionAbout = [](const std::string& name, const std::string& folder) {
        AlfaRig rig;
        REQUIRE(rig.own.save({{.name = name}, folder}).ok());
        rig.settle();
        rig.instrument.load(rig.own.all().back().sound, rig.own.all().back().number);
        rig.settle();
        REQUIRE(rig.instrument.preset()->folder.name == folder);
        test::press(*rig.page, "Delete");
        return aboveRenameAndDelete(rig);
    };
    const std::string longName = "Slow and very wide sounds for an ending1";
    REQUIRE(longName.size() == PresetList::longestName);
    CHECK_FALSE(looksTheSame(questionAbout("Zoom", "Drums"), questionAbout("Zoom", "Pads")));
    CHECK_FALSE(looksTheSame(questionAbout(longName, "Drums"), questionAbout(longName, "Pads")));
    const std::string zName = "Z" + longName.substr(1);
    const auto inLongFolder = questionAbout(zName, longName);
    CHECK_FALSE(looksTheSame(inLongFolder, questionAbout(zName, "Pads")));
    CHECK_FALSE(looksTheSame(inLongFolder, questionAbout(zName.substr(0, zName.size() - 1) + "2", longName)));

    const std::string wide(PresetList::longestName, 'W'); // Twice, that is more than there is room for.
    const auto tooLong = questionAbout(wide, wide);
    CHECK_FALSE(looksTheSame(tooLong, questionAbout(wide.substr(1) + "2", wide)));
    const auto lastRowOf = [](const juce::Image& image) {
        return image.getClippedImage(image.getBounds().removeFromBottom(1));
    };
    CHECK(looksTheSame(lastRowOf(tooLong), lastRowOf(questionAbout("Zoom", "Pads")))); // Nothing goes over the edge.
}

TEST_CASE("Undo after a deleted sound was saved again takes back whose sound it is, and nothing else")
{
    AlfaRig rig;
    const auto steps = test::undoStepsIn(rig.app.editor);
    const auto before = rig.app.editor.song();
    rig.deleteSound("Alfa");
    CHECK(rig.presetName() == "none");
    REQUIRE(rig.instrument.saveAs("Alfa").ok());
    CHECK(rig.presetName() == "Alfa");
    CHECK(test::undoStepsIn(rig.app.editor) == steps + 1);
    CHECK(rig.app.editor.song() == before);
    rig.undo(1);
    CHECK(rig.presetName() == "none"); // Or Save would write older settings over the new file.
    CHECK(rig.kept() == "Alfa: 1");
}
