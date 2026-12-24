#include "DeskRig.h"
#include "DiskWithOthers.h"
#include "files/OwnPresetsOnDisk.h"
#include "files/Paths.h"
#include "files/SynthRules.h"

using namespace iconsequence;

namespace {
Instrument soundCalled(const char* name, double value = 0.25)
{
    const auto& control = controlTable().front();
    return {.name = name,
            .isDrum = false,
            .controls = {{std::string{control.id},
                          toStore(control, control.lowest + value * (control.highest - control.lowest))}}};
}

// The real disk's test hooks, plus a check that can fail for a file.
class DiskWithFailedChecks final : public Disk {
public:
    explicit DiskWithFailedChecks(test::DiskWithOthers& used) : disk(used) {}

    std::function<std::optional<DiskResult>(const std::filesystem::path&)> beforeChecksum;

    std::filesystem::path resolved(const std::filesystem::path& path) override { return disk.resolved(path); }
    Found look(const std::filesystem::path& path) override { return disk.look(path); }
    bool canChange(const std::filesystem::path& path) override { return disk.canChange(path); }
    DiskResult read(const std::filesystem::path& path, std::size_t mostBytes, std::string& contents) override
    {
        return disk.read(path, mostBytes, contents);
    }
    DiskResult checksum(const std::filesystem::path& path, Checksum& result) override
    {
        const auto answer = beforeChecksum ? beforeChecksum(path) : std::nullopt;
        return answer ? *answer : disk.checksum(path, result);
    }
    DiskResult list(const std::filesystem::path& folder, std::vector<FileInFolder>& files) override
    {
        return disk.list(folder, files);
    }
    DiskResult listFolders(const std::filesystem::path& folder, std::vector<std::string>& names) override
    {
        return disk.listFolders(folder, names);
    }
    bool canRenameSafely(const std::filesystem::path& folder) override { return disk.canRenameSafely(folder); }
    std::optional<std::uint64_t> freeSpace(const std::filesystem::path& folder) override
    {
        return disk.freeSpace(folder);
    }
    bool isSameFile(const std::filesystem::path& one, const std::filesystem::path& other) override
    {
        return disk.isSameFile(one, other);
    }
    bool isLink(const std::filesystem::path& path) override { return disk.isLink(path); }
    DiskResult makeFile(const std::filesystem::path& path, std::unique_ptr<NewFile>& file) override
    {
        return disk.makeFile(path, file);
    }
    DiskResult append(const std::filesystem::path& path, std::string_view contents) override
    {
        return disk.append(path, contents);
    }
    DiskResult flush(const std::filesystem::path& path) override { return disk.flush(path); }
    DiskResult rename(const std::filesystem::path& from, const std::filesystem::path& to) override
    {
        return disk.rename(from, to);
    }
    DiskResult remove(const std::filesystem::path& path) override { return disk.remove(path); }
    DiskResult removeOurs(const std::filesystem::path& path, const Checksum& content) override
    {
        return disk.removeOurs(path, content);
    }
    DiskResult makeFolder(const std::filesystem::path& folder) override { return disk.makeFolder(folder); }
    DiskResult removeEmptyFolder(const std::filesystem::path& folder) override
    {
        return disk.removeEmptyFolder(folder);
    }
    std::unique_ptr<FolderLock> lock(const std::filesystem::path& file) override { return disk.lock(file); }

private:
    test::DiskWithOthers& disk;
};

// The person's sounds in a folder that is there for one test. The app can close and start again.
struct SoundsRig {
    SoundsRig() { start(); }

    void start()
    {
        own.reset(); // Finishes its work first.
        own = std::make_unique<OwnPresetsOnDisk>(
            folders, soundRulesOf(controlTable()), settings,
            [this](Question question, auto then) { asked.emplace_back(std::move(question), std::move(then)); },
            fileDisk);
    }

    void settle()
    {
        const auto end = juce::Time::getMillisecondCounter() + 5000;
        do {
            test::deliverMessages();
            juce::Thread::sleep(1);
            REQUIRE(juce::Time::getMillisecondCounter() < end);
        } while (own->isWorking());
    }

    void restart()
    {
        start();
        settle();
    }

    juce::String names() const
    {
        juce::StringArray all;
        for (const auto& preset : own->all())
            all.add(toText(preset.sound.name));
        return all.joinIntoString(", ");
    }

    juce::Array<juce::File> files() const
    {
        return folders.sounds.findChildFiles(juce::File::findFiles, true, "*" + toText(soundFile.ending));
    }

    test::TemporaryFolder disk;
    AppFolders folders = disk.appFolders();
    juce::PropertySet settings;
    std::vector<std::pair<Question, std::vector<std::function<void()>>>> asked;
    test::DiskWithOthers theDisk;
    DiskWithFailedChecks fileDisk{theDisk};
    std::unique_ptr<OwnPresetsOnDisk> own;
};
} // namespace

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
        REQUIRE(rig.own->save({soundCalled("Deep bass", 0.75)}));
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
        for (const auto& [sound, folder] : own->all())
            all.add(folder + "/" + sound.name);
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
        REQUIRE(rig.own->save({soundCalled("Bass", 0.9), "Hard"}));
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
        REQUIRE(rig.own->save({soundCalled("Air")}));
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
    const auto newFile = rig.folders.sounds.getChildFile("B" + toText(soundFile.ending));

    bool refuseWrites = true;
    rig.theDisk.beforeRename = [&](const auto&, const auto&) -> std::optional<DiskResult> {
        return refuseWrites ? std::optional{DiskResult::notAllowed} : std::nullopt;
    };
    REQUIRE(rig.own->save(changed));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked.back().first.title.contains("was not saved"));
    rig.asked.clear();

    SUBCASE("the write after the rename works")
    {
        refuseWrites = false;
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.settle();
        CHECK(rig.asked.empty());
        rig.restart();
        CHECK(rig.names() == "B");
        CHECK(rig.own->all()[0].sound.controls.at(std::string{control.id}) == changed.sound.controls.begin()->second);
    }
    SUBCASE("the write after the rename fails, so Quit still asks")
    {
        bool allowedRename = false;
        rig.theDisk.beforeRename = [&](const auto&, const auto& to) -> std::optional<DiskResult> {
            if (!allowedRename && to == pathTo(newFile)) {
                allowedRename = true;
                return std::nullopt;
            }
            return DiskResult::notAllowed;
        };
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.settle();
        CHECK(rig.asked.size() == 1);
        if (!rig.asked.empty()) {
            CHECK(rig.asked.back().first.title.contains("B"));
            CHECK(rig.asked.back().first.title.contains("was not saved"));
        }
        rig.asked.clear();

        bool mayClose = false;
        rig.own->finish([&](bool yes) { mayClose = yes; });
        rig.settle();
        CHECK_FALSE(mayClose);
        CHECK(rig.asked.size() == 1);
        if (!rig.asked.empty()) {
            CHECK(rig.asked.back().first.title.contains("not saved as a file"));
            CHECK(rig.asked.back().first.title.contains("B"));
        }
    }
    SUBCASE("the save was still running when the sound got its new name")
    {
        refuseWrites = false;
        REQUIRE(rig.own->save(first));
        rig.settle();
        juce::WaitableEvent isRenamed;
        std::atomic hasFailed{false};
        rig.theDisk.beforeRename = [&](const auto&, const auto&) -> std::optional<DiskResult> {
            if (hasFailed.exchange(true))
                return std::nullopt;
            isRenamed.wait(5000);
            return DiskResult::notAllowed;
        };
        REQUIRE(rig.own->save(changed));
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
    const auto aFile = rig.folders.sounds.getChildFile("A" + toText(soundFile.ending));
    bool failCheck = true;
    int checksLeft = 1;
    rig.fileDisk.beforeChecksum = [&](const auto& path) -> std::optional<DiskResult> {
        if (!failCheck || path.filename() != aFile.getFileName().toStdString() || checksLeft == 0)
            return std::nullopt;
        return --checksLeft == 0 ? std::optional{DiskResult::unreachable} : std::nullopt;
    };
    REQUIRE(rig.own->save({soundCalled("A")}));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked.back().first.title.contains("is not finished"));
    rig.asked.clear();
    REQUIRE(aFile.existsAsFile());

    failCheck = false;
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
    const auto aFile = rig.folders.sounds.getChildFile("A" + toText(soundFile.ending));
    bool failCheck = true;
    int checksLeft = 3;
    rig.fileDisk.beforeChecksum = [&](const auto& path) -> std::optional<DiskResult> {
        if (!failCheck || path.filename() != aFile.getFileName().toStdString() || checksLeft == 0)
            return std::nullopt;
        return --checksLeft == 0 ? std::optional{DiskResult::unreachable} : std::nullopt;
    };
    REQUIRE(rig.own->save(changed));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked.back().first.title.contains("is not finished"));
    rig.asked.clear();

    failCheck = false;
    REQUIRE(rig.own->save({soundCalled("Z")}));
    rig.settle();
    rig.asked.clear();
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.settle();
    rig.restart();
    CHECK(rig.names() == "B, Z");
    CHECK(rig.files().size() == 2);
    const auto b = std::ranges::find_if(rig.own->all(), [](const OwnPreset& preset) {
        return preset.sound.name == "B";
    });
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
    const auto aFile = rig.folders.sounds.getChildFile("A" + toText(soundFile.ending));
    bool failCheck = true;
    int checksLeft = 3;
    rig.fileDisk.beforeChecksum = [&](const auto& path) -> std::optional<DiskResult> {
        if (!failCheck || path.filename() != aFile.getFileName().toStdString() || checksLeft == 0)
            return std::nullopt;
        return --checksLeft == 0 ? std::optional{DiskResult::unreachable} : std::nullopt;
    };
    REQUIRE(rig.own->save(changed));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked.back().first.title.contains("is not finished"));
    rig.asked.clear();

    failCheck = false;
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
        REQUIRE(rig.own->save(newest));
        rig.settle();
        rig.restart();
        CHECK(rig.names() == "A, Z");
        CHECK(rig.files().size() == 2);
        CHECK_FALSE(rig.folders.sounds.getChildFile("A 2" + toText(soundFile.ending)).existsAsFile());
        const auto a = std::ranges::find_if(rig.own->all(), [](const OwnPreset& preset) {
            return preset.sound.name == "A";
        });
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
    const auto aFile = rig.folders.sounds.getChildFile("A" + toText(soundFile.ending));
    const auto secondFile = rig.folders.sounds.getChildFile("A 2" + toText(soundFile.ending));
    REQUIRE(rig.own->save(first));
    rig.settle();
    bool failCheck = true;
    int checksLeft = 3;
    rig.fileDisk.beforeChecksum = [&](const auto& path) -> std::optional<DiskResult> {
        if (!failCheck || path.filename() != aFile.getFileName().toStdString() || checksLeft == 0)
            return std::nullopt;
        return --checksLeft == 0 ? std::optional{DiskResult::unreachable} : std::nullopt;
    };
    REQUIRE(rig.own->save(older));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    rig.asked.clear();

    failCheck = false;
    SUBCASE("a newer save that worked keeps its place in known")
    {
        REQUIRE(rig.own->save(newer));
        rig.settle();
        rig.asked.clear();
        REQUIRE(rig.own->remove({"A"}));
        rig.settle();
        CHECK_FALSE(secondFile.existsAsFile());
        CHECK(aFile.existsAsFile());
    }
    SUBCASE("a newer save that failed keeps the warning")
    {
        bool refuseWrites = true;
        rig.theDisk.beforeRename = [&](const auto&, const auto&) -> std::optional<DiskResult> {
            return refuseWrites ? std::optional{DiskResult::notAllowed} : std::nullopt;
        };
        REQUIRE(rig.own->save(newer));
        rig.settle();
        CHECK(std::ranges::any_of(rig.asked, [](const auto& one) { return one.first.title.contains("was not saved"); }));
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
        const auto b = std::ranges::find_if(rig.own->all(), [](const OwnPreset& preset) {
            return preset.sound.name == "B";
        });
        REQUIRE(b != rig.own->all().end());
        CHECK(b->sound.controls.at(std::string{control.id}) == newer.sound.controls.begin()->second);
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
    REQUIRE(rig.own->save(changed));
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
    REQUIRE(rig.own->save({soundCalled("Air", 0.75)}));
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
