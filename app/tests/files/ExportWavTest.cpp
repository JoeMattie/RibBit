#include "ExportRig.h"
#include "LinkedFile.h"
#include "PageRig.h"
#include "export/render/SongRender.h"
#include "files/DriveName.h"
#include "files/ExportBox.h"
#include "files/Paths.h"
#include "synth/mix/LufsMeter.h"
#include "tests/support/Songs.h"

#include <filesystem>

using namespace iconsequence;
using juce::KeyPress;
using test::command;
using test::DeskRig;
using test::longTune;
using test::PageRig;
using test::readWav;
using test::tune;

namespace {
using ExportRig = test::Exporting<DeskRig>;
using ExportPageRig = test::Exporting<PageRig>;

#if !JUCE_WINDOWS
struct CannotBeRead {
    explicit CannotBeRead(const juce::File& file) : file(file)
    {
        std::error_code error;
        std::filesystem::permissions(pathTo(file), std::filesystem::perms::owner_write,
                                     std::filesystem::perm_options::replace, error);
        REQUIRE_FALSE(error);
    }
    ~CannotBeRead()
    {
        std::error_code error;
        std::filesystem::permissions(pathTo(file), std::filesystem::perms::owner_all,
                                     std::filesystem::perm_options::replace, error);
    }
    void canBeReadNow()
    {
        std::error_code error;
        std::filesystem::permissions(pathTo(file), std::filesystem::perms::owner_all,
                                     std::filesystem::perm_options::replace, error);
        REQUIRE_FALSE(error);
    }

    juce::File file;
};
#endif
} // namespace

TEST_CASE("an exported song sounds as the app plays it, with its title and author")
{
    auto song = tune();
    SUBCASE("all tracks") {}
    SUBCASE("a muted track")
    {
        song.tracks[1].mute = true;
    }
    SUBCASE("a track on solo, and the break on one that is silent")
    {
        song.tracks[0].solo = true;
    }
    ExportRig rig{song};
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

TEST_CASE("an exported file follows Master and is the same whatever Playback Volume says")
{
    const auto exportedWith = [](const char* fader, int percent) {
        ExportPageRig rig;
        rig.press(rig.page(), "Mixer");
        test::find<juce::Slider>(rig.page(), fader).setValue(percent, juce::sendNotificationSync);
        rig.settle();
        CHECK(test::find<juce::Slider>(rig.page(), fader).getValue() == percent);
        rig.exportTo(rig.wav);
        return test::bytesOf(rig.wav);
    };
    const auto atFull = exportedWith("Playback Volume", 100);
    CHECK(exportedWith("Playback Volume", 20) == atFull);
    CHECK(exportedWith("Playback Volume", 0) == atFull);
    CHECK(exportedWith("Master volume", 20) != atFull);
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

TEST_CASE("an export stops the music also when it comes from the song that is not in view")
{
    ExportRig rig;
    const auto listen = [&rig] {
        rig.hear(0.02);
        rig.model.refreshHeardPlayhead();
    };
    rig.app.workspace.togglePlay();
    listen();
    rig.desk.show(WhichSong::b);
    REQUIRE(rig.app.workspace.openSong(tune()).ok());
    rig.askForName();
    CHECK(rig.app.workspace.isPlayingInBackground());
    rig.windows->choose(rig.wav, false);
    REQUIRE(rig.desk.runningExport() != nullptr);
    listen();
    CHECK_FALSE(rig.app.workspace.isPlayingInBackground());
    rig.settle();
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
    // The file needs 2 MB at most, and the sound 4 MB in the app's own folder until the file is there.
    rig.exportDisk.bytesFree = [](const auto&) { return 5'000'000; };
    rig.exportTo(rig.wav);
    CHECK(rig.asked().contains("was not saved"));
    const auto drive = driveNameOf(rig.wav);
    REQUIRE(drive.isNotEmpty());
    CHECK(rig.askedText() ==
          "Not enough space on " + questions::quoted(drive) + ". This export needs about 6 MB there.");
    CHECK_FALSE(rig.wav.existsAsFile());
    CHECK(rig.scratchFiles() == 0);
    SUBCASE("Try again, once there is space")
    {
        rig.exportDisk.bytesFree = nullptr;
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

TEST_CASE("the drive with the app's own folder can be the one that is full")
{
    ExportRig rig;
    rig.exportDisk.bytesFree = [exports = pathTo(rig.folders.exports)](const auto& folder) {
        return folder == exports ? 1'000'000'000 : 1'000'000;
    };
    rig.exportTo(rig.wav);
    CHECK(rig.asked().contains("was not saved"));
    CHECK(rig.askedText().contains("needs about 4 MB there"));
    CHECK_FALSE(rig.wav.existsAsFile());
}

TEST_CASE("a drive is called what Finder or Explorer calls it")
{
#if JUCE_WINDOWS
    CHECK(driveNameOf(juce::File{"C:\\Songs\\Bus.wav"}).contains("C:"));
    CHECK(driveNameOf(juce::File{"\\\\studio\\music\\Songs\\Bus.wav"}) == "\\\\studio\\music");
#else
    CHECK(driveNameOf(juce::File{"/Volumes/Blue stick/Songs/Bus.wav"}) == "Blue stick");
    CHECK(driveNameOf(juce::File{"/Users/Shared/Bus.wav"}) == juce::File{"/"}.getVolumeLabel());
#endif
}

TEST_CASE("a drive that gets full while the file is written keeps the older file and no part of the new one")
{
    ExportRig rig;
    DeskRig::putOnDisk(rig.wav, "An older export");
    rig.exportDisk.writesUntilFull = 5;
    rig.exportTo(rig.wav);
    CHECK(rig.asked().contains("was not saved"));
    CHECK(rig.askedText().startsWith("Not enough space on " + questions::quoted(driveNameOf(rig.wav))));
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

TEST_CASE("an export never writes into the file that a link leads to")
{
    ExportRig rig;
    const auto song = rig.folders.songs.getChildFile("Bus.rib");
    bool hasSystemAsked = true;
    SUBCASE("after the system has asked whether to replace it") {}
    SUBCASE("before anybody has asked")
    {
        hasSystemAsked = false;
    }
    const test::LinkedFile linked{song, rig.wav};
    if (!linked.canMakeLinks)
        return;
    std::atomic<int> filesMade = 0;
    rig.exportDisk.beforeMakeFile = [&](const auto&) { ++filesMade; };
    rig.exportTo(rig.wav, hasSystemAsked);
    CHECK(rig.asked() == "Nothing was saved.");
    CHECK(rig.askedText().contains("link"));
    CHECK(filesMade == 0); // Said before the long work.
    CHECK(linked.isAsBefore());
    rig.answer("Other place");
    rig.windows->choose(rig.wav.getSiblingFile("Other.wav"));
    rig.settle();
    CHECK(readWav(rig.wav.getSiblingFile("Other.wav")).sound.getNumSamples() > 44100);
    CHECK(linked.isAsBefore());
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

#if !JUCE_WINDOWS
TEST_CASE("an export over a file that cannot be read says why instead of asking to replace")
{
    ExportRig rig;
    const juce::String older = "An older export";
    DeskRig::putOnDisk(rig.wav, older);
    CannotBeRead unreadable{rig.wav};
    rig.exportTo(rig.wav, false);

    REQUIRE(rig.desk.question() != nullptr);
    CHECK(rig.asked() == "Nothing was saved.");
    CHECK(rig.askedText() == questions::quoted("Night bus.wav") +
                                  " cannot be replaced, because the app cannot read it. Another program may be using it. "
                                  "Close it there and try again, or choose another name.");
    CHECK_FALSE(rig.asked().contains("There already is a file"));
    const auto& answers = rig.desk.question()->answers;
    REQUIRE(answers.size() == 3);
    CHECK(answers[0].label == "Try again");
    CHECK(answers[1].label == "Other name");
    CHECK(answers[2].label == "Cancel");

    SUBCASE("Try again after it can be read brings Replace, and Replace works")
    {
        unreadable.canBeReadNow();
        rig.answer("Try again");
        REQUIRE(rig.asked().contains("There already is a file"));
        rig.answer("Replace");
        CHECK(rig.asked().contains("Exported"));
        rig.answer("OK");
        CHECK(readWav(rig.wav).sound.getNumSamples() > 0);
    }
    SUBCASE("Try again after the file is gone goes on")
    {
        REQUIRE(rig.wav.deleteFile());
        rig.answer("Try again");
        CHECK(rig.asked().contains("Exported"));
        rig.answer("OK");
        CHECK(readWav(rig.wav).sound.getNumSamples() > 0);
    }
    SUBCASE("Other name")
    {
        rig.answer("Other name");
        REQUIRE(rig.windows->isOpen());
        const auto other = rig.folders.exports.getChildFile("Other.wav");
        rig.windows->choose(other);
        rig.settle();
        CHECK(rig.asked().contains("Exported"));
        rig.answer("OK");
        CHECK(other.existsAsFile());
        unreadable.canBeReadNow();
        CHECK(rig.wav.loadFileAsString() == older);
    }
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.desk.question() == nullptr);
        unreadable.canBeReadNow();
        CHECK(rig.wav.loadFileAsString() == older);
    }
}

TEST_CASE("an export after the system window asked also says why a file cannot be read")
{
    ExportRig rig;
    DeskRig::putOnDisk(rig.wav, "An older export");
    CannotBeRead unreadable{rig.wav};
    rig.exportTo(rig.wav, true);

    REQUIRE(rig.desk.question() != nullptr);
    CHECK(rig.asked() == "Nothing was saved.");
    CHECK(rig.askedText() == questions::quoted("Night bus.wav") +
                                  " cannot be replaced, because the app cannot read it. Another program may be using it. "
                                  "Close it there and try again, or choose another name.");
    CHECK_FALSE(rig.asked().contains("There already is a file"));

    unreadable.canBeReadNow();
    rig.answer("Try again");
    REQUIRE(rig.asked().contains("There already is a file called"));
    CHECK(rig.wav.loadFileAsString() == "An older export");
    rig.answer("Replace");
    CHECK(rig.asked().contains("Exported"));
    rig.answer("OK");
    CHECK(readWav(rig.wav).sound.getNumSamples() > 0);
}

TEST_CASE("a folder with the chosen name is never replaced or deleted, and says so again")
{
    ExportRig rig;
    REQUIRE(rig.wav.createDirectory().wasOk());
    const auto keep = rig.wav.getChildFile("keep.txt");
    REQUIRE(keep.replaceWithText("Keep"));
    rig.exportTo(rig.wav, true);
    REQUIRE(rig.desk.question() != nullptr);
    CHECK(rig.asked().contains("was not saved"));
    CHECK(rig.askedText() == "A folder has this name. Choose another one.");
    CHECK(rig.wav.isDirectory());
    CHECK(keep.loadFileAsString() == "Keep");

    rig.answer("Try again");
    REQUIRE(rig.desk.question() != nullptr);
    CHECK(rig.asked().contains("was not saved"));
    CHECK(rig.askedText() == "A folder has this name. Choose another one.");
    CHECK(rig.wav.isDirectory());
    CHECK(keep.loadFileAsString() == "Keep");
    rig.answer("Cancel");
    CHECK(rig.wav.isDirectory());
    CHECK(keep.loadFileAsString() == "Keep");
}

TEST_CASE("an export over a file that gets new contents before Try again asks before replacing")
{
    ExportRig rig;
    DeskRig::putOnDisk(rig.wav, "An older export");
    CannotBeRead unreadable{rig.wav};
    rig.exportTo(rig.wav, true);
    REQUIRE(rig.asked() == "Nothing was saved.");

    unreadable.canBeReadNow();
    DeskRig::putOnDisk(rig.wav, "New contents");
    rig.answer("Try again");
    REQUIRE(rig.asked().contains("There already is a file called"));
    CHECK(rig.wav.loadFileAsString() == "New contents");

    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.wav.loadFileAsString() == "New contents");
    }
    SUBCASE("Replace")
    {
        rig.answer("Replace");
        CHECK(rig.asked().contains("Exported"));
        rig.answer("OK");
        CHECK(readWav(rig.wav).sound.getNumSamples() > 0);
    }
}

TEST_CASE("an export to a free name where an unreadable file appears asks before replacing")
{
    ExportRig rig;
    rig.askForName();
    REQUIRE_FALSE(rig.wav.exists());
    DeskRig::putOnDisk(rig.wav, "New contents");
    CannotBeRead unreadable{rig.wav};
    rig.windows->choose(rig.wav, true);
    rig.settle();
    REQUIRE(rig.asked() == "Nothing was saved.");

    unreadable.canBeReadNow();
    rig.answer("Try again");
    REQUIRE(rig.asked().contains("There already is a file called"));
    CHECK(rig.wav.loadFileAsString() == "New contents");

    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.wav.loadFileAsString() == "New contents");
    }
    SUBCASE("Replace")
    {
        rig.answer("Replace");
        CHECK(rig.asked().contains("Exported"));
        rig.answer("OK");
        CHECK(readWav(rig.wav).sound.getNumSamples() > 0);
    }
}

TEST_CASE("an export asks again when the file changes after the Replace question")
{
    ExportRig rig;
    DeskRig::putOnDisk(rig.wav, "An older export");
    CannotBeRead unreadable{rig.wav};
    rig.exportTo(rig.wav, true);
    REQUIRE(rig.asked() == "Nothing was saved.");

    unreadable.canBeReadNow();
    DeskRig::putOnDisk(rig.wav, "New contents");
    rig.answer("Try again");
    REQUIRE(rig.asked().contains("There already is a file called"));
    DeskRig::putOnDisk(rig.wav, "Changed again");
    rig.answer("Replace");
    REQUIRE(rig.asked().contains("There already is a file called"));
    CHECK(rig.wav.loadFileAsString() == "Changed again");
    rig.answer("Replace");
    CHECK(rig.asked().contains("Exported"));
    rig.answer("OK");
    CHECK(readWav(rig.wav).sound.getNumSamples() > 0);
}
#endif

TEST_CASE("a song in which nothing can be heard is refused before anybody has to choose a name")
{
    auto song = test::songCalled("Quiet");
    juce::String why;
    SUBCASE("no notes")
    {
        why = "There are no notes to export.";
    }
    SUBCASE("only muted tracks")
    {
        slotIn(song, 0, {2, 0}) = Note{};
        song.tracks[2].mute = true;
        why = "All tracks with notes are muted, or silent because of SOLO.";
    }
    ExportRig rig{song};
    rig.desk.exportSound();
    rig.settle();
    CHECK_FALSE(rig.windows->isOpen());
    CHECK(rig.askedText() == why);
    rig.answer("OK");
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("a song that turns out to be silent makes no file, and nobody is asked for another place")
{
    auto song = tune();
    song.instruments[0].controls = {{"volume", 0.0}};
    ExportRig rig{song};
    DeskRig::putOnDisk(rig.wav, "An older export");
    rig.exportTo(rig.wav);
    CHECK(rig.askedText() == "Nothing in this song can be heard.");
    REQUIRE(rig.desk.question()->answers.size() == 1);
    rig.answer("OK");
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.wav.loadFileAsString() == "An older export");
}

TEST_CASE("the app names the tracks that are left out, while the export runs and at the end")
{
    auto song = tune();
    song.tracks[1].mute = song.tracks[6].mute = true; // Nothing is on track 7.
    juce::String expected = "Left out: track 2 (muted).";
    SUBCASE("one muted track") {}
    SUBCASE("several, for both reasons")
    {
        song.tracks[0].solo = true;
        song.tracks[3].mute = true;
        slotIn(song, 0, {4, 0}) = Note{};
        slotIn(song, 0, {5, 0}) = Note{};
        expected = "Left out: tracks 2 and 4 (muted), tracks 3, 5 and 6 (another track is on solo).";
    }
    ExportPageRig rig{song};
    {
        test::Hold hold{rig.exportDisk, pathTo(rig.folders.exports)};
        rig.askForName();
        rig.windows->choose(rig.wav);
        rig.waitUntil([&] { return test::partOf<ExportBox>(rig.window) != nullptr; });
        CHECK(test::partOf<ExportBox>(rig.window)->getDescription() == expected);
    }
    rig.settle();
    CHECK(rig.asked().contains("Exported"));
    CHECK(rig.askedText().endsWith("\n" + expected));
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
            rig.desk.answer(0, rig.desk.questionNumber());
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
            rig.desk.answer(1, rig.desk.questionNumber());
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
    rig.press(rig.openSongWindow(), "Export WAV, MP3 or MIDI");
    rig.rest();
    rig.press(*rig.box(), "Export");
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
        rig.desk.answer(1, rig.desk.questionNumber());
        rig.waitUntil([&] { return shownBox() != nullptr; });
        CHECK(rig.box() == nullptr);
    }
}

TEST_CASE("the export completion window displays accurate integrated LUFS and sample peak dBFS")
{
    ExportPageRig rig;
    rig.exportTo(rig.wav);
    REQUIRE(rig.desk.question() != nullptr);
    const juce::String text = rig.askedText();
    REQUIRE(text.contains("Integrated loudness: "));
    REQUIRE(text.contains(" LUFS, Peak: "));
    REQUIRE(text.contains(" dBFS."));

    // Verify displayed values match an independent BS.1770-4 measurement of the exported WAV file.
    const auto wav = readWav(rig.wav);
    IntegratedLufs meter(wav.sampleRate);
    std::vector<float> left(static_cast<std::size_t>(wav.sound.getNumSamples()));
    std::vector<float> right(static_cast<std::size_t>(wav.sound.getNumSamples()));
    for (int i = 0; i < wav.sound.getNumSamples(); ++i) {
        left[static_cast<std::size_t>(i)] = wav.sound.getSample(0, i);
        right[static_cast<std::size_t>(i)] = wav.sound.getSample(1, i);
    }
    meter.add({left, right});
    const ExportLoudness measured = meter.finish();
    REQUIRE(measured.integratedLufs.has_value());
    REQUIRE(measured.samplePeakDbfs.has_value());

    const double shownLufs =
        text.fromFirstOccurrenceOf("Integrated loudness: ", false, false).upToFirstOccurrenceOf(" LUFS", false, false).getDoubleValue();
    const double shownPeak =
        text.fromFirstOccurrenceOf("Peak: ", false, false).upToFirstOccurrenceOf(" dBFS", false, false).getDoubleValue();
    CHECK(std::abs(shownLufs - *measured.integratedLufs) <= 0.2);
    CHECK(std::abs(shownPeak - *measured.samplePeakDbfs) <= 0.15);

    // The QuestionBox on screen exposes the loudness text as part of its description too.
    REQUIRE(rig.box() != nullptr);
    CHECK(rig.box()->getDescription().contains("LUFS"));
    CHECK(rig.box()->getDescription().contains("dBFS"));
    rig.answer("OK");

    // MP3 export displays integrated LUFS and sample peak as well.
    const auto mp3 = rig.folders.exports.getChildFile("Night bus.mp3");
    rig.exportTo(mp3, ExportChoices{.format = ExportFormat::mp3});
    CHECK(rig.askedText().contains("Integrated loudness: "));
    CHECK(rig.askedText().contains(" LUFS, Peak: "));
    CHECK(rig.askedText().contains(" dBFS."));
}

TEST_CASE("live-only Compare on Chick never affects exported WAV files")
{
    auto song = tune();
    song.masterEffects[0] = Maximizer{
        .loudness = MaximizerLoudness{36}, // +18 dB
        .ceiling = MaximizerCeiling{-12},  // -6 dBFS
        .release = MaximizerRelease{100},
        .isOn = true,
    };
    ExportRig rig{song};
    rig.exportTo(rig.wav);
    rig.answer("OK");
    const auto baseline = test::bytesOf(rig.wav);

    // Turn live Compare ON for Chick on Master 1 while playing, then export again.
    const auto place = static_cast<std::size_t>(firstPlaceOf(Rack::master));
    const MaximizerCompare compareTarget{.effect = song.effectIdentities.value.at(place).tag()};
    rig.app.engine.prepare(44100, 512);
    rig.app.workspace.togglePlay();
    rig.app.engine.setMaximizerCompare(compareTarget);
    REQUIRE(rig.app.engine.maximizerCompare() == compareTarget);

    const auto secondWav = rig.folders.exports.getChildFile("Night bus compare.wav");
    rig.exportTo(secondWav);
    rig.answer("OK");
    CHECK(test::bytesOf(secondWav) == baseline);
    CHECK_FALSE(rig.app.engine.maximizerCompare().has_value());
}
