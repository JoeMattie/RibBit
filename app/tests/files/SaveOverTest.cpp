#include "PageRig.h"
#include "SoundsRig.h"
#include "core/edit/InstrumentCommands.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "synth/SoundList.h"
#include "synth/SynthPage.h"

using namespace iconsequence;
using test::PageRig;
using test::soundCalled;
using test::SoundsRig;
using test::valueOf;

// The button Save writes over the file of an own sound without a question. So nothing may go that nobody has seen.

namespace {
juce::String textOf(const Instrument& sound)
{
    const auto text = soundToText(sound, soundRulesOf(controlTable()));
    REQUIRE(text.ok());
    return text.value();
}

// "Bass" in Custom 1, as the app has read it at its start.
struct BassRig : SoundsRig {
    BassRig() { startWith(textOf(soundCalled("Bass", 0.25))); }

    void startWith(const juce::String& text)
    {
        test::DeskRig::putOnDisk(bass, text);
        restart();
        REQUIRE(names() == "Bass");
    }

    const OwnPreset& inList() const { return own->all().front(); }

    // Returns how it ended.
    std::optional<SavedOver> saveOver(double value)
    {
        std::optional<SavedOver> answer;
        own->saveOver(inList().number, {soundCalled("Bass", value)}, [&](const SavedOver& end) { answer = end; });
        settle();
        return answer;
    }

    juce::File bass = fileCalled("Bass");
};
} // namespace

TEST_CASE("a sound goes over its own file, and is there the next time the app starts")
{
    BassRig rig;
    const auto answer = rig.saveOver(0.75);
    REQUIRE(answer);
    CHECK(answer->end == SavedOver::End::saved);
    CHECK(rig.asked.empty());
    CHECK(rig.files().size() == 1);
    CHECK(rig.saveOver(0.5)->end == SavedOver::End::saved); // Its file is known again.
    rig.restart();
    CHECK(rig.names() == "Bass");
    CHECK(valueOf(rig.inList().sound) == valueOf(soundCalled("", 0.5)));
}

TEST_CASE("a file that is not the one that the app knows is never written over")
{
    BassRig rig;
    juce::String why, inFile;
    SUBCASE("it is gone")
    {
        REQUIRE(rig.bass.deleteFile());
        why = "gone";
    }
    SUBCASE("something else has changed it")
    {
        inFile = "Somebody else's work";
        why = "changed";
    }
    SUBCASE("another program has saved another sound there")
    {
        inFile = textOf(soundCalled("Bass", 0.9));
        why = "changed";
    }
    SUBCASE("it cannot be read")
    {
        rig.theDisk.beforeChecksum = [name = pathTo(rig.bass).filename()](const auto& path) {
            return path.filename() == name ? std::optional{DiskResult::notAllowed} : std::nullopt;
        };
        why = "cannot be read";
    }
    SUBCASE("a newer version has written it")
    {
        const juce::String number = "\"formatVersion\": ";
        inFile = textOf(soundCalled("Bass")).replace(number + "1", number + "99");
        rig.startWith(inFile);
        why = "newer version";
    }
    if (inFile.isNotEmpty())
        REQUIRE(rig.bass.replaceWithText(inFile));
    const auto before = rig.bass.loadFileAsString();
    const auto listed = rig.inList().sound;

    const auto answer = rig.saveOver(0.75);
    REQUIRE(answer);
    CHECK(answer->end == SavedOver::End::refused);
    CHECK(juce::String{answer->why}.contains(why));
    CHECK(rig.asked.empty()); // The page opens Save as.
    CHECK(rig.bass.loadFileAsString() == before);
    CHECK(rig.files().size() == (why == "gone" ? 0 : 1));
    CHECK(rig.names() == "Bass");
    CHECK(rig.inList().sound == listed); // So the instrument still counts as changed.
    CHECK(rig.own->areFinished());
}

TEST_CASE("when a folder cannot be written, the person hears why, and the file and the list stay as they are")
{
    BassRig rig;
    const auto before = rig.bass.loadFileAsString();
    const auto listed = rig.inList().sound;
    rig.theDisk.insteadOfMakeFile = [](const auto&) { return std::optional{DiskResult::notAllowed}; };
    const auto answer = rig.saveOver(0.75);
    REQUIRE(answer);
    CHECK(answer->end == SavedOver::End::failed);
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked[0].first.title.contains("Bass"));
    CHECK(rig.asked[0].first.title.contains("was not saved"));
    CHECK(rig.bass.loadFileAsString() == before);
    CHECK(rig.files().size() == 1);
    CHECK(rig.inList().sound == listed);

    rig.theDisk.insteadOfMakeFile = nullptr; // Now it can work.
    CHECK(rig.saveOver(0.75)->end == SavedOver::End::saved);
    CHECK(rig.asked.size() == 1);
    CHECK(rig.bass.loadFileAsString() != before);
}

TEST_CASE("that a sound is saved is only told once its file holds it")
{
    BassRig rig;
    const auto before = rig.bass.loadFileAsString();
    int told = 0;
    const auto replaceWith = [&](double value) {
        const auto number = rig.inList().number;
        REQUIRE(rig.own->replace(number, {soundCalled("Bass", value)}));
        rig.own->whenSaved(number, [&](const OwnPresetId& id) {
            ++told;
            CHECK(id.name == "Bass");
            CHECK(rig.bass.loadFileAsString() != before);
        });
        CHECK(told == 0);
        rig.settle();
    };
    SUBCASE("at once")
    {
        replaceWith(0.75);
        CHECK(told == 1);
    }
    SUBCASE("never when the folder cannot be written")
    {
        rig.theDisk.insteadOfMakeFile = [](const auto&) { return std::optional{DiskResult::notAllowed}; };
        replaceWith(0.75);
        CHECK(told == 0);
        CHECK(rig.asked.size() == 1);
        CHECK(rig.bass.loadFileAsString() == before);
    }
}

TEST_CASE("after two quick presses that could not write, the list shows what is in the file")
{
    BassRig rig;
    const auto listed = rig.inList().sound;
    REQUIRE(rig.bass.replaceWithText("Somebody else's work"));
    int refused = 0;
    for (const double value : {0.6, 0.75})
        rig.own->saveOver(rig.inList().number, {soundCalled("Bass", value)},
                          [&](const SavedOver& answer) { refused += answer.end == SavedOver::End::refused ? 1 : 0; });
    rig.settle();
    CHECK(refused == 2);
    CHECK(rig.inList().sound == listed);
}

TEST_CASE("what somebody does right after Save counts, also when the file has not been written yet")
{
    BassRig rig;
    const auto number = rig.inList().number;
    std::vector<SavedOver::End> ends;
    const auto keep = [&](const SavedOver& answer) { ends.push_back(answer.end); };
    SUBCASE("another name")
    {
        rig.own->saveOver(number, {soundCalled("Bass", 0.75)}, keep);
        REQUIRE(rig.own->rename({"Bass"}, "Low"));
        rig.settle();
        CHECK(rig.names() == "Low");
        CHECK(rig.files().size() == 1);
        CHECK(valueOf(rig.inList().sound) == valueOf(soundCalled("", 0.75)));
    }
    SUBCASE("another name, while something else has changed the file")
    {
        REQUIRE(rig.bass.replaceWithText("Somebody else's work"));
        rig.own->saveOver(number, {soundCalled("Bass", 0.75)}, keep);
        REQUIRE(rig.own->rename({"Bass"}, "Low"));
        rig.settle();
        CHECK(rig.names() == "Low");
        CHECK(rig.bass.loadFileAsString() == "Somebody else's work");
        CHECK(valueOf(rig.inList().sound) == valueOf(soundCalled("", 0.75)));
    }
    SUBCASE("Delete")
    {
        rig.own->saveOver(number, {soundCalled("Bass", 0.75)}, keep);
        REQUIRE(rig.own->remove({"Bass"}));
        rig.settle();
        CHECK(rig.names() == "");
        CHECK(rig.files().isEmpty());
    }
    CHECK(ends.size() == 1);
}

namespace {
// The whole page with a folder of own sounds, in which there is one "Bass" at the start.
struct SavePage {
    SavePage()
    {
        test::DeskRig::putOnDisk(bass, textOf(soundCalled("Bass", 0.25)));
        start();
    }

    // As after a new start of the app.
    void start()
    {
        app.reset();
        app = std::make_unique<PageRig>(folders);
        app->press(app->window, "Edit");
    }

    SynthPage& page() { return *test::partOf<SynthPage>(app->window); }
    juce::Button& save() { return test::find<juce::Button>(page().titleRow(), "Save sound"); }
    juce::TextEditor& nameField() { return test::find<juce::TextEditor>(page().titleRow(), "Name of the sound"); }
    bool isNaming() { return nameField().getParentComponent()->isVisible(); }

    void chooseBass()
    {
        page().show(SynthPage::Shows::sounds);
        app->press(page(), "Custom 1");
        app->press(page(), "Bass");
    }

    void change(double value)
    {
        const std::string control{controlTable().front().id};
        REQUIRE(app->app.workspace.change(
            setInstrumentControl(InstrumentNumber{1}, control, valueOf(soundCalled("", value)))));
        app->settle();
    }

    void pressSave()
    {
        REQUIRE(save().isEnabled());
        save().onClick();
        app->settle();
    }

    ControlValue valueOnDisk() const
    {
        const auto read = soundFromText(bass.loadFileAsString().toStdString(), soundRulesOf(controlTable()));
        REQUIRE(read.ok());
        return valueOf(read.value().sound);
    }

    test::TemporaryFolder disk;
    AppFolders folders = disk.appFolders();
    juce::File bass = folders.sounds.getChildFile("Bass" + toText(soundFile.ending));
    std::unique_ptr<PageRig> app;
};
} // namespace

TEST_CASE("a changed own sound has the change in a new song, after one press on Save")
{
    SavePage rig;
    rig.chooseBass();
    CHECK_FALSE(rig.save().isEnabled()); // Nothing to save yet.
    rig.change(0.75);
    rig.pressSave();
    CHECK_FALSE(rig.isNaming());
    CHECK_FALSE(rig.save().isEnabled());
    CHECK(rig.app->app.editor.song().savedSounds.empty());
    CHECK(rig.valueOnDisk() == valueOf(soundCalled("", 0.75)));

    rig.start();
    rig.chooseBass();
    CHECK(valueOf(rig.app->app.editor.song().instruments.front()) == valueOf(soundCalled("", 0.75)));
}

TEST_CASE("Save as on a changed own sound begins with a free name in its open folder, and the first file stays")
{
    SavePage rig;
    const auto bytesOf = [](const juce::File& file) {
        juce::MemoryBlock bytes;
        REQUIRE(file.loadFileAsData(bytes));
        return bytes;
    };
    rig.chooseBass();
    rig.change(0.75);
    const auto before = bytesOf(rig.bass);
    rig.app->press(rig.page().titleRow(), "Save as");
    CHECK(rig.nameField().getText() == "Bass 2");
    CHECK(PageRig::button(rig.page(), "Custom 1").getToggleState());
    rig.app->press(*rig.nameField().getParentComponent(), "Save"); // And not Replace.
    CHECK_FALSE(rig.isNaming());

    CHECK(bytesOf(rig.bass) == before);
    CHECK(rig.folders.sounds.getNumberOfChildFiles(juce::File::findFiles) == 2);
    rig.bass = rig.bass.getSiblingFile("Bass 2" + toText(soundFile.ending));
    CHECK(rig.valueOnDisk() == valueOf(soundCalled("", 0.75)));
}

TEST_CASE("when somebody else has changed the file meanwhile, Save asks for a name, and their file stays")
{
    SavePage rig;
    rig.chooseBass();
    rig.change(0.75);
    REQUIRE(rig.bass.replaceWithText(textOf(soundCalled("Bass", 0.5))));
    const auto theirs = rig.bass.loadFileAsString(); // It can have other line ends.
    rig.pressSave();
    CHECK(rig.isNaming());
    CHECK(rig.nameField().getText() == "Bass");
    CHECK(rig.bass.loadFileAsString() == theirs);

    juce::Thread::sleep(600); // The warning has to have shown for half a second.
    rig.app->press(*rig.nameField().getParentComponent(), "Replace");
    CHECK_FALSE(rig.isNaming());
    CHECK(rig.bass.loadFileAsString() == theirs); // The list has never shown this one, so both stay.
    CHECK(rig.folders.sounds.getNumberOfChildFiles(juce::File::findFiles) == 2);
}

TEST_CASE("Save asks before writing over an identical own sound that took the old name while the song was closed")
{
    SavePage rig;
    const auto drums = rig.folders.sounds.getChildFile("Drums/Probe.bit");
    const auto pads = rig.folders.sounds.getChildFile("Pads/Probe.bit");
    const auto original = textOf(soundCalled("Probe", 0.25));
    test::DeskRig::putOnDisk(drums, original);
    rig.start();
    rig.page().show(SynthPage::Shows::sounds);
    rig.app->press(rig.page(), "Drums");
    rig.app->press(rig.page(), "Probe");
    const auto rules = soundRulesOf(controlTable());
    const auto song = rig.app->app.desk.asWritten(rig.app->app.editor.snapshot());
    const auto file = songToText(*song, rules).value();
    rig.app.reset();

    REQUIRE(drums.deleteFile());
    test::DeskRig::putOnDisk(pads, original);
    rig.start();
    auto& reopened = rig.app->app;
    REQUIRE(reopened.workspace.openSong(songFromText(file, rules).value().song).ok());
    rig.app->settle();
    rig.change(0.75);
    const auto edited = reopened.editor.song();
    rig.pressSave();
    REQUIRE(rig.isNaming());
    CHECK(rig.nameField().getText() == "Probe");
    rig.app->press(*rig.nameField().getParentComponent(), "Cancel");
    CHECK(reopened.editor.song() == edited);
    CHECK(pads.loadFileAsString() == original);

    rig.pressSave();
    REQUIRE(rig.isNaming());
    juce::Thread::sleep(600); // Replace becomes available after half a second.
    rig.app->press(*rig.nameField().getParentComponent(), "Replace");
    rig.bass = pads;
    CHECK(rig.valueOnDisk() == valueOf(soundCalled("", 0.75)));
    rig.change(0.5);
    rig.pressSave();
    CHECK_FALSE(rig.isNaming());
    CHECK(rig.valueOnDisk() == valueOf(soundCalled("", 0.5)));
}

TEST_CASE("Save writes an own sound where it has gone to, without a question")
{
    SavePage rig;
    const auto drums = rig.folders.sounds.getChildFile("Drums");
    REQUIRE(drums.createDirectory().wasOk());
    const auto name = rig.bass.getFileName();
    SUBCASE("its folder has another name")
    {
        REQUIRE(rig.bass.moveFileTo(drums.getChildFile(name)));
        rig.start();
        rig.page().show(SynthPage::Shows::sounds);
        for (const auto* button : {"Drums", "Bass", "Drums", "Rename folder"})
            rig.app->press(rig.page(), button);
        auto& field = test::find<juce::TextEditor>(rig.page().titleRow(), "Name of the folder");
        field.setText("Beats");
        rig.app->settle();
        rig.app->press(*field.getParentComponent(), "Rename");
        rig.bass = rig.folders.sounds.getChildFile("Beats").getChildFile(name);
    }
    SUBCASE("it is in another folder")
    {
        rig.start();
        rig.chooseBass();
        constexpr OwnPresetNumber onlyOne = 1;
        // As when the mouse has dragged it there.
        test::partOf<SoundList>(rig.page())->onDrop(SoundId{onlyOne}, {SoundFolder::Kind::own, "Drums"});
        rig.app->settle();
        rig.bass = drums.getChildFile(name);
    }
    REQUIRE(rig.bass.existsAsFile());
    CHECK_FALSE(rig.save().isEnabled()); // It is still the same sound.
    rig.change(0.75);
    rig.pressSave();
    CHECK_FALSE(rig.isNaming());
    CHECK(rig.app->box() == nullptr);
    CHECK_FALSE(rig.save().isEnabled());
    CHECK(rig.valueOnDisk() == valueOf(soundCalled("", 0.75)));
    CHECK(rig.folders.sounds.getNumberOfChildFiles(juce::File::findFiles) == 0); // None in the old place.
    CHECK(rig.folders.sounds.findChildFiles(juce::File::findFiles, true, "*" + toText(soundFile.ending)).size() == 1);
    CHECK(rig.app->app.editor.song().savedSounds.empty());
}

TEST_CASE("when the file of a sound is gone, the button Save offers to save it again, and says when it is there")
{
    SavePage rig;
    test::DeskRig::putOnDisk(rig.folders.sounds.getChildFile("Low" + toText(soundFile.ending)),
                             textOf(soundCalled("Low", 0.5)));
    rig.start();
    rig.chooseBass();
    rig.change(0.75);
    REQUIRE(rig.bass.deleteFile());
    test::Ear ear{rig.app->app.workspace};
    rig.pressSave();
    REQUIRE(rig.isNaming());
    CHECK(ear.message == "The file of this sound is gone. Choose a name for yours.");
    auto& line = *rig.nameField().getParentComponent();
    const auto says = [&line] {
        for (auto* child : line.getChildren())
            if (auto* label = dynamic_cast<juce::Label*>(child))
                return label->getText();
        return juce::String{};
    };
    const auto accepts = [&line](const juce::String& words) {
        return std::ranges::any_of(line.getChildren(), [&](auto* child) {
            auto* button = dynamic_cast<juce::TextButton*>(child);
            return button != nullptr && button->getButtonText() == words;
        });
    };
    const auto offersToSaveAgain = [&] {
        return accepts("Save") && says() == "The file of this sound is gone. This saves it again.";
    };
    CHECK(offersToSaveAgain());
    const auto type = [&rig](const char* name) {
        rig.nameField().setText(name);
        rig.app->settle();
    };
    type("Low"); // This one has its file, so it would be lost.
    CHECK(accepts("Replace"));
    CHECK(says() == "This folder already has a sound with this name. This replaces it.");
    type("Bass");
    CHECK(offersToSaveAgain());

    rig.app->press(line, "Save"); // At once, because nothing can be lost.
    CHECK_FALSE(rig.isNaming());
    CHECK(rig.valueOnDisk() == valueOf(soundCalled("", 0.75)));
    CHECK(ear.message == juce::String::fromUTF8("Saved “Bass” in Custom 1."));
}

TEST_CASE("a failed Save keeps a replacement that could not be written")
{
    BassRig rig;
    const auto before = rig.bass.loadFileAsString();
    rig.theDisk.insteadOfMakeFile = [](const auto&) { return std::optional{DiskResult::full}; };
    const auto replacement = soundCalled("Bass", 0.5);
    REQUIRE(rig.replace({replacement}));
    rig.settle();
    REQUIRE(rig.inList().sound == replacement);
    REQUIRE_FALSE(rig.own->areFinished());

    const auto answer = rig.saveOver(0.75);
    REQUIRE(answer);
    CHECK(answer->end == SavedOver::End::failed);
    CHECK(rig.bass.loadFileAsString() == before);
    CHECK(rig.inList().sound == replacement);
    CHECK_FALSE(rig.own->areFinished());
}

TEST_CASE("Retry on close writes the unsaved replacement after two queued Saves")
{
    BassRig rig;
    const auto original = rig.bass.loadFileAsString();
    rig.theDisk.insteadOfMakeFile = [](const auto&) { return std::optional{DiskResult::full}; };
    const auto replacement = soundCalled("Bass", 0.5);
    REQUIRE(rig.replace({replacement}));
    rig.settle();
    REQUIRE_FALSE(rig.own->areFinished());
    auto expected = SavedOver::End::failed;
    SUBCASE("the drive stays full") {}
    SUBCASE("the file cannot be checked")
    {
        rig.theDisk.beforeChecksum = [name = pathTo(rig.bass).filename()](const auto& path) {
            return path.filename() == name ? std::optional{DiskResult::notAllowed} : std::nullopt;
        };
        expected = SavedOver::End::refused;
    }
    std::vector<SavedOver::End> ends;
    for (const auto value : {0.6, 0.75})
        rig.own->saveOver(rig.inList().number, {soundCalled("Bass", value)},
                          [&](const SavedOver& answer) { ends.push_back(answer.end); });
    rig.settle();
    CHECK(ends == std::vector{expected, expected});
    CHECK(rig.inList().sound == replacement);
    CHECK(rig.bass.loadFileAsString() == original);

    rig.asked.clear();
    std::optional<bool> mayClose;
    rig.own->finish([&](bool may) { mayClose = may; });
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    rig.theDisk.beforeChecksum = nullptr;
    rig.theDisk.insteadOfMakeFile = nullptr;
    rig.asked.back().second.at(0)();
    rig.settle();
    REQUIRE(mayClose == true);
    rig.restart();
    REQUIRE(rig.names() == "Bass");
    CHECK(valueOf(rig.inList().sound) == valueOf(replacement));
}
