#include "RealRig.h"
#include "TwoCopies.h"
#include "songfile/format/SongText.h"
#include "songfile/storage/LeftCopies.h"

namespace iconsequence::test {

// The last release had its songs in Documents and was killed with unsaved work. The new one has its songs beside
// itself. These use the real keeper and real files.

namespace {
const juce::String replaceLake = "Replace " + questions::quoted("Lake.rib") + " with the recovered song?";

std::string songAt(const juce::String& title, int tempo)
{
    auto song = songCalled(title.toStdString());
    song.tempo = Tempo{tempo};
    return songToText(song, soundRulesOf(controlTable())).value();
}

// Nothing is as good as a tempo to tell the states of a song apart. 0 when there is no song.
int tempoIn(const juce::File& file)
{
    const auto read = songFromText(file.loadFileAsString().toStdString(), soundRulesOf(controlTable()));
    return read ? read.value().song.tempo.value() : 0;
}

juce::File realFile(const juce::File& file)
{
    return fileOf(realDisk().resolved(pathTo(file)));
}

struct NewRelease : RealRig {
    using RealRig::RealRig;

    void settle()
    {
        REQUIRE(waitUntil([this] { return !desk.isLookingAtDisk() && !desk.isSaving(); }));
    }
    juce::String asked() const { return desk.question() != nullptr ? desk.question()->title : juce::String{}; }
    void choose(const juce::String& label)
    {
        answer(label);
        settle();
    }
    void readNews()
    {
        while (desk.question() != nullptr)
            choose("OK");
    }
    // Up to the moment when the app has looked for songs in other folders.
    void recover()
    {
        waitForQuestion();
        REQUIRE(asked().startsWith("Recover "));
        answer("Recover");
        REQUIRE(waitUntil([this] { return desk.hasUnsavedChanges(); }));
        settle();
    }
    void saveAndReplace()
    {
        desk.save();
        waitForQuestion();
        REQUIRE(asked() == "Replace " + questions::quoted(desk.file().getFileName()) + " with the recovered song?");
        answer("Replace");
        REQUIRE(waitUntil([this] { return !desk.hasUnsavedChanges(); }));
        settle();
    }
    // For a song whose file stays in the old folder.
    void saveAndSayWhere(const juce::File& old)
    {
        CHECK(desk.file() == old);
        saveAndReplace();
        CHECK(ear.message == "Saved " + old.getFileName() + ", but not in the Songs folder beside the app. It is in " +
                                 old.getParentDirectory().getFullPathName() + ".");
    }
    // The file window is open. Nobody may replace this file, whatever they answer.
    void chooseInVain(const juce::File& file)
    {
        const auto before = file.loadFileAsString();
        REQUIRE(waitUntil([this] { return windows->isOpen(); }));
        windows->choose(file);
        REQUIRE(waitUntil([this] {
            if (asked().startsWith("There already is"))
                answer("Replace");
            return asked() == "Nothing was saved.";
        }));
        CHECK(desk.question()->text.contains("not everything is as it was"));
        choose("Cancel");
        CHECK(file.loadFileAsString() == before);
    }
    // The file window has to open by itself, and it has to suggest this name.
    void nameBesideTheApp(const juce::File& expected)
    {
        REQUIRE(waitUntil([this] { return windows->isOpen(); }));
        CHECK(realFile(windows->startedAt) == expected);
        windows->choose(expected);
        REQUIRE(waitUntil([this] { return !desk.hasUnsavedChanges(); }));
        settle();
    }
    juce::File whereSaveAsBegins()
    {
        desk.saveAs();
        REQUIRE(waitUntil([this] { return windows->isOpen(); }));
        const auto place = windows->startedAt;
        windows->cancel();
        return place;
    }
    bool listMarksOpenSong()
    {
        SongBrowser browser{desk};
        browser.goHome();
        return waitUntil([&] {
            return std::ranges::any_of(browser.rows(), [&](const auto& row) { return browser.isOpenSong(row); });
        });
    }

    Ear ear{app.workspace};
};

// When something happens to the file of a recovered song in the folder of this release.
enum class When {
    beforeTheStart,
    afterRecover, // The song has got its place.
    whileAsked,   // The question whether to replace the file is open.
    afterAKill    // The recovery copy names the file here.
};

struct Releases {
    explicit Releases(bool wasBesideTheApp = false) : last(wasBesideTheApp ? copies.older : documents)
    {
        for (const auto& [name, tempo] : {std::pair{"Lake", 100}, std::pair{"Creek", 90}})
            if (wasBesideTheApp)
                copies.saveInOlder(name, juce::String{songAt(name, tempo)});
            else
                put(old(name), tempo); // Releases before that have noted nothing.
    }

    juce::File old(const juce::String& name) const { return realFile(last.getChildFile("Songs/" + name + ".rib")); }
    juce::File here(const juce::String& name) const
    {
        return realFile(copies.newer.getChildFile("Songs/" + name + ".rib"));
    }
    // The same as Lake, under another name and in another folder.
    void putEqualSongs() const
    {
        REQUIRE(old("Creek").deleteFile());
        REQUIRE(old("Backup/Lake").getParentDirectory().createDirectory());
        for (const auto& name : {"Creek", "Backup/Lake"})
            REQUIRE(old("Lake").copyFileTo(old(name)));
    }
    static void put(const juce::File& file, int tempo)
    {
        DeskRig::putOnDisk(file, songAt(file.getFileNameWithoutExtension(), tempo));
    }

    // What the last release leaves behind when it is killed with unsaved work in this song.
    void leaveWork(const juce::String& name, int tempo, bool mustStay = false) const
    {
        leaveWorkOf(name, tempo, old(name), last == documents ? juce::File{} : last, mustStay);
    }
    // What this release leaves behind, after the song has got its file here.
    void leaveWorkHere(const juce::String& name, int tempo) const
    {
        leaveWorkOf(name, tempo, here(name), copies.newer, false);
    }
    void leaveWorkOf(const juce::String& name, int tempo, const juce::File& itsFile, const juce::File& home,
                     bool mustStay) const
    {
        SongFolder stopped{realDisk(), RunFolder::make(realDisk(), pathTo(next().recovery)), pathTo(home)};
        const auto file = pathTo(itsFile);
        const auto title = name.fromLastOccurrenceOf("/", false, false);
        REQUIRE(stopped.copies.write(1, songAt(title, tempo),
                                     {.title = title.toStdString(),
                                      .original = file,
                                      .keepOriginal = mustStay,
                                      .protectedFile = mustStay ? file : std::filesystem::path{},
                                      .songBegan = 0}));
    }

    // Every file in the old folder, with its date.
    std::map<juce::String, std::pair<juce::String, juce::int64>> oldFolder() const
    {
        std::map<juce::String, std::pair<juce::String, juce::int64>> all;
        for (const auto& file : last.findChildFiles(juce::File::findFiles, true))
            all[file.getFullPathName()] = {file.loadFileAsString(), file.getLastModificationTime().toMilliseconds()};
        return all;
    }

    AppFolders next() const { return copies.in(copies.newer); }
    // Whatever a start still has to say about songs in other folders.
    juce::String askedAtNextStart() const
    {
        NewRelease app{next()};
        app.settle();
        return app.asked();
    }

    // Up to the moment when Save has to ask for a name, because something has happened to the file here.
    std::unique_ptr<NewRelease> recoverAndSave(const juce::String& name, When when,
                                               const std::function<void()>& something) const
    {
        when == When::afterAKill ? leaveWorkHere(name, 133) : leaveWork(name, 133);
        if (when == When::beforeTheStart || when == When::afterAKill)
            something();
        auto app = std::make_unique<NewRelease>(next());
        app->recover();
        app->readNews();
        if (when == When::afterRecover) {
            CHECK(app->desk.file() == here(name));
            something();
        }
        app->desk.save();
        if (when == When::whileAsked) {
            app->waitForQuestion();
            REQUIRE(app->asked() == replaceLake);
            something();
            app->answer("Replace");
        }
        return app;
    }

    TwoCopies copies;
    const juce::File documents = copies.in(copies.newer).homeInDocuments;
    const juce::File last; // The home folder of the last release.
};
} // namespace

TEST_CASE("recovered song: Save goes into its copy beside the app, and the old folder stays as it is")
{
    auto wasBesideTheApp = false;
    SUBCASE("the last release had its songs in Documents") {}
    SUBCASE("the last release had them beside itself")
    {
        wasBesideTheApp = true;
    }
    Releases releases{wasBesideTheApp};
    releases.leaveWork("Lake", 133);
    const auto before = releases.oldFolder();
    {
        NewRelease app{releases.next()};
        app.recover();
        CHECK(app.asked() == "Brought over 2 songs.");
        app.choose("OK");
        CHECK(app.desk.file() == releases.here("Lake"));
        CHECK(app.desk.hasUnsavedChanges());
        CHECK(app.listMarksOpenSong());
        CHECK(app.whereSaveAsBegins() == releases.copies.newer.getChildFile("Songs/Lake 2.rib"));
        CHECK(tempoIn(releases.here("Lake")) == 100); // The state before stays until somebody replaces it.

        app.saveAndReplace();
        CHECK(app.ear.message == "Saved Lake.rib.");
        CHECK(app.listMarksOpenSong());
        app.edit(140);
        app.desk.save(); // From now on without a question.
        REQUIRE(app.waitUntil([&] { return !app.desk.hasUnsavedChanges(); }));
    }
    CHECK(tempoIn(releases.here("Lake")) == 140);
    CHECK(releases.oldFolder() == before);
    CHECK(releases.askedAtNextStart().isEmpty());
}

TEST_CASE("recovered song: another song beside the app has its name, and that one stays as it is")
{
    Releases releases;
    releases.put(releases.here("Lake"), 77);
    releases.leaveWork("Lake", 133);
    const auto before = releases.oldFolder();
    {
        NewRelease app{releases.next()};
        app.recover();
        CHECK(app.asked() == "Bring over 2 songs?");
        app.choose("Bring over");
        CHECK(app.asked() == "The songs are here, and some have new names.");
        CHECK(app.desk.question()->lines == juce::StringArray{"Lake is now Lake 2"});
        app.choose("OK");
        CHECK(app.desk.file() == releases.here("Lake 2"));
        CHECK(app.listMarksOpenSong());
        app.saveAndReplace();
    }
    CHECK(tempoIn(releases.here("Lake 2")) == 133);
    CHECK(tempoIn(releases.here("Lake")) == 77);
    CHECK(releases.oldFolder() == before);
    CHECK(releases.askedAtNextStart().isEmpty());
}

TEST_CASE("recovered song: its file was brought over at an earlier start, and somebody went on with it here")
{
    Releases releases;
    CHECK(releases.askedAtNextStart() == "Brought over 2 songs.");
    releases.leaveWork("Lake", 133);
    const auto before = releases.oldFolder();
    {
        releases.put(releases.here("Lake"), 150);
        NewRelease app{releases.next()};
        app.recover();
        CHECK(app.asked().isEmpty());
        CHECK(app.desk.file() == releases.here("Lake"));
        app.desk.save();
        app.waitForQuestion();
        CHECK(app.asked() == replaceLake);
        CHECK(app.desk.question()->answers.front().label == "Save as");
        CHECK(tempoIn(releases.here("Lake")) == 150);
        app.answer("Save as");
        REQUIRE(app.waitUntil([&] { return app.windows->isOpen(); }));
        CHECK(app.windows->startedAt == releases.copies.newer.getChildFile("Songs/Lake 2.rib"));
        app.windows->choose(releases.here("Lake 2"));
        REQUIRE(app.waitUntil([&] { return !app.desk.hasUnsavedChanges(); }));
        CHECK(tempoIn(releases.here("Lake 2")) == 133);
        CHECK(tempoIn(releases.here("Lake")) == 150);
    }
    CHECK(releases.oldFolder() == before);
}

TEST_CASE("recovered song: the app is killed before Save, and the next start has the work and its place")
{
    Releases releases;
    releases.leaveWork("Lake", 133);
    const auto before = releases.oldFolder();
    {
        NewRelease app{releases.next()};
        app.waitForQuestion();
        app.answer("Recover");
        REQUIRE(app.waitUntil([&] { return app.desk.hasUnsavedChanges(); }));
        SUBCASE("while the songs are brought over") {}
        SUBCASE("after that")
        {
            app.settle();
        }
    } // Without closing.
    {
        NewRelease app{releases.next()};
        app.recover();
        CHECK(app.tempo() == Tempo{133});
        app.readNews();
        CHECK(app.desk.file() == releases.here("Lake"));
        app.saveAndReplace();
    }
    CHECK(tempoIn(releases.here("Lake")) == 133);
    CHECK(releases.oldFolder() == before);
    CHECK(releases.askedAtNextStart().isEmpty());
}

TEST_CASE("recovered song: the app offers one after the other, and each goes into its copy")
{
    Releases releases;
    releases.leaveWork("Lake", 133);
    releases.leaveWork("Creek", 144);
    const auto before = releases.oldFolder();
    for (int start = 1; start <= 2; ++start) {
        CAPTURE(start);
        NewRelease app{releases.next()};
        app.recover();
        app.readNews();
        CHECK(app.desk.file().getParentDirectory() == releases.here("Lake").getParentDirectory());
        app.saveAndReplace();
    }
    CHECK(tempoIn(releases.here("Lake")) == 133);
    CHECK(tempoIn(releases.here("Creek")) == 144);
    CHECK(releases.oldFolder() == before);
    CHECK(releases.askedAtNextStart().isEmpty());
}

TEST_CASE("recovered song: its file does not come over, and Save says where the song went")
{
    Releases releases;
    releases.put(releases.here("Car"), 77); // So that the app asks.
    releases.leaveWork("Lake", 133);
    juce::String answer;
    SUBCASE("somebody decides later")
    {
        answer = "Later";
    }
    SUBCASE("somebody does not want the songs")
    {
        answer = "Leave them there";
    }
    NewRelease app{releases.next()};
    app.recover();
    REQUIRE(app.asked() == "Bring over 2 songs?");
    app.choose(answer);
    app.readNews();
    CHECK(app.whereSaveAsBegins().getParentDirectory() == releases.copies.newer.getChildFile("Songs"));
    app.saveAndSayWhere(releases.old("Lake"));
    CHECK(tempoIn(releases.old("Lake")) == 133);
    CHECK_FALSE(releases.here("Lake").exists());
}

TEST_CASE("recovered song: there is no room for the songs, and Save says where the song went")
{
    Releases releases;
    releases.leaveWork("Lake", 133);
    auto hasRoomForNotes = true;
    SUBCASE("only for the small notes of the app") {}
    SUBCASE("not even for those")
    {
        hasRoomForNotes = false;
    }
    NewRelease app{releases.next(), [&](DiskWithOthers& disk) {
                       disk.insteadOfMakeFile = [&](const auto& file) {
                           const auto isSong = fileOf(file).isAChildOf(releases.here("Lake").getParentDirectory());
                           return isSong || !hasRoomForNotes ? std::optional{DiskResult::full} : std::nullopt;
                       };
                   }};
    app.recover();
    if (hasRoomForNotes) {
        REQUIRE(app.asked().contains("could not be brought over"));
        app.choose("Later");
    }
    CHECK(app.asked().isEmpty());
    app.saveAndSayWhere(releases.old("Lake"));
}

TEST_CASE("recovered song: its old file is deleted, and Save goes into the one that was brought over")
{
    Releases releases;
    releases.leaveWork("Lake", 133);
    {
        NewRelease app{releases.next()};
        app.choose("Later");
        app.readNews();
    }
    SUBCASE("only the file")
    {
        REQUIRE(releases.old("Lake").deleteFile());
    }
    SUBCASE("the whole folder")
    {
        REQUIRE(releases.last.deleteRecursively());
    }
    const auto before = releases.oldFolder();
    NewRelease app{releases.next()};
    app.recover();
    app.readNews();
    CHECK(app.desk.file() == releases.here("Lake"));
    app.saveAndReplace();
    CHECK(tempoIn(releases.here("Lake")) == 133);
    CHECK(releases.oldFolder() == before);
}

TEST_CASE("recovered song: somebody presses Save while the songs come over, and Save waits for them")
{
    Releases releases;
    releases.leaveWork("Lake", 133);
    const auto before = releases.oldFolder();
    juce::WaitableEvent mayCome{true};
    NewRelease app{releases.next(),
                   [&](DiskWithOthers& disk) { disk.beforeMakeFile = [&](const auto&) { mayCome.wait(10'000); }; }};
    app.waitForQuestion();
    app.answer("Recover");
    REQUIRE(app.waitUntil([&] { return app.desk.hasUnsavedChanges(); }));
    app.desk.save();
    deliverMessages();
    CHECK(app.asked().isEmpty());
    mayCome.signal();
    app.waitForQuestion();
    CHECK(app.asked() == "Brought over 2 songs.");
    app.answer("OK");
    app.waitForQuestion();
    REQUIRE(app.asked() == replaceLake);
    app.choose("Replace");
    CHECK(tempoIn(releases.here("Lake")) == 133);
    CHECK(releases.oldFolder() == before);
}

TEST_CASE("recovered song: its file comes over while the other of two songs is in view")
{
    Releases releases;
    releases.leaveWork("Lake", 133);
    juce::WaitableEvent mayCome{true};
    NewRelease app{releases.next(),
                   [&](DiskWithOthers& disk) { disk.beforeMakeFile = [&](const auto&) { mayCome.wait(10'000); }; }};
    app.waitForQuestion();
    app.answer("Recover");
    REQUIRE(app.waitUntil([&] { return app.desk.hasUnsavedChanges() && app.desk.canChangeSongs(); }));
    CHECK(app.desk.file() == releases.old("Lake"));
    app.desk.show(WhichSong::b);
    REQUIRE(app.desk.file() == juce::File{});
    app.edit(144);
    mayCome.signal();
    app.waitForQuestion();
    CHECK(app.asked() == "Brought over 2 songs.");
    app.choose("OK");
    CHECK(app.desk.file() == juce::File{});
    app.desk.show(WhichSong::a);
    CHECK(app.desk.file() == releases.here("Lake"));
    CHECK(app.tempo() == Tempo(133));
    app.saveAndReplace();
    CHECK(tempoIn(releases.here("Lake")) == 133);
}

TEST_CASE("recovered song: Replace is pressed when its file has just come, before the app has noticed that")
{
    Releases releases;
    releases.put(releases.here("Car"), 77); // So that the app asks.
    releases.leaveWork("Lake", 133);
    const auto before = releases.oldFolder();
    juce::WaitableEvent mayLook{true};
    NewRelease app{releases.next(), [&](DiskWithOthers& disk) {
                       disk.beforeChecksum = [&](const auto&) {
                           mayLook.wait(10'000);
                           return std::optional<DiskResult>{};
                       };
                   }};
    app.waitForQuestion();
    app.answer("Recover");
    REQUIRE(app.waitUntil([&] { return app.desk.hasUnsavedChanges(); }));
    app.desk.save();
    mayLook.signal();
    app.waitForQuestion();
    app.settle();
    REQUIRE(app.asked() == "Bring over 2 songs?");
    app.answer("Bring over");
    REQUIRE(app.asked() == replaceLake);
    // From here on without messages, so the app does not know that they have come.
    const auto haveCome = [&] {
        return tempoIn(releases.here("Creek")) == 90 && tempoIn(releases.here("Lake")) == 100;
    };
    for (auto tries = 0; tries < 5'000 && !haveCome(); ++tries)
        juce::Thread::sleep(1);
    REQUIRE(haveCome());
    app.answer("Replace"); // That was about the old file.
    REQUIRE(app.waitUntil([&] { return app.desk.file() == releases.here("Lake") && app.asked() == replaceLake; }));
    CHECK(tempoIn(releases.here("Lake")) == 100);
    app.choose("Replace");
    CHECK(tempoIn(releases.here("Lake")) == 133);
    CHECK(releases.oldFolder() == before);
}

TEST_CASE("recovered song: another copy of the app brings the songs over, and Save goes into the file here")
{
    Releases releases;
    const auto songsHere = releases.here("Lake").getParentDirectory();
    juce::WaitableEvent mayCome{true};
    std::atomic<bool> hasBegun = false;
    NewRelease other{releases.next(), [&](DiskWithOthers& disk) {
                         disk.beforeMakeFile = [&](const auto& file) {
                             if (!fileOf(file).isAChildOf(songsHere))
                                 return;
                             hasBegun = true;
                             mayCome.wait(20'000);
                         };
                     }};
    REQUIRE(other.waitUntil([&] { return hasBegun.load(); }));
    releases.leaveWork("Lake", 133);
    const auto before = releases.oldFolder();
    NewRelease app{releases.next()};
    app.recover();
    CHECK(app.desk.file() == releases.old("Lake"));
    mayCome.signal();
    other.waitForQuestion();
    CHECK(other.asked() == "Brought over 2 songs.");
    other.choose("OK");
    CHECK(app.desk.file() == releases.old("Lake")); // Nobody has told it.
    app.saveAndReplace();
    CHECK(app.desk.file() == releases.here("Lake"));
    CHECK(tempoIn(releases.here("Lake")) == 133);
    CHECK(releases.oldFolder() == before);
}

TEST_CASE("recovered song: Save fails, the songs come while the app says so, and Try again goes into the file here")
{
    Releases releases;
    releases.put(releases.here("Car"), 77); // So that the app asks.
    releases.leaveWork("Lake", 133);
    const auto before = releases.oldFolder();
    std::atomic<bool> isFull = true;
    NewRelease app{releases.next(), {}, [&](DiskWithOthers& disk) {
                       disk.insteadOfMakeFile = [&](const auto& file) {
                           const auto isOld = fileOf(file).isAChildOf(releases.old("Lake").getParentDirectory());
                           return isFull && isOld ? std::optional{DiskResult::full} : std::nullopt;
                       };
                   }};
    app.recover();
    app.choose("Later");
    app.desk.save();
    app.waitForQuestion();
    REQUIRE(app.asked() == replaceLake);
    app.choose("Replace");
    app.waitForQuestion();
    REQUIRE(app.asked() != replaceLake);
    {
        NewRelease other{releases.next()};
        other.waitForQuestion();
        other.choose("Bring over");
        other.readNews();
    }
    isFull = false;
    app.answer("Try again");
    app.waitForQuestion();
    REQUIRE(app.asked() == replaceLake);
    CHECK(app.desk.file() == releases.here("Lake"));
    CHECK(releases.oldFolder() == before);
    app.choose("Replace");
    CHECK(tempoIn(releases.here("Lake")) == 133);
    CHECK(releases.oldFolder() == before);
}

TEST_CASE("recovered song: the drive with the other songs does not answer, and Save waits only for a short time")
{
    Releases releases;
    releases.leaveWork("Lake", 133);
    const auto before = releases.oldFolder();
    juce::WaitableEvent mayCome{true};
    NewRelease app{releases.next(),
                   [&](DiskWithOthers& disk) { disk.beforeMakeFile = [&](const auto&) { mayCome.wait(20'000); }; }};
    app.desk.millisecondsForSongs = 200;
    app.waitForQuestion();
    app.answer("Recover");
    REQUIRE(app.waitUntil([&] { return app.desk.hasUnsavedChanges(); }));
    const auto mine = releases.here("Mine");
    auto isClosed = false;
    SUBCASE("then Other name saves at once")
    {
        app.desk.save();
        app.waitForQuestion();
        CHECK(app.asked() == "Nothing was saved.");
        app.answer("Other name");
        REQUIRE(app.waitUntil([&] { return app.windows->isOpen(); }));
        app.windows->choose(mine);
        REQUIRE(app.waitUntil([&] { return !app.desk.hasUnsavedChanges(); }));
        CHECK(tempoIn(mine) == 133);
    }
    SUBCASE("then Try again waits again, and the answer that comes late writes nothing")
    {
        app.desk.save();
        app.waitForQuestion();
        app.answer("Try again");
        app.waitForQuestion();
        CHECK(app.asked() == "Nothing was saved.");
    }
    SUBCASE("and so does Close")
    {
        app.desk.close([&] { isClosed = true; });
        app.answer("Save");
        app.waitForQuestion();
        CHECK(app.asked() == "Nothing was saved.");
        app.answer("Cancel");
        CHECK_FALSE(isClosed);
        app.desk.close([&] { isClosed = true; });
        app.answer("Don't save");
        REQUIRE(app.waitUntil([&] { return isClosed; }));
    }
    mayCome.signal();
    app.settle();
    CHECK(tempoIn(releases.here("Lake")) == 100);
    CHECK(tempoIn(releases.here("Creek")) == 90);
    CHECK(releases.oldFolder() == before);
    CHECK(app.desk.file() == (mine.exists() ? mine : releases.here("Lake")));
}

TEST_CASE("recovered song: what cannot be read for a moment does not count as an answer")
{
    Releases releases;
    CHECK(releases.askedAtNextStart() == "Brought over 2 songs.");
    releases.leaveWork("Lake", 133);
    const auto before = releases.oldFolder();
    std::atomic<bool> isInUse = true;
    juce::File which;
    SUBCASE("its old file")
    {
        which = releases.old("Lake");
    }
    SUBCASE("its file here")
    {
        which = releases.here("Lake");
    }
    SUBCASE("the note in which it says what has come")
    {
        which = realFile(releases.copies.newer).getChildFile("about-this-folder.txt");
        REQUIRE(which.existsAsFile());
    }
    const auto inUse = [&](const std::filesystem::path& file) {
        const auto isIt = isInUse && realFile(fileOf(file)) == which;
        return isIt ? std::optional{DiskResult::inUse} : std::nullopt;
    };
    NewRelease app{releases.next(), {}, [&](DiskWithOthers& disk) { disk.beforeChecksum = disk.beforeRead = inUse; }};
    app.recover();
    app.desk.save();
    app.waitForQuestion();
    CHECK(app.asked() == "Nothing was saved.");
    CHECK(app.desk.hasUnsavedChanges());
    isInUse = false;
    app.answer("Try again");
    app.waitForQuestion();
    REQUIRE(app.asked() == replaceLake);
    CHECK(app.desk.file() == releases.here("Lake"));
    app.choose("Replace");
    CHECK(tempoIn(releases.here("Lake")) == 133);
    CHECK(releases.oldFolder() == before);
}

TEST_CASE("a song that somebody opens in the old folder stays there, and each Save says so")
{
    Releases releases;
    CHECK(releases.askedAtNextStart() == "Brought over 2 songs.");
    NewRelease app{releases.next()};
    app.settle();
    app.open(releases.old("Lake"));
    auto tempo = 100;
    SUBCASE("without a change, so that it is still equal to the one here") {}
    SUBCASE("with a change")
    {
        tempo = 133;
        app.edit(tempo);
    }
    for (int save = 1; save <= 2; ++save) {
        CAPTURE(save);
        app.ear.message.clear();
        app.desk.save();
        REQUIRE(app.waitUntil([&] { return app.ear.message.contains("but not in the Songs folder beside the app"); }));
        app.settle();
        CHECK(app.desk.file() == releases.old("Lake"));
    }
    CHECK(tempoIn(releases.old("Lake")) == tempo);
    CHECK(tempoIn(releases.here("Lake")) == 100);
}

TEST_CASE("recovered song: equal songs came with it, and Save goes into its own copy")
{
    Releases releases;
    releases.putEqualSongs();
    CHECK(releases.askedAtNextStart() == "Brought over 3 songs.");
    juce::String name = "Lake";
    SUBCASE("in the Songs folder") {}
    SUBCASE("in a folder of its own, where another one has the same name")
    {
        name = "Backup/Lake";
    }
    releases.put(releases.here(name), 150); // Somebody has gone on with it here.
    releases.leaveWork(name, 133);
    NewRelease app{releases.next()};
    app.recover();
    app.readNews();
    CHECK(app.desk.file() == releases.here(name));
    app.saveAndReplace();
    for (const auto& each : {"Lake", "Creek", "Backup/Lake"})
        CHECK(tempoIn(releases.here(each)) == (name == each ? 133 : 100));
}

TEST_CASE("recovered song: its file here is not there any more, and Save asks for a name beside the app")
{
    enum class What { isDeleted, isRenamed, isRenamedAndChanged };
    for (const auto what : {What::isDeleted, What::isRenamed, What::isRenamedAndChanged})
        for (const auto when : {When::beforeTheStart, When::afterRecover, When::whileAsked, When::afterAKill}) {
            CAPTURE(static_cast<int>(what));
            CAPTURE(static_cast<int>(when));
            Releases releases;
            releases.putEqualSongs();
            REQUIRE(releases.askedAtNextStart() == "Brought over 3 songs.");
            const auto lake = releases.here("Lake");
            const auto sea = releases.here("Sea");
            const auto takeAway = [&] {
                REQUIRE((what == What::isDeleted ? lake.deleteFile() : lake.moveFileTo(sea)));
                if (what == What::isRenamedAndChanged)
                    releases.put(sea, 150);
            };
            const auto before = releases.oldFolder();
            const auto app = releases.recoverAndSave("Lake", when, takeAway);
            app->nameBesideTheApp(lake);
            CHECK(tempoIn(lake) == 133);
            CHECK(tempoIn(sea) == (what == What::isDeleted ? 0 : what == What::isRenamed ? 100 : 150));
            CHECK(tempoIn(releases.here("Creek")) == 100);
            CHECK(tempoIn(releases.here("Backup/Lake")) == 100);
            CHECK(releases.oldFolder() == before);
        }
}

TEST_CASE("recovered song: somebody went back to the last release and saved the song there, so it comes once more")
{
    Releases releases;
    CHECK(releases.askedAtNextStart() == "Brought over 2 songs.");
    releases.put(releases.old("Lake"), 120);
    releases.leaveWork("Lake", 133);
    const auto before = releases.oldFolder();
    NewRelease app{releases.next()};
    app.recover();
    if (app.asked().startsWith("Bring over"))
        app.choose("Bring over");
    app.readNews();
    CHECK(app.desk.file() == releases.here("Lake 2"));
    CHECK(tempoIn(releases.here("Lake 2")) == 120);
    app.saveAndReplace();
    CHECK(tempoIn(releases.here("Lake 2")) == 133);
    CHECK(tempoIn(releases.here("Lake")) == 100);
    CHECK(releases.oldFolder() == before);
}

TEST_CASE("recovered song: a copy that somebody has made here by hand is not its file")
{
    Releases releases;
    REQUIRE(releases.here("Band/Lake").getParentDirectory().createDirectory());
    REQUIRE(releases.old("Lake").copyFileTo(releases.here("Band/Lake")));
    releases.leaveWork("Lake", 133);
    NewRelease app{releases.next()};
    app.recover();
    app.choose("Bring over"); // The other song.
    app.readNews();
    app.saveAndSayWhere(releases.old("Lake"));
    CHECK(tempoIn(releases.here("Band/Lake")) == 100);
}

TEST_CASE("recovered song: not all of it could be read, and neither its old file nor the one here is ever replaced")
{
    Releases releases;
    const auto damaged = releases.old("Lake").loadFileAsString().replace("\"tempo\": 100", "\"tempo\": 9999");
    REQUIRE(damaged.contains("9999"));
    REQUIRE(releases.old("Lake").replaceWithText(damaged, false, false, nullptr));
    releases.leaveWork("Lake", 133, true);
    for (int start = 1; start <= 2; ++start) { // Killed in between.
        CAPTURE(start);
        NewRelease app{releases.next()};
        app.recover();
        app.readNews();
        CHECK(app.desk.file() == releases.here("Lake"));
        for (const auto& file : {releases.here("Lake"), releases.old("Lake")}) {
            app.desk.save();
            app.chooseInVain(file);
            app.desk.saveAs();
            app.chooseInVain(file);
            app.desk.exportProjectFile();
            app.chooseInVain(file);
            CHECK(file.loadFileAsString() == damaged);
        }
        CHECK(app.desk.hasUnsavedChanges());
    }
}

TEST_CASE("a newer version has written the song: this one opens it, says so, and never replaces the copy in its folder")
{
    Releases releases;
    const auto later = juce::File{SONGFILE_FORMAT_TESTS}.getChildFile("later/FourOscillators.rib").loadFileAsString();
    REQUIRE(releases.old("Lake").replaceWithText(later, false, false, nullptr));
    REQUIRE(releases.askedAtNextStart() == "Brought over 2 songs.");
    const auto here = releases.here("Lake");
    int number = 2;
    for (const auto& opened : {here, releases.old("Lake")}) {
        CAPTURE(opened.getFullPathName());
        NewRelease app{releases.next()};
        app.settle();
        app.open(opened);
        app.waitForQuestion();
        CHECK(app.desk.question()->text.contains("made with a newer version"));
        app.readNews();
        app.edit(77);
        app.desk.save();
        app.chooseInVain(here);
        app.desk.saveAs();
        app.chooseInVain(here);
        app.desk.exportProjectFile();
        app.chooseInVain(here);
        CHECK(app.desk.hasUnsavedChanges());

        const auto copy = releases.here("Lake " + juce::String{number++});
        app.desk.save();
        app.nameBesideTheApp(copy);
        CHECK(tempoIn(copy) == 77);
        for (const auto& file : {here, releases.old("Lake")})
            CHECK(file.loadFileAsString() == later);
    }
}

TEST_CASE("recovered song: its file here is written with other capital letters now, and it is still its file")
{
    Releases releases;
    REQUIRE(releases.old("Band/Lake").getParentDirectory().createDirectory());
    releases.put(releases.old("Band/Lake"), 110);
    REQUIRE(releases.askedAtNextStart().startsWith("Brought over"));
    const auto lake = releases.here("Band/Lake");
    const auto band = lake.getParentDirectory();
    if (!band.getSiblingFile("BAND").exists()) // This disk tells them apart.
        return;
    SUBCASE("the song")
    {
        REQUIRE(lake.moveFileTo(lake.getSiblingFile("LAKE.rib")));
    }
    SUBCASE("the folder around it")
    {
        REQUIRE(band.moveFileTo(band.getSiblingFile("BAND")));
    }
    releases.leaveWork("Band/Lake", 133);
    const auto before = releases.oldFolder();
    NewRelease app{releases.next()};
    app.recover();
    app.saveAndReplace();
    CHECK(tempoIn(lake) == 133);
    CHECK(releases.oldFolder() == before);
}

#if !JUCE_WINDOWS // Only an administrator can make links there.
TEST_CASE("recovered song: a link leads from the place of its file here to another one, and that is not replaced")
{
    for (const auto when : {When::beforeTheStart, When::afterRecover, When::whileAsked, When::afterAKill}) {
        CAPTURE(static_cast<int>(when));
        Releases releases;
        REQUIRE(releases.askedAtNextStart() == "Brought over 2 songs.");
        const auto place = releases.here("Lake");
        const auto other = releases.copies.disk.folder.getChildFile("Other/Lake.rib");
        REQUIRE(other.getParentDirectory().createDirectory());
        const auto before = releases.oldFolder();
        const auto app = releases.recoverAndSave("Lake", when, [&] {
            REQUIRE(place.moveFileTo(other));
            REQUIRE(other.createSymbolicLink(place, false));
        });
        app->nameBesideTheApp(releases.here("Lake 2"));
        CHECK(tempoIn(releases.here("Lake 2")) == 133);
        CHECK(tempoIn(other) == 100);
        CHECK(releases.oldFolder() == before);
    }
}

TEST_CASE("recovered song: the folder around its file here is a link to another one here now, and Save asks for a name")
{
    for (const auto when : {When::beforeTheStart, When::afterRecover, When::whileAsked, When::afterAKill})
        for (const auto tempoOfOther : {110, 70}) { // An equal song, and a different one.
            CAPTURE(static_cast<int>(when));
            CAPTURE(tempoOfOther);
            Releases releases;
            REQUIRE(releases.old("Band/Lake").getParentDirectory().createDirectory());
            releases.put(releases.old("Band/Lake"), 110);
            REQUIRE(releases.askedAtNextStart() == "Brought over 3 songs.");
            const auto band = releases.here("Band/Lake").getParentDirectory();
            const auto other = releases.here("Other/Lake");
            REQUIRE(other.getParentDirectory().createDirectory());
            releases.put(other, tempoOfOther);
            const auto before = releases.oldFolder();
            const auto app = releases.recoverAndSave("Band/Lake", when, [&] {
                REQUIRE(band.moveFileTo(band.getSiblingFile("Band before")));
                REQUIRE(other.getParentDirectory().createSymbolicLink(band, false));
            });
            app->nameBesideTheApp(releases.here("Lake 2"));
            CHECK(tempoIn(releases.here("Lake 2")) == 133);
            CHECK(tempoIn(releases.here("Lake")) == 100);
            CHECK(tempoIn(other) == tempoOfOther);
            CHECK(releases.oldFolder() == before);
        }
}

TEST_CASE("recovered song: Documents has a second name, and Save as begins beside the app all the same")
{
    Releases releases;
    releases.put(releases.here("Car"), 77);
    releases.leaveWork("Lake", 133);
    const auto link = releases.copies.disk.folder.getChildFile("link");
    REQUIRE(releases.documents.createSymbolicLink(link, false));
    auto folders = releases.next();
    folders.homeInDocuments = link;
    NewRelease app{folders};
    app.recover();
    app.choose("Later");
    CHECK(app.desk.file() == releases.old("Lake"));
    CHECK(app.whereSaveAsBegins() == releases.copies.newer.getChildFile("Songs/Lake.rib"));
}
#endif

} // namespace iconsequence::test
