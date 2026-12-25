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
        test::press(*page, name);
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
        test::wait(600);
        test::press(*page, test::reallyDelete(name));
        settle();
    }

    juce::TextEditor& nameField() { return test::find<juce::TextEditor>(page->titleRow(), "Name of the sound"); }
};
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
            test::press(rig.page->titleRow(), "Save as");
            CHECK(rig.nameField().getText() == "Beta");
            test::wait(600);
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
    press(view, "Edit");
    auto& page = test::find<SynthPage>(view, "Edit instrument");
    auto& field = test::find<juce::TextEditor>(page.titleRow(), "Name of the sound");
    press(page.titleRow(), "Save as");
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
    press(view, "Close");
    test::buttonNamed(view, "Sound: Beta");
    test::buttonNamed(view, "Instrument 1, Beta");

    listChangesByItself("Beta", "Gamma");
    test::buttonNamed(view, "Sound: Gamma");
    test::buttonNamed(view, "Instrument 1, Gamma");
}

TEST_CASE("in an opened song the name decides, and the question before Delete names the sound that goes")
{
    AlfaRig rig;
    const char* keptAfterDelete = nullptr;
    SUBCASE("a copy of the older settings has another name")
    {
        rig.turnTuneTo(2);
        REQUIRE(rig.instrument.saveAs("Alfa", rig.presets.ownNamed("Alfa")).ok());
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
    test::press(rig.page->titleRow(), "Save as");
    CHECK(rig.nameField().getText() == "Alfa");
    test::buttonNamed(rig.page->titleRow(), "Replace");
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

TEST_CASE("the question before Delete fits on its button, and says the whole name to a screen reader")
{
    AlfaRig rig;
    const juce::String name = "A long name that a person gave a bass 12"; // As long as it may be.
    REQUIRE(name.length() == PresetList::longestName);
    REQUIRE(rig.instrument.renamePreset(name).ok());
    rig.settle();
    auto& button = test::buttonNamed(*rig.page, "Delete");
    test::press(*rig.page, "Delete");
    CHECK(button.getButtonText().startsWith(test::reallyDelete("A long").dropLastCharacters(2)));
    CHECK(button.getButtonText().endsWith(test::reallyDelete("12").getLastCharacters(4)));
    const auto widthInside = button.getWidth() - 2 * 6 - look::size::warningSign - look::size::gap;
    const auto nameLine = button.getButtonText().fromLastOccurrenceOf(" ", false, false);
    CHECK(nameLine == button.getButtonText().fromFirstOccurrenceOf("Really delete ", false, false));
    CHECK(juce::GlyphArrangement::getStringWidthInt(look::font::body(), nameLine) <= widthInside);
    CHECK(button.getTooltip().contains(name));
    CHECK_FALSE(rig.offers("Rename")); // The question needs its room.
    rig.choose("Low");
    rig.choose(name.toRawUTF8());
    CHECK(rig.offers("Rename"));
    CHECK(button.getButtonText() == "Delete");
}

TEST_CASE("saving a sound again after it was deleted is no step for Undo")
{
    AlfaRig rig;
    const auto steps = test::undoStepsIn(rig.app.editor);
    rig.deleteSound("Alfa");
    CHECK(rig.presetName() == "none");
    REQUIRE(rig.instrument.saveAs("Alfa").ok());
    CHECK(rig.presetName() == "Alfa");
    CHECK(test::undoStepsIn(rig.app.editor) == steps);
}
