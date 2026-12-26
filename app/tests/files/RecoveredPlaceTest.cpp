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
    juce::File whereSaveAsBegins()
    {
        desk.saveAs();
        REQUIRE(waitUntil([this] { return windows->isOpen(); }));
        const auto place = windows->startedAt;
        windows->cancel();
        return place;
    }
    bool listMarksOpenSong() const
    {
        return std::ranges::any_of(desk.songs(),
                                   [this](const SongInFolder& song) { return fileOf(song.file) == desk.file(); });
    }

    Ear ear{app.workspace};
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

    static juce::File real(const juce::File& file) { return fileOf(realDisk().resolved(pathTo(file))); }
    juce::File old(const juce::String& name) const { return real(last.getChildFile("Songs/" + name + ".rib")); }
    juce::File here(const juce::String& name) const
    {
        return real(copies.newer.getChildFile("Songs/" + name + ".rib"));
    }
    static void put(const juce::File& file, int tempo)
    {
        DeskRig::putOnDisk(file, songAt(file.getFileNameWithoutExtension(), tempo));
    }

    // What the last release leaves behind when it is killed with unsaved work in this song.
    void leaveWork(const juce::String& name, int tempo) const
    {
        const auto home = last == documents ? juce::File{} : last;
        SongFolder stopped{realDisk(), RunFolder::make(realDisk(), pathTo(next().recovery)), pathTo(home)};
        REQUIRE(stopped.copies.write(1, songAt(name, tempo),
                                     {.title = name.toStdString(), .original = pathTo(old(name)), .songBegan = 0}));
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

TEST_CASE("recovered song: its file was brought over at an earlier start, and somebody went on with it there")
{
    Releases releases;
    CHECK(releases.askedAtNextStart() == "Brought over 2 songs.");
    releases.leaveWork("Lake", 133);
    const auto before = releases.oldFolder();
    SUBCASE("nothing of that is replaced without a question, and Save as keeps both")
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
    SUBCASE("it has another name now")
    {
        REQUIRE(releases.here("Lake").moveFileTo(releases.here("Sea")));
        NewRelease app{releases.next()};
        app.recover();
        CHECK(app.desk.file() == releases.here("Sea"));
        app.saveAndReplace();
        CHECK(tempoIn(releases.here("Sea")) == 133);
    }
    SUBCASE("it is deleted, so Save asks for a name")
    {
        REQUIRE(releases.here("Lake").deleteFile());
        NewRelease app{releases.next()};
        app.recover();
        CHECK(app.desk.file() == juce::File{});
        app.desk.save();
        REQUIRE(app.waitUntil([&] { return app.windows->isOpen(); }));
        CHECK(app.windows->startedAt == releases.copies.newer.getChildFile("Songs/Lake.rib"));
        app.windows->cancel();
        CHECK(app.desk.hasUnsavedChanges());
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
    CHECK(app.desk.file() == releases.old("Lake"));
    CHECK(app.whereSaveAsBegins().getParentDirectory() == releases.copies.newer.getChildFile("Songs"));
    app.saveAndReplace();
    CHECK(app.ear.message == "Saved Lake.rib, but not in the Songs folder beside the app. It is in " +
                                 releases.old("Lake").getParentDirectory().getFullPathName() + ".");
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
    CHECK(app.desk.file() == releases.old("Lake"));
    app.saveAndReplace();
    CHECK(app.ear.message.startsWith("Saved Lake.rib, but not in the Songs folder beside the app. "));
}

TEST_CASE("recovered song: its file is gone, and Save asks for a name beside the app")
{
    Releases releases;
    releases.leaveWork("Lake", 133);
    juce::String freeName;
    SUBCASE("only the file")
    {
        REQUIRE(releases.old("Lake").deleteFile());
        freeName = "Lake";
    }
    SUBCASE("the whole folder, after its songs were brought over")
    {
        {
            NewRelease app{releases.next()};
            app.choose("Later");
            app.readNews();
        }
        REQUIRE(releases.last.deleteRecursively());
        freeName = "Lake 2";
    }
    const auto before = releases.oldFolder();
    NewRelease app{releases.next()};
    app.recover();
    app.readNews();
    app.desk.save();
    REQUIRE(app.waitUntil([&] { return app.windows->isOpen(); }));
    CHECK(app.windows->startedAt == releases.copies.newer.getChildFile("Songs/" + freeName + ".rib"));
    app.windows->choose(releases.here(freeName));
    REQUIRE(app.waitUntil([&] { return !app.desk.hasUnsavedChanges(); }));
    CHECK(tempoIn(releases.here(freeName)) == 133);
    CHECK(releases.oldFolder() == before);
}

TEST_CASE("recovered song: the question about Replace is open while its file comes over, and Replace asks again")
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
    app.waitForQuestion();
    REQUIRE(app.asked() == replaceLake);
    mayCome.signal();
    app.settle();
    app.answer("Replace"); // It was about the old file.
    app.choose("OK");
    CHECK(tempoIn(releases.here("Lake")) == 100);
    app.waitForQuestion();
    CHECK(app.asked() == replaceLake);
    app.choose("Replace");
    CHECK(tempoIn(releases.here("Lake")) == 133);
    CHECK(releases.oldFolder() == before);
}

TEST_CASE("recovered song: what cannot be read for a moment does not count as an answer")
{
    Releases releases;
    releases.leaveWork("Lake", 133);
    const auto before = releases.oldFolder();
    std::atomic<bool> isInUse = true;
    NewRelease app{releases.next(), [&](DiskWithOthers& disk) {
                       disk.beforeChecksum = [&](const std::filesystem::path& file) {
                           const auto isIt = isInUse && fileOf(file) == releases.old("Lake");
                           return isIt ? std::optional{DiskResult::inUse} : std::nullopt;
                       };
                   }};
    app.recover();
    app.choose("OK");
    app.desk.save();
    app.waitForQuestion();
    CHECK(app.asked() == "Nothing was saved.");
    isInUse = false;
    app.answer("Try again");
    app.waitForQuestion();
    REQUIRE(app.asked() == replaceLake);
    app.choose("Replace");
    CHECK(app.desk.file() == releases.here("Lake"));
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
    app.edit(133);
    app.desk.save();
    REQUIRE(app.waitUntil([&] { return !app.desk.hasUnsavedChanges(); }));
    app.settle();
    CHECK(app.desk.file() == releases.old("Lake"));
    CHECK(app.ear.message.startsWith("Saved Lake.rib, but not in the Songs folder beside the app. "));
    CHECK(tempoIn(releases.old("Lake")) == 133);
    CHECK(tempoIn(releases.here("Lake")) == 100);
}

#if !JUCE_WINDOWS // Only an administrator can make links there.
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
