#include "PageRig.h"
#include "SoundsRig.h"
#include "songfile/format/SongText.h"
#include "synth/SynthPage.h"

using namespace iconsequence;
using test::soundCalled;
using test::valueOf;

// The list shows a change at once, and the files follow. So a name can be free in the list while a sound on the disk
// still has it, and keeps it when the drive refuses the change.

namespace {
struct TakenRig : test::SoundsRig {
    TakenRig()
    {
        settle();
        saveNew("A", 0.25);
        settle();
    }

    void saveNew(const char* name, double value) { REQUIRE(own->save({soundCalled(name, value)})); }
    void replace(const char* name, double value) { REQUIRE(SoundsRig::replace({soundCalled(name, value)})); }

    // The app may not give any file this name, or not write at all.
    void refuseTheName(const char* name)
    {
        theDisk.beforeRename = [file = pathTo(fileCalled(name)).filename()](const auto&, const auto& to) {
            return to.filename() == file ? std::optional{DiskResult::notAllowed} : std::nullopt;
        };
    }
    void refuseToWrite()
    {
        theDisk.beforeRename = [](const auto&, const auto&) { return std::optional{DiskResult::notAllowed}; };
    }
    void refuseToDeleteAOnce()
    {
        theDisk.beforeRemoveOurs = [this, file = pathTo(fileCalled("A")).filename()](const auto& path) {
            return path.filename() == file && deletes++ == 0 ? std::optional{DiskResult::inUse} : std::nullopt;
        };
    }
    void worksAgain()
    {
        answerAgain();
        theDisk.beforeRename = nullptr;
        theDisk.beforeRemoveOurs = nullptr;
    }

    // Every name in the list with the value that this sound has.
    juce::String sounds() const
    {
        juce::StringArray all;
        for (const auto& preset : own->all())
            for (const auto value : {0.25, 0.5, 0.75})
                if (valueOf(preset.sound) == valueOf(soundCalled("", value)))
                    all.add(toText(preset.sound.name) + " " + juce::String(value));
        return all.joinIntoString(", ");
    }

    void checkNowAndAfterARestart(const char* expected)
    {
        CHECK(sounds() == expected);
        restart();
        CHECK(sounds() == expected);
    }

    bool hasHeard(const char* words) const
    {
        return std::ranges::any_of(asked, [&](const auto& one) { return one.first.title.contains(words); });
    }

    bool closes()
    {
        asked.clear();
        mayClose = false;
        own->finish([this](bool may) { mayClose = may; });
        settle();
        return mayClose;
    }

    std::atomic<int> deletes = 0;
    bool mayClose = false;
};
} // namespace

TEST_CASE("a new sound never replaces one that keeps its name because its rename is refused")
{
    TakenRig rig;
    rig.refuseTheName("B");
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.saveNew("A", 0.5);
    rig.settle();
    CHECK(rig.hasHeard("was not renamed"));
    CHECK(rig.hasHeard("A 2"));
    CHECK(rig.closes());
    rig.checkNowAndAfterARestart("A 0.25, A 2 0.5");
}

TEST_CASE("a new sound never replaces one whose rename ends late")
{
    for (const auto givesUp : {false, true}) {
        CAPTURE(givesUp);
        TakenRig rig;
        rig.stopAnsweringAbout("B", 0);
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.saveNew("A", 0.5);
        rig.settle();
        CHECK(rig.sounds() == "A 0.25, A 2 0.5");
        REQUIRE(rig.asked[0].first.title.contains("is not finished"));
        if (givesUp)
            rig.asked[0].second.at(1)();
        rig.settle();
        rig.worksAgain();
        CHECK(rig.closes());
        rig.restart();
        CHECK(rig.sounds() == "A 0.25, A 2 0.5, B 0.25");
    }
}

TEST_CASE("the list has the sound of a late rename as well when a new one was given its name")
{
    for (const auto changes : {0, 1}) {
        CAPTURE(changes);
        TakenRig rig;
        rig.stopAnsweringAbout("B", 0);
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.settle();
        CHECK(rig.sounds() == "A 0.25");
        rig.worksAgain();
        rig.saveNew("B", changes == 0 ? 0.75 : 0.5);
        if (changes > 0)
            rig.replace("B", 0.75); // Its save has not been answered yet.
        rig.settle();
        CHECK(rig.closes());
        rig.checkNowAndAfterARestart("A 0.25, B 0.25, B 2 0.75");
    }
}

TEST_CASE("a new sound never replaces one that was not deleted after all")
{
    for (const auto isDeleted : {false, true}) {
        CAPTURE(isDeleted);
        TakenRig rig;
        if (!isDeleted)
            rig.refuseToDeleteAOnce();
        REQUIRE(rig.own->remove({"A"}));
        rig.saveNew("A", 0.5);
        rig.settle();
        CHECK(rig.hasHeard("was not deleted") != isDeleted);
        CHECK(rig.hasHeard("A 2") != isDeleted);
        rig.checkNowAndAfterARestart(isDeleted ? "A 0.5" : "A 0.25, A 2 0.5");
    }
}

TEST_CASE("a rename never replaces a sound that was not deleted after all")
{
    TakenRig rig;
    rig.saveNew("X", 0.75);
    rig.settle();
    rig.refuseToDeleteAOnce();
    REQUIRE(rig.own->remove({"A"}));
    REQUIRE(rig.own->rename({"X"}, "A"));
    SUBCASE("only the rename")
    {
        rig.settle();
        CHECK(rig.hasHeard("was not deleted"));
        CHECK(rig.hasHeard("was not renamed"));
        rig.checkNowAndAfterARestart("A 0.25, X 0.75");
    }
    SUBCASE("and then Replace on the renamed one")
    {
        rig.replace("A", 0.5);
        rig.settle();
        rig.checkNowAndAfterARestart("A 0.25, X 0.5");
    }
}

TEST_CASE("Replace goes to the sound that had the name in the list, whatever it is called by then")
{
    TakenRig rig;
    rig.refuseTheName("B");
    REQUIRE(rig.own->rename({"A"}, "B"));
    SUBCASE("the new one")
    {
        rig.saveNew("A", 0.5);
        rig.replace("A", 0.75);
        rig.settle();
        CHECK(rig.closes());
        rig.checkNowAndAfterARestart("A 0.25, A 2 0.75");
    }
    SUBCASE("the renamed one")
    {
        rig.saveNew("A", 0.5);
        rig.replace("B", 0.75);
        rig.settle();
        CHECK(rig.closes());
        rig.checkNowAndAfterARestart("A 2 0.5, B 0.75"); // The old A was still in the way of the new one.
    }
}

TEST_CASE("Delete and Rename go to the sound that had the name in the list too")
{
    TakenRig rig;
    rig.refuseTheName("B");
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.saveNew("A", 0.5);
    const char* expected = nullptr;
    SUBCASE("Delete the new one")
    {
        REQUIRE(rig.own->remove({"A"}));
        expected = "A 0.25";
    }
    SUBCASE("Rename the new one")
    {
        REQUIRE(rig.own->rename({"A"}, "C"));
        expected = "A 0.25, C 0.5";
    }
    rig.settle();
    rig.checkNowAndAfterARestart(expected);
}

TEST_CASE("new sounds that meet taken names get the next free ones")
{
    TakenRig rig;
    const char* expected = nullptr;
    SUBCASE("a sound has the next name already")
    {
        rig.saveNew("A 2", 0.75);
        rig.settle();
        rig.refuseTheName("B");
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.saveNew("A", 0.5);
        expected = "A 0.25, A 2 0.75, A 3 0.5";
    }
    SUBCASE("the next one is saved with the name that the first one gets")
    {
        rig.refuseTheName("B");
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.saveNew("A", 0.5);
        rig.saveNew("A 2", 0.75);
        expected = "A 0.25, A 2 0.5, A 3 0.75";
    }
    rig.settle();
    CHECK(rig.closes());
    rig.checkNowAndAfterARestart(expected);
}

TEST_CASE("a new sound that met a taken name and was not saved can be tried again")
{
    TakenRig rig;
    rig.refuseToWrite();
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.saveNew("A", 0.5);
    rig.settle();
    CHECK(rig.sounds() == "A 0.25, A 2 0.5");
    CHECK(rig.hasHeard("was not saved"));
    CHECK_FALSE(rig.closes());
    CHECK(rig.asked.back().first.title.contains("A 2"));
    rig.worksAgain();
    SUBCASE("at Quit")
    {
        const auto tryAgain = rig.asked.back().second.at(0);
        tryAgain();
        rig.settle();
        CHECK(rig.mayClose);
        rig.checkNowAndAfterARestart("A 0.25, A 2 0.5");
    }
    SUBCASE("with Replace")
    {
        rig.replace("A 2", 0.75);
        rig.settle();
        CHECK(rig.closes());
        rig.checkNowAndAfterARestart("A 0.25, A 2 0.75");
    }
}

TEST_CASE("after Give up of a new sound that met a taken name, both are still there")
{
    TakenRig rig;
    rig.theDisk.beforeRemoveOurs = [](const auto&) { return std::optional{DiskResult::inUse}; };
    rig.stopAnsweringAbout("A 2", 0);
    REQUIRE(rig.own->remove({"A"}));
    rig.saveNew("A", 0.5);
    rig.settle();
    CHECK(rig.sounds() == "A 0.25, A 2 0.5");
    const auto late =
        std::ranges::find_if(rig.asked, [](const auto& one) { return one.first.title.contains("is not finished"); });
    REQUIRE(late != rig.asked.end());
    const auto giveUp = late->second.at(1);
    giveUp();
    rig.settle();
    rig.worksAgain();
    SUBCASE("without doing anything")
    {
        rig.checkNowAndAfterARestart("A 0.25, A 2 0.5");
    }
    SUBCASE("and Replace after that")
    {
        rig.replace("A 2", 0.75);
        rig.settle();
        CHECK(rig.closes());
        rig.checkNowAndAfterARestart("A 0.25, A 2 0.75");
    }
}

TEST_CASE("closing does not ask about a sound that is in its file after two changes were refused")
{
    TakenRig rig;
    rig.refuseToWrite();
    rig.refuseToDeleteAOnce();
    REQUIRE(rig.own->rename({"A"}, "a"));
    SUBCASE("the second is a rename")
    {
        REQUIRE(rig.own->rename({"a"}, "C"));
    }
    SUBCASE("the second is a delete")
    {
        REQUIRE(rig.own->remove({"a"}));
    }
    rig.settle();
    CHECK(rig.sounds() == "A 0.25");
    CHECK(rig.closes());
    rig.checkNowAndAfterARestart("A 0.25");
}

TEST_CASE("new settings of a sound whose rename was refused are not lost")
{
    TakenRig rig;
    rig.refuseToWrite();
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.replace("B", 0.75);
    rig.settle();
    CHECK(rig.sounds() == "A 0.75");
    CHECK_FALSE(rig.closes());
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked[0].first.title.contains(juce::String::fromUTF8("“A”")));
    rig.worksAgain();
    const auto tryAgain = rig.asked[0].second.at(0);
    tryAgain();
    rig.settle();
    CHECK(rig.mayClose);
    rig.checkNowAndAfterARestart("A 0.75");
}

TEST_CASE("new settings that are saved after a refused rename have the new name everywhere")
{
    TakenRig rig;
    std::atomic isFirst{true};
    rig.theDisk.beforeRename = [&](const auto&, const auto&) {
        return isFirst.exchange(false) ? std::optional{DiskResult::notAllowed} : std::nullopt;
    };
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.replace("B", 0.75);
    rig.settle();
    CHECK(rig.closes());
    rig.checkNowAndAfterARestart("B 0.75");
}

TEST_CASE("new settings of a sound are not lost when its rename ends late")
{
    int renamed = 0, notSaved = 0;
    for (const auto everythingStops : {false, true})
        for (int looksThatWork = 0; looksThatWork <= 3; ++looksThatWork) {
            CAPTURE(everythingStops);
            CAPTURE(looksThatWork);
            TakenRig rig;
            rig.stopAnsweringAbout("B", looksThatWork);
            std::atomic renames = 0;
            if (everythingStops)
                rig.theDisk.beforeRename = [&](const auto&, const auto&) {
                    return renames++ == 0 ? std::nullopt : std::optional{DiskResult::unreachable};
                };
            REQUIRE(rig.own->rename({"A"}, "B"));
            rig.replace("B", 0.75);
            rig.settle();
            if (!rig.hasHeard("is not finished"))
                continue;
            const auto isRenamed = !rig.hasHeard("was not renamed"); // Then only the new settings are late.
            renamed += isRenamed ? 1 : 0;
            CHECK(rig.sounds() == (isRenamed ? "B 0.75" : "A 0.75"));
            const auto closes = rig.closes();
            rig.worksAgain();
            if (!closes) {
                ++notSaved;
                CHECK(rig.asked.back().first.title.contains(juce::String::fromUTF8(isRenamed ? "“B”" : "“A”")));
                const auto tryAgain = rig.asked.back().second.at(0);
                tryAgain();
                rig.settle();
            }
            CHECK(rig.closes());
            rig.checkNowAndAfterARestart(isRenamed ? "B 0.75" : "A 0.75, B 0.25");
        }
    CHECK(renamed > 0);
    CHECK(notSaved > renamed);
}

TEST_CASE("a sound that stays in its file when it is renamed is never there twice, also when that ends late")
{
    for (const auto hasOldFileName : {false, true}) {
        int late = 0;
        for (const auto everythingStops : {false, true})
            for (int looksThatWork = 0; looksThatWork <= 3; ++looksThatWork) {
                CAPTURE(hasOldFileName);
                CAPTURE(everythingStops);
                CAPTURE(looksThatWork);
                TakenRig rig;
                const char *from = "Lead 1/2", *to = "Lead 1-2";
                if (hasOldFileName) { // "B" in the file of "A".
                    from = "B", to = "A";
                    rig.refuseTheName("B");
                    REQUIRE(rig.own->rename({"A"}, "B"));
                    rig.replace("B", 0.5); // Goes into the file that the sound still has.
                } else {
                    REQUIRE(rig.own->remove({"A"}));
                    rig.saveNew(from, 0.5);
                }
                rig.settle();
                REQUIRE(rig.files().size() == 1);
                REQUIRE(rig.fileCalled(to).existsAsFile());

                rig.worksAgain();
                rig.stopAnsweringAbout(to, looksThatWork);
                std::atomic renames = 0;
                if (everythingStops)
                    rig.theDisk.beforeRename = [&](const auto&, const auto&) {
                        return renames++ == 0 ? std::nullopt : std::optional{DiskResult::unreachable};
                    };
                REQUIRE(rig.own->rename({from}, to));
                rig.settle();
                late += rig.hasHeard("is not finished") ? 1 : 0;
                rig.worksAgain();
                CHECK(rig.closes());
                CHECK(rig.own->all().size() == 1);
                const auto name = rig.own->all()[0].sound.name;
                CHECK((name == from || name == to));
                rig.checkNowAndAfterARestart((name + " 0.5").c_str());
            }
        CHECK(late > 0);
    }
}

TEST_CASE("a new sound is refused when the list has its name, and Replace is not")
{
    TakenRig rig;
    CHECK_FALSE(rig.own->save({soundCalled("a", 0.5)}).ok());
    rig.settle();
    CHECK(rig.sounds() == "A 0.25");
    rig.start(); // The list has not been read yet.
    CHECK_FALSE(rig.own->save({soundCalled("A", 0.5)}).ok());
    rig.settle();
    CHECK_FALSE(rig.own->save({soundCalled("A", 0.5)}).ok());
    rig.settle();
    rig.checkNowAndAfterARestart("A 0.25");
    rig.replace("A", 0.5);
    rig.settle();
    rig.checkNowAndAfterARestart("A 0.5");
    CHECK(rig.files().size() == 1);
}

namespace {
const juce::String stillInUse = "This name is still in use while an earlier change is being saved. Try again in a "
                                "moment, or choose another name.";

bool shows(const juce::Component& parent, const juce::String& text)
{
    return std::ranges::any_of(parent.getChildren(), [&](const juce::Component* child) {
        const auto* label = dynamic_cast<const juce::Label*>(child);
        return child->isVisible() && ((label != nullptr && label->getText() == text) || shows(*child, text));
    });
}
} // namespace

TEST_CASE("from the button to the file, a new sound waits for its name, and no older one is lost")
{
    TakenRig rig;
    bool driveRefuses = false;
    const char* expected = nullptr;
    SUBCASE("the older one gets its new name")
    {
        expected = "A 0.5, B 0.25";
    }
    SUBCASE("the older one keeps the name")
    {
        driveRefuses = true;
        expected = "A 0.5";
    }
    {
        test::Rig app;
        auto song = makeNewSong();
        song.instruments = {soundCalled("X", 0.5)};
        REQUIRE(app.app.workspace.openSong(song).ok());
        PresetList presets{builtInPresets(), *rig.own, app.app};
        OpenInstrument instrument{app.app, controlTable(), presets};
        SynthPage page{app.app, instrument, SynthPage::Shows::controls};
        page.setSize(1248, 172);
        auto& title = page.titleRow();
        title.setSize(1040, look::size::touchTarget);
        const auto settle = [&] {
            app.deliverChanges();
            rig.settle();
        };
        auto& name = *test::partOf<juce::TextEditor>(title);
        const auto isOpen = [&] { return name.getParentComponent()->isVisible(); };

        test::PageRig::button(title, "Save as").onClick();
        test::PageRig::button(page, "Custom 1").onClick();
        settle();
        name.setText("A");
        settle();
        test::PageRig::button(title, "Replace"); // The list has the old one, so the name is not free yet.
        juce::WaitableEvent mayAnswer;
        rig.theDisk.beforeRename = [&, file = pathTo(rig.fileCalled("B")).filename()](const auto&, const auto& to) {
            if (to.filename() != file)
                return std::optional<DiskResult>{};
            mayAnswer.wait(5000);
            return driveRefuses ? std::optional{DiskResult::notAllowed} : std::nullopt;
        };
        REQUIRE(rig.own->rename({"A"}, "B"));
        for (const auto* typed : {"B", "A"}) {
            name.setText(typed);
            test::deliverMessages();
        }
        test::PageRig::button(title, "Save").onClick(); // The list has no A, and the drive may still have it.
        CHECK(rig.sounds() == "B 0.25");
        CHECK(isOpen());
        CHECK(shows(title, stillInUse));

        mayAnswer.signal();
        settle();
        CHECK(isOpen());
        CHECK(name.getText() == "A");
        if (driveRefuses) {
            CHECK_FALSE(shows(title, stillInUse));
            name.keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
            settle();
            CHECK(rig.sounds() == "A 0.25"); // It takes a click on Replace.
            juce::Thread::sleep(600);        // The warning has to have shown for half a second.
        }
        test::PageRig::button(title, driveRefuses ? "Replace" : "Save").onClick();
        settle();
        CHECK_FALSE(isOpen());
        CHECK(instrument.sound()->name == "A");
        CHECK(instrument.preset()->sound->name == "A");
        CHECK_FALSE(instrument.differsFromPreset());
    }
    rig.checkNowAndAfterARestart(expected);
    CHECK_FALSE(rig.hasHeard("is called"));
}

TEST_CASE("an instrument belongs to the sound that it was saved as, whatever that is called by then")
{
    TakenRig rig;
    const char* expected = nullptr;
    {
        test::Rig app;
        auto song = makeNewSong();
        song.instruments = {soundCalled("X", 0.5)};
        REQUIRE(app.app.workspace.openSong(song).ok());
        PresetList presets{builtInPresets(), *rig.own, app.app};
        OpenInstrument instrument{app.app, controlTable(), presets};
        REQUIRE(instrument.saveAs("D"));
        REQUIRE(rig.own->rename({"D"}, "E"));
        rig.settle();
        rig.saveNew("D", 0.75);
        rig.settle();
        REQUIRE(rig.sounds() == "A 0.25, D 0.75, E 0.5");
        REQUIRE(instrument.sound()->name == "D"); // Its name belongs to the song.
        REQUIRE(instrument.preset());
        CHECK(instrument.preset()->sound->name == "E");
        CHECK_FALSE(instrument.differsFromPreset());

        SUBCASE("Rename")
        {
            REQUIRE(instrument.renamePreset("C"));
            CHECK(instrument.preset()->sound->name == "C");
            expected = "A 0.25, C 0.5, D 0.75";
        }
        SUBCASE("Delete")
        {
            REQUIRE(rig.own->remove(instrument.preset()->ownId()));
            CHECK_FALSE(instrument.preset()); // The other sound with its name is not this one.
            expected = "A 0.25, D 0.75";
        }
        SUBCASE("after a control was turned, in a copy, and after Undo")
        {
            const auto& control = controlTable().front();
            instrument.set(control, control.highest);
            instrument.addCopy();
            CHECK(instrument.preset()->sound->name == "E");
            instrument.open(1);
            for (int steps = 0; steps < 3; ++steps)
                app.app.workspace.undo();
            CHECK(instrument.sound()->name == "X");
            CHECK_FALSE(instrument.preset());
            app.app.workspace.redo();
            CHECK(instrument.sound()->name == "D");
            CHECK(instrument.preset()->sound->name == "E");
            expected = "A 0.25, D 0.75, E 0.5";
        }
        rig.settle();
    }
    rig.checkNowAndAfterARestart(expected);
}

namespace {
// The instrument of a song has the sound A. The person renames or deletes that one, turns a control, and saves the
// instrument as A again. When the drive refuses the first of these, the older A is still there.
struct UsesNameAgain : TakenRig {
    UsesNameAgain()
    {
        instrument.load(own->all().front().sound, own->all().front().number);
        REQUIRE(instrument.sound()->name == "A");
    }

    void renameAndSaveAgain()
    {
        REQUIRE(instrument.renamePreset("B"));
        turnAndSaveAgain();
    }
    void deleteAndSaveAgain()
    {
        REQUIRE(own->remove({"A"}));
        turnAndSaveAgain();
    }

    void turn()
    {
        const auto& control = controlTable().front();
        instrument.set(control, control.lowest + 0.5 * (control.highest - control.lowest));
    }

    // What a person would do: try once more when the drive has answered, or else take another name.
    void turnAndSaveAgain()
    {
        turn();
        for (const auto* name : {"A", "A", "C"}) {
            if (instrument.saveAs(name))
                return;
            settle();
        }
        FAIL("the sound could not be saved");
    }

    // A file says nothing about where a sound came from.
    void openAgain(Song song)
    {
        for (auto& each : song.instruments)
            each.sound = Identity();
        REQUIRE(app.app.workspace.openSong(std::move(song)));
    }

    // Replace, Rename and Delete go to the sound that the page takes the instrument for.
    bool isTakenForAnotherSound() const
    {
        const auto from = instrument.preset();
        return from && valueOf(*from->sound) != valueOf(*instrument.sound());
    }

    test::Rig app;
    PresetList presets{builtInPresets(), *own, app.app};
    OpenInstrument instrument{app.app, controlTable(), presets};
};
} // namespace

namespace {
bool isStillInUse(const Status& status)
{
    return !status && toText(status.error().message) == stillInUse;
}
} // namespace

TEST_CASE("after a song is opened again, its instrument is not taken for the older sound with the name it was to get")
{
    for (const auto isDeleted : {false, true})
        for (const auto closesFirst : {false, true}) {
            CAPTURE(isDeleted);
            CAPTURE(closesFirst); // Before the drive has answered.
            UsesNameAgain rig;
            if (isDeleted) {
                rig.refuseToDeleteAOnce();
                rig.deleteAndSaveAgain();
            } else {
                rig.refuseTheName("B");
                rig.renameAndSaveAgain();
            }
            if (!closesFirst)
                rig.settle();
            const auto song = rig.app.app.editor.song();
            rig.settle();
            CHECK_FALSE(rig.isTakenForAnotherSound());
            rig.openAgain(song);
            CHECK(valueOf(*rig.instrument.sound()) == valueOf(soundCalled("", 0.5)));
            CHECK_FALSE(rig.isTakenForAnotherSound());
        }
}

TEST_CASE("Undo goes back to the sound that an instrument had, also after its name was used again")
{
    for (const auto isRefused : {false, true}) {
        CAPTURE(isRefused);
        UsesNameAgain rig;
        if (isRefused)
            rig.refuseTheName("B");
        rig.renameAndSaveAgain();
        rig.settle();
        const auto isAsBefore = [&] {
            const auto& now = *rig.instrument.sound();
            return now.name == "A" && valueOf(now) == valueOf(soundCalled("", 0.25));
        };
        while (!isAsBefore() && rig.app.app.editor.canUndo())
            rig.app.app.workspace.undo();
        REQUIRE(isAsBefore());
        REQUIRE(rig.instrument.preset());
        CHECK_FALSE(rig.isTakenForAnotherSound());
    }
}

TEST_CASE("a name that an older sound may still have goes to no other one until the drive has answered")
{
    UsesNameAgain rig;
    const char* expected = nullptr;
    SUBCASE("while it is renamed")
    {
        REQUIRE(rig.instrument.renamePreset("B"));
        CHECK(isStillInUse(rig.instrument.saveAs("a")));
        CHECK(rig.sounds() == "B 0.25");
        rig.settle();
        REQUIRE(rig.instrument.saveAs("a"));
        expected = "a 0.25, B 0.25";
    }
    SUBCASE("while it is renamed twice")
    {
        REQUIRE(rig.instrument.renamePreset("B"));
        REQUIRE(rig.instrument.renamePreset("C"));
        CHECK(isStillInUse(rig.instrument.saveAs("A")));
        CHECK(isStillInUse(rig.instrument.saveAs("B")));
        REQUIRE(rig.instrument.renamePreset("B")); // Its own name.
        rig.settle();
        REQUIRE(rig.instrument.saveAs("C"));
        expected = "B 0.25, C 0.25";
    }
    SUBCASE("while it is deleted")
    {
        REQUIRE(rig.own->remove({"A"}));
        CHECK(isStillInUse(rig.instrument.saveAs("A")));
        CHECK(rig.own->all().empty());
        REQUIRE(rig.instrument.saveAs("X"));
        CHECK(isStillInUse(rig.instrument.renamePreset("A")));
        CHECK(rig.sounds() == "X 0.25");
        rig.settle();
        REQUIRE(rig.instrument.renamePreset("A"));
        expected = "A 0.25";
    }
    SUBCASE("while its rename can still end late")
    {
        rig.stopAnsweringAbout("B", 0);
        REQUIRE(rig.instrument.renamePreset("B"));
        rig.settle();
        REQUIRE(rig.sounds() == "A 0.25");
        CHECK(isStillInUse(rig.instrument.saveAs("B")));
        rig.worksAgain();
        SUBCASE("and it does")
        {
            CHECK(rig.closes()); // Tries it once more.
            CHECK(rig.sounds() == "A 0.25, B 0.25");
        }
        SUBCASE("and it is renamed once more")
        {
            REQUIRE(rig.instrument.renamePreset("B"));
            rig.settle();
            CHECK(rig.sounds() == "B 0.25");
        }
        expected = rig.sounds() == "B 0.25" ? "B 0.25" : "A 0.25, B 0.25";
    }
    rig.settle();
    CHECK(rig.closes());
    CHECK_FALSE(rig.hasHeard("is called"));
    rig.checkNowAndAfterARestart(expected);
}

TEST_CASE("after Give up of a rename, its new name can be used again as soon as the drive answers")
{
    for (const auto isRenamed : {false, true}) {
        CAPTURE(isRenamed);
        UsesNameAgain rig;
        rig.stopAnsweringAbout("B", 0);
        REQUIRE(rig.instrument.renamePreset("B"));
        rig.settle();
        REQUIRE(rig.asked.size() == 2);
        REQUIRE(rig.asked[0].first.title.contains("is not finished"));
        const auto giveUp = rig.asked[0].second.at(1);
        giveUp();
        rig.settle();
        REQUIRE(rig.fileCalled("B").existsAsFile());
        if (!isRenamed)
            REQUIRE(rig.fileCalled("B").deleteFile());
        rig.asked.clear();

        rig.turn();
        for (int tries = 0; tries < 2; ++tries) {
            CHECK(isStillInUse(rig.instrument.saveAs("B")));
            rig.settle();
            CHECK(rig.sounds() == "A 0.25");
        }
        rig.worksAgain();
        CHECK(isStillInUse(rig.instrument.saveAs("B"))); // It looks again now.
        rig.settle();
        if (isRenamed) {
            CHECK(rig.sounds() == "A 0.25, B 0.25");
            CHECK(rig.hasHeard("is saved now"));
            REQUIRE(rig.instrument.saveAs("C"));
        } else {
            CHECK(rig.asked.empty());
            REQUIRE(rig.instrument.saveAs("B"));
        }
        rig.settle();
        CHECK(rig.closes());
        CHECK_FALSE(rig.hasHeard("is called"));
        rig.checkNowAndAfterARestart(isRenamed ? "A 0.25, B 0.25, C 0.5" : "A 0.25, B 0.5");
    }
}

TEST_CASE("a change of capitals that ended late does not keep the name of a sound that was deleted")
{
    int late = 0;
    for (const auto givesUp : {false, true})
        for (const auto everythingStops : {false, true})
            for (int looksThatWork = 0; looksThatWork <= 3; ++looksThatWork) {
                CAPTURE(givesUp);
                CAPTURE(everythingStops);
                CAPTURE(looksThatWork);
                UsesNameAgain rig;
                rig.stopAnsweringAbout("A", looksThatWork);
                std::atomic renames = 0;
                if (everythingStops)
                    rig.theDisk.beforeRename = [&](const auto&, const auto&) {
                        return renames++ == 0 ? std::nullopt : std::optional{DiskResult::unreachable};
                    };
                REQUIRE(rig.instrument.renamePreset("a"));
                rig.settle();
                if (!rig.hasHeard("is not finished"))
                    continue;
                ++late;
                if (givesUp) {
                    const auto giveUp = rig.asked[0].second.at(1);
                    giveUp();
                    rig.settle();
                }
                rig.worksAgain();
                REQUIRE(rig.own->remove(rig.own->all().front().id()));
                rig.settle();
                REQUIRE(rig.own->all().empty());
                rig.turn();
                if (!rig.instrument.saveAs("A")) {
                    rig.settle();
                    REQUIRE(rig.instrument.saveAs("A"));
                }
                rig.settle();
                CHECK(rig.closes());
                CHECK(rig.sounds() == "A 0.5");
            }
    CHECK(late > 0);
}

TEST_CASE("an instrument stays with its sound when the app had to call that one A 2")
{
    TakenRig rig;
    const char* expected = nullptr;
    {
        test::Rig app;
        PresetList presets{builtInPresets(), *rig.own, app.app};
        OpenInstrument instrument{app.app, controlTable(), presets};
        rig.refuseTheName("B");
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.saveNew("A", 0.5);
        const auto chosen = rig.own->all().front();
        instrument.load(chosen.sound, chosen.number);
        rig.settle();
        REQUIRE(rig.sounds() == "A 0.25, A 2 0.5");
        REQUIRE(instrument.sound()->name == "A");
        REQUIRE(instrument.preset());
        CHECK(instrument.preset()->sound->name == "A 2");
        CHECK(instrument.shownName() == "A 2");
        CHECK_FALSE(instrument.differsFromPreset());
        for (const auto& [question, answers] : rig.asked) // So the message must not say that it has another name.
            CHECK_FALSE(question.text.contains("instrument"));
        SUBCASE("Rename")
        {
            REQUIRE(instrument.renamePreset("C"));
            expected = "A 0.25, C 0.5";
        }
        SUBCASE("Delete")
        {
            REQUIRE(instrument.deletePreset());
            CHECK_FALSE(instrument.preset());
            expected = "A 0.25";
        }
        rig.settle();
    }
    rig.checkNowAndAfterARestart(expected);
}

TEST_CASE("in a song that is opened after a restart, the name decides, and the instrument shows that it differs")
{
    TakenRig rig;
    std::string text;
    const auto rules = soundRulesOf(controlTable());
    {
        test::Rig app;
        PresetList presets{builtInPresets(), *rig.own, app.app};
        OpenInstrument instrument{app.app, controlTable(), presets};
        instrument.load(rig.own->all().front().sound, rig.own->all().front().number);
        REQUIRE(instrument.renamePreset("B"));
        rig.settle();
        instrument.set(controlTable().front(), controlTable().front().highest);
        REQUIRE(instrument.saveAs("A"));
        rig.settle();
        for (int steps = 0; steps < 3; ++steps)
            app.app.workspace.undo();
        CHECK(instrument.preset()->sound->name == "B");
        text = songToText(app.app.editor.song(), rules).value();
    }
    rig.restart();
    REQUIRE(rig.names() == "A, B");
    test::Rig app;
    PresetList presets{builtInPresets(), *rig.own, app.app};
    OpenInstrument instrument{app.app, controlTable(), presets};
    REQUIRE(app.app.workspace.openSong(songFromText(text, rules).value().song));
    REQUIRE(instrument.sound()->name == "A");
    REQUIRE(instrument.preset());
    CHECK(instrument.preset()->sound->name == "A");
    CHECK(instrument.differsFromPreset());
}
