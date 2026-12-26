#include "DeskRig.h"
#include "files/OwnPresetsOnDisk.h"
#include "files/Paths.h"

namespace iconsequence::test {

void FakeWindows::chooseSongToOpen(const juce::File& folder, std::function<void(std::optional<juce::File>)> then)
{
    heading = "Open";
    startedAt = folder;
    toOpen = std::move(then);
}

void FakeWindows::chooseWhereToSave(const juce::String& newHeading, const juce::File& suggestion,
                                    std::function<void(std::optional<FileToWrite>)> then)
{
    heading = newHeading;
    startedAt = suggestion;
    toSave = std::move(then);
}

void FakeWindows::choose(const juce::File& file, bool mayReplace)
{
    REQUIRE(isOpen());
    if (const auto then = std::exchange(toOpen, nullptr))
        then(file);
    else
        std::exchange(toSave, nullptr)(FileToWrite{file, mayReplace});
}

void FakeWindows::cancel()
{
    REQUIRE(isOpen());
    if (const auto then = std::exchange(toOpen, nullptr))
        then(std::nullopt);
    else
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
            .recovery = folder.getChildFile("Recovery"),
            .saves = folder.getChildFile("Saves")};
}

Song songCalled(const std::string& title)
{
    auto song = makeNewSong();
    song.name = title;
    return song;
}

DeskRig::DeskRig(std::unique_ptr<juce::PropertySet> settings, std::optional<AppFolders> otherFolders)
    : folders(otherFolders.value_or(disk.appFolders())),
      ownModel(std::make_unique<AppModel>(std::move(settings), files()))
{
    settle();
    keeper->events.clear();
}

SongFiles DeskRig::files()
{
    auto newKeeper = std::make_unique<FakeKeeper>();
    auto newWindows = std::make_unique<FakeWindows>();
    keeper = newKeeper.get();
    windows = newWindows.get();
    return {.folders = folders,
            .disk = spareDisk,
            .keeper = std::move(newKeeper),
            .sound = std::make_unique<SoundExport>(folders.saves, exportDisk,
                                                   [this](int rate) { return mp3EncoderMaker(rate); }),
            .windows = std::move(newWindows),
            .showInFolder = [this](const juce::File& file) { shownInFolder.push_back(file); },
            .moveToRecycleBin =
                [this](const juce::File& file) {
                    if (realRecycleBin)
                        return realRecycleBin(file);
                    if (recycleBinWorks)
                        recycled.push_back(file);
                    return recycleBinWorks;
                }};
}

void DeskRig::settle()
{
    constexpr int longestWait = 5000;
    const auto start = juce::Time::getMillisecondCounter();
    const auto* ownSounds = dynamic_cast<OwnPresetsOnDisk*>(&app.ownPresets);
    const auto isLookingAtDisk = [&] {
        return desk.isLookingAtDisk() || app.songFinder.isLooking() || (ownSounds != nullptr && ownSounds->isWorking());
    };
    do {
        keeper->deliver();
        deliverMessages();
        if (isLookingAtDisk())
            juce::Thread::sleep(1);
        REQUIRE(juce::Time::getMillisecondCounter() - start < longestWait);
    } while (isLookingAtDisk() || keeper->isWaiting());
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
    desk.answer(static_cast<int>(found - answers.begin()));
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
    REQUIRE(file.replaceWithText(text));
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
