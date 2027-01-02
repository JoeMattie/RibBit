#include "../TimeGoesBy.h"
#include "PageRig.h"
#include "files/Paths.h"
#include "files/SynthRules.h"
#include "shell/Picture.h"
#include "synth/SynthPage.h"
#include "synth/instruments/Factory.h"

#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"

using namespace iconsequence;
using test::PageRig;

namespace {

const juce::String newerWords =
    "This sound was made with a newer version. Some of it will be missing or sound different.";
const juce::String fourWaves = "Four drawn waves"; // What the sound in the example file is called.
const juce::String ours = "Air";
const juce::String onlyNumber = "Newer number"; // Its file has a higher version number, and nothing else is new.

// What a later version could write.
std::string exampleFile(const juce::String& name)
{
    const auto file = juce::File{SONGFILE_FORMAT_TESTS}.getChildFile("later/" + name);
    REQUIRE(file.existsAsFile());
    return file.loadFileAsString().toStdString();
}

juce::String fileWith(const juce::String& name, int version)
{
    const auto text =
        soundToText({.name = name.toStdString(), .isDrum = false, .controls = {}}, soundRulesOf(controlTable()));
    REQUIRE(text.ok());
    const juce::String number = "\"formatVersion\": ";
    const auto file = juce::String{text.value()};
    REQUIRE(file.contains(number + "1"));
    return file.replace(number + "1", number + juce::String{version});
}

// The whole page and a folder with own sounds, of which a later version has written some.
struct NewerSoundsRig {
    NewerSoundsRig()
    {
        put("FourOscillators", juce::String{exampleFile("FourOscillators.bit")});
        put(ours, fileWith(ours, 1));
        put(onlyNumber, fileWith(onlyNumber, 99));
        start();
    }

    void put(const juce::String& file, const juce::String& text) const
    {
        test::DeskRig::putOnDisk(folders.sounds.getChildFile(file + toText(soundFile.ending)), text);
    }

    // As after a new start of the app.
    void start()
    {
        app.reset();
        app = std::make_unique<PageRig>(folders);
        app->press(app->window, "Edit");
        CHECK(song().instruments.size() == 6);
    }

    SynthPage& page() { return *test::partOf<SynthPage>(app->window); }

    juce::Button& inList(const juce::String& sound)
    {
        page().show(SynthPage::Shows::sounds);
        app->press(page(), "Custom 1");
        return PageRig::button(page(), sound);
    }

    void choose(const juce::String& sound)
    {
        inList(sound).onClick();
        app->settle();
    }

    void step(const juce::String& arrow)
    {
        test::click(page().titleRow(), arrow);
        app->settle();
    }

    void saveAs(const juce::String& name, const juce::String& button = "Save")
    {
        app->press(page().titleRow(), "Save as");
        app->press(page(), "Custom 1");
        auto& typed = test::find<juce::TextEditor>(page().titleRow(), "Name of the sound");
        typed.setText(name);
        app->settle(); // Now the button says Save, or Replace when a sound has this name.
        if (button == "Replace")
            test::letTimeGoBy(600); // The warning has to have shown for half a second.
        app->press(*typed.getParentComponent(), button); // The name of a wave has a line of its own.
        REQUIRE(openSound() == name);
    }

    const Song& song() const { return app->app.editor.song(); }
    juce::String openSound() const { return toText(song().instruments.front().name); }

    // On the page, and for a screen reader. Nothing has to be closed before the next step.
    juce::String message()
    {
        CHECK(app->box() == nullptr);
        const auto& shown = test::find<juce::Component>(app->window, "Message");
        if (!shown.isVisible())
            return {};
        for (const auto* control : shown.getParentComponent()->getChildren()) {
            const auto name = control->getTitle().isNotEmpty() ? control->getTitle() : control->getName();
            CAPTURE(name);
            const bool isBehind = juce::StringArray{"Files", "RibBit"}.contains(name);
            if (control != &shown && control->isVisible() && !isBehind)
                CHECK_FALSE(control->getBounds().intersects(shown.getBounds()));
        }
        return shown.getDescription();
    }

    test::TemporaryFolder disk;
    AppFolders folders = disk.appFolders();
    std::unique_ptr<PageRig> app;
};

} // namespace

TEST_CASE("a sound of a later version says so when it is loaded")
{
    NewerSoundsRig rig;
    SUBCASE("with a click in the list")
    {
        rig.choose(fourWaves);
    }
    SUBCASE("with the keyboard in the list")
    {
        static_cast<juce::Component&>(rig.inList(fourWaves)).keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        rig.app->settle();
    }
    SUBCASE("with an arrow")
    {
        rig.choose(ours);
        CHECK(rig.message().isEmpty());
        rig.step("Next sound");
    }
    REQUIRE(rig.openSound() == fourWaves);
    CHECK(rig.message() == newerWords);
}

TEST_CASE("going through the list never stops, and the message is always about the sound that is open")
{
    NewerSoundsRig rig;
    rig.choose(ours);
    CHECK(rig.message().isEmpty());
    rig.step("Next sound");
    CHECK(rig.openSound() == fourWaves);
    CHECK(rig.message() == newerWords);
    rig.step("Next sound");
    CHECK(rig.openSound() == onlyNumber);
    CHECK(rig.message() == newerWords);
    rig.step("Next sound");
    CHECK(rig.openSound() == toText(factoryPresets(Family::kick).front().sound.name));
    CHECK(rig.message().isEmpty());

    rig.choose(fourWaves);
    CHECK(rig.message().isNotEmpty());
    rig.app->app.workspace.undo();
    rig.app->settle();
    CHECK(rig.message().isEmpty());
}

TEST_CASE("the next sound takes only the message about the newer one away, and no other")
{
    NewerSoundsRig rig;
    rig.choose(fourWaves);
    REQUIRE(rig.message() == newerWords);
    rig.app->app.workspace.say("Saved Night bus.rib.");
    rig.choose(ours);
    CHECK(rig.message() == "Saved Night bus.rib.");
}

TEST_CASE("a sound of a later version says so once for each time it is loaded")
{
    NewerSoundsRig rig;
    rig.choose(fourWaves);
    CHECK(rig.app->ear.message.isNotEmpty());

    rig.app->ear.message.clear();
    REQUIRE(rig.app->app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "cutoff", 987.5)));
    rig.app->settle();
    CHECK(rig.app->ear.message.isEmpty());

    rig.choose(fourWaves); // As it was before the change.
    CHECK(rig.app->ear.message.isNotEmpty());
}

TEST_CASE("a sound of a later version still says so after it was saved here, also the next time the app starts")
{
    NewerSoundsRig rig;
    rig.choose(fourWaves);
    const auto loaded = rig.song().instruments.front().controls;
    rig.saveAs("Mine");
    const auto check = [&] {
        rig.choose(ours);
        CHECK(rig.message().isEmpty());
        rig.choose("Mine");
        CHECK(rig.message() == newerWords);
        CHECK(rig.song().instruments.front().controls == loaded);
    };
    check();
    rig.start();
    check();
}

TEST_CASE("a sound that replaces another one says so when it is of a later version, and only then")
{
    NewerSoundsRig rig;
    const auto check = [&](const juce::String& name, const juce::String& message) {
        for (int start = 0; start < 2; ++start) {
            rig.choose(onlyNumber);
            rig.step("Next sound");
            REQUIRE(rig.message().isEmpty());
            rig.choose(name);
            CHECK(rig.message() == message);
            rig.start();
        }
    };
    SUBCASE("a newer one in place of one of ours")
    {
        rig.choose(fourWaves);
        rig.saveAs(ours, "Replace");
        check(ours, newerWords);
    }
    SUBCASE("one of ours in place of a newer one")
    {
        rig.choose(ours);
        rig.saveAs(fourWaves, "Replace");
        check(fourWaves, {});
    }
}

TEST_CASE("a sound with nothing new in it is one of this version as soon as it is saved here")
{
    NewerSoundsRig rig;
    rig.choose(onlyNumber);
    CHECK(rig.message() == newerWords);
    rig.saveAs("Mine");
    for (int start = 0; start < 2; ++start) {
        rig.choose(ours);
        rig.choose("Mine");
        CHECK(rig.message().isEmpty());
        rig.start();
    }
}

TEST_CASE("a song says once that a sound in it is newer: when it opens")
{
    NewerSoundsRig rig;
    auto opened = songFromText(exampleFile("FourOscillators.rib"), soundRulesOf(controlTable()));
    REQUIRE(opened.ok());
    const auto file = rig.app->addSong("Later");
    rig.app->keeper->files[pathTo(file)] = {opened.value().song, opened.value().report, {}};
    rig.app->desk.open(file);
    rig.app->settle();
    CHECK(rig.app->askedText().startsWith(newerWords.replace("sound was", "song was")));
    rig.app->answer("OK");

    rig.app->ear.message.clear();
    rig.page().show(SynthPage::Shows::sounds);
    rig.app->settle();
    rig.page().show(SynthPage::Shows::controls);
    test::click(rig.page().titleRow(), "Next instrument");
    rig.app->settle();
    test::click(rig.page().titleRow(), "Previous instrument");
    rig.app->settle();
    CHECK(rig.app->ear.message.isEmpty());
    CHECK(rig.message().isEmpty());
}

TEST_CASE("an own sound whose arpeggiator began with another pitch says so when it is loaded, until it is saved")
{
    const juce::String differentWords = 
        "Roll and the arpeggiator have changed. So this sound may be a little different.";
    const juce::String old = "Octave first"; // As test 54 saved it.
    auto rules = soundRulesOf(controlTable());
    rules.bringSoundUpToDate = {};
    const auto text = soundToText(
        {.name = old.toStdString(), .isDrum = false, .controls = {{"arpeggio", "on"}, {"arpeggio_1", 12.0}}}, rules);
    REQUIRE(text.ok());
    NewerSoundsRig rig;
    rig.put(old, juce::String{text.value()});
    for (int start = 0; start < 2; ++start) {
        rig.start();
        rig.choose(ours);
        CHECK(rig.message().isEmpty());
        rig.choose(old);
        CHECK(rig.message() == differentWords);
        CHECK(rig.song().instruments.front().controls.at("arpeggio_1") == ControlValue{0.0});
        rig.choose(fourWaves);
        CHECK(rig.message() == newerWords);
    }
    rig.choose(old);
    rig.saveAs("Mine");
    for (int start = 0; start < 2; ++start) {
        rig.choose(ours);
        rig.choose("Mine");
        CHECK(rig.message().isEmpty());
        rig.start();
    }
}

// Draws the page after such a sound was loaded, when this names a folder:
//   ICONSEQUENCE_PICTURES=/tmp/pictures app_files_tests -tc="pictures*"
TEST_CASE("pictures of a newer sound")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    const juce::ScopeGuard usualStyle{[] { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }};
    NewerSoundsRig rig;
    rig.choose(fourWaves);
    for (const auto size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
        rig.app->page().setSize(size.x, size.y);
        rig.app->settle();
        const auto file = juce::File{folder}.getChildFile("newer-sound-" + juce::String{size.x} + ".png");
        CHECK(savePicture(rig.app->page(), file).wasOk());
    }
}
