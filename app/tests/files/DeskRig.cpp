#include "DeskRig.h"
#include "files/OwnPresetsOnDisk.h"
#include "mixer/OwnEffects.h"
#include "files/OwnSkins.h"
#include "files/Paths.h"
#include "files/SongWindow.h"
#include "tests/support/Songs.h"

namespace iconsequence::test {

void FakeWindows::chooseWhereToSave(const juce::String& newHeading, const juce::File& suggestion,
                                    std::function<void(std::optional<FileToWrite>)> then)
{
    heading = newHeading;
    startedAt = suggestion;
    toSave = std::move(then);
}

void FakeWindows::chooseFolder(const juce::String& newHeading, const juce::File& startsIn,
                               std::function<void(std::optional<juce::File>)> then)
{
    heading = newHeading;
    startedAt = startsIn;
    toChooseFolder = std::move(then);
}

void FakeWindows::choose(const juce::File& file, bool mayReplace)
{
    REQUIRE(isOpen());
    if (toChooseFolder)
        return std::exchange(toChooseFolder, nullptr)(file);
    std::exchange(toSave, nullptr)(FileToWrite{file, mayReplace});
}

void FakeWindows::cancel()
{
    REQUIRE(isOpen());
    if (toChooseFolder)
        return std::exchange(toChooseFolder, nullptr)(std::nullopt);
    std::exchange(toSave, nullptr)(std::nullopt);
}

TemporaryFolder::TemporaryFolder()
    : folder(juce::File::getSpecialLocation(juce::File::tempDirectory)
                 .getChildFile("iconsequence-test-" + juce::Uuid{}.toString()))
{
    REQUIRE(folder.createDirectory().wasOk());
    folder = fileOf(realDisk().resolved(pathTo(folder))); // On a Mac, the way to it leads through a link.
}

AppFolders TemporaryFolder::appFolders() const
{
    return {.songs = folder.getChildFile("Songs"),
            .exports = folder.getChildFile("Exports"),
            .sounds = folder.getChildFile("Sounds"),
            .effects = folder.getChildFile("Effects"),
            .skins = folder.getChildFile("Skins"),
            .recovery = folder.getChildFile("Recovery"),
            .saves = folder.getChildFile("Saves")};
}

Song songCalled(const std::string& title)
{
    auto song = songWithFourPatterns();
    song.name = title;
    return song;
}

DeskRig::DeskRig(std::unique_ptr<juce::PropertySet> settings, std::optional<AppFolders> otherFolders,
                 const BrowsedDisk& browsed)
    : folders(otherFolders.value_or(disk.appFolders())),
      ownModel(std::make_unique<AppModel>(std::move(settings), files(browsed)))
{
    app.settings.setValue(SongWindow::asListSetting, true); // The gallery has tests of its own.
    settle();
    keeper->events.clear();
}

SongFiles DeskRig::files(const BrowsedDisk& browsed)
{
    auto newKeeper = std::make_unique<FakeKeeper>();
    auto newWindows = std::make_unique<FakeWindows>();
    keeper = newKeeper.get();
    windows = newWindows.get();
    return {.folders = folders,
            .disk = spareDisk,
            .keeper = std::move(newKeeper),
            .makeKeeperForB =
                [this] {
                    auto second = std::make_unique<FakeKeeper>(keeper->files);
                    second->recoverable = keeper->recoverable;
                    keeperB = second.get();
                    return second;
                },
            .sound = std::make_unique<SoundExport>(
                folders.saves, exportDisk, [this](int rate) { return mp3EncoderMaker(rate); },
                [this](const auto& song, const auto& digits, const auto& palette) {
                    return coverMaker(song, digits, palette);
                }),
            .windows = std::move(newWindows),
            .showInFolder = [this](const juce::File& file) { shownInFolder.push_back(file); },
            .moveToRecycleBin =
                [this](const juce::File& file) {
                    if (realRecycleBin)
                        return realRecycleBin(file);
                    if (recycleBinWorks)
                        recycled.push_back(file);
                    return recycleBinWorks;
                },
            .waitUntilFree = [this](const juce::File&) { whileFileIsHeld(); },
            .browsed = browsed};
}

void DeskRig::settle()
{
    constexpr int longestWait = 5000;
    const auto start = juce::Time::getMillisecondCounter();
    const auto* ownSounds = dynamic_cast<OwnPresetsOnDisk*>(&app.ownPresets);
    const auto isPresetWorking = [](const auto& list) {
        const auto* onDisk = dynamic_cast<const OwnPresetsOnDiskOf<NamedEffect>*>(list.get());
        return onDisk != nullptr && onDisk->isWorking();
    };
    const auto isLookingAtDisk = [&] {
        return desk.isLookingAtDisk() || isWindowWorking() || app.ownSkins.isWorking() ||
               (ownSounds != nullptr && ownSounds->isWorking()) ||
               std::ranges::any_of(app.ownEffects.all(), isPresetWorking);
    };
    const auto isKeeperWaiting = [&] { return keeper->isWaiting() || (keeperB != nullptr && keeperB->isWaiting()); };
    do {
        keeper->deliver();
        if (keeperB != nullptr)
            keeperB->deliver();
        deliverMessages();
        if (isLookingAtDisk())
            juce::Thread::sleep(1);
        REQUIRE(juce::Time::getMillisecondCounter() - start < longestWait);
    } while (isLookingAtDisk() || isKeeperWaiting());
}

void DeskRig::browse()
{
    browser = std::make_unique<SongBrowser>(desk);
    browser->goHome();
    settle();
}

juce::String DeskRig::shown()
{
    REQUIRE(songBrowser() != nullptr);
    juce::StringArray names;
    for (const auto& row : songBrowser()->rows())
        if (row.kind != SongBrowser::Row::Kind::above)
            names.add(row.name + (row.kind == SongBrowser::Row::Kind::folder ? "/" : ""));
    names.sort(false);
    return names.joinIntoString(", ");
}

float DeskRig::hear(double seconds)
{
    constexpr double sampleRate = 48000;
    if (!isSoundReady)
        app.engine.prepare(sampleRate, 480);
    isSoundReady = true;
    std::vector<float> left(static_cast<size_t>(seconds * sampleRate));
    auto right = left;
    app.engine.process(left.data(), right.data(), static_cast<int>(left.size()));
    return juce::FloatVectorOperations::findMaximum(left.data(), static_cast<int>(left.size()));
}

void DeskRig::answer(const juce::String& label)
{
    REQUIRE(desk.question() != nullptr);
    const auto& answers = desk.question()->answers;
    const auto found = std::ranges::find(answers, label, &Question::Answer::label);
    REQUIRE_MESSAGE(found != answers.end(), "No answer is called ", label, " in: ", asked());
    desk.answer(static_cast<int>(found - answers.begin()), desk.questionNumber());
    settle();
}

void DeskRig::askToDelete(const juce::File& song)
{
    desk.deleteSong(song);
    settle();
}

Checksum DeskRig::putOnDisk(const juce::File& file, const juce::String& text)
{
    REQUIRE(file.getParentDirectory().createDirectory().wasOk());
    REQUIRE(file.replaceWithText(text, false, false, nullptr)); // With its line endings.
    return checksumOf(text.toStdString());
}

juce::File DeskRig::addSong(const juce::String& name, ReadReport report)
{
    const auto file = song(name);
    keeper->files.insert_or_assign(pathTo(file), ReadSong{songCalled(name.toStdString()), std::move(report), {}});
    return file;
}

void DeskRig::saveOpenSongAs(const juce::String& name)
{
    desk.saveAs();
    settle();
    windows->choose(song(name));
    settle();
    REQUIRE(desk.file() == song(name));
    REQUIRE_FALSE(desk.hasUnsavedChanges());
    keeper->allSaves.clear();
    keeper->events.clear();
}

} // namespace iconsequence::test
