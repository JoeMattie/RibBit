#include "PageRig.h"
#include "export/render/SongRender.h"
#include "files/ExportBox.h"
#include "files/Paths.h"

using namespace iconsequence;
using juce::KeyPress;
using test::command;
using test::DeskRig;
using test::PageRig;

namespace {
// Several tracks, a glide, a stop and a break, below the limiter. It lasts for a good second.
Song tune()
{
    auto song = test::songCalled("Night bus");
    song.author = "Somebody";
    song.masterVolume = Volume{70};
    song.tempo = Tempo{180};
    auto& pattern = song.patterns[0];
    for (int step = 0; step < 14; step += 3)
        pattern.at({step % 4, step}) = Note{.pitch = Pitch{40 + 3 * step}, .glide = step == 6};
    pattern.at({1, 5}) = Stop{};
    pattern.at({7, 14}) = PatternBreak{};
    return song;
}

// Long enough to do something while it is being exported.
Song longTune()
{
    auto song = tune();
    for (int i = 0; i < 60; ++i)
        song.order.push_back(song.patterns[0].id);
    return song;
}

struct Wav {
    juce::AudioBuffer<float> sound;
    juce::StringPairArray tags;
    int bits;
    double sampleRate;
};

// Read by JUCE, which shares no code with what writes it.
Wav readWav(const juce::File& file)
{
    juce::WavAudioFormat format;
    const std::unique_ptr<juce::AudioFormatReader> reader{
        format.createReaderFor(new juce::FileInputStream{file}, true)};
    REQUIRE(reader != nullptr);
    const auto frames = static_cast<int>(reader->lengthInSamples);
    Wav wav{.sound = {static_cast<int>(reader->numChannels), frames},
            .tags = reader->metadataValues,
            .bits = static_cast<int>(reader->bitsPerSample),
            .sampleRate = reader->sampleRate};
    REQUIRE(reader->read(&wav.sound, 0, frames, 0, true, true));
    return wav;
}

template <typename Rig>
struct Exporting : Rig {
    explicit Exporting(Song song = tune())
    {
        REQUIRE(this->app.workspace.openSong(std::move(song)));
        this->settle();
        REQUIRE(this->desk.question() == nullptr);
    }

    // Up to the system's window for the name.
    void askForName()
    {
        this->desk.exportWav();
        this->settle();
        REQUIRE(this->windows->isOpen());
    }

    void exportTo(const juce::File& file, bool mayReplace = true)
    {
        askForName();
        this->windows->choose(file, mayReplace);
        this->settle();
    }

    // Goes on until this is so, while an export runs.
    template <typename Test>
    void waitUntil(Test test)
    {
        const auto end = juce::Time::getMillisecondCounter() + 20'000;
        while (!test()) {
            this->keeper->deliver();
            test::deliverMessages();
            juce::Thread::sleep(1);
            REQUIRE(juce::Time::getMillisecondCounter() < end);
        }
    }

    // What is in the folders that an export writes to. None of its own files may stay.
    int filesIn(const juce::File& folder) const
    {
        return folder.getNumberOfChildFiles(juce::File::findFiles) +
               folder.getNumberOfChildFiles(juce::File::findDirectories);
    }
    int scratchFiles() const
    {
        return this->folders.saves.findChildFiles(juce::File::findFiles, true, "export-*;*.note").size();
    }

    const juce::File wav = this->folders.exports.getChildFile("Night bus.wav");
};
using ExportRig = Exporting<DeskRig>;
using ExportPageRig = Exporting<PageRig>;
} // namespace

TEST_CASE("an exported song sounds as the app plays it, with its title and author")
{
    ExportRig rig;
    rig.exportTo(rig.wav);
    const auto wav = readWav(rig.wav);
    CHECK(wav.bits == 16);
    CHECK(wav.sampleRate == 44100);
    CHECK(wav.tags[juce::WavAudioFormat::riffInfoTitle] == "Night bus");
    CHECK(wav.tags[juce::WavAudioFormat::riffInfoArtist] == "Somebody");

    // The app itself plays it, at the same rate.
    auto& engine = rig.app.engine;
    engine.prepare(44100, 512);
    rig.app.workspace.togglePlay();
    const auto frames = static_cast<int>(songFrames(tune(), 44100));
    REQUIRE(wav.sound.getNumSamples() > frames); // The last sounds fade out.
    const auto delay = engine.delayFrames();
    juce::AudioBuffer<float> played{2, delay + frames};
    engine.process(played.getWritePointer(0), played.getWritePointer(1), delay + frames);
    REQUIRE(played.getMagnitude(0, delay + frames) > 0.05f);

    constexpr float roundingAndDither = 2.0f / 32768;
    float furthest = 0;
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < frames; ++i)
            furthest = std::max(furthest, std::abs(wav.sound.getSample(side, i) - played.getSample(side, delay + i)));
    CHECK(furthest <= roundingAndDither);
}

TEST_CASE("the end says where the file is and shows it there")
{
    ExportRig rig;
    rig.exportTo(rig.wav);
    CHECK(rig.asked().contains("Exported"));
    CHECK(rig.asked().contains("Night bus.wav"));
    CHECK(rig.askedText().contains("Exports"));
    CHECK(rig.shownInFolder.empty());
    SUBCASE("OK")
    {
        rig.answer("OK");
        CHECK(rig.shownInFolder.empty());
    }
    SUBCASE("Show in folder")
    {
        rig.answer("Show in folder");
        CHECK(rig.shownInFolder == std::vector{rig.wav});
    }
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.scratchFiles() == 0);
}

TEST_CASE("an export suggests the title, and the folder of the last export")
{
    ExportRig rig;
    SUBCASE("the first time")
    {
        rig.askForName();
        CHECK(rig.windows->heading == "Export WAV");
        CHECK(rig.windows->startedAt == rig.wav);
    }
    SUBCASE("after an export to another folder")
    {
        const auto other = rig.disk.folder.getChildFile("For the band");
        REQUIRE(other.createDirectory().wasOk());
        rig.exportTo(other.getChildFile("One.wav"));
        rig.answer("OK");
        rig.askForName();
        CHECK(rig.windows->startedAt == other.getChildFile("Night bus.wav"));
    }
    SUBCASE("a song without a title, but with a file")
    {
        rig.saveOpenSongAs("Tram");
        REQUIRE(rig.app.workspace.change(renameSong("  ")));
        rig.askForName();
        CHECK(rig.windows->startedAt.getFileName() == "Tram.wav");
    }
    SUBCASE("a song with neither")
    {
        REQUIRE(rig.app.workspace.change(renameSong("")));
        rig.askForName();
        CHECK(rig.windows->startedAt.getFileName() == "New song.wav");
    }
}

TEST_CASE("the music plays until the export starts, and then stops")
{
    ExportRig rig;
    rig.app.workspace.togglePlay();
    rig.askForName();
    CHECK(rig.app.workspace.isPlaying());
    SUBCASE("the person changes their mind")
    {
        rig.windows->cancel();
        rig.settle();
        CHECK(rig.app.workspace.isPlaying());
        CHECK(rig.desk.question() == nullptr);
    }
    SUBCASE("the export starts")
    {
        rig.windows->choose(rig.wav, false); // Without a file there, it starts at once.
        CHECK(rig.desk.runningExport() != nullptr);
        CHECK_FALSE(rig.app.workspace.isPlaying());
        rig.settle();
    }
}

TEST_CASE("an export takes the song as it was, and changes neither the song nor its saved state")
{
    ExportRig rig;
    SUBCASE("a saved song")
    {
        rig.saveOpenSongAs("Bus");
    }
    SUBCASE("a song with changes")
    {
        rig.edit(140);
    }
    const auto song = rig.app.editor.snapshot();
    const auto wasUnsaved = rig.desk.hasUnsavedChanges();
    const auto file = rig.desk.file();
    rig.exportTo(rig.wav);
    rig.answer("OK");
    CHECK(rig.app.editor.snapshot() == song);
    CHECK(rig.desk.hasUnsavedChanges() == wasUnsaved);
    CHECK(rig.desk.file() == file);
    CHECK(rig.keeper->allSaves.empty());

    const auto first = checksumOf(rig.wav.loadFileAsString().toStdString());
    const auto again = rig.wav.getSiblingFile("Again.wav");
    {
        test::Hold hold{rig.exportDisk, pathTo(rig.folders.exports)};
        rig.askForName();
        rig.windows->choose(again);
        rig.waitUntil([&] { return hold.isHeld(); });
        rig.edit(200);
    }
    rig.settle();
    CHECK(checksumOf(again.loadFileAsString().toStdString()) == first); // The same bytes each time.
}

TEST_CASE("Cancel leaves no file, says nothing, and works at every step")
{
    ExportRig rig{longTune()};
    const auto isThere = [&] { return rig.desk.runningExport() != nullptr; };
    REQUIRE(rig.folders.exports.createDirectory().wasOk());
    SUBCASE("no older file") {}
    SUBCASE("an older file with this name")
    {
        DeskRig::putOnDisk(rig.wav, "An older export");
    }
    const auto filesBefore = rig.filesIn(rig.folders.exports);

    double cancelAt = 0;
    SUBCASE("at once") {}
    SUBCASE("in the middle")
    {
        cancelAt = 0.45;
    }
    SUBCASE("when the file is about to be written")
    {
        cancelAt = 2; // Never by the test.
        REQUIRE(rig.app.workspace.openSong(tune()));
        rig.exportDisk.beforeMakeFile = [&](const auto& path) {
            if (path.parent_path() == pathTo(rig.folders.exports))
                rig.desk.runningExport()->cancel();
        };
    }
    rig.askForName();
    rig.windows->choose(rig.wav);
    rig.waitUntil(isThere);
    rig.waitUntil([&] { return !isThere() || rig.desk.runningExport()->fractionDone() >= cancelAt; });
    if (cancelAt < 1) {
        REQUIRE(isThere());
        const auto start = juce::Time::getMillisecondCounter();
        rig.desk.runningExport()->cancel();
        rig.waitUntil([&] { return !isThere(); });
        CHECK(juce::Time::getMillisecondCounter() - start < 500);
    }
    rig.settle();
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.filesIn(rig.folders.exports) == filesBefore);
    if (filesBefore == 1)
        CHECK(rig.wav.loadFileAsString() == "An older export");
    CHECK(rig.scratchFiles() == 0);

    rig.exportDisk.beforeMakeFile = nullptr;
    REQUIRE(rig.app.workspace.openSong(tune()));
    rig.exportTo(rig.wav); // The next one is not cancelled.
    CHECK(rig.asked().contains("Exported"));
}

TEST_CASE("a full drive is said before the long work, and nothing is left behind")
{
    ExportRig rig;
    rig.exportDisk.bytesFree = 100'000;
    rig.exportTo(rig.wav);
    CHECK(rig.asked().contains("was not saved"));
    CHECK(rig.askedText().contains("Not enough space"));
    CHECK_FALSE(rig.wav.existsAsFile());
    CHECK(rig.scratchFiles() == 0);
    SUBCASE("Try again, once there is space")
    {
        rig.exportDisk.bytesFree = std::nullopt;
        rig.answer("Try again");
        CHECK(rig.asked().contains("Exported"));
        CHECK(rig.wav.existsAsFile());
    }
    SUBCASE("Other place")
    {
        rig.answer("Other place");
        CHECK(rig.windows->isOpen());
        CHECK(rig.windows->startedAt == rig.wav);
    }
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.desk.question() == nullptr);
    }
}

TEST_CASE("a drive that gets full while the file is written keeps the older file and no part of the new one")
{
    ExportRig rig;
    DeskRig::putOnDisk(rig.wav, "An older export");
    rig.exportDisk.writesUntilFull = 5;
    rig.exportTo(rig.wav);
    CHECK(rig.asked().contains("was not saved"));
    CHECK(rig.askedText().contains("Not enough space"));
    CHECK(rig.wav.loadFileAsString() == "An older export");
    CHECK(rig.filesIn(rig.folders.exports) == 1);
}

TEST_CASE("an older file stays whole until the new one is finished")
{
    ExportRig rig;
    DeskRig::putOnDisk(rig.wav, "An older export");
    {
        test::Hold hold{rig.exportDisk, pathTo(rig.folders.exports)};
        rig.askForName();
        CHECK(rig.windows->startedAt.getFileName() == "Night bus 2.wav"); // Not by accident.
        rig.windows->choose(rig.wav);                                     // The system has asked.
        rig.waitUntil([&] { return hold.isHeld(); });
        CHECK(rig.wav.loadFileAsString() == "An older export");
    }
    rig.settle();
    CHECK(rig.asked().contains("Exported"));
    CHECK(readWav(rig.wav).sound.getNumSamples() > 44100);
    CHECK(rig.filesIn(rig.folders.exports) == 1);
}

TEST_CASE("a name that the system has not asked about is asked about before the long work")
{
    ExportRig rig;
    DeskRig::putOnDisk(rig.wav, "An older export");
    std::atomic<int> filesMade = 0;
    rig.exportDisk.beforeMakeFile = [&](const auto&) { ++filesMade; };
    rig.exportTo(rig.wav, false);
    CHECK(rig.asked().contains("There already is a file"));
    CHECK(filesMade == 0);
    CHECK(rig.wav.loadFileAsString() == "An older export");
    SUBCASE("Replace")
    {
        rig.answer("Replace");
        CHECK(rig.asked().contains("Exported"));
        CHECK(readWav(rig.wav).sound.getNumSamples() > 44100);
    }
    SUBCASE("Other name")
    {
        rig.answer("Other name");
        REQUIRE(rig.windows->isOpen());
        rig.windows->choose(rig.wav.getSiblingFile("Other.wav"));
        rig.settle();
        CHECK(rig.wav.getSiblingFile("Other.wav").existsAsFile());
        CHECK(rig.wav.loadFileAsString() == "An older export");
    }
}

TEST_CASE("a file that changed after the person agreed to replace it is asked about again")
{
    ExportRig rig;
    DeskRig::putOnDisk(rig.wav, "An older export");
    {
        test::Hold hold{rig.exportDisk, pathTo(rig.folders.exports)};
        rig.askForName();
        rig.windows->choose(rig.wav);
        rig.waitUntil([&] { return hold.isHeld(); });
        DeskRig::putOnDisk(rig.wav, "Something that came later");
    }
    rig.settle();
    CHECK(rig.asked().contains("There already is a file"));
    CHECK(rig.wav.loadFileAsString() == "Something that came later");
}

TEST_CASE("a song without notes is refused before anybody has to choose a name")
{
    ExportRig rig{test::songCalled("Empty")};
    rig.desk.exportWav();
    rig.settle();
    CHECK_FALSE(rig.windows->isOpen());
    CHECK(rig.askedText() == "There are no notes to export.");
    rig.answer("OK");
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("closing the app asks about an export that runs")
{
    ExportRig rig;
    rig.saveOpenSongAs("Bus");
    bool hasClosed = false;
    const auto close = [&] { rig.desk.close([&] { hasClosed = true; }); };
    {
        test::Hold hold{rig.exportDisk, pathTo(rig.folders.exports)};
        rig.askForName();
        rig.windows->choose(rig.wav);
        rig.waitUntil([&] { return hold.isHeld(); });
        close();
        CHECK_FALSE(hasClosed);
        REQUIRE(rig.desk.question() != nullptr);
        CHECK(rig.asked().contains("Night bus.wav"));
        CHECK(rig.desk.question()->answers[0].label == "Keep exporting");
        CHECK(rig.desk.question()->answers[1].losesSomething);
        SUBCASE("Keep exporting")
        {
            rig.desk.answer(0);
            hold.letGo();
            rig.settle();
            CHECK_FALSE(hasClosed);
            CHECK(rig.wav.existsAsFile());
            CHECK(rig.asked().contains("Exported"));
            rig.answer("OK");
            close();
            rig.settle();
            CHECK(hasClosed); // Now there is nothing to ask.
        }
        SUBCASE("Cancel export")
        {
            rig.desk.answer(1);
            CHECK_FALSE(hasClosed); // Not before the unfinished file is gone.
            hold.letGo();
            rig.settle();
            CHECK(hasClosed);
            CHECK(rig.filesIn(rig.folders.exports) == 0);
            CHECK(rig.desk.question() == nullptr);
        }
        SUBCASE("the export is finished before they answer")
        {
            hold.letGo();
            rig.settle();
            CHECK_FALSE(hasClosed);
            rig.answer("Cancel export");
            CHECK(rig.wav.existsAsFile());
            CHECK_FALSE(hasClosed);
            rig.answer("OK"); // To what the app says about the file.
            CHECK(hasClosed);
        }
    }
}

TEST_CASE("an export that cannot tidy up says so, and what became of it")
{
    ExportRig rig;
    DeskRig::putOnDisk(rig.wav, "An older export");
    rig.exportDisk.beforeRemoveOurs = [](const auto& path) -> std::optional<DiskResult> {
        return path.filename().string().find(" backup") != std::string::npos ? std::optional{DiskResult::inUse}
                                                                             : std::nullopt;
    };
    rig.exportTo(rig.wav);
    CHECK(rig.asked().contains("is not finished"));
    rig.answer("Give up");
    CHECK(rig.asked().contains("Exported")); // The new file has its name.
    rig.answer("OK");
    CHECK(rig.asked().contains("are still there"));
    CHECK(rig.desk.question()->lines.size() == 1);
    rig.answer("OK");
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.scratchFiles() == 0);
}

TEST_CASE("the page shows how far the export is, and Save works meanwhile")
{
    ExportPageRig rig;
    rig.saveOpenSongAs("Bus");
    rig.edit(150);
    const auto shownBox = [&] { return test::partOf<ExportBox>(rig.window); };
    test::Hold hold{rig.exportDisk, pathTo(rig.folders.exports)};
    rig.press(rig.openSongWindow(), "Export WAV");
    rig.windows->choose(rig.wav);
    rig.waitUntil([&] { return hold.isHeld() && shownBox() != nullptr; });
    auto& box = *shownBox();
    CHECK(box.getTitle().contains("Night bus.wav"));
    CHECK(box.getBounds() == box.getParentComponent()->getLocalBounds()); // Nothing else can be touched.
    rig.waitUntil([&] { return test::partOf<juce::Label>(box)->getText() == "90%"; });

    const auto type = [&](const KeyPress& key) {
        rig.window.getPeer()->handleKeyPress(key);
        rig.window.getPeer()->handleKeyUpOrDown(false);
        rig.waitUntil([&] { return !rig.desk.isSaving(); });
    };
    type(KeyPress{KeyPress::spaceKey, 0, ' '});
    CHECK_FALSE(rig.app.workspace.isPlaying());
    CHECK(rig.desk.hasUnsavedChanges());
    type(KeyPress{'s', command, 0});
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK(shownBox() == &box);

    SUBCASE("to the end")
    {
        hold.letGo();
        rig.settle();
        CHECK(shownBox() == nullptr);
        REQUIRE(rig.box() != nullptr);
        rig.press(*rig.box(), "OK");
        CHECK(rig.box() == nullptr);
        CHECK(rig.wav.existsAsFile());
    }
    SUBCASE("Cancel")
    {
        SUBCASE("with the button")
        {
            PageRig::button(box, "Cancel").onClick();
        }
        SUBCASE("with the Escape key")
        {
            type(KeyPress{KeyPress::escapeKey});
        }
        hold.letGo();
        rig.settle();
        CHECK(shownBox() == nullptr);
        CHECK(rig.box() == nullptr);
        CHECK(rig.songWindow() != nullptr);
        CHECK_FALSE(rig.wav.existsAsFile());
    }
    SUBCASE("a question comes in front, and then the export is back")
    {
        rig.desk.ask(questions::copyNotDeleted(), {});
        rig.waitUntil([&] { return rig.box() != nullptr; });
        CHECK(shownBox() == nullptr);
        rig.desk.answer(1);
        rig.waitUntil([&] { return shownBox() != nullptr; });
        CHECK(rig.box() == nullptr);
    }
}
