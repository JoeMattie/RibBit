#include "SynthRig.h"
#include "files/SynthRules.h"
#include "songfile/format/SongText.h"

// A person renames a sound and saves another one with the old name. The page may never take the first for the second.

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

    void deleteSound()
    {
        test::press(*page, "Delete");
        test::wait(600);
        test::press(*page, "Really delete?");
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
        CHECK(rig.shownSoundName() == "Alfa");

        SUBCASE("Delete")
        {
            rig.deleteSound();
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
            rig.deleteSound();
            CHECK(rig.kept() == "Beta: 1");
        }
    }
}

TEST_CASE("after its song was opened again, an instrument with the settings of another sound belongs to none")
{
    AlfaRig rig;
    rig.renameToBetaAndUseNameAgain();
    rig.undo(3);
    rig.closeAndOpenSong();
    REQUIRE(rig.sound().name == "Alfa");
    CHECK(rig.valueOf("tune") == 1);
    SUBCASE("as it was opened") {}
    SUBCASE("after a control was turned")
    {
        rig.turnTuneTo(5);
    }
    SUBCASE("in a copy, after a control was turned")
    {
        rig.turnTuneTo(5);
        rig.instrument.addCopy();
        rig.settle();
        REQUIRE(rig.instrument.number().value() == 2);
    }
    CHECK(rig.presetName() == "none");
    CHECK(rig.shownSoundName() == "Alfa (changed)");
    CHECK_FALSE(rig.offers("Delete"));
    CHECK_FALSE(rig.offers("Rename"));
    test::press(rig.page->titleRow(), "Save as");
    CHECK(rig.nameField().getText() == "Alfa 2"); // So Return replaces nothing.
}

TEST_CASE("after its song was opened again, an instrument belongs to the sound with its name in every other case")
{
    AlfaRig rig;
    SUBCASE("the name was used again, and it has the newer sound")
    {
        rig.renameToBetaAndUseNameAgain();
        rig.closeAndOpenSong();
        CHECK(rig.shownSoundName() == "Alfa");
    }
    SUBCASE("no sound has its settings")
    {
        rig.turnTuneTo(5);
        rig.closeAndOpenSong();
        CHECK(rig.shownSoundName() == "Alfa (changed)");
    }
    CHECK(rig.presetName() == "Alfa");
    CHECK(rig.offers("Delete"));

    // Nobody can use the name of a built-in sound again.
    rig.openSongWith({{.name = "Plain", .isDrum = false, .controls = {{"tune", 1.0}}}});
    CHECK(rig.presetName() == "Plain");
}

TEST_CASE("the other instruments of an opened song stay with their sound when its name is used again")
{
    AlfaRig rig;
    rig.openSongWith({alfa(1), alfa(7), alfa(1)});
    SUBCASE("they are looked at afterwards")
    {
        rig.renameToBetaAndUseNameAgain();
        for (const auto slot : {2, 3}) {
            CAPTURE(slot);
            rig.instrument.open(slot);
            CHECK(rig.presetName() == "Beta");
        }
    }
    SUBCASE("one of them is saved with the name")
    {
        rig.instrument.open(3);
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
        CHECK(rig.valueOf("tune") == 7);
        CHECK(rig.presetName() == "Beta");
    }
}

TEST_CASE("saving a sound again after it was deleted is no step for Undo")
{
    AlfaRig rig;
    const auto steps = test::undoStepsIn(rig.app.editor);
    rig.deleteSound();
    CHECK(rig.presetName() == "none");
    REQUIRE(rig.instrument.saveAs("Alfa").ok());
    CHECK(rig.presetName() == "Alfa");
    CHECK(test::undoStepsIn(rig.app.editor) == steps);
}
