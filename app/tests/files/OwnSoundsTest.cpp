#include "SoundsRig.h"
#include "synth/PresetList.h"

using namespace iconsequence;
using test::soundCalled;
using test::SoundsRig;
using test::valueOf;

TEST_CASE("own sounds are still there the next time the app starts")
{
    SoundsRig rig;
    rig.settle();
    CHECK(rig.own->areKeptForNextTime());
    CHECK_FALSE(rig.folders.sounds.exists()); // Made when it is first needed.
    REQUIRE(rig.own->save({soundCalled("Deep bass")}));
    REQUIRE(rig.own->save({soundCalled("Air")}));
    CHECK(rig.names() == "Air, Deep bass"); // At once.

    rig.restart(); // Without waiting for the disk first.
    REQUIRE(rig.names() == "Air, Deep bass");
    CHECK(rig.own->all()[1].sound.controls.at(std::string{controlTable().front().id}) ==
          soundCalled("").controls.begin()->second);
    CHECK(rig.asked.empty());

    SUBCASE("saving again replaces the file")
    {
        REQUIRE(rig.replace({soundCalled("Deep bass", 0.75)}));
        rig.settle();
        CHECK(rig.files().size() == 2);
        rig.restart();
        CHECK(rig.own->all()[1].sound.controls.begin()->second != soundCalled("").controls.begin()->second);
    }
    SUBCASE("rename")
    {
        REQUIRE(rig.own->rename({"Deep bass"}, "Low bass"));
        REQUIRE(rig.own->rename({"Air"}, "AIR"));
        rig.settle();
        CHECK(rig.files().size() == 2);
        rig.restart();
        CHECK(rig.names() == "AIR, Low bass");
    }
    SUBCASE("delete")
    {
        REQUIRE(rig.own->remove({"Air"}));
        rig.settle();
        CHECK(rig.files().size() == 1);
        rig.restart();
        CHECK(rig.names() == "Deep bass");
    }
    for (const auto& [question, then] : rig.asked)
        FAIL_CHECK(question.title, " ", question.text);
}

namespace {
// A "Bass" in the folder Soft and another one in the folder Hard, also after the app has started again.
struct TwoBassFiles : SoundsRig {
    explicit TwoBassFiles(bool startsAgain)
    {
        settle();
        REQUIRE(own->save({soundCalled("Bass", 0.1), "Soft"}));
        REQUIRE(own->save({soundCalled("Bass", 0.2), "Hard"}));
        settle();
        REQUIRE(soft.existsAsFile());
        REQUIRE(hard.existsAsFile());
        softBefore = soft.loadFileAsString();
        hardBefore = hard.loadFileAsString();
        REQUIRE(softBefore != hardBefore);
        if (startsAgain)
            restart();
        REQUIRE(kept() == "Hard/Bass, Soft/Bass");
    }

    juce::File fileIn(const char* folder, const char* name) const
    {
        return folders.sounds.getChildFile(folder).getChildFile(name + toText(soundFile.ending));
    }

    juce::String kept() const
    {
        juce::StringArray all;
        for (const auto& preset : own->all())
            all.add(preset.folder + "/" + preset.sound.name);
        all.sort(false);
        return all.joinIntoString(", ");
    }

    juce::File soft = fileIn("Soft", "Bass"), hard = fileIn("Hard", "Bass");
    juce::String softBefore, hardBefore;
};

void changeOneOfTwo(bool startsAgain)
{
    TwoBassFiles rig{startsAgain};
    juce::String expected;
    SUBCASE("replaced")
    {
        REQUIRE(rig.replace({soundCalled("Bass", 0.9), "Hard"}));
        rig.settle();
        CHECK(rig.hard.loadFileAsString() != rig.hardBefore);
        expected = "Hard/Bass, Soft/Bass";
    }
    SUBCASE("renamed")
    {
        REQUIRE(rig.own->rename({"Bass", "Hard"}, "Lead"));
        rig.settle();
        CHECK_FALSE(rig.hard.exists());
        CHECK(rig.fileIn("Hard", "Lead").existsAsFile());
        expected = "Hard/Lead, Soft/Bass";
    }
    SUBCASE("deleted")
    {
        REQUIRE(rig.own->remove({"Bass", "Hard"}));
        rig.settle();
        CHECK_FALSE(rig.hard.exists());
        expected = "Soft/Bass";
    }
    SUBCASE("a third one, in no folder")
    {
        REQUIRE(rig.own->save({soundCalled("Bass", 0.9)}));
        rig.settle();
        CHECK(rig.folders.sounds.getChildFile("Bass" + toText(soundFile.ending)).existsAsFile());
        CHECK(rig.hard.loadFileAsString() == rig.hardBefore);
        expected = "/Bass, Hard/Bass, Soft/Bass";
    }
    CHECK(rig.soft.loadFileAsString() == rig.softBefore);
    CHECK(rig.kept() == expected);
    rig.restart();
    CHECK(rig.kept() == expected);
    CHECK(rig.asked.empty());
}
} // namespace

TEST_CASE("the person's own waves are kept beside the sounds, and still waves the next time the app starts")
{
    SoundsRig rig;
    test::Rig app;
    rig.settle();
    const DrawnWave tent{"Tent", {-10'000, 10'000, -10'000}};
    REQUIRE(rig.own->save({soundCalled("Tent")})); // A sound can have the same name.
    REQUIRE(rig.own->save(asOwnWave(tent)));
    rig.restart();

    REQUIRE(rig.own->all().size() == 2);
    const PresetList sounds{builtInPresets(), *rig.own, app.app};
    const auto waves = PresetList::ofWaves(*rig.own);
    REQUIRE(sounds.allNamed("Tent").size() == 1);
    REQUIRE(waves.allNamed("Tent").size() == 1);
    CHECK(sounds.allNamed("Tent").front().id != waves.allNamed("Tent").front().id);
    CHECK(sounds.folders().size() == 3); // This song, Defaults and Custom 1. Only the disk shows that of the waves.
    const auto kept = waves.allNamed("Tent").front();
    CHECK(kept.sound->controls.at("drawn_wave") == ControlValue{tent});
    CHECK(std::ranges::none_of(rig.own->all(), [](const OwnPreset& own) { return own.report.newer; }));

    REQUIRE(rig.own->remove(kept.ownId()));
    rig.settle();
    CHECK(rig.files().size() == 1);
    CHECK(sounds.allNamed("Tent").size() == 1);
    CHECK(rig.asked.empty());
}

TEST_CASE("a sound and a wave share a folder on the disk, and neither takes the place of the other")
{
    SoundsRig rig;
    test::Rig app;
    rig.settle();
    const DrawnWave tent{"Tent", {-10'000, 10'000, -10'000}};
    REQUIRE(rig.own->save(asOwnWave(tent)));
    REQUIRE(rig.own->save({soundCalled("Sea"), "Waves"})); // As in a folder that somebody has made by hand.
    const auto check = [&](int foldersInList) {
        rig.restart();
        const PresetList sounds{builtInPresets(), *rig.own, app.app};
        const auto waves = PresetList::ofWaves(*rig.own);
        CHECK(static_cast<int>(sounds.folders().size()) == foldersInList);
        CHECK(sounds.problemWithFolderName("waves"));
        CHECK(sounds.problemWith({"tent", "Waves"}));
        CHECK_FALSE(sounds.problemWith({"tent", ""}));
        CHECK(waves.problemWith(idOfOwnWave("sea")).has_value() == (foldersInList == 4));
        CHECK_FALSE(rig.own->save({soundCalled("tent"), "Waves"}));
        CHECK_FALSE(rig.own->rename({"Sea", "Waves"}, "Tent"));
        REQUIRE(waves.allNamed("Tent").size() == 1);
        CHECK(*drawnWaveIn(waves.allNamed("Tent").front().sound->controls) == tent);
    };
    check(4);
    REQUIRE(rig.own->remove({"Sea", "Waves"}));
    rig.settle();
    check(3);
    CHECK(rig.files().size() == 1);
    CHECK(rig.asked.empty());
}

TEST_CASE("a sound with a drawn wave is still a sound the next time the app starts, wherever it is")
{
    SoundsRig rig;
    test::Rig app;
    rig.settle();
    const DrawnWave tent{"Tent", {-10'000, 10'000, -10'000}};
    auto plain = asOwnWave(tent).sound;
    auto quiet = plain;
    plain.name = "Plain";
    quiet.name = "Quiet";
    quiet.controls["sustain"] = 20.0;
    auto four = plain;
    four.name = "Four";
    for (auto& oscillator : four.otherOscillators) {
        oscillator = plain.controls;
        oscillator["oscillator"] = "on";
    }
    REQUIRE(rig.own->save({plain})); // As Save as does. Only its place tells it from a wave.
    REQUIRE(rig.own->save({quiet, "Waves"}));
    REQUIRE(rig.own->save({plain, "Pads"}));
    REQUIRE(rig.own->save({four, "Pads"}));
    rig.restart();

    REQUIRE(rig.own->all().size() == 4);
    const PresetList sounds{builtInPresets(), *rig.own, app.app};
    const auto waves = PresetList::ofWaves(*rig.own);
    CHECK(sounds.allNamed("Plain").size() == 2);
    CHECK(sounds.allNamed("Quiet").size() == 1);
    const auto inPads = sounds.soundsIn({SoundFolder::Kind::own, "Pads"});
    REQUIRE(inPads.size() == 2);
    REQUIRE(inPads.front().sound->name == "Four");
    for (size_t oscillator = 0; oscillator <= four.otherOscillators.size(); ++oscillator) {
        const auto* drawn = drawnWaveIn(settingsOf(*inPads.front().sound, oscillator));
        REQUIRE(drawn != nullptr);
        CHECK(*drawn == tent);
    }
    CHECK(waves.allNamed("Plain").empty());
    CHECK(waves.allNamed("Quiet").empty());
}

TEST_CASE("an app that lies in its folder in Documents and cannot write there shows each sound once")
{
    SoundsRig rig;
    rig.settle();
    REQUIRE(rig.own->save({soundCalled("Air")}));
    rig.settle();
    rig.folders.homeInDocuments = rig.folders.sounds.getParentDirectory();
    rig.folders.homeTakesFiles = false;
#if !JUCE_WINDOWS // Only an administrator can make links there.
    const auto giveSecondName = [&] {
        const auto link = rig.disk.folder.getChildFile("link");
        REQUIRE(rig.folders.homeInDocuments.createSymbolicLink(link, false));
        rig.folders.homeInDocuments = link;
    };
    SUBCASE("which has a second name")
    {
        giveSecondName();
    }
    SUBCASE("which has a second name, and the system cannot compare the two")
    {
        giveSecondName();
        rig.theDisk.cannotCompare = [](const auto&) { return true; };
    }
#endif
    SUBCASE("which has one name") {}
    rig.restart();
    CHECK(rig.names() == "Air");

    REQUIRE(rig.fileCalled("Air").copyFileTo(rig.fileCalled("Water")));
    rig.own->lookForNew();
    rig.settle();
    CHECK(rig.own->all().size() == 2);
    CHECK(rig.asked.empty());
}

TEST_CASE("of two sounds with one name in two folders, only the right file is changed")
{
    SUBCASE("in the same run")
    {
        changeOneOfTwo(false);
    }
    SUBCASE("after the next start")
    {
        changeOneOfTwo(true);
    }
}

TEST_CASE("nothing can be changed before the sounds have been read")
{
    SoundsRig rig;
    CHECK_FALSE(rig.own->save({soundCalled("Air")}).ok());
    CHECK_FALSE(rig.own->rename({"Air"}, "Water").ok());
    CHECK_FALSE(rig.own->remove({"Air"}).ok());
    CHECK(rig.own->all().empty());
    rig.settle();
    CHECK(rig.own->save({soundCalled("Air")}).ok());
}

TEST_CASE("a sound that the list has not shown yet is not replaced by a save under its name")
{
    juce::WaitableEvent mayRead;
    std::atomic<bool> heldRead{false};
    SoundsRig rig;
    rig.settle();
    REQUIRE(rig.own->save({soundCalled("Major Pad 2", 0.25)}));
    rig.settle();
    const auto oldFile = rig.fileCalled("Major Pad 2");
    REQUIRE(oldFile.existsAsFile());
    const auto oldContent = oldFile.loadFileAsString();

    // The drive does not answer at once, so the list has not been read when the save begins.
    rig.theDisk.beforeRead = [&](const auto&) -> std::optional<DiskResult> {
        if (!heldRead.exchange(true))
            mayRead.wait(5000);
        return std::nullopt;
    };
    rig.start();
    CHECK(rig.own->all().empty());
    CHECK_FALSE(rig.own->save({soundCalled("Major Pad 2", 0.75)}).ok());
    mayRead.signal();
    rig.settle();

    bool isOldThere = false;
    for (const auto& file : rig.files())
        isOldThere = isOldThere || file.loadFileAsString() == oldContent;
    CHECK(isOldThere);
    rig.theDisk.beforeRead = nullptr;
}

TEST_CASE("a sound that cannot be written stays in the list, and the person hears why")
{
    SoundsRig rig;
    rig.settle();
    REQUIRE(rig.folders.sounds.create().wasOk()); // A file where the folder should be.
    REQUIRE(rig.own->save({soundCalled("Air")}));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked[0].first.title.contains("Air"));
    CHECK(rig.asked[0].first.title.contains("was not saved"));
    CHECK(rig.names() == "Air");

    REQUIRE(rig.folders.sounds.deleteFile()); // Now it can work.
    SUBCASE("saving once more")
    {
        REQUIRE(rig.replace({soundCalled("Air")}));
    }
    SUBCASE("renaming")
    {
        REQUIRE(rig.own->rename({"Air"}, "Water"));
    }
    const auto expected = rig.names();
    rig.settle();
    rig.restart();
    CHECK(rig.names() == expected);
    CHECK(rig.asked.size() == 1);
}

TEST_CASE("a file that something else has changed is never deleted, and the list says what is there")
{
    SoundsRig rig;
    rig.settle();
    REQUIRE(rig.own->save({soundCalled("Air")}));
    rig.settle();
    REQUIRE(rig.files().size() == 1);
    const auto file = rig.files()[0];
    REQUIRE(file.replaceWithText("Somebody else's work"));

    SUBCASE("delete")
    {
        REQUIRE(rig.own->remove({"Air"}));
        CHECK(rig.names() == "");
        rig.settle();
        CHECK(rig.names() == "Air");
        REQUIRE(rig.asked.size() == 1);
        CHECK(rig.asked[0].first.title.contains("was not deleted"));
    }
    SUBCASE("rename")
    {
        REQUIRE(rig.own->rename({"Air"}, "Water"));
        rig.settle();
        CHECK(rig.names() == "Water");
        REQUIRE(rig.asked.size() == 1);
        CHECK(rig.asked[0].first.title.contains("stays"));
    }
    CHECK(file.loadFileAsString() == "Somebody else's work");
}

TEST_CASE("a renamed own sound keeps changes that could not be saved until they are on the disk")
{
    SoundsRig rig;
    rig.settle();
    const auto& control = controlTable().front();
    const OwnPreset first{soundCalled("A", 0.25)};
    const OwnPreset changed{soundCalled("A", 0.75)};
    REQUIRE(rig.own->save(first));
    rig.settle();

    bool refuseWrites = true;
    rig.theDisk.beforeRename = [&](const auto&, const auto&) -> std::optional<DiskResult> {
        return refuseWrites ? std::optional{DiskResult::notAllowed} : std::nullopt;
    };
    REQUIRE(rig.replace(changed));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked.back().first.title.contains("was not saved"));
    rig.asked.clear();

    SUBCASE("the rename works, and writes what the list shows")
    {
        refuseWrites = false;
        int renames = 0;
        rig.theDisk.beforeRename = [&](const auto&, const auto&) -> std::optional<DiskResult> {
            // Never the older settings first. A crash could leave only these.
            return renames++ == 0 ? std::nullopt : std::optional{DiskResult::notAllowed};
        };
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.settle();
        CHECK(rig.asked.empty());
        rig.restart();
        CHECK(rig.names() == "B");
        CHECK(rig.own->all()[0].sound.controls.at(std::string{control.id}) == changed.sound.controls.begin()->second);
    }
    SUBCASE("the rename fails, so Quit still asks")
    {
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.settle();
        CHECK(rig.names() == "A");
        REQUIRE(rig.asked.size() == 1);
        CHECK(rig.asked.back().first.title.contains("was not renamed"));
        rig.asked.clear();

        std::optional<bool> mayClose;
        rig.own->finish([&](bool may) { mayClose = may; });
        rig.settle();
        CHECK(mayClose == std::nullopt);
        REQUIRE(rig.asked.size() == 1);
        CHECK(rig.asked.back().first.title.contains("not saved as a file"));
        CHECK(rig.asked.back().first.title.contains("A"));

        refuseWrites = false;
        rig.asked.back().second.at(0)(); // Try again.
        rig.settle();
        CHECK(mayClose == true);
        rig.restart();
        CHECK(rig.names() == "A");
        CHECK(rig.own->all()[0].sound.controls.at(std::string{control.id}) == changed.sound.controls.begin()->second);
    }
    SUBCASE("the save was still running when the sound got its new name")
    {
        refuseWrites = false;
        REQUIRE(rig.replace(first));
        rig.settle();
        juce::WaitableEvent isRenamed;
        std::atomic hasFailed{false};
        rig.theDisk.beforeRename = [&](const auto&, const auto&) -> std::optional<DiskResult> {
            if (hasFailed.exchange(true))
                return std::nullopt;
            isRenamed.wait(5000);
            return DiskResult::notAllowed;
        };
        REQUIRE(rig.replace(changed));
        REQUIRE(rig.own->rename({"A"}, "B"));
        isRenamed.signal();
        rig.settle();
        rig.restart();
        CHECK(rig.names() == "B");
        CHECK(rig.own->all()[0].sound.controls.at(std::string{control.id}) == changed.sound.controls.begin()->second);
    }
    SUBCASE("Quit right after the rename waits for the write")
    {
        refuseWrites = false;
        REQUIRE(rig.own->rename({"A"}, "B"));
        bool mayClose = false;
        rig.own->finish([&](bool yes) { mayClose = yes; });
        rig.settle();
        CHECK(mayClose);
        CHECK(rig.asked.empty());
        rig.restart();
        CHECK(rig.names() == "B");
        CHECK(rig.own->all()[0].sound.controls.at(std::string{control.id}) == changed.sound.controls.begin()->second);
    }
}

TEST_CASE("a new sound whose save ends late is known to the files, so Delete removes it")
{
    SoundsRig rig;
    rig.settle();
    const auto aFile = rig.fileCalled("A");
    rig.stopAnsweringAbout("A", 0);
    REQUIRE(rig.own->save({soundCalled("A")}));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked.back().first.title.contains("is not finished"));
    rig.asked.clear();
    REQUIRE(aFile.existsAsFile());

    rig.answerAgain();
    REQUIRE(rig.own->save({soundCalled("Z")}));
    rig.settle();
    rig.asked.clear();

    REQUIRE(rig.own->remove({"A"}));
    rig.settle();
    rig.restart();
    CHECK(rig.names() == "Z");
    CHECK_FALSE(aFile.existsAsFile());
}

TEST_CASE("a sound whose late save ends well is renamed with its newest settings once")
{
    SoundsRig rig;
    rig.settle();
    const auto& control = controlTable().front();
    const OwnPreset first{soundCalled("A", 0.25)};
    const OwnPreset changed{soundCalled("A", 0.75)};
    REQUIRE(rig.own->save(first));
    rig.settle();
    const auto aFile = rig.fileCalled("A");
    rig.stopAnsweringAbout("A", 2);
    REQUIRE(rig.replace(changed));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked.back().first.title.contains("is not finished"));
    rig.asked.clear();

    rig.answerAgain();
    REQUIRE(rig.own->save({soundCalled("Z")}));
    rig.settle();
    rig.asked.clear();
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.settle();
    rig.restart();
    CHECK(rig.names() == "B, Z");
    CHECK(rig.files().size() == 2);
    const auto b =
        std::ranges::find_if(rig.own->all(), [](const OwnPreset& preset) { return preset.sound.name == "B"; });
    REQUIRE(b != rig.own->all().end());
    CHECK(b->sound.controls.at(std::string{control.id}) == changed.sound.controls.begin()->second);
}

TEST_CASE("a sound whose late save replaces it is known with the new checksum")
{
    SoundsRig rig;
    rig.settle();
    const auto& control = controlTable().front();
    const OwnPreset first{soundCalled("A", 0.25)};
    const OwnPreset changed{soundCalled("A", 0.75)};
    REQUIRE(rig.own->save(first));
    rig.settle();
    const auto aFile = rig.fileCalled("A");
    rig.stopAnsweringAbout("A", 2);
    REQUIRE(rig.replace(changed));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked.back().first.title.contains("is not finished"));
    rig.asked.clear();

    rig.answerAgain();
    REQUIRE(rig.own->save({soundCalled("Z")}));
    rig.settle();
    rig.asked.clear();

    SUBCASE("Delete removes the file")
    {
        REQUIRE(rig.own->remove({"A"}));
        rig.settle();
        rig.restart();
        CHECK(rig.names() == "Z");
        CHECK_FALSE(aFile.existsAsFile());
    }
    SUBCASE("Save again replaces the same file")
    {
        const OwnPreset newest{soundCalled("A", 0.5)};
        REQUIRE(rig.replace(newest));
        rig.settle();
        rig.restart();
        CHECK(rig.names() == "A, Z");
        CHECK(rig.files().size() == 2);
        CHECK_FALSE(rig.fileCalled("A 2").existsAsFile());
        const auto a =
            std::ranges::find_if(rig.own->all(), [](const OwnPreset& preset) { return preset.sound.name == "A"; });
        REQUIRE(a != rig.own->all().end());
        CHECK(a->sound.controls.at(std::string{control.id}) == newest.sound.controls.begin()->second);
    }
}

TEST_CASE("an older save that ends late keeps the newer save's place and a warning")
{
    SoundsRig rig;
    rig.settle();
    const auto& control = controlTable().front();
    const OwnPreset first{soundCalled("A", 0.25)};
    const OwnPreset older{soundCalled("A", 0.5)};
    const OwnPreset newer{soundCalled("A", 0.75)};
    const auto aFile = rig.fileCalled("A");
    const auto secondFile = rig.fileCalled("A 2");
    REQUIRE(rig.own->save(first));
    rig.settle();
    rig.stopAnsweringAbout("A", 2);
    REQUIRE(rig.replace(older));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    rig.asked.clear();

    rig.answerAgain();
    SUBCASE("a newer save that worked keeps its place in known")
    {
        REQUIRE(rig.replace(newer));
        rig.settle();
        rig.asked.clear();
        REQUIRE(rig.own->remove({"A"}));
        rig.settle();
        CHECK_FALSE(secondFile.existsAsFile());
        CHECK_FALSE(aFile.existsAsFile());
    }
    SUBCASE("a newer save that failed keeps the warning")
    {
        bool refuseWrites = true;
        rig.theDisk.beforeRename = [&](const auto&, const auto&) -> std::optional<DiskResult> {
            return refuseWrites ? std::optional{DiskResult::notAllowed} : std::nullopt;
        };
        REQUIRE(rig.replace(newer));
        rig.settle();
        CHECK(
            std::ranges::any_of(rig.asked, [](const auto& one) { return one.first.title.contains("was not saved"); }));
        rig.asked.clear();

        refuseWrites = false;
        rig.theDisk.beforeRename = nullptr;
        REQUIRE(rig.own->save({soundCalled("Z")}));
        rig.settle();
        rig.asked.clear();
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.settle();
        rig.restart();
        CHECK(rig.names() == "B, Z");
        const auto b =
            std::ranges::find_if(rig.own->all(), [](const OwnPreset& preset) { return preset.sound.name == "B"; });
        REQUIRE(b != rig.own->all().end());
        CHECK(b->sound.controls.at(std::string{control.id}) == newer.sound.controls.begin()->second);
    }
}

namespace {
enum class Waiting { newSound, changedSound, changedSoundWithoutFile };

// The person has saved the sound "A" with the value 0.75, and nobody knows yet how that ended.
struct WaitingRig : SoundsRig {
    explicit WaitingRig(Waiting waiting)
    {
        settle();
        if (waiting != Waiting::newSound) {
            REQUIRE(own->save({soundCalled("A", 0.25)}));
            settle();
        }
        stopAnsweringAbout("A", waiting == Waiting::newSound ? 0 : 2);
        if (waiting ==
            Waiting::changedSoundWithoutFile) // The old file has made room, and then the drive stops working.
            theDisk.beforeRename = [this](const auto&, const auto&) {
                return renames++ == 0 ? std::nullopt : std::optional{DiskResult::unreachable};
            };
        const OwnPreset changed{soundCalled("A", 0.75)};
        REQUIRE((waiting == Waiting::newSound ? own->save(changed) : replace(changed)));
        settle();
        REQUIRE(asked.size() == 1);
        REQUIRE(asked[0].first.title.contains("is not finished"));
        CHECK(fileCalled("A").existsAsFile() == (waiting != Waiting::changedSoundWithoutFile));
        giveUp = asked[0].second.at(1);
        asked.clear();
    }

    void worksAgain()
    {
        answerAgain();
        theDisk.beforeRename = nullptr;
    }

    // Any other save lets the app look at the waiting one again, as it does every 10 seconds.
    void saveAnother()
    {
        REQUIRE(own->save({soundCalled("Z")}));
        settle();
    }

    int renames = 0;
    std::function<void()> giveUp;
};

template <typename Test>
void inEachWaitingWay(Test test)
{
    SUBCASE("a new sound")
    {
        test(Waiting::newSound);
    }
    SUBCASE("a changed sound")
    {
        test(Waiting::changedSound);
    }
    SUBCASE("a changed sound whose old file was put aside")
    {
        test(Waiting::changedSoundWithoutFile);
    }
}
} // namespace

TEST_CASE("a sound cannot be deleted before its save has ended, and then it is gone for good")
{
    inEachWaitingWay([](Waiting waiting) {
        WaitingRig rig{waiting};
        REQUIRE(rig.own->remove({"A"}));
        rig.settle();
        CHECK(rig.names() == "A");
        REQUIRE(rig.asked.size() == 1);
        CHECK(rig.asked[0].first.title.contains("was not deleted"));
        CHECK(rig.asked[0].first.text.contains("is not finished yet"));
        rig.asked.clear();

        rig.worksAgain();
        REQUIRE(rig.own->remove({"A"}));
        rig.settle();
        CHECK(rig.asked.empty()); // Nor does it say that the sound is saved now.
        CHECK(rig.names() == "");
        CHECK(rig.files().isEmpty());
        rig.restart();
        CHECK(rig.names() == "");
    });
}

TEST_CASE("a sound cannot be renamed before its save has ended, and then there is only the new name")
{
    inEachWaitingWay([](Waiting waiting) {
        WaitingRig rig{waiting};
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.settle();
        CHECK(rig.names() == "A");
        REQUIRE(rig.asked.size() == 1);
        CHECK(rig.asked[0].first.title.contains("was not renamed"));
        CHECK(rig.asked[0].first.text.contains("is not finished yet"));

        rig.worksAgain();
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.settle();
        CHECK(rig.files().size() == 1);
        rig.restart();
        REQUIRE(rig.names() == "B");
        CHECK(valueOf(rig.own->all()[0].sound) == valueOf(soundCalled("B", 0.75)));
    });
}

TEST_CASE("a sound whose save has waited since the last run cannot be deleted before it has ended either")
{
    WaitingRig rig{Waiting::changedSound};
    rig.restart();
    REQUIRE(rig.names() == "A, A 2"); // What it was before is there too, until the save has ended.
    rig.asked.clear();
    REQUIRE(rig.own->remove({"A"}));
    rig.settle();
    CHECK(rig.names() == "A, A 2");
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked[0].first.title.contains("was not deleted"));

    rig.worksAgain();
    REQUIRE(rig.own->remove({"A"}));
    rig.settle();
    rig.restart();
    CHECK(rig.names() == "");
    CHECK(rig.files().isEmpty());
}

TEST_CASE("Delete and Rename refresh the path when a save from the last run ends")
{
    for (const auto isRename : {false, true}) {
        CAPTURE(isRename);
        WaitingRig rig{Waiting::changedSoundWithoutFile};
        rig.restart();
        REQUIRE(rig.names() == "A");
        rig.asked.clear();
        rig.worksAgain();
        if (isRename)
            REQUIRE(rig.own->rename({"A"}, "B"));
        else
            REQUIRE(rig.own->remove({"A"}));
        rig.settle();
        CHECK(rig.names() == (isRename ? "B" : ""));
        rig.restart();
        CHECK(rig.names() == (isRename ? "B" : ""));
    }
}

TEST_CASE("when a save of the last run ends, a newer sound with the same name inside keeps its own file")
{
    WaitingRig rig{Waiting::changedSound};
    rig.restart();
    rig.answerAgain();
    rig.theDisk.beforeRead = [](const auto& path) -> std::optional<DiskResult> { // So it goes on waiting.
        return path.extension() == ".note" ? std::optional{DiskResult::inUse} : std::nullopt;
    };
    REQUIRE(rig.own->save({soundCalled("B", 0.5)}));
    rig.settle();
    const auto fromElsewhere = rig.folders.sounds.getSiblingFile("Other B");
    REQUIRE(rig.fileCalled("B").copyFileTo(fromElsewhere));
    REQUIRE(rig.replace({soundCalled("B", 0.25)}));
    rig.settle();
    REQUIRE(fromElsewhere.copyFileTo(rig.fileCalled("B"))); // Another program has changed it.
    REQUIRE(rig.replace({soundCalled("B", 0.75)}));
    rig.settle();
    REQUIRE(rig.fileCalled("B 2").existsAsFile());

    rig.theDisk.beforeRead = nullptr;
    rig.saveAnother();
    REQUIRE(rig.own->remove({"B"}));
    rig.settle();
    CHECK_FALSE(rig.fileCalled("B 2").existsAsFile());
    CHECK(rig.fileCalled("B").hasIdenticalContentTo(fromElsewhere));
}

TEST_CASE("when a save of the last run changed nothing, Delete of what it was before leaves the sound")
{
    SoundsRig rig;
    rig.settle();
    REQUIRE(rig.own->save({soundCalled("A")}));
    rig.settle();
    rig.stopAnsweringAbout("A", 2);
    REQUIRE(rig.replace({soundCalled("A")}));
    rig.settle();
    rig.restart();
    REQUIRE(rig.names() == "A, A 2");
    rig.answerAgain();
    REQUIRE(rig.own->save({soundCalled("Z")}));
    rig.settle();
    REQUIRE(rig.files().size() == 2);

    REQUIRE(rig.own->remove({"A 2"}));
    rig.settle();
    rig.restart();
    CHECK(rig.names() == "A, Z");
}

TEST_CASE("what a sound was before can be deleted, also when the save of the last run has given it the old name back")
{
    WaitingRig rig{Waiting::changedSound};
    rig.worksAgain();
    rig.theDisk.beforeRead = [](const auto& path) -> std::optional<DiskResult> { // So nobody knows whose save waits.
        return path.extension() == ".note" ? std::optional{DiskResult::inUse} : std::nullopt;
    };
    rig.restart();
    REQUIRE(rig.names() == "A, A 2");
    REQUIRE(rig.own->remove({"A"}));
    rig.settle();
    CHECK(rig.names() == "A 2");

    rig.theDisk.beforeRead = nullptr;
    rig.saveAnother();
    REQUIRE(rig.fileCalled("A").existsAsFile());
    REQUIRE(rig.own->remove({"A 2"}));
    rig.settle();
    rig.restart();
    CHECK(rig.names() == "Z");
}

TEST_CASE("the file that a save of the last run has put back is not taken for that of another sound")
{
    WaitingRig rig{Waiting::changedSoundWithoutFile};
    rig.answerAgain(); // But it still cannot rename.
    rig.restart();
    REQUIRE(rig.names() == "A");
    rig.theDisk.beforeRename = [&](const auto&, const auto& to) {
        return to.filename() == pathTo(rig.fileCalled("A")).filename() ? std::optional{DiskResult::unreachable}
                                                                       : std::nullopt;
    };
    REQUIRE(rig.own->save({soundCalled("1", 0.5)}));
    rig.settle();
    REQUIRE(rig.fileCalled("1").deleteFile());
    REQUIRE_FALSE(rig.fileCalled("A").exists());

    rig.worksAgain();
    rig.saveAnother();
    REQUIRE(rig.fileCalled("A").existsAsFile());
    REQUIRE(rig.own->remove({"1"}));
    rig.settle();
    CHECK(rig.names() == "A, Z");
    REQUIRE(rig.own->remove({"A"}));
    rig.settle();
    rig.restart();
    CHECK(rig.names() == "Z");
}

TEST_CASE("Delete finds the sound that a save of the last run has put back into a folder that is a link")
{
    SoundsRig rig;
    rig.settle();
    const auto elsewhere = rig.folders.sounds.getSiblingFile("Elsewhere");
    REQUIRE(elsewhere.createDirectory().wasOk());
    REQUIRE(rig.folders.sounds.createDirectory().wasOk());
    if (!elsewhere.createSymbolicLink(rig.folders.sounds.getChildFile("Soft"), false))
        return; // Windows allows it only to some people.
    REQUIRE(rig.own->save({soundCalled("A"), "Soft"}));
    rig.settle();
    rig.stopAnsweringAbout("A", 2);
    std::atomic renames = 0;
    rig.theDisk.beforeRename = [&](const auto&, const auto&) {
        return renames++ == 0 ? std::nullopt : std::optional{DiskResult::unreachable};
    };
    REQUIRE(rig.replace({soundCalled("A", 0.75), "Soft"}));
    rig.settle();
    rig.restart();
    REQUIRE(rig.names() == "A");

    rig.answerAgain();
    rig.theDisk.beforeRename = nullptr;
    REQUIRE(rig.own->remove({"A", "Soft"}));
    rig.settle();
    rig.restart();
    CHECK(rig.names() == "");
}

TEST_CASE("after Give up, Delete and Rename still find the file that the save has left")
{
    for (const auto waiting : {Waiting::newSound, Waiting::changedSound, Waiting::changedSoundWithoutFile}) {
        CAPTURE(static_cast<int>(waiting));
        for (const auto isRename : {false, true}) {
            CAPTURE(isRename);
            WaitingRig rig{waiting};
            rig.giveUp();
            rig.settle();
            rig.asked.clear();
            REQUIRE(rig.fileCalled("A").existsAsFile() == (waiting != Waiting::changedSoundWithoutFile));
            rig.worksAgain();
            if (isRename)
                REQUIRE(rig.own->rename({"A"}, "B"));
            else
                REQUIRE(rig.own->remove({"A"}));
            rig.settle();
            CHECK(rig.names() == (isRename ? "B" : ""));
            rig.restart();
            const auto hasBackup = waiting != Waiting::newSound;
            CHECK(rig.names() == (hasBackup ? (isRename ? "A, B" : "A") : (isRename ? "B" : "")));
        }
    }

    WaitingRig rig{Waiting::changedSound};
    rig.giveUp();
    rig.settle();
    rig.asked.clear();
    REQUIRE(rig.fileCalled("A").replaceWithText("Somebody else's work"));
    REQUIRE(rig.own->remove({"A"}));
    rig.settle();
    CHECK(rig.names() == "A");
    REQUIRE_FALSE(rig.asked.empty());
    CHECK(rig.asked.back().first.title.contains("was not deleted"));
    CHECK(rig.fileCalled("A").loadFileAsString() == "Somebody else's work");
}

TEST_CASE("after Give up, Save replaces the file that the save has left")
{
    inEachWaitingWay([](Waiting waiting) {
        WaitingRig rig{waiting};
        rig.giveUp();
        rig.settle();
        rig.worksAgain();
        REQUIRE(rig.replace({soundCalled("A", 0.5)}));
        rig.settle();
        CHECK(rig.fileCalled("A").existsAsFile());
        CHECK_FALSE(rig.fileCalled("A 2").existsAsFile());
    });
}

TEST_CASE("after Give up, renaming once more leaves no second sound")
{
    SoundsRig rig;
    rig.settle();
    REQUIRE(rig.own->save({soundCalled("A")}));
    rig.settle();
    rig.stopAnsweringAbout("B", 0);
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.settle();
    REQUIRE(rig.asked.size() == 2);
    REQUIRE(rig.asked[0].first.title.contains("is not finished"));
    rig.asked[0].second.at(1)();
    rig.settle();
    REQUIRE(rig.fileCalled("B").existsAsFile());
    rig.answerAgain();
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.settle();
    rig.restart();
    CHECK(rig.names() == "B");
    CHECK(rig.files().size() == 1);
}

TEST_CASE("after Give up, Delete says so when the drive still does not answer")
{
    WaitingRig rig{Waiting::newSound};
    rig.giveUp();
    rig.settle();
    rig.asked.clear();
    rig.theDisk.beforeRemoveOurs = [](const auto&) { return std::optional{DiskResult::unreachable}; };
    REQUIRE(rig.own->remove({"A"}));
    rig.settle();
    CHECK(rig.names() == "A");
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked[0].first.title.contains("was not deleted"));

    rig.theDisk.beforeRemoveOurs = nullptr;
    rig.worksAgain();
    REQUIRE(rig.own->remove({"A"}));
    rig.settle();
    rig.restart();
    CHECK(rig.names() == "");
}

TEST_CASE("when a rename works after all, the list shows what the next start would find")
{
    SoundsRig rig;
    rig.settle();
    REQUIRE(rig.own->save({soundCalled("A", 0.75)}));
    rig.settle();
    rig.stopAnsweringAbout("B", 0);
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.settle();
    CHECK(rig.names() == "A");
    REQUIRE(rig.asked.size() == 2);
    CHECK(rig.asked[0].first.title.contains("is not finished"));
    CHECK(rig.asked[1].first.title.contains("was not renamed"));
    rig.asked.clear();

    juce::String expected;
    SUBCASE("nobody has tried again")
    {
        rig.answerAgain();
        REQUIRE(rig.own->save({soundCalled("Z")}));
        rig.settle();
        REQUIRE(rig.asked.size() == 1);
        CHECK(rig.asked[0].first.title.contains("is saved now"));
        expected = "A, B, Z";
    }
    SUBCASE("the person renames it again, too early and then in time")
    {
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.settle();
        CHECK(rig.names() == "A");
        REQUIRE(rig.asked.size() == 1);
        CHECK(rig.asked[0].first.text.contains("is not finished yet"));

        rig.answerAgain();
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.settle();
        expected = "B";
    }
    CHECK(rig.names() == expected);
    rig.restart();
    CHECK(rig.names() == expected);
    for (const auto& preset : rig.own->all())
        if (preset.sound.name != "Z")
            CHECK(valueOf(preset.sound) == valueOf(soundCalled("", 0.75)));
}

TEST_CASE("a capital-only rename that ends at once keeps the newest settings")
{
    SoundsRig rig;
    rig.settle();
    REQUIRE(rig.own->save({soundCalled("A", 0.25)}));
    rig.settle();
    rig.theDisk.beforeRename = [](const auto&, const auto&) -> std::optional<DiskResult> {
        return DiskResult::notAllowed;
    };
    REQUIRE(rig.replace({soundCalled("A", 0.75)}));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked[0].first.title.contains("was not saved"));
    rig.asked.clear();
    rig.theDisk.beforeRename = nullptr;

    REQUIRE(rig.own->rename({"A"}, "a"));
    rig.settle();
    rig.restart();
    REQUIRE(rig.names() == "a");
    CHECK(valueOf(rig.own->all()[0].sound) == valueOf(soundCalled("", 0.75)));
}

TEST_CASE("a late capital-only rename keeps the warning until the newest settings are saved")
{
    bool sawLateRename = false;
    for (int looksThatWork = 0; looksThatWork <= 3; ++looksThatWork) {
        SoundsRig rig;
        rig.settle();
        REQUIRE(rig.own->save({soundCalled("A", 0.25)}));
        rig.settle();
        rig.theDisk.beforeRename = [](const auto&, const auto&) -> std::optional<DiskResult> {
            return DiskResult::notAllowed;
        };
        REQUIRE(rig.replace({soundCalled("A", 0.75)}));
        rig.settle();
        REQUIRE(rig.asked.size() == 1);
        CHECK(rig.asked[0].first.title.contains("was not saved"));
        rig.asked.clear();
        rig.theDisk.beforeRename = nullptr;
        rig.stopAnsweringAbout("A", looksThatWork);
        REQUIRE(rig.own->rename({"A"}, "a"));
        rig.settle();
        if (std::ranges::none_of(rig.asked,
                                 [](const auto& one) { return one.first.title.contains("is not finished"); }))
            continue;
        sawLateRename = true;
        rig.asked.clear();

        std::optional<bool> mayClose;
        rig.own->finish([&](bool may) { mayClose = may; });
        rig.settle();
        CHECK(mayClose == std::nullopt);
        REQUIRE(rig.asked.size() == 1);
        CHECK(rig.asked[0].first.title.contains("not saved as a file"));
        rig.asked.clear();

        rig.answerAgain();
        REQUIRE(rig.own->save({soundCalled("Z")}));
        rig.settle();
        rig.asked.clear();
        rig.own->finish([&](bool may) { mayClose = may; });
        rig.settle();
        CHECK(rig.asked.empty() == (mayClose == true));
        const auto hasNewName = rig.asked.empty();
        if (!hasNewName) { // The rename has failed after all.
            const auto tryAgain = rig.asked[0].second.at(0);
            tryAgain();
            rig.settle();
        }
        CHECK(mayClose == true);
        rig.restart();
        REQUIRE(rig.names() == (hasNewName ? "a, Z" : "A, Z"));
        CHECK(valueOf(rig.own->all()[0].sound) == valueOf(soundCalled("", 0.75)));
    }
    CHECK(sawLateRename);
}

namespace {
// "Mine" is in its file with the value 0.25. The list has the same, or newer settings that could not be saved.
struct CapitalsRig : SoundsRig {
    explicit CapitalsRig(bool settingsAreSaved)
    {
        settle();
        REQUIRE(own->save({soundCalled("Mine", 0.25)}));
        settle();
        if (settingsAreSaved)
            return;
        refuse();
        REQUIRE(replace({soundCalled("Mine", 0.75)}));
        settle();
        REQUIRE(asked.size() == 1);
        REQUIRE(asked[0].first.title.contains("was not saved"));
        asked.clear();
        theDisk.beforeRename = nullptr;
    }

    void refuse()
    {
        theDisk.beforeRename = [](const auto&, const auto&) { return std::optional{DiskResult::notAllowed}; };
    }

    void worksAgain()
    {
        answerAgain();
        theDisk.beforeRename = nullptr;
    }

    void rename(const char* newName)
    {
        REQUIRE(own->rename({"Mine"}, newName));
        settle();
    }

    bool hasAsked(const char* words) const
    {
        return std::ranges::any_of(asked, [&](const auto& one) { return one.first.title.contains(words); });
    }

    // Whether the app closes without a question. Otherwise it has asked about the sound with this name.
    bool closes(const char* name)
    {
        asked.clear();
        mayClose = std::nullopt;
        own->finish([this](bool may) { mayClose = may; });
        settle();
        if (mayClose == true)
            return true;
        REQUIRE_FALSE(asked.empty());
        CHECK(asked.back().first.title.contains("not saved as a file"));
        CHECK(asked.back().first.title.contains(name));
        return false;
    }

    // The answer to the question that closes() has seen.
    bool closesAfterTryAgain(const char* name)
    {
        const auto tryAgain = asked.back().second.at(0);
        tryAgain();
        settle();
        CHECK(asked.back().first.title.contains(name));
        return mayClose == true;
    }

    // The next start has to find what the app showed before.
    void checkNextStart(const char* name, double value)
    {
        CHECK(names() == name);
        restart();
        CHECK(names() == name);
        CHECK(files().size() == 1);
        REQUIRE(own->all().size() == 1);
        CHECK(valueOf(own->all()[0].sound) == valueOf(soundCalled("", value)));
    }

    std::optional<bool> mayClose;
};

// The app cannot find out whether "Mine" is called "MINE" now, because the drive stops answering on the way.
struct LateCapitals : CapitalsRig {
    LateCapitals(bool settingsAreSaved, bool renamesStop, int looksThatWork) : CapitalsRig(settingsAreSaved)
    {
        stopAnsweringAbout("Mine", looksThatWork);
        if (renamesStop)
            theDisk.beforeRename = [this](const auto&, const auto&) {
                return renames++ == 0 ? std::nullopt : std::optional{DiskResult::unreachable};
            };
        rename("MINE");
    }

    bool isLate() const { return hasAsked("is not finished"); }

    void giveUp()
    {
        for (const auto& [question, then] : std::exchange(asked, {}))
            if (question.title.contains("is not finished"))
                then.at(1)();
        settle();
    }

    int renames = 0;
};

template <typename Test>
void inEachLateWay(Test test)
{
    int ways = 0;
    for (const auto settingsAreSaved : {true, false})
        for (const auto renamesStop : {false, true})
            for (int looksThatWork = 0; looksThatWork <= 3; ++looksThatWork) {
                CAPTURE(settingsAreSaved);
                CAPTURE(renamesStop);
                CAPTURE(looksThatWork);
                LateCapitals rig{settingsAreSaved, renamesStop, looksThatWork};
                if (!rig.isLate())
                    continue;
                ++ways;
                CHECK(rig.names() == "Mine");
                test(rig, settingsAreSaved);
            }
    CHECK(ways >= 4);
}
} // namespace

TEST_CASE("after a refused rename of capitals only, the list and closing go by the file")
{
    for (const auto settingsAreSaved : {true, false}) {
        CAPTURE(settingsAreSaved);
        CapitalsRig rig{settingsAreSaved};
        rig.refuse();
        rig.rename("MINE");
        CHECK(rig.names() == "Mine");
        REQUIRE(rig.asked.size() == 1);
        CHECK(rig.asked[0].first.title.contains("was not renamed"));

        CHECK(rig.closes("Mine") == settingsAreSaved);
        if (!settingsAreSaved) {
            CHECK_FALSE(rig.closesAfterTryAgain("Mine")); // It is still refused.
            rig.worksAgain();
            CHECK(rig.closesAfterTryAgain("Mine"));
        }
        rig.checkNextStart("Mine", settingsAreSaved ? 0.25 : 0.75);
    }
}

TEST_CASE("a rename of capitals only that is refused first and then works has the new name everywhere")
{
    for (const auto settingsAreSaved : {true, false})
        for (const auto* second : {"MINE", "Yours"}) {
            CAPTURE(settingsAreSaved);
            CAPTURE(second);
            CapitalsRig rig{settingsAreSaved};
            rig.refuse();
            rig.rename("MINE");
            rig.worksAgain();
            rig.rename(second);
            CHECK(rig.closes(second));
            rig.checkNextStart(second, settingsAreSaved ? 0.25 : 0.75);
        }
}

TEST_CASE("the change after a refused rename of capitals only decides, also when it came before the answer")
{
    for (const auto isRename : {true, false})
        for (const auto secondWorks : {true, false}) {
            CAPTURE(isRename);
            CAPTURE(secondWorks);
            CapitalsRig rig{true};
            std::atomic isFirst{true};
            rig.theDisk.beforeRename = [&](const auto&, const auto&) {
                const auto works = !isFirst.exchange(false) && secondWorks;
                return works ? std::nullopt : std::optional{DiskResult::notAllowed};
            };
            REQUIRE(rig.own->rename({"Mine"}, "MINE"));
            if (isRename)
                REQUIRE(rig.own->rename({"MINE"}, "mInE"));
            else
                REQUIRE(rig.replace({soundCalled("MINE", 0.75)}));
            rig.settle();
            const auto* expected = secondWorks ? (isRename ? "mInE" : "MINE") : "Mine";
            CHECK(rig.names() == expected);
            const auto hasNewSettings = !isRename;
            CHECK(rig.closes(expected) == (secondWorks || !hasNewSettings));
            rig.worksAgain();
            if (rig.mayClose != true)
                CHECK(rig.closesAfterTryAgain(expected));
            rig.checkNextStart(expected, hasNewSettings ? 0.75 : 0.25);
        }
}

TEST_CASE("a rename of capitals only that ends late shows what the next start finds")
{
    int renamed = 0, stillOld = 0;
    inEachLateWay([&](LateCapitals& rig, bool settingsAreSaved) {
        rig.worksAgain();
        const auto closes = rig.closes("Mine");
        const auto* name = rig.names() == "MINE" ? "MINE" : "Mine";
        ++(rig.names() == "MINE" ? renamed : stillOld);
        CHECK(closes == (settingsAreSaved || rig.names() == "MINE")); // The new settings came with the new name.
        if (!closes)
            CHECK(rig.closesAfterTryAgain("Mine"));
        rig.checkNextStart(name, settingsAreSaved ? 0.25 : 0.75);
    });
    CHECK(renamed > 0);
    CHECK(stillOld > 0);
}

TEST_CASE("after Give up of a rename of capitals only, closing asks only about settings that are not saved")
{
    inEachLateWay([](LateCapitals& rig, bool settingsAreSaved) {
        rig.giveUp();
        CHECK(rig.names() == "Mine");
        CHECK(rig.closes("Mine") == settingsAreSaved);
        rig.worksAgain();
        const auto gotNewName = rig.fileCalled("Mine").loadFileAsString().contains("MINE"); // The app could not see it.
        if (!settingsAreSaved)
            CHECK(rig.closesAfterTryAgain("Mine"));

        rig.restart(); // Give up leaves every file, so what the sound was before can be a second one now.
        REQUIRE_FALSE(rig.own->all().empty());
        const auto& found = rig.own->all()[0].sound;
        CHECK(found.name == (gotNewName && settingsAreSaved ? "MINE" : "Mine"));
        CHECK(valueOf(found) == valueOf(soundCalled("", settingsAreSaved ? 0.25 : 0.75)));
    });
}

TEST_CASE("a late rename to a different name still shows what the next start finds")
{
    std::unique_ptr<SoundsRig> found;
    for (int looksThatWork = 0; looksThatWork <= 3 && found == nullptr; ++looksThatWork) {
        auto rig = std::make_unique<SoundsRig>();
        rig->settle();
        REQUIRE(rig->own->save({soundCalled("A", 0.25)}));
        rig->settle();
        rig->theDisk.beforeRename = [](const auto&, const auto&) -> std::optional<DiskResult> {
            return DiskResult::notAllowed;
        };
        REQUIRE(rig->replace({soundCalled("A", 0.75)}));
        rig->settle();
        REQUIRE(rig->asked.size() == 1);
        CHECK(rig->asked[0].first.title.contains("was not saved"));
        rig->asked.clear();
        rig->theDisk.beforeRename = nullptr;
        rig->stopAnsweringAbout("B", looksThatWork);
        REQUIRE(rig->own->rename({"A"}, "B"));
        rig->settle();
        if (std::ranges::any_of(rig->asked,
                                [](const auto& one) { return one.first.title.contains("is not finished"); }))
            found = std::move(rig);
    }
    REQUIRE(found != nullptr);
    auto& rig = *found;
    rig.asked.clear();
    rig.answerAgain();
    REQUIRE(rig.own->save({soundCalled("Z")}));
    rig.settle();
    rig.asked.clear();

    std::optional<bool> mayClose;
    rig.own->finish([&](bool may) { mayClose = may; });
    rig.settle();
    if (mayClose == std::nullopt) {
        REQUIRE(rig.asked.size() == 1);
        auto tryAgain = rig.asked[0].second.at(0);
        rig.asked.clear();
        REQUIRE(tryAgain);
        tryAgain();
        rig.settle();
    }
    rig.restart();
    CHECK(rig.names() == "A, B, Z");
}

TEST_CASE("a late rename keeps the newest settings when another sound takes the old name at once")
{
    SoundsRig rig;
    rig.settle();
    REQUIRE(rig.own->save({soundCalled("A", 0.25)}));
    rig.settle();
    rig.theDisk.beforeRename = [](const auto&, const auto&) { return std::optional{DiskResult::notAllowed}; };
    REQUIRE(rig.replace({soundCalled("A", 0.75)}));
    rig.settle();
    rig.theDisk.beforeRename = nullptr;
    rig.stopAnsweringAbout("B", 0);
    REQUIRE(rig.own->rename({"A"}, "B"));
    REQUIRE(rig.own->save({soundCalled("A", 0.5)}));
    rig.settle();
    CHECK(rig.names() == "A, A 2"); // The new one does not take the file of the old one.
    REQUIRE(
        std::ranges::any_of(rig.asked, [](const auto& one) { return one.first.title.contains("is not finished"); }));

    rig.answerAgain();
    REQUIRE(rig.own->save({soundCalled("Z")}));
    rig.settle();
    juce::String expected = "A, A 2, B, Z";
    SUBCASE("until Quit") {}
    SUBCASE("when it is renamed again")
    {
        REQUIRE(rig.own->rename({"B"}, "C"));
        rig.settle();
        expected = "A, A 2, C, Z";
    }
    std::optional<bool> mayClose;
    rig.asked.clear();
    rig.own->finish([&](bool may) { mayClose = may; });
    rig.settle();
    CHECK(mayClose == std::nullopt); // The old one still has its old settings in its own file.
    REQUIRE(rig.asked.size() == 1);
    const auto tryAgain = rig.asked[0].second.at(0);
    tryAgain();
    rig.settle();
    CHECK(mayClose == true);

    rig.restart();
    REQUIRE(rig.names() == expected);
    CHECK(valueOf(rig.own->all()[0].sound) == valueOf(soundCalled("", 0.75)));
    CHECK(valueOf(rig.own->all()[1].sound) == valueOf(soundCalled("", 0.5)));
    CHECK(valueOf(rig.own->all()[2].sound) == valueOf(soundCalled("", 0.75)));
}

TEST_CASE("an older save ends after a newer one, and both stay")
{
    WaitingRig rig{Waiting::changedSound};
    rig.worksAgain();
    rig.theDisk.beforeRead = [](const auto& path) -> std::optional<DiskResult> { // So the older one goes on waiting.
        return path.extension() == ".note" ? std::optional{DiskResult::inUse} : std::nullopt;
    };
    REQUIRE(rig.replace({soundCalled("A", 0.5)}));
    rig.settle();
    CHECK(rig.fileCalled("A 2").existsAsFile());
    rig.theDisk.beforeRead = nullptr;
    rig.saveAnother();
    rig.restart();
    REQUIRE(rig.names() == "A, A 2, Z");
    CHECK(valueOf(rig.own->all()[0].sound) == valueOf(soundCalled("", 0.75)));
    CHECK(valueOf(rig.own->all()[1].sound) == valueOf(soundCalled("", 0.5)));
}

TEST_CASE("a sound that is a link stays one when its save ends late, so Delete does not reach the other place")
{
    SoundsRig rig;
    rig.settle();
    REQUIRE(rig.own->save({soundCalled("A", 0.25)}));
    rig.settle();
    const auto elsewhere =
        rig.folders.sounds.getSiblingFile("Elsewhere").getChildFile(rig.fileCalled("A").getFileName());
    REQUIRE(elsewhere.getParentDirectory().createDirectory().wasOk());
    REQUIRE(rig.fileCalled("A").moveFileTo(elsewhere));
    if (!elsewhere.createSymbolicLink(rig.fileCalled("A"), false))
        return; // Windows allows it only to some people.
    rig.restart();
    REQUIRE(rig.names() == "A");

    rig.stopAnsweringAbout("A", 2);
    REQUIRE(rig.replace({soundCalled("A", 0.75)}));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    REQUIRE(rig.asked[0].first.title.contains("is not finished"));
    rig.asked.clear();
    rig.answerAgain();
    REQUIRE(rig.own->save({soundCalled("Z")}));
    rig.settle();
    REQUIRE(rig.own->remove({"A"}));
    rig.settle();
    CHECK(elsewhere.existsAsFile());
    CHECK(rig.names() == "A, Z");
    CHECK(std::ranges::any_of(rig.asked, [](const auto& one) { return one.first.text.contains("is a link"); }));
}

TEST_CASE("an older save that ends late does not delete a file reached through a link")
{
    bool canSeeLinks = true;
    SUBCASE("the app sees that it is a link") {}
    SUBCASE("the app cannot see that while it saves")
    {
        canSeeLinks = false;
    }
    SoundsRig rig;
    rig.settle();
    REQUIRE(rig.own->save({soundCalled("A", 0.25)}));
    rig.settle();
    const auto aFile = rig.fileCalled("A");
    const auto elsewhere = rig.folders.sounds.getSiblingFile("Elsewhere").getChildFile(aFile.getFileName());
    REQUIRE(elsewhere.getParentDirectory().createDirectory().wasOk());
    REQUIRE(aFile.moveFileTo(elsewhere));
    if (!elsewhere.createSymbolicLink(aFile, false))
        return; // Windows allows it only to some people.
    rig.restart();
    REQUIRE(rig.names() == "A");

    rig.theDisk.canSeeLinks = canSeeLinks;
    rig.stopAnsweringAbout("A", 2);
    REQUIRE(rig.replace({soundCalled("A", 0.75)}));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    REQUIRE(rig.asked[0].first.title.contains("is not finished"));
    rig.asked.clear();

    rig.answerAgain();
    rig.theDisk.beforeRead = [](const auto& path) -> std::optional<DiskResult> { // So the older one goes on waiting.
        return path.extension() == ".note" ? std::optional{DiskResult::inUse} : std::nullopt;
    };
    REQUIRE(rig.replace({soundCalled("A", 0.5)}));
    rig.settle();
    CHECK(rig.fileCalled("A 2").existsAsFile());
    rig.theDisk.beforeRead = nullptr;
    REQUIRE(rig.own->save({soundCalled("Z")}));
    rig.settle();
    rig.asked.clear();

    CHECK(aFile.isSymbolicLink());
    CHECK(elsewhere.existsAsFile());
    CHECK(rig.fileCalled("A 2").existsAsFile());
    rig.restart();
    CHECK(rig.names() == "A, A 2, Z");
    CHECK(valueOf(rig.own->all()[0].sound) == valueOf(soundCalled("", 0.75)));
    CHECK(valueOf(rig.own->all()[1].sound) == valueOf(soundCalled("", 0.5)));
}

TEST_CASE("closing tries a sound that waits once more, and does not touch a slow drive for anything else")
{
    WaitingRig rig{Waiting::changedSound};
    std::optional<bool> mayClose;
    int looksBefore = rig.looks;
    SUBCASE("the drive works again, so nothing is lost and nobody is asked")
    {
        rig.worksAgain();
        rig.own->finish([&](bool may) { mayClose = may; });
        rig.settle();
        CHECK(mayClose == true);
        REQUIRE(rig.asked.size() == 1);
        CHECK(rig.asked[0].first.title.contains("is saved now"));
    }
    SUBCASE("the drive still does not answer")
    {
        rig.own->finish([&](bool may) { mayClose = may; });
        rig.settle();
        CHECK(rig.looks - looksBefore == 1);
        CHECK(mayClose == std::nullopt);
        REQUIRE(rig.asked.size() == 1);
        CHECK(rig.asked[0].first.title.contains("is not saved as a file"));
    }
    SUBCASE("only a save of the last run waits, which the next start tries again")
    {
        rig.restart();
        looksBefore = rig.looks;
        rig.own->finish([&](bool may) { mayClose = may; });
        rig.settle();
        CHECK(rig.looks == looksBefore);
        CHECK(mayClose == true);
    }
}

TEST_CASE("a failed delete keeps a sound that is still behind the list")
{
    SoundsRig rig;
    rig.settle();
    const auto& control = controlTable().front();
    const OwnPreset first{soundCalled("A", 0.25)};
    const OwnPreset changed{soundCalled("A", 0.75)};
    REQUIRE(rig.own->save(first));
    rig.settle();

    bool refuseWrites = true;
    rig.theDisk.beforeRename = [&](const auto&, const auto&) -> std::optional<DiskResult> {
        return refuseWrites ? std::optional{DiskResult::notAllowed} : std::nullopt;
    };
    REQUIRE(rig.replace(changed));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked.back().first.title.contains("was not saved"));
    rig.asked.clear();

    rig.theDisk.beforeRemoveOurs = [&](const auto&) -> std::optional<DiskResult> {
        return refuseWrites ? std::optional{DiskResult::inUse} : std::nullopt;
    };
    REQUIRE(rig.own->remove({"A"}));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked.back().first.title.contains("was not deleted"));
    CHECK(rig.names() == "A");
    rig.asked.clear();

    refuseWrites = false;
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.settle();
    CHECK(rig.asked.empty());
    rig.restart();
    CHECK(rig.names() == "B");
    CHECK(rig.own->all()[0].sound.controls.at(std::string{control.id}) == changed.sound.controls.begin()->second);
}

TEST_CASE("a deleted sound that was never saved leaves no warning for a sound that gets its name")
{
    SoundsRig rig;
    rig.settle();
    REQUIRE(rig.folders.sounds.create().wasOk());
    REQUIRE(rig.own->save({soundCalled("A")}));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    REQUIRE(rig.folders.sounds.deleteFile());
    REQUIRE(rig.own->save({soundCalled("X", 0.75)}));
    rig.settle();
    REQUIRE(rig.own->remove({"A"}));
    rig.settle();
    REQUIRE(rig.own->rename({"X"}, "A"));
    rig.settle();
    REQUIRE(rig.files().size() == 1);
    CHECK(rig.files()[0].getFileNameWithoutExtension() == "A");
    std::optional<bool> mayClose;
    rig.own->finish([&](bool may) { mayClose = may; });
    rig.settle();
    CHECK(rig.asked.size() == 1);
    CHECK(mayClose == true);
}

TEST_CASE("a sound made again after a delete can be renamed as usual")
{
    SoundsRig rig;
    rig.settle();
    const auto& control = controlTable().front();
    REQUIRE(rig.own->save({soundCalled("A", 0.25)}));
    rig.settle();
    REQUIRE(rig.own->remove({"A"}));
    rig.settle();
    CHECK(rig.names() == "");
    CHECK(rig.asked.empty());

    const OwnPreset changed{soundCalled("A", 0.75)};
    REQUIRE(rig.own->save(changed));
    rig.settle();
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.settle();
    CHECK(rig.asked.empty());
    rig.restart();
    CHECK(rig.names() == "B");
    CHECK(rig.own->all()[0].sound.controls.at(std::string{control.id}) == changed.sound.controls.begin()->second);
}

TEST_CASE("giving up an own sound that cannot be finished yet goes on quietly")
{
    SoundsRig rig;
    rig.settle();
    REQUIRE(rig.own->save({soundCalled("Air")}));
    rig.settle();
    REQUIRE(rig.asked.empty());

    rig.theDisk.beforeRemoveOurs = [](const auto& path) -> std::optional<DiskResult> {
        return path.filename().string().find(" backup") != std::string::npos ? std::optional{DiskResult::inUse}
                                                                             : std::nullopt;
    };
    REQUIRE(rig.replace({soundCalled("Air", 0.75)}));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked[0].first.title.contains("is not finished"));
    auto giveUp = rig.asked[0].second.at(1);
    rig.asked.clear();

    rig.theDisk.beforeRead = [](const auto& path) -> std::optional<DiskResult> {
        return path.extension() == ".note" ? std::optional{DiskResult::notAllowed} : std::nullopt;
    };
    REQUIRE(giveUp);
    giveUp();
    rig.settle();
    CHECK(rig.asked.empty());
}

TEST_CASE("sound files that do not open are named once, and left alone")
{
    SoundsRig rig;
    rig.settle();
    REQUIRE(rig.own->save({soundCalled("Air")}));
    rig.settle();
    const auto broken = rig.folders.sounds.getChildFile("Broken" + toText(soundFile.ending));
    REQUIRE(broken.replaceWithText("Not a sound"));

    rig.restart();
    CHECK(rig.names() == "Air");
    REQUIRE(rig.asked.size() == 1);
    REQUIRE(rig.asked[0].first.lines.size() == 1);
    CHECK(rig.asked[0].first.lines[0].startsWith(broken.getFileName()));
    CHECK(broken.loadFileAsString() == "Not a sound");

    rig.restart();
    CHECK(rig.asked.size() == 1);
}

TEST_CASE("the app keeps own sounds on disk when it has files, and tells about them through the desk")
{
    test::DeskRig rig;
    CHECK(rig.app.ownPresets.areKeptForNextTime());
    const auto end = juce::Time::getMillisecondCounter() + 5000;
    while (!rig.app.ownPresets.save({soundCalled("Air")}).ok() && juce::Time::getMillisecondCounter() < end)
        test::deliverMessages();
    while (rig.folders.sounds.getNumberOfChildFiles(juce::File::findFiles) == 0 &&
           juce::Time::getMillisecondCounter() < end)
        juce::Thread::sleep(1);
    CHECK(rig.folders.sounds.getNumberOfChildFiles(juce::File::findFiles) == 1);
    CHECK_FALSE(rig.desk.hasUnsavedChanges()); // Saving a sound changes nothing about the song.
}
