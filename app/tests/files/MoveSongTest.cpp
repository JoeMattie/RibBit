#include "RealRig.h"
#include "TwoCopies.h"

using namespace iconsequence;
using test::DeskRig;
using test::RealRig;
using test::TwoCopies;

namespace {
// The song Bus is open, is saved in Songs and has a change that is not saved. Beside it is the folder Drafts.
struct MoveRig {
    MoveRig()
    {
        REQUIRE(drafts.createDirectory().wasOk());
        app.saveIn(bus);
        app.edit(133);
        saved = bus.loadFileAsString();
    }

    SeveralFilesEnd move(const juce::File& song, const juce::File& folder)
    {
        std::optional<SeveralFilesEnd> answer;
        app.desk.moveSongs({song}, folder, [&](const SeveralFilesEnd& end) { answer = end; });
        REQUIRE(app.waitUntil([&] { return answer.has_value(); }));
        return *answer;
    }
    void save()
    {
        app.desk.save();
        REQUIRE(app.waitUntil([this] { return !app.desk.isSaving() && !app.desk.hasUnsavedChanges(); }));
    }
    bool hasSpareCopy(const juce::File& song)
    {
        REQUIRE(app.waitUntil([this] { return !app.desk.isLookingAtDisk(); }));
        const auto content = contentNow(realDisk(), pathTo(song));
        return content && SpareCopies::hasCopyOf(realDisk(), pathTo(folders.spareSongs), pathTo(folders.home),
                                                 pathTo(song), *content);
    }

    TwoCopies copies;
    const AppFolders folders = copies.in(copies.newer);
    const juce::File bus = folders.songs.getChildFile("Bus.rib");
    const juce::File drafts = folders.songs.getChildFile("Drafts");
    const juce::File busInDrafts = drafts.getChildFile("Bus.rib");
    juce::String saved;
    RealRig app{folders};
};
} // namespace

TEST_CASE("the open song is moved: it stays open with its changes, and Save and its spare copy go with it")
{
    MoveRig rig;
    REQUIRE(rig.hasSpareCopy(rig.bus));
    const auto filesChanged = rig.app.desk.filesChanged();
    CHECK(rig.move(rig.bus, rig.drafts).isWhole());
    CHECK(rig.app.desk.file() == rig.busInDrafts);
    CHECK(rig.app.desk.title() == "Bus");
    CHECK(rig.app.desk.hasUnsavedChanges());
    CHECK(rig.app.desk.filesChanged() > filesChanged);
    CHECK(rig.app.desk.question() == nullptr);
    CHECK_FALSE(rig.bus.exists());
    CHECK(rig.busInDrafts.loadFileAsString() == rig.saved);
    CHECK(rig.hasSpareCopy(rig.busInDrafts));

    rig.save();
    CHECK_FALSE(rig.bus.exists());
    CHECK(rig.busInDrafts.loadFileAsString().contains("133"));
    CHECK(rig.hasSpareCopy(rig.busInDrafts));
}

TEST_CASE("another song is moved, and the open one stays as it is")
{
    MoveRig rig;
    const auto tram = rig.folders.songs.getChildFile("Tram.rib");
    DeskRig::putOnDisk(tram, "tram");
    CHECK(rig.move(tram, rig.drafts).isWhole());
    CHECK_FALSE(tram.exists());
    CHECK(rig.drafts.getChildFile("Tram.rib").loadFileAsString() == "tram");
    CHECK(rig.app.desk.file() == rig.bus);
    CHECK(rig.app.desk.hasUnsavedChanges());
    CHECK(rig.bus.loadFileAsString() == rig.saved);
}

TEST_CASE("a song that cannot be moved stays, and the desk says why without a question")
{
    MoveRig rig;
    auto reason = DiskResult::taken;
    SUBCASE("the folder has a song with that name") { DeskRig::putOnDisk(rig.busInDrafts, "theirs"); }
    SUBCASE("the folder is gone")
    {
        REQUIRE(rig.drafts.deleteFile());
        reason = DiskResult::unreachable;
    }
    const auto end = rig.move(rig.bus, rig.drafts);
    REQUIRE(end.inTheWay);
    CHECK(end.inTheWay->why.reason == reason);
    CHECK(rig.app.desk.question() == nullptr);
    CHECK(rig.app.desk.file() == rig.bus);
    CHECK(rig.bus.loadFileAsString() == rig.saved);
    CHECK(rig.busInDrafts.loadFileAsString() == (reason == DiskResult::taken ? "theirs" : ""));
    rig.save();
    CHECK(rig.bus.loadFileAsString().contains("133"));
}

namespace {
// Bus is open with a change. The keeper is not the real one, so the test says when a save ends.
struct HeldMove : DeskRig {
    HeldMove()
    {
        saveOpenSongAs("Bus");
        putOnDisk(song("Bus"), "bus");
        REQUIRE(drafts.createDirectory().wasOk());
        edit();
    }

    void beginMove()
    {
        desk.moveSongs({song("Bus")}, drafts, [this](const SeveralFilesEnd& end) { ends.push_back(end); });
    }
    void beginSaveAs()
    {
        keeper->holdsSavesBack = true;
        desk.saveAs();
        settle();
        windows->choose(song("Tram"));
        settle();
        REQUIRE(keeper->isSaving());
        keeper->holdsSavesBack = false;
    }
    void isBusyNow() const
    {
        REQUIRE_FALSE(ends.empty());
        REQUIRE(ends.back().inTheWay);
        CHECK_FALSE(ends.back().inTheWay->why.reason);
        CHECK(ends.back().inTheWay->why.error.message == "RibBit is busy with another file.");
    }

    const juce::File drafts = folders.songs.getChildFile("Drafts");
    const juce::File busInDrafts = drafts.getChildFile("Bus.rib");
    std::vector<SeveralFilesEnd> ends;
};
} // namespace

TEST_CASE("Save during a move waits for it and goes to the new place, and no second move begins")
{
    HeldMove rig;
    const auto saves = rig.keeper->allSaves.size();
    rig.beginMove();
    rig.desk.save();
    CHECK(rig.keeper->allSaves.size() == saves);
    rig.beginMove();
    rig.isBusyNow();
    rig.settle();
    REQUIRE(rig.ends.size() == 2);
    CHECK(rig.ends.back().isWhole());
    REQUIRE(rig.keeper->allSaves.size() == saves + 1);
    CHECK(rig.keeper->allSaves.back().file == pathTo(rig.busInDrafts));
    CHECK(rig.desk.file() == rig.busInDrafts);
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}

TEST_CASE("a move during a Save as waits for it and takes the old file, and Save goes into the new one")
{
    HeldMove rig;
    rig.beginSaveAs();
    rig.edit(144);
    rig.desk.save();
    rig.beginMove();
    rig.settle();
    CHECK(rig.ends.empty());
    rig.keeper->endSaveWell();
    rig.settle();
    REQUIRE(rig.ends.size() == 1);
    CHECK(rig.ends.back().isWhole());
    CHECK(rig.desk.file() == rig.song("Tram"));
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK(rig.keeper->allSaves.back().file == pathTo(rig.song("Tram")));
    CHECK(rig.keeper->files.contains(pathTo(rig.busInDrafts)));
}

TEST_CASE("the open song stays where it is while nobody knows whether its Save as has worked")
{
    HeldMove rig;
    rig.beginSaveAs();
    SUBCASE("since before the move")
    {
        rig.keeper->endSaveUnfinished();
        rig.settle();
        rig.answer("Keep trying");
        rig.beginMove();
    }
    SUBCASE("since the middle of the move")
    {
        rig.beginMove();
        rig.settle();
        rig.keeper->endSaveUnfinished();
    }
    rig.settle();
    rig.isBusyNow();
    CHECK(rig.desk.file() == rig.song("Bus"));
    CHECK_FALSE(rig.keeper->files.contains(pathTo(rig.busInDrafts)));
    rig.keeper->endUnfinished(true);
    rig.settle();
    CHECK(rig.desk.file() == rig.song("Tram"));
}

TEST_CASE("the answer to a Save that failed goes to the new place, when the song was moved meanwhile")
{
    struct Failure {
        SaveTrouble trouble;
        const char* question;
        const char* answer;
    };
    for (const auto& failure : {Failure{SaveTrouble::driveIsFull, "was not saved", "Try again"},
                                Failure{SaveTrouble::nameIsTaken, "was changed somewhere else", "Replace"}})
        for (const bool isSaveAs : {false, true}) {
            CAPTURE(failure.answer);
            CAPTURE(isSaveAs); // Over the song's own file.
            HeldMove rig;
            rig.keeper->holdsSavesBack = true;
            if (isSaveAs) {
                rig.desk.saveAs();
                rig.settle();
                rig.windows->choose(rig.song("Bus"));
                rig.settle();
            } else {
                rig.desk.save();
            }
            rig.beginMove();
            rig.settle();
            REQUIRE(rig.ends.empty());
            rig.keeper->holdsSavesBack = false;
            rig.keeper->endSaveBadly(failure.trouble);
            rig.settle();
            REQUIRE(rig.ends.size() == 1);
            REQUIRE(rig.ends.back().isWhole());
            REQUIRE(rig.desk.file() == rig.busInDrafts);

            CHECK(rig.asked().contains(failure.question));
            rig.answer(failure.answer);
            CHECK(rig.desk.file() == rig.busInDrafts);
            CHECK(rig.keeper->allSaves.back().file == pathTo(rig.busInDrafts));
            CHECK_FALSE(rig.keeper->files.contains(pathTo(rig.song("Bus"))));
            CHECK(rig.desk.question() == nullptr);
            CHECK_FALSE(rig.desk.hasUnsavedChanges());
        }
}

TEST_CASE("the answer to a Save that failed waits for a move that still runs, and goes to the new place")
{
    for (const bool isSaveAs : {false, true}) {
        CAPTURE(isSaveAs);
        HeldMove rig;
        rig.keeper->holdsSavesBack = true;
        if (isSaveAs) {
            rig.desk.saveAs();
            rig.settle();
            rig.windows->choose(rig.song("Bus"));
            rig.settle();
        } else {
            rig.desk.save();
        }
        rig.beginMove();
        rig.settle();
        rig.keeper->holdsSavesBack = false;
        const auto saves = rig.keeper->allSaves.size();
        rig.keeper->endSaveBadly(SaveTrouble::driveIsFull);
        REQUIRE(rig.asked().contains("was not saved"));
        rig.desk.answer(0, rig.desk.questionNumber());
        CHECK(rig.keeper->allSaves.size() == saves);
        CHECK(rig.ends.empty());
        rig.settle();
        REQUIRE(rig.ends.size() == 1);
        CHECK(rig.ends.back().isWhole());
        CHECK(rig.desk.file() == rig.busInDrafts);
        CHECK(rig.keeper->allSaves.back().file == pathTo(rig.busInDrafts));
        CHECK_FALSE(rig.keeper->files.contains(pathTo(rig.song("Bus"))));
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
    }
}

TEST_CASE("Try again after a Save as to another place still goes there, when the old file was moved meanwhile")
{
    HeldMove rig;
    rig.beginSaveAs();
    rig.beginMove();
    rig.keeper->endSaveBadly(SaveTrouble::driveIsFull);
    rig.settle();
    REQUIRE(rig.ends.size() == 1);
    REQUIRE(rig.ends.back().isWhole());
    rig.answer("Try again");
    CHECK(rig.desk.file() == rig.song("Tram"));
    CHECK(rig.keeper->files.contains(pathTo(rig.busInDrafts)));
    CHECK_FALSE(rig.keeper->files.contains(pathTo(rig.song("Bus"))));
}
