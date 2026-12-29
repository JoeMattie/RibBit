#include "SynthRig.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/SavedSoundCommands.h"
#include "files/SynthRules.h"
#include "songfile/format/SongText.h"
#include "synth/ToText.h"

using namespace iconsequence;
using test::SynthRig;

namespace {
Instrument named(const std::string& name, double tune = 1)
{
    return {.name = name, .isDrum = false, .controls = {{"tune", tune}}};
}

double tuneOf(const Instrument& sound)
{
    const auto found = sound.controls.find("tune");
    return found == sound.controls.end() ? 0 : std::get<double>(found->second);
}

std::vector<juce::Viewport*> listsIn(juce::Component& page)
{
    std::vector<juce::Viewport*> all;
    for (auto* child : page.getChildren()) {
        if (!child->isVisible())
            continue;
        if (auto* list = dynamic_cast<juce::Viewport*>(child))
            all.push_back(list);
        else
            std::ranges::copy(listsIn(*child), std::back_inserter(all));
    }
    return all;
}

// The list of sounds, on the first instrument of a song with "Plain", "Low" and "Thud" from Defaults.
struct SongRig : SynthRig {
    explicit SongRig(const std::vector<Instrument>& saved = {})
    {
        auto song = makeNewSong();
        song.instruments.clear();
        for (const auto& preset : test::smallPresets())
            song.instruments.push_back(preset.sound);
        song.savedSounds = saved;
        openSong(std::move(song));
        openPage(SynthPage::Shows::sounds);
        settle();
    }

    void openSong(Song song)
    {
        REQUIRE(app.workspace.openSong(std::move(song)).ok());
        settle();
    }
    // As after the app was closed and started again.
    void openAgain()
    {
        const auto rules = soundRulesOf(test::smallTable());
        openSong(songFromText(songToText(app.editor.song(), rules).value(), rules).value().song);
    }

    void pressHere(const juce::String& name)
    {
        test::press(*page, name);
        settle();
    }
    void turn(double tune)
    {
        instrument.set(test::smallTableControl("tune"), tune);
        settle();
    }
    void pressInTitle(const juce::String& name)
    {
        test::press(page->titleRow(), name);
        settle();
    }
    void replaceOnceWarned()
    {
        test::letTimeGoBy(600);
        pressInTitle("Replace");
    }
    void type(const juce::String& name)
    {
        nameField().setText(name);
        settle();
    }
    void undo()
    {
        app.workspace.undo();
        settle();
    }

    juce::TextEditor& nameField() { return test::find<juce::TextEditor>(page->titleRow(), "Name of the sound"); }
    bool isNaming() { return nameField().getParentComponent()->isVisible(); }
    juce::String said()
    {
        for (auto* child : nameField().getParentComponent()->getChildren())
            if (auto* label = dynamic_cast<juce::Label*>(child))
                return label->getText();
        return {};
    }

    // The marked ones have a star, such as "1 Plain*, 2 Low".
    juce::String namesIn(size_t list)
    {
        const auto lists = listsIn(*page);
        if (list >= lists.size())
            return "no list";
        juce::StringArray names;
        for (auto* child : lists[list]->getViewedComponent()->getChildren())
            if (auto* button = dynamic_cast<juce::Button*>(child))
                names.add(button->getButtonText() + (button->getToggleState() ? "*" : ""));
        return names.joinIntoString(", ");
    }
    juce::String folders() { return namesIn(0); }
    juce::String saved() { return namesIn(1); }
    juce::String inUse() { return namesIn(2); }

    const std::vector<Instrument>& savedSounds() const { return app.editor.song().savedSounds; }
    const Instrument& instrumentAt(size_t number) const { return app.editor.song().instruments.at(number - 1); }
    int undoSteps() { return test::undoStepsIn(app.editor); }
};
} // namespace

TEST_CASE("This song has a line for each instrument, and the sounds that somebody saved in it")
{
    SongRig rig{{named("Zap"), named("Bass")}};
    CHECK(rig.folders() == "This song, Defaults*, Custom 1");
    CHECK(rig.inUse() == "no list");
    rig.pressHere("This song");
    CHECK(rig.folders() == "This song*, Defaults, Custom 1");
    CHECK(rig.inUse() == "1 Plain*, 2 Low, 3 Thud");
    CHECK(rig.saved() == "Zap, Bass"); // In the order in which they were saved.
    rig.pressHere("Defaults");
    CHECK(rig.inUse() == "no list");
}

TEST_CASE("a line under In use gives the open instrument a copy of that sound, and This song stays open")
{
    SongRig rig;
    rig.pressHere("This song");
    rig.instrument.open(2);
    rig.instrument.set(test::smallTableControl("tune"), 7);
    rig.instrument.open(1);
    rig.settle();
    const auto theirs = rig.instrumentAt(2);
    const auto steps = rig.undoSteps();

    rig.pressHere("Instrument 2: Low");
    CHECK(rig.inUse() == "1 Low*, 2 Low, 3 Thud");
    CHECK(rig.instrumentAt(1) == theirs);
    CHECK(rig.shownSoundName() == "Low (changed)");
    CHECK(rig.folders() == "This song*, Defaults, Custom 1");
    CHECK(rig.undoSteps() == steps + 1);

    rig.pressHere("Instrument 2: Low"); // It has that sound by now.
    rig.pressHere("Instrument 1: Low");
    CHECK(rig.undoSteps() == steps + 1);

    rig.instrument.set(test::smallTableControl("tune"), 3);
    rig.settle();
    CHECK(rig.instrumentAt(2) == theirs);
    rig.undo();
    rig.undo();
    CHECK(rig.inUse() == "1 Plain*, 2 Low, 3 Thud");
}

TEST_CASE("a line under In use can give a new instrument its sound")
{
    SongRig rig{{named("Zap", 5)}};
    rig.instrument.open(4);
    rig.settle();
    REQUIRE(rig.instrument.isEmptySlot());
    rig.pressHere("This song");
    rig.pressHere("Instrument 3: Thud");
    CHECK(rig.inUse() == "1 Plain, 2 Low, 3 Thud, 4 Thud*");
    CHECK(rig.instrumentAt(4) == rig.instrumentAt(3));
}

TEST_CASE("a sound under Saved is copied into the instrument, and stays as it was saved")
{
    SongRig rig{{named("Zap", 5)}};
    rig.pressHere("This song");
    const auto steps = rig.undoSteps();
    rig.pressHere("Zap");
    CHECK(rig.saved() == "Zap*");
    CHECK(rig.inUse() == "1 Zap*, 2 Low, 3 Thud");
    CHECK(rig.undoSteps() == steps + 1);
    rig.instrument.set(test::smallTableControl("tune"), 9);
    rig.settle();
    CHECK(rig.shownSoundName() == "Zap (changed)");
    CHECK(tuneOf(rig.savedSounds().front()) == 5);
    rig.pressHere("Zap");
    CHECK(tuneOf(rig.sound()) == 5);
}

TEST_CASE("Save as goes into This song unless an own folder is open, with the next number, and is one Undo step")
{
    SongRig rig;
    const auto before = rig.app.editor.song();
    const auto steps = rig.undoSteps();
    rig.pressInTitle("Save as");
    CHECK(rig.folders() == "This song*, Defaults, Custom 1");
    CHECK(rig.nameField().getText() == "Plain 1");
    CHECK(rig.said() == "Goes into This song.");
    rig.pressInTitle("Save");
    CHECK_FALSE(rig.isNaming());
    CHECK(rig.saved() == "Plain 1*");
    CHECK(rig.inUse() == "1 Plain 1*, 2 Low, 3 Thud");
    CHECK(rig.undoSteps() == steps + 1);
    CHECK(rig.app.editor.hasUnsavedChanges());
    CHECK(rig.own.all().empty());

    rig.pressInTitle("Save as");
    rig.pressHere("Custom 1");
    CHECK(rig.nameField().getText() == "Plain 1");
    rig.pressInTitle("Save");
    REQUIRE(rig.own.all().size() == 1);
    CHECK(rig.savedSounds().size() == 1);

    rig.pressInTitle("Save as"); // The one in Custom 1 is on the page now, and so is its folder.
    CHECK(rig.folders() == "This song, Defaults, Custom 1*");
    rig.pressHere("This song");
    CHECK(rig.nameField().getText() == "Plain 2");
    rig.pressInTitle("Save");
    CHECK(rig.saved() == "Plain 1, Plain 2*");

    while (rig.undoSteps() > steps)
        rig.undo();
    CHECK(rig.app.editor.song() == before);
    CHECK(rig.shownSoundName() == "Plain");
    CHECK(rig.own.all().size() == 1); // A folder is not a part of the song.
}

TEST_CASE("a name that This song has already is only replaced after a warning, and Undo brings the old one back")
{
    SongRig rig{{named("Zap", 5), named("Bass", 6)}};
    rig.instrument.set(test::smallTableControl("tune"), 9);
    rig.settle();
    rig.pressInTitle("Save as");
    rig.type("zap"); // Capitals do not count.
    CHECK(rig.said().startsWith("This folder already has a sound with this name."));
    rig.pressInTitle("Replace"); // Too early to have read it.
    CHECK(rig.isNaming());
    CHECK(tuneOf(rig.savedSounds().front()) == 5);
    const auto steps = rig.undoSteps();
    rig.replaceOnceWarned();
    CHECK(rig.saved() == "zap*, Bass");
    CHECK(tuneOf(rig.savedSounds().front()) == 9);
    CHECK(rig.undoSteps() == steps + 1);
    rig.undo();
    CHECK(rig.saved() == "Zap, Bass");
    CHECK(tuneOf(rig.savedSounds().front()) == 5);
    CHECK(rig.shownSoundName() == "Plain (changed)");
}

TEST_CASE("an instrument whose saved sound is replaced keeps its own, and counts as changed")
{
    SongRig rig{{named("Zap", 5)}};
    rig.pressHere("This song");
    rig.pressHere("Zap");
    rig.instrument.open(2);
    rig.settle();
    rig.pressInTitle("Save as");
    rig.type("Zap");
    rig.replaceOnceWarned();
    rig.instrument.open(1);
    rig.settle();
    CHECK(tuneOf(rig.instrumentAt(1)) == 5);
    CHECK(rig.shownSoundName() == "Zap (changed)");
    CHECK(rig.saved() == "Zap*");
}

TEST_CASE("a saved sound gets another name together with the open instrument, in one Undo step")
{
    SongRig rig{{named("Zap", 5), named("Bass", 6)}};
    rig.pressHere("This song");
    rig.pressHere("Zap");
    const auto steps = rig.undoSteps();
    rig.pressHere("Rename");
    REQUIRE(rig.isNaming());
    CHECK(rig.said() == juce::String::fromUTF8("Renames “Zap” in This song."));
    rig.type("BASS");
    CHECK(rig.said() == "This song already has a sound with this name.");
    CHECK_FALSE(rig.inTitle("Rename").isEnabled());
    rig.type("Buzz");
    rig.pressInTitle("Rename");
    CHECK_FALSE(rig.isNaming());
    CHECK(rig.saved() == "Buzz*, Bass");
    CHECK(rig.sound().name == "Buzz");
    CHECK(rig.undoSteps() == steps + 1);
    rig.undo();
    CHECK(rig.saved() == "Zap*, Bass");
    CHECK(rig.sound().name == "Zap");
}

TEST_CASE("Rename takes the unchanged name also when another saved sound differs from it only in capitals")
{
    SongRig rig{{named("Bass", 5), named("bass", 6)}};
    rig.pressHere("This song");
    rig.pressHere("bass");
    CHECK(rig.saved() == "Bass, bass*");
    const auto before = rig.app.editor.song();
    rig.pressHere("Rename");
    REQUIRE(rig.nameField().getText() == "bass");
    rig.pressInTitle("Rename");
    CHECK_FALSE(rig.isNaming());
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("Delete takes a sound out of Saved after a question, and no instrument changes")
{
    SongRig rig{{named("Zap", 5), named("Bass", 6)}};
    rig.pressHere("This song");
    CHECK_FALSE(test::buttonNamed(*rig.page, "Delete").isVisible()); // Plain is one of Defaults.
    rig.pressHere("Zap");
    const auto instruments = rig.app.editor.song().instruments;
    const auto steps = rig.undoSteps();
    rig.pressHere("Delete");
    CHECK(rig.savedSounds().size() == 2);
    test::letTimeGoBy(600);
    rig.pressHere(test::reallyDelete("Zap", "This song"));
    CHECK(rig.saved() == "Bass");
    CHECK(rig.app.editor.song().instruments == instruments);
    CHECK(rig.shownSoundName() == "Zap");
    CHECK(rig.undoSteps() == steps + 1);
    rig.undo();
    CHECK(rig.saved() == "Zap*, Bass");
}

TEST_CASE("with 200 saved sounds, the line for the name says that there is no room, and nothing changes")
{
    std::vector<Instrument> many;
    for (int index = 1; index <= static_cast<int>(mostSavedSounds); ++index)
        many.push_back(named("Zap " + std::to_string(index)));
    SongRig rig{many};
    const auto before = rig.app.editor.song();
    rig.pressInTitle("Save as");
    rig.pressInTitle("Save");
    CHECK(rig.isNaming());
    CHECK(rig.said().contains("200 saved sounds"));
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("a sound from another computer opens This song, because no other folder has it")
{
    SongRig rig;
    auto song = rig.app.editor.song();
    song.instruments = {named("Night bus", 4)};
    rig.closePage();
    rig.openSong(std::move(song));
    rig.openPage(SynthPage::Shows::sounds);
    rig.settle();
    CHECK(rig.folders() == "This song*, Defaults, Custom 1");
    CHECK(rig.inUse() == "1 Night bus*");
}

TEST_CASE("a new song opens Defaults, because nobody has chosen a sound for it yet")
{
    SongRig rig;
    rig.closePage();
    rig.openSong(makeNewSong());
    rig.openPage(SynthPage::Shows::sounds);
    rig.settle();
    CHECK(rig.folders() == "This song, Defaults*, Custom 1");
    rig.instrument.set(test::smallTableControl("tune"), 3);
    rig.closePage();
    rig.openPage(SynthPage::Shows::sounds);
    rig.settle();
    CHECK(rig.folders() == "This song*, Defaults, Custom 1");
}

TEST_CASE("a song takes a default, a saved sound and one from an own folder to a computer that has none of them")
{
    SongRig here;
    REQUIRE(here.own.save({named("Night bus", 4), "Bass"}).ok());
    here.instrument.open(2);
    here.settle();
    here.instrument.set(test::smallTableControl("tune"), 8);
    here.pressInTitle("Save as");
    here.pressInTitle("Save");
    here.instrument.open(3);
    here.instrument.load(here.own.all().front().sound, here.own.all().front().number);
    here.settle();
    const auto rules = soundRulesOf(test::smallTable());
    const auto file = songToText(here.app.editor.song(), rules).value();

    SongRig there;
    there.openSong(songFromText(file, rules).value().song);
    there.pressHere("This song");
    CHECK(there.folders() == "This song*, Defaults, Custom 1");
    CHECK(there.inUse() == "1 Plain*, 2 Low 1, 3 Night bus");
    CHECK(there.saved() == "Low 1");
    CHECK(songToText(there.app.editor.song(), rules).value() == file);
}

TEST_CASE("a sound with drawn waves in oscillators 1 and 2 stays under Saved when no instrument has it any more")
{
    const DrawnWave hills{"Hills", {0, 5'000, 10'000, -10'000, 0}}, steps{"Steps", {-10'000, -10'000, 10'000}};
    const auto rules = soundRulesOf(controlTable());
    std::string file;
    {
        SynthRig here{controlTable(), builtInPresets()};
        auto song = here.app.editor.song();
        auto& sound = song.instruments.front();
        sound.controls = {{"waveform", "drawn"}, {"drawn_wave", hills}};
        sound.otherOscillators[0] = {
            {std::string{oscillatorSwitch}, std::string{oscillatorIsOn}}, {"waveform", "drawn"}, {"drawn_wave", steps}};
        REQUIRE(here.app.workspace.openSong(std::move(song)).ok());
        here.settle();
        REQUIRE(here.instrument.saveAs("Two waves", {SoundFolder::Kind::song}).ok());
        here.instrument.load(builtInPresets().front().sound);
        file = songToText(here.app.editor.song(), rules).value();
    }
    SynthRig there{controlTable(), builtInPresets()};
    REQUIRE(there.app.workspace.openSong(songFromText(file, rules).value().song).ok());
    there.settle();
    REQUIRE(drawnWaveIn(there.sound().controls) == nullptr);
    there.openPage(SynthPage::Shows::sounds);
    there.settle();
    for (const auto* button : {"This song", "Two waves"}) {
        test::press(*there.page, button);
        there.settle();
    }
    const auto *first = drawnWaveIn(settingsOf(there.sound(), 0)), *second = drawnWaveIn(settingsOf(there.sound(), 1));
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    CHECK(*first == hills);
    CHECK(*second == steps);
}

TEST_CASE("the person's own waves are not among the sounds of the song")
{
    SynthRig rig{controlTable(), builtInPresets()};
    REQUIRE(rig.own.save(asOwnWave({"Hills", {0, 10'000, 0}})).ok());
    CHECK(rig.presets.soundsIn({SoundFolder::Kind::song}).empty());
    CHECK(rig.presets.allNamed("Hills").empty());
}

TEST_CASE("after a song was opened again, a sound under Saved counts before one with its name in a folder")
{
    SongRig rig{{named("Zap", 5)}};
    REQUIRE(rig.own.save({named("Zap", 6)}).ok());
    rig.pressHere("This song");
    rig.pressHere("Zap");
    SUBCASE("as it was saved") {}
    SUBCASE("and also when somebody has changed the instrument")
    {
        rig.instrument.set(test::smallTableControl("tune"), 9);
    }
    rig.openAgain();
    REQUIRE(rig.instrument.preset());
    CHECK(rig.instrument.preset()->folder == SoundFolder{SoundFolder::Kind::song});
}

TEST_CASE("after a song was opened again, an instrument with exactly the settings of an own sound belongs to that one")
{
    SongRig rig{{named("Zap", 5)}};
    REQUIRE(rig.own.save({named("Zap", 6)}).ok());
    rig.instrument.load(rig.own.all().front().sound, rig.own.all().front().number);
    rig.openAgain();
    REQUIRE(rig.instrument.preset());
    CHECK(rig.instrument.preset()->isOwn());
}

TEST_CASE("Undo after saving under the name of an own sound brings back that own sound")
{
    SongRig rig;
    REQUIRE(rig.own.save({named("Zap", 6), "Bass"}).ok());
    REQUIRE(rig.own.save({named("Zap", 7), "Drums"}).ok());
    rig.instrument.load(rig.own.all()[1].sound, rig.own.all()[1].number);
    rig.instrument.set(test::smallTableControl("tune"), 9);
    rig.settle();
    REQUIRE(rig.instrument.preset()->folder.name == "Drums");
    rig.pressInTitle("Save as");
    rig.pressHere("This song");
    CHECK(rig.nameField().getText() == "Zap"); // That name is free in the song.
    rig.pressInTitle("Save");
    REQUIRE(rig.instrument.preset()->folder.kind == SoundFolder::Kind::song);
    rig.undo();
    REQUIRE(rig.instrument.preset());
    CHECK(rig.instrument.preset()->folder.name == "Drums");
    CHECK(rig.shownSoundName() == "Zap (changed)");
}

TEST_CASE("Undo while a name is typed takes back the warning about a sound that the song no longer has")
{
    SongRig rig;
    rig.instrument.open(2);
    rig.settle();
    rig.pressInTitle("Save as");
    rig.type("Zap");
    rig.pressInTitle("Save");
    rig.instrument.open(1);
    rig.settle();
    rig.pressInTitle("Save as");
    rig.type("Zap");
    test::buttonNamed(rig.page->titleRow(), "Replace");
    rig.undo();
    REQUIRE(rig.isNaming());
    test::buttonNamed(rig.page->titleRow(), "Save");
    CHECK(rig.said() == "Goes into This song.");
}

TEST_CASE("the arrows go through the saved sounds too, before those of Defaults")
{
    SongRig rig{{named("Zap", 5), named("Bass", 6)}};
    rig.pressInTitle("Previous sound");
    CHECK(rig.shownSoundName() == "Bass");
    rig.pressInTitle("Previous sound");
    CHECK(rig.shownSoundName() == "Zap");
    rig.pressInTitle("Next sound");
    rig.pressInTitle("Next sound");
    CHECK(rig.shownSoundName() == "Plain");
}

TEST_CASE("an own folder that is called This song is told apart from the one of the song")
{
    SongRig rig{{named("Zap", 5)}};
    REQUIRE(rig.own.save({named("Deep", 6), "This Song"}).ok());
    rig.own.changes.sendChangeMessage();
    rig.settle();
    CHECK(rig.folders() == "This song, Defaults*, Custom 1, This Song (yours)");
    rig.pressHere("This Song (yours)");
    CHECK(rig.saved() == "Deep");
    CHECK(rig.inUse() == "no list");
    rig.pressInTitle("Save as");
    CHECK(rig.folders() == "This song, Defaults, Custom 1, This Song (yours)*");
    rig.pressHere("This song");
    CHECK(rig.folders() == "This song*, Defaults, Custom 1, This Song (yours)");
    rig.pressHere("This Song (yours)");
    CHECK(rig.said().isNotEmpty());
    rig.pressInTitle("Save");
    CHECK(rig.savedSounds().size() == 1);
    CHECK(rig.own.all().size() == 2);
}

TEST_CASE("New folder cannot have the name of This song")
{
    SongRig rig;
    rig.pressHere("New folder");
    auto& name = test::find<juce::TextEditor>(rig.page->titleRow(), "Name of the folder");
    name.setText("this song");
    rig.settle();
    CHECK_FALSE(test::buttonNamed(*name.getParentComponent(), "Create").isEnabled());
}

TEST_CASE("the button Save keeps a sound from Defaults with a number, without a question")
{
    SongRig rig;
    const test::Ear ear{rig.app.workspace};
    rig.pressHere("This song");
    CHECK_FALSE(rig.inTitle("Save sound").isEnabled()); // Nobody has changed it.
    rig.turn(7);
    const auto steps = rig.undoSteps();
    rig.pressInTitle("Save sound");
    CHECK_FALSE(rig.isNaming());
    CHECK(rig.saved() == "Plain 1*");
    CHECK(rig.inUse() == "1 Plain 1*, 2 Low, 3 Thud");
    CHECK(ear.message == juce::String::fromUTF8("Saved “Plain 1” in This song."));
    CHECK(rig.undoSteps() == steps + 1);
    CHECK_FALSE(rig.inTitle("Save sound").isEnabled());

    rig.pressHere("Defaults");
    rig.pressHere("Plain");
    CHECK_FALSE(rig.inTitle("Save sound").isEnabled());
    rig.turn(8);
    rig.pressInTitle("Save sound");
    rig.pressHere("This song");
    CHECK(rig.saved() == "Plain 1, Plain 2*");
}

TEST_CASE("the button Save puts a changed sound in the place of its version in the song, and Undo brings that back")
{
    SongRig rig{{named("Zap", 5), named("Bass", 6)}};
    rig.pressHere("This song");
    rig.pressHere("Zap");
    CHECK_FALSE(rig.inTitle("Save sound").isEnabled());
    SUBCASE("somebody has chosen it") {}
    SUBCASE("somebody has clicked on it after the song was opened again") // Before that, Save asks.
    {
        rig.openAgain();
        rig.pressHere("This song");
        rig.pressHere("Zap");
    }
    SUBCASE("somebody has saved it there")
    {
        rig.turn(7);
        rig.pressInTitle("Save sound");
        rig.undo();
        rig.app.workspace.redo();
        rig.settle();
        rig.turn(5);
        rig.pressInTitle("Save sound");
    }
    SUBCASE("it is a copy of such an instrument")
    {
        rig.turn(7);
        rig.instrument.addCopy();
        rig.settle();
    }
    rig.turn(9);
    const auto steps = rig.undoSteps();
    CHECK(rig.shownSoundName() == "Zap (changed)");
    rig.pressInTitle("Save sound");
    CHECK(rig.saved() == "Zap*, Bass");
    CHECK(tuneOf(rig.savedSounds()[0]) == 9);
    CHECK(rig.shownSoundName() == "Zap");
    CHECK_FALSE(rig.inTitle("Save sound").isEnabled());
    CHECK(rig.undoSteps() == steps + 1);
    rig.undo();
    CHECK(tuneOf(rig.savedSounds()[0]) == 5);
    CHECK(tuneOf(rig.sound()) == 9);
    CHECK(rig.shownSoundName() == "Zap (changed)");
    CHECK(rig.inTitle("Save sound").isEnabled());
}

TEST_CASE("a wave that is drawn anew makes a saved sound another one, until the button Save keeps the new drawing")
{
    const DrawnWave hills{"Hills", {0, 10'000, 0}}, valleys{"Hills", {0, -10'000, 0}};
    SynthRig rig{controlTable(), builtInPresets()};
    const auto put = [&](const char* id, const ControlValue& value) {
        REQUIRE(rig.app.workspace.change(setInstrumentControl(rig.instrument.number(), id, value)));
    };
    put("waveform", "drawn");
    put("drawn_wave", hills);
    const auto save = [&] {
        juce::String whereItIs;
        rig.instrument.save([&](const auto& answer) { whereItIs = answer.whereItIs; });
        return whereItIs.isNotEmpty();
    };
    REQUIRE(save());
    CHECK_FALSE(rig.instrument.differsFromPreset());

    put("drawn_wave", valleys);
    CHECK(rig.instrument.differsFromPreset());
    REQUIRE(save());
    CHECK_FALSE(rig.instrument.differsFromPreset());
    const auto& saved = rig.app.editor.song().savedSounds;
    REQUIRE(saved.size() == 1);
    REQUIRE(drawnWaveIn(saved.front().controls) != nullptr);
    CHECK(*drawnWaveIn(saved.front().controls) == valleys);
}

namespace {
// An own sound in the folder Drums, and a song in which the first instrument has that name.
struct OwnRig : SongRig {
    explicit OwnRig(const Instrument& inFolder, const char* folder = "Drums")
    {
        REQUIRE(own.save({inFolder, folder}).ok());
        number = own.all().front().number;
        own.changes.sendChangeMessage(); // As when the files have been read.
        settle();
    }

    void openSongWith(const Instrument& first)
    {
        auto song = app.editor.song();
        song.instruments.front() = first;
        song.instruments.front().sound = Identity();
        openSong(std::move(song));
    }

    double tuneInFolder(size_t index = 0) const { return tuneOf(own.all().at(index).sound); }
    void save() { pressInTitle("Save sound"); }

    OwnPresetNumber number = 0;
    test::Ear ear{app.workspace};
};

const juce::String mayBeAnother = " may be another sound.";           // Nobody has said that it is this one.
const juce::String hasChanged = " has changed, or is another sound."; // It is this one, but not as it was.
} // namespace

TEST_CASE("the button Save writes a sound over the own one that it came from, and nothing else changes")
{
    OwnRig rig{named("Zap", 6)};
    REQUIRE(rig.own.save({named("Zap", 7), "Bells"}).ok()); // Another one with that name.
    SUBCASE("somebody has chosen it")
    {
        rig.pressHere("Drums");
        rig.pressHere("Zap");
    }
    SUBCASE("somebody has saved it there")
    {
        rig.instrument.set(test::smallTableControl("tune"), 5);
        REQUIRE(rig.instrument.saveAs("Zap", {SoundFolder::Kind::own, "Drums"}, SoundId{rig.number}).ok());
        rig.settle();
    }
    SUBCASE("somebody has chosen it in an opened song, where it was marked already")
    {
        rig.openSongWith(named("Zap", 3));
        rig.turn(6);
        const auto steps = rig.undoSteps();
        rig.pressHere("Drums");
        rig.pressHere("Zap");
        CHECK(rig.undoSteps() == steps + 1); // Undo takes only the choice back.
    }
    SUBCASE("it is a copy of such an instrument")
    {
        rig.pressHere("Drums");
        rig.pressHere("Zap");
        rig.turn(4);
        rig.instrument.addCopy();
        rig.settle();
    }
    SUBCASE("it has been chosen from In use")
    {
        rig.pressHere("Drums");
        rig.pressHere("Zap");
        rig.turn(4);
        rig.instrument.open(2);
        rig.settle();
        rig.instrument.loadFrom(InstrumentNumber{1});
        rig.settle();
    }
    rig.turn(9);
    REQUIRE(rig.shownSoundName() == "Zap (changed)");
    const auto steps = rig.undoSteps();
    const auto before = rig.app.editor.song();
    rig.save();
    CHECK_FALSE(rig.isNaming());
    CHECK(rig.ear.message == juce::String::fromUTF8("Saved “Zap” in Drums."));
    CHECK(rig.shownSoundName() == "Zap");
    CHECK_FALSE(rig.inTitle("Save sound").isEnabled());
    CHECK(rig.undoSteps() == steps); // The song stays as it is, and Undo brings no file back.
    CHECK(rig.app.editor.song() == before);
    REQUIRE(rig.own.all().size() == 2);
    for (const auto& sound : rig.own.all())
        CHECK(tuneOf(sound.sound) == (sound.folder == "Drums" ? 9 : 7));
}

TEST_CASE("the button Save never writes over an own sound that only has the same name")
{
    OwnRig rig{named("Zap", 6)};
    juce::String name = "Zap", why = mayBeAnother;
    double there = 6;
    SUBCASE("in an opened song, also with the same settings")
    {
        rig.openSongWith(named("Zap", 6));
        rig.turn(3);
    }
    SUBCASE("in a song from somebody else")
    {
        rig.openSongWith(named("Zap", 3));
    }
    SUBCASE("in a song that was saved after a change")
    {
        rig.pressHere("Drums");
        rig.pressHere("Zap");
        rig.turn(3);
        rig.openAgain();
    }
    SUBCASE("also when the settings were the same for a moment")
    {
        rig.openSongWith(named("Zap", 3));
        rig.turn(6);
        REQUIRE(rig.shownSoundName() == "Zap");
        rig.instrument.addCopy();
        rig.settle();
        rig.turn(3);
    }
    SUBCASE("when something else has changed that one, and the list shows it")
    {
        rig.pressHere("Drums");
        rig.pressHere("Zap");
        rig.turn(3);
        REQUIRE(rig.own.replace(rig.number, {named("Zap", 8), "Drums"}).ok());
        rig.own.changes.sendChangeMessage();
        rig.settle();
        there = 8;
        why = hasChanged;
    }
    SUBCASE("also after somebody has given the own one another name")
    {
        rig.openSongWith(named("Zap", 3));
        REQUIRE(rig.instrument.renamePreset("Zip").ok());
        rig.settle();
        name = "Zip";
    }
    SUBCASE("in a copy of the instrument")
    {
        rig.openSongWith(named("Zap", 3));
        rig.instrument.addCopy();
        rig.settle();
    }
    const auto before = rig.app.editor.song();
    rig.save();
    CHECK(rig.tuneInFolder() == there);
    CHECK(rig.app.editor.song() == before);
    CHECK(rig.ear.message.startsWith(juce::String::fromUTF8("“") + name + juce::String::fromUTF8("” in Drums") + why));

    // Save as is open, with this folder and name.
    REQUIRE(rig.isNaming());
    CHECK(rig.nameField().getText() == name);
    CHECK(rig.said().contains("This replaces it."));
    CHECK(rig.folders().contains("Drums*"));
    rig.pressInTitle("Replace"); // At once. It could be the end of a double click.
    CHECK(rig.tuneInFolder() == there);
    rig.replaceOnceWarned();
    CHECK_FALSE(rig.isNaming());
    CHECK(rig.tuneInFolder() == 3);
    CHECK(rig.ear.message == juce::String::fromUTF8("Saved “") + name + juce::String::fromUTF8("” in Drums."));

    rig.turn(2); // Now it is known to be this one.
    rig.save();
    CHECK_FALSE(rig.isNaming());
    CHECK(rig.tuneInFolder() == 2);
}

TEST_CASE("the button Save never replaces a sound of the song that is not the version that the instrument came from")
{
    OwnRig rig{named("Bass", 6)};
    juce::String name = "Bass", why = mayBeAnother;
    const auto saveInSongAs = [&](const char* wanted) {
        REQUIRE(rig.instrument.saveAs(wanted, {SoundFolder::Kind::song}).ok());
        rig.settle();
    };
    const auto openInstrument = [&](int number) {
        rig.instrument.open(number);
        rig.settle();
    };
    SUBCASE("it has the name of a default that somebody has changed")
    {
        name = "Plain";
        openInstrument(2);
        saveInSongAs("Plain");
        openInstrument(1);
        rig.turn(3);
        rig.openAgain();
    }
    SUBCASE("it has the name of an own sound that somebody has changed")
    {
        openInstrument(2);
        saveInSongAs("Bass");
        openInstrument(1);
        rig.pressHere("Drums");
        rig.pressHere("Bass");
        rig.turn(3);
        rig.openAgain();
    }
    SUBCASE("another instrument from the same own sound has been saved there")
    {
        for (const int number : {2, 1}) {
            openInstrument(number);
            rig.pressHere("Drums");
            rig.pressHere("Bass");
        }
        openInstrument(2);
        saveInSongAs("Bass");
        openInstrument(1);
        rig.turn(3);
        rig.openAgain();
    }
    SUBCASE("the song is from somebody else")
    {
        auto song = rig.app.editor.song();
        song.savedSounds = {named("Bass", 5)};
        song.instruments.front() = named("Bass", 3);
        rig.openSong(song);
        SUBCASE("as it was opened") {}
        SUBCASE("in a copy of the instrument")
        {
            rig.instrument.addCopy();
            rig.settle();
        }
        SUBCASE("in an instrument that got the sound from In use")
        {
            openInstrument(2);
            rig.instrument.loadFrom(InstrumentNumber{1});
            rig.settle();
        }
        SUBCASE("after Undo of a Replace that the person had agreed to")
        {
            rig.save();
            rig.replaceOnceWarned();
            REQUIRE(tuneOf(rig.savedSounds().front()) == 3);
            rig.undo(); // The answer is taken back too.
        }
        SUBCASE("when the settings were the same for a moment")
        {
            rig.turn(5);
            REQUIRE(rig.shownSoundName() == "Bass");
            rig.turn(3);
        }
    }
    SUBCASE("somebody has changed the instrument before the song was closed")
    {
        saveInSongAs("Bass");
        rig.turn(3);
        rig.openAgain();
    }
    SUBCASE("another instrument has saved its changes there")
    {
        saveInSongAs("Bass");
        rig.instrument.addCopy();
        rig.settle();
        rig.turn(7);
        rig.save();
        openInstrument(1);
        rig.turn(3);
        why = hasChanged;
    }
    REQUIRE(rig.shownSoundName() == name + " (changed)");
    const auto before = rig.app.editor.song();
    REQUIRE(before.savedSounds.size() == 1);
    REQUIRE(tuneOf(before.savedSounds.front()) != 3);
    rig.save();
    CHECK(rig.app.editor.song() == before);
    CHECK(rig.tuneInFolder() == 6);
    CHECK(rig.ear.message.startsWith(juce::String::fromUTF8("“") + name + juce::String::fromUTF8("” in This song") +
                                     why));

    // Save as is open, with This song and the name.
    REQUIRE(rig.isNaming());
    CHECK(rig.nameField().getText() == name);
    CHECK(rig.said().contains("This replaces it."));
    CHECK(rig.folders().startsWith("This song*"));
    rig.replaceOnceWarned();
    CHECK_FALSE(rig.isNaming());
    CHECK(rig.ear.message == juce::String::fromUTF8("Saved “") + name + juce::String::fromUTF8("” in This song."));
    REQUIRE(rig.savedSounds().size() == 1);
    CHECK(tuneOf(rig.savedSounds().front()) == 3);
    rig.undo();
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("the button Save never puts an older version into a file that another instrument has just saved")
{
    OwnRig rig{named("Zap", 6)};
    rig.pressHere("Drums");
    rig.pressHere("Zap");
    rig.instrument.addCopy();
    rig.settle();
    rig.turn(9);
    rig.save();
    REQUIRE(rig.tuneInFolder() == 9);
    rig.instrument.open(1);
    rig.settle();
    REQUIRE(rig.shownSoundName() == "Zap (changed)"); // Nobody has touched it.
    rig.save();
    CHECK(rig.tuneInFolder() == 9);
    CHECK(rig.isNaming());
    CHECK(rig.nameField().getText() == "Zap");
    CHECK(rig.folders().contains("Drums*"));
}

TEST_CASE("after Undo to the first of two own sounds, the button Save writes over that one and not the other")
{
    OwnRig rig{named("Low bell", 6)};
    REQUIRE(rig.own.save({named("Zap", 7), "Drums"}).ok());
    rig.own.changes.sendChangeMessage();
    rig.settle();
    const auto tuneOfOwn = [&](const std::string& name) {
        const auto found = std::ranges::find(rig.own.all(), name, [](const auto& own) { return own.sound.name; });
        return found == rig.own.all().end() ? 0.0 : tuneOf(found->sound);
    };
    rig.pressHere("Drums");
    rig.pressHere("Low bell");
    rig.pressHere("Zap");
    rig.undo();
    REQUIRE(rig.shownSoundName() == "Low bell");
    rig.turn(9);
    rig.save();
    CHECK_FALSE(rig.isNaming());
    CHECK(tuneOfOwn("Low bell") == 9);
    CHECK(tuneOfOwn("Zap") == 7);
}

TEST_CASE("the button Save never writes over an own sound that was deleted and made again with the same name")
{
    OwnRig rig{named("Zap", 6)};
    rig.pressHere("Drums");
    rig.pressHere("Zap");
    rig.turn(9);
    REQUIRE(rig.own.remove({"Zap", "Drums"}).ok());
    REQUIRE(rig.own.save({named("Zap", 7), "Drums"}).ok());
    rig.own.changes.sendChangeMessage();
    rig.settle();
    rig.save();
    REQUIRE(rig.own.all().size() == 1);
    CHECK(rig.tuneInFolder() == 7);
}

TEST_CASE("an instrument whose sound is deleted belongs to none, and never to another sound with that name")
{
    OwnRig rig{named("Snare", 6), "Pads"};
    SUBCASE("deleted from the song")
    {
        rig.turn(6);
        REQUIRE(rig.instrument.saveAs("Snare", {SoundFolder::Kind::song}).ok());
        REQUIRE(rig.app.workspace.change(removeSavedSound("Snare")));
    }
    SUBCASE("deleted from another folder")
    {
        REQUIRE(rig.own.save({named("Snare", 6), "Drums"}).ok());
        rig.own.changes.sendChangeMessage();
        rig.settle();
        rig.pressHere("Drums");
        rig.pressHere("Snare");
        REQUIRE(rig.own.remove({"Snare", "Drums"}).ok());
        rig.own.changes.sendChangeMessage();
    }
    rig.settle();
    CHECK_FALSE(rig.instrument.preset());
    rig.turn(9);
    rig.save();
    CHECK_FALSE(rig.isNaming());
    REQUIRE(rig.own.all().size() == 1);
    CHECK(rig.tuneInFolder() == 6);
    REQUIRE(rig.savedSounds().size() == 1);
    CHECK(tuneOf(rig.savedSounds().front()) == 9);
}

TEST_CASE("Undo brings back the sound that an instrument belonged to, also when its name was the same")
{
    OwnRig rig{named("Zap", 6)};
    rig.pressHere("Drums");
    rig.pressHere("Zap");
    const auto sound = rig.sound().sound;
    const auto folderNow = [&] { return rig.instrument.preset().value().folder; };
    const auto saveIn = [&](const SoundFolder& folder) {
        REQUIRE(rig.instrument.saveAs("Zap", folder).ok());
        rig.settle();
        CHECK(folderNow() == folder);
        CHECK(rig.sound().sound == sound); // It is still the same sound, so its open oscillator stays open.
        rig.undo();
        CHECK(folderNow().name == "Drums");
        rig.app.workspace.redo();
        rig.settle();
        CHECK(folderNow() == folder);
        rig.undo();
    };
    saveIn({SoundFolder::Kind::own, "Bells"});
    SUBCASE("then the song keeps it no longer either")
    {
        REQUIRE(rig.instrument.saveAs("Zap", {SoundFolder::Kind::song}).ok());
        rig.settle();
        CHECK(folderNow().kind == SoundFolder::Kind::song);
        rig.undo();
        CHECK(rig.savedSounds().empty());
        CHECK(folderNow().name == "Drums");
    }
}

TEST_CASE("Undo to before somebody clicked on the sound that was marked already makes Save ask again")
{
    OwnRig rig{named("Zap", 6)};
    double there = 6;
    auto isInSong = false;
    juce::String why = mayBeAnother;
    SUBCASE("an own sound, in an opened song")
    {
        rig.openSongWith(named("Zap", 3));
        rig.pressHere("Drums");
    }
    SUBCASE("a sound of the song that was opened")
    {
        auto song = rig.app.editor.song();
        song.savedSounds = {named("Zap", 6)};
        song.instruments.front() = named("Zap", 3);
        rig.openSong(song);
        rig.pressHere("This song");
        isInSong = true;
    }
    SUBCASE("an own sound that something else has changed since somebody chose it")
    {
        rig.pressHere("Drums");
        rig.pressHere("Zap");
        rig.turn(3);
        there = 8;
        REQUIRE(rig.own.replace(rig.number, {named("Zap", there), "Drums"}).ok());
        rig.own.changes.sendChangeMessage();
        rig.settle();
        why = hasChanged;
    }
    const auto kept = [&] { return isInSong ? tuneOf(rig.savedSounds().front()) : rig.tuneInFolder(); };
    rig.turn(there);
    const auto steps = rig.undoSteps();
    rig.pressHere("Zap");
    CHECK(rig.undoSteps() == steps + 1);
    rig.pressHere("Zap");
    CHECK(rig.undoSteps() == steps + 1); // It is chosen already.

    rig.undo();
    rig.undo();
    REQUIRE(tuneOf(rig.sound()) == 3);
    rig.save();
    CHECK(rig.isNaming());
    CHECK(rig.ear.message.contains(why));
    CHECK(kept() == there);

    rig.pressInTitle("Cancel");
    rig.app.workspace.redo();
    rig.app.workspace.redo();
    rig.settle();
    rig.turn(9);
    rig.save();
    CHECK_FALSE(rig.isNaming());
    CHECK(kept() == 9);
}

TEST_CASE("Undo to before somebody answered Replace makes Save ask again, also when the settings were the same")
{
    OwnRig rig{named("Zap", 6)};
    auto song = rig.app.editor.song();
    song.instruments.front() = named("Zap", 6);
    SUBCASE("an own sound") {}
    SUBCASE("a sound of the song")
    {
        song.savedSounds = {named("Zap", 6)};
    }
    const auto isInSong = !song.savedSounds.empty();
    rig.openSong(song);
    const auto kept = [&] { return isInSong ? tuneOf(rig.savedSounds().front()) : rig.tuneInFolder(); };
    rig.turn(9);
    rig.save();
    REQUIRE(rig.isNaming());
    const auto steps = rig.undoSteps();
    rig.replaceOnceWarned();
    REQUIRE(kept() == 9);
    CHECK(rig.undoSteps() == steps + 1);

    rig.undo();
    if (!isInSong) // Undo brings no file back, so the older settings are the ones that must not get into it.
        rig.undo();
    REQUIRE(tuneOf(rig.sound()) == (isInSong ? 9 : 6));
    REQUIRE(kept() == (isInSong ? 6 : 9));
    rig.save();
    CHECK(rig.isNaming());
    CHECK(rig.ear.message.contains(mayBeAnother));
    CHECK(kept() == (isInSong ? 6 : 9));
}

TEST_CASE("in an opened song, Save asks once for each instrument before it writes over a sound")
{
    OwnRig rig{named("Snare", 6)};
    REQUIRE(rig.own.save({named("Zap", 7), "Drums"}).ok());
    rig.own.changes.sendChangeMessage();
    auto song = rig.app.editor.song();
    song.instruments.at(0) = named("Snare", 6);
    song.instruments.at(1) = named("Zap", 7);
    rig.openSong(song);
    const auto tunes = [&] {
        juce::StringArray all;
        for (const auto& own : rig.own.all())
            all.add(toText(own.sound.name) + " " + juce::String(tuneOf(own.sound)));
        all.sort(false);
        return all.joinIntoString(", ");
    };
    const auto saveIn = [&](int number, double tune) { // Whether it has asked.
        rig.instrument.open(number);
        rig.settle();
        rig.turn(tune);
        rig.save();
        const auto hasAsked = rig.isNaming();
        if (hasAsked)
            rig.replaceOnceWarned();
        return hasAsked;
    };
    CHECK(saveIn(1, 1));
    CHECK(tunes() == "Snare 1, Zap 7");
    CHECK_FALSE(saveIn(1, 2));
    CHECK(saveIn(2, 3)); // The answer was only about the first one.
    CHECK(tunes() == "Snare 2, Zap 3");
    CHECK_FALSE(saveIn(2, 4));
    CHECK_FALSE(saveIn(1, 5));
    CHECK(tunes() == "Snare 5, Zap 4");
}

TEST_CASE("Save never writes over a copy in a folder, once the sound of the song that it was made from is gone")
{
    SongRig rig;
    test::Ear ear{rig.app.workspace};
    REQUIRE(rig.own.makeFolder("Pads"));
    auto song = rig.app.editor.song();
    song.instruments.front() = named("Zap", 5); // No folder has it.
    rig.openSong(song);
    rig.pressInTitle("Save sound");
    REQUIRE(rig.savedSounds().size() == 1);
    REQUIRE(rig.instrument.copySound(SoundId{rig.savedSounds().front().sound}, {SoundFolder::Kind::own, "Pads"}).ok());
    rig.settle();
    REQUIRE(rig.own.all().size() == 1);
    REQUIRE(rig.own.all().front().sound.name == "Zap");
    auto asks = false;
    SUBCASE("somebody has deleted it") // The instrument belongs to none then.
    {
        REQUIRE(rig.instrument.deletePreset().ok());
    }
    SUBCASE("Undo has taken Save back") // Nobody has said anything about the instrument then.
    {
        rig.undo();
        asks = true;
    }
    rig.settle();
    REQUIRE(rig.savedSounds().empty());
    rig.turn(9);
    rig.pressInTitle("Save sound");
    CHECK(rig.isNaming() == asks);
    CHECK(ear.message.contains(mayBeAnother) == asks);
    CHECK(tuneOf(rig.own.all().front().sound) == 5);
    CHECK(rig.savedSounds().size() == (asks ? 0 : 1));
}

TEST_CASE("in an opened song, Save still asks after a sound got another name and Undo took that back")
{
    OwnRig rig{named("Zap", 6)};
    auto song = rig.app.editor.song();
    song.instruments.front() = named("Zap", 6);
    juce::String name = "Zip"; // Undo gives a file no name back.
    SUBCASE("an own sound") {}
    SUBCASE("a sound of the song")
    {
        song.savedSounds = {named("Zap", 6)};
        name = "Zap";
    }
    rig.openSong(song);
    REQUIRE(rig.instrument.renamePreset("Zip").ok());
    rig.settle();
    rig.undo();
    REQUIRE(rig.sound().name == "Zap");
    rig.turn(9);
    const auto before = rig.app.editor.song();
    rig.save();
    CHECK(rig.isNaming());
    CHECK(rig.nameField().getText() == name);
    CHECK(rig.ear.message.contains(mayBeAnother));
    CHECK(rig.tuneInFolder() == 6);
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("in an opened song, Save asks when an own sound and one of the song both fit")
{
    OwnRig rig{named("Snare", 6)};
    rig.pressHere("Drums");
    rig.pressHere("Snare");
    REQUIRE(rig.instrument.copySound(SoundId{rig.number}, {SoundFolder::Kind::song}).ok());
    REQUIRE(rig.savedSounds().size() == 1);
    REQUIRE(rig.app.workspace.change(renameSavedSound(rig.savedSounds().front().name, "Snare")));
    rig.openAgain(); // Now both have the name and the settings, and the file does not say which one it is.
    rig.turn(9);
    rig.save();
    REQUIRE(rig.isNaming());
    CHECK(rig.nameField().getText() == "Snare");
    CHECK(rig.ear.message.contains(mayBeAnother));
    CHECK(rig.tuneInFolder() == 6);
    CHECK(tuneOf(rig.savedSounds().front()) == 6);

    rig.pressInTitle("Cancel");
    REQUIRE(rig.instrument.saveAs("Snare", {SoundFolder::Kind::own, "Drums"}, SoundId{rig.number}).ok());
    rig.settle();
    CHECK(rig.tuneInFolder() == 9);
    rig.turn(3);
    rig.save();
    CHECK_FALSE(rig.isNaming());
    CHECK(rig.tuneInFolder() == 3);
    CHECK(tuneOf(rig.savedSounds().front()) == 6);
}

TEST_CASE("the button Save never asks about a sound that no folder has, and puts it into the song")
{
    OwnRig rig{named("Zap", 6)};
    rig.openSongWith(named("Zip", 3));
    CHECK(rig.inTitle("Save sound").isEnabled());
    rig.save();
    CHECK_FALSE(rig.isNaming());
    REQUIRE(rig.savedSounds().size() == 1);
    CHECK(rig.savedSounds().front().name == "Zip");
    CHECK(rig.tuneInFolder() == 6);
}

TEST_CASE("an own sound with a drawn wave keeps the new drawing after a press on Save")
{
    const DrawnWave hills{"Hills", {0, 10'000, 0}}, valleys{"Hills", {0, -10'000, 0}};
    SynthRig rig{controlTable(), builtInPresets()};
    const auto put = [&](const char* id, const ControlValue& value) {
        REQUIRE(rig.app.workspace.change(setInstrumentControl(rig.instrument.number(), id, value)));
    };
    put("waveform", "drawn");
    put("drawn_wave", hills);
    REQUIRE(rig.instrument.saveAs("Reed").ok());
    put("drawn_wave", valleys);
    juce::String whereItIs;
    rig.instrument.save([&](const auto& answer) { whereItIs = answer.whereItIs; });
    CHECK(whereItIs == juce::String::fromUTF8("“Reed” in Custom 1"));
    REQUIRE(rig.own.all().size() == 1);
    REQUIRE(drawnWaveIn(rig.own.all().front().sound.controls) != nullptr);
    CHECK(*drawnWaveIn(rig.own.all().front().sound.controls) == valleys);
}

TEST_CASE("the button Save works on the exact saved sound when others from elsewhere have nearly the same name")
{
    SongRig rig{{named("Bass", 5), named("bass", 6), named(" Bass ", 7)}};
    rig.pressHere("This song");
    const auto& wanted = rig.savedSounds()[2];
    rig.instrument.load(wanted, wanted.sound);
    rig.instrument.set(test::smallTableControl("tune"), 9);
    rig.settle();
    rig.pressInTitle("Save sound");
    REQUIRE(rig.savedSounds().size() == 3);
    CHECK(tuneOf(rig.savedSounds()[0]) == 5);
    CHECK(tuneOf(rig.savedSounds()[1]) == 6);
    CHECK(tuneOf(rig.savedSounds()[2]) == 9);
    CHECK(rig.savedSounds()[2].name == " Bass ");
}

TEST_CASE("the button Save never replaces a saved sound whose name differs in capitals, also in a song opened again")
{
    SongRig rig{{named("Bass", 5), named("bass", 6)}};
    rig.pressHere("This song");
    rig.pressHere("bass");
    rig.turn(9);
    std::string name = "bass";
    SUBCASE("the song has both") {}
    SUBCASE("the song has only the other one")
    {
        REQUIRE(rig.app.workspace.change(removeSavedSound("bass")));
        name = "bass 2";
    }
    rig.openAgain();
    rig.pressInTitle("Save sound");
    if (rig.isNaming()) { // It could be another sound by now, so the person has to say it.
        CHECK(rig.nameField().getText() == "bass");
        CHECK(tuneOf(rig.savedSounds()[1]) == 6);
        rig.replaceOnceWarned();
    }
    REQUIRE(rig.savedSounds().size() == 2);
    CHECK(rig.savedSounds()[0].name == "Bass");
    CHECK(tuneOf(rig.savedSounds()[0]) == 5);
    CHECK(rig.savedSounds()[1].name == name);
    CHECK(tuneOf(rig.savedSounds()[1]) == 9);
}

TEST_CASE("when the button Save cannot keep a sound, it says why, and nothing changes")
{
    std::vector<Instrument> saved{named("Zap", 5)};
    juce::String why;
    bool isArmed = false;
    SUBCASE("because the song is full")
    {
        for (int index = 2; index <= static_cast<int>(mostSavedSounds); ++index)
            saved.push_back(named("Zap " + std::to_string(index)));
        why = "200 saved sounds";
    }
    SUBCASE("because an automation note is armed, and the page shows what that holds")
    {
        isArmed = true;
        why = "An automation note is armed";
    }
    SongRig rig{saved};
    rig.turn(9);
    if (isArmed) {
        rig.app.workspace.showSide(PatternSide::automation);
        rig.app.workspace.putAutomationNote({0, 4});
        rig.app.workspace.setArmed(true);
        REQUIRE(rig.app.workspace.isArmed());
        rig.settle();
    }
    const test::Ear ear{rig.app.workspace};
    const auto before = rig.app.editor.song();
    rig.pressInTitle("Save sound");
    CHECK_FALSE(rig.isNaming());
    CHECK(ear.message.contains(why));
    CHECK(rig.app.editor.song() == before);
}
