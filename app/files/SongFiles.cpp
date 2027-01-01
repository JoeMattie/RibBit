#include "SongFiles.h"
#include "DriveName.h"
#include "LastFolders.h"
#include "Paths.h"
#include "RecycleBin.h"
#include "SynthRules.h"

namespace iconsequence {

namespace {

void onScreen(std::function<void()> work)
{
    juce::MessageManager::callAsync(std::move(work));
}

Error noDisk()
{
    return {ErrorKind::refused, "Files are switched off in this run of the app."};
}

class NoKeeper final : public SongKeeper {
public:
    void tick() override {}
    bool hasUnsavedChanges() const override { return false; }
    bool isSaving() const override { return false; }
    bool isStillTrying(const SaveEnd&) const override { return false; }
    std::filesystem::path file() const override { return {}; }
    NextSave nextSave() const override { return NextSave::asksForName; }
    void songChanged(SongState) override {}
    void songOpened(SongState, SongOrigin) override {}
    void read(const std::filesystem::path&, std::function<void(Result<ReadSong>)> then) override { refuse(then); }
    void save(const std::filesystem::path&, Agreed, std::function<void(const SaveEnd&)> then) override { fail(then); }
    SongToExport songToExport() const override { return {}; }
    void saveCopy(const SongToExport&, const std::filesystem::path&, Agreed,
                  std::function<void(const SaveEnd&)> then) override
    {
        fail(then);
    }
    void renameFile(const std::filesystem::path&, std::function<void(const RenameEnd&)> then) override
    {
        onScreen([then] { then({.trouble = SaveTrouble::other, .error = noDisk()}); });
    }
    void moveFile(const std::filesystem::path&, const std::filesystem::path& newFile,
                  std::function<void(const RenameEnd&)> then) override
    {
        renameFile(newFile, std::move(then));
    }
    void whenNoSaveRuns(std::function<void()> then) override { onScreen(std::move(then)); }
    void dropCopies(std::function<void(bool)> then) override
    {
        onScreen([then] { then(true); });
    }
    void giveUp(std::uint64_t) override {}
    void filesWereShown(const SaveEnd&) override {}
    void fileWasDeleted(const std::filesystem::path&, std::function<void()> then) override
    {
        onScreen(std::move(then));
    }
    void findFile(std::function<void(bool)> then) override
    {
        onScreen([then] { then(true); });
    }
    void findLeftCopies(std::function<void(std::vector<LeftCopy>)> then) override
    {
        onScreen([then] { then({}); });
    }
    void recover(const LeftCopy&, std::function<void(Result<ReadSong>)> then) override { refuse(then); }
    void deleteCopy(const LeftCopy&, std::function<void(bool)> then) override
    {
        onScreen([then] { then(true); });
    }

private:
    static void refuse(const std::function<void(Result<ReadSong>)>& then)
    {
        onScreen([then] { then(noDisk()); });
    }

    static void fail(const std::function<void(const SaveEnd&)>& then)
    {
        SaveEnd end;
        end.trouble = SaveTrouble::other;
        end.error = noDisk();
        onScreen([then, end] { then(end); });
    }
};

class NoWindows final : public FileWindows {
public:
    void chooseWhereToSave(const juce::String&, const juce::File&,
                           std::function<void(std::optional<FileToWrite>)> then) override
    {
        then(std::nullopt);
    }
    void chooseFolder(const juce::String&, const juce::File&,
                      std::function<void(std::optional<juce::File>)> then) override
    {
        then(std::nullopt);
    }
};

} // namespace

SongFiles SongFiles::ofThisUser()
{
    auto folders = AppFolders::ofThisUser();
    const auto makeKeeper = [folders](WhichSong openAs) {
        return makeSongKeeper(pathTo(folders.recovery), soundRulesOf(controlTable()), onScreen, pathTo(folders.home),
                              userFolders(folders), realDisk(), openAs);
    };
    auto keeper = makeKeeper(WhichSong::a);
    auto sound = std::make_unique<SoundExport>(folders.saves);
    const auto isNoSong = [recovery = pathTo(folders.recovery)](const std::filesystem::path& file) {
        return belongsToSave(realDisk(), recovery, file);
    };
    const auto hasTriedToWrite = !folders.found.whyDocuments || folders.found.whyDocuments == WhyDocuments::cannotWrite;
    return {.folders = std::move(folders),
            .keeper = std::move(keeper),
            .makeKeeperForB = [makeKeeper] { return makeKeeper(WhichSong::b); },
            .sound = std::move(sound),
            .windows = std::make_unique<SystemFileWindows>(),
            .showInFolder = OtherPrograms::showInFolder,
            .moveToRecycleBin = [](const juce::File& file) { return iconsequence::moveToRecycleBin(pathTo(file)); },
            .waitUntilFree = [](const juce::File& file) { iconsequence::waitUntilFree(pathTo(file)); },
            .tidyUp =
                [hasTriedToWrite] {
                    if (hasTriedToWrite)
                        removeLeftTries(realDisk(), PlaceOfApp::ofThisApp());
                },
            .shipDefaultTemplate = true,
            .browsed = {.nameOfDrive = [](const std::filesystem::path& drive) {
                return driveNameOf(fileOf(drive)).toStdString();
            },
                        .isNoSong = isNoSong}};
}

SongFiles SongFiles::none()
{
    return {.folders = {},
            .keeper = std::make_unique<NoKeeper>(),
            .makeKeeperForB = [] { return std::make_unique<NoKeeper>(); },
            .sound = std::make_unique<SoundExport>(juce::File{}),
            .windows = std::make_unique<NoWindows>(),
            .showInFolder = [](const juce::File&) {},
            .moveToRecycleBin = [](const juce::File&) { return false; }};
}

} // namespace iconsequence
