#include "TwoCopies.h"
#include "files/Paths.h"

namespace iconsequence::test {

namespace {
// One start of the app, in which somebody goes to the folder of another copy and deletes songs there.
struct Deleting : Started {
    Deleting(const TwoCopies& copies, const AppFolders& itsFolders) : Started(copies, itsFolders)
    {
        realRecycleBin = [this](const juce::File& file) {
            recycled.push_back(file);
            return file.deleteFile();
        };
    }

    void open(const juce::File& song)
    {
        REQUIRE(song.existsAsFile());
        keeper->files.insert_or_assign(pathTo(song), ReadSong{songCalled("A song"), {}, {}});
        desk.open(song);
        settle();
        REQUIRE(desk.file() == song);
    }
};

juce::File songIn(const juce::File& home, const juce::String& name)
{
    return home.getChildFile("Songs/" + name + ".rib");
}
} // namespace

TEST_CASE("a song that was deleted in the folder of another copy is in no later question, and its copy stays")
{
    TwoCopies copies;
    for (const auto* name : {"Bus", "Tram"})
        copies.saveInOlder(name, name);
    const auto folders = copies.in(copies.newer);
    auto wasBrought = true;
    SUBCASE("when the songs were brought over") {}
    SUBCASE("when they were left there")
    {
        wasBrought = false;
        DeskRig::putOnDisk(songIn(copies.newer, "Car"), "car");
    }
    {
        Deleting rig{copies, folders};
        rig.answer(wasBrought ? "OK" : "Leave them there");
        if (!wasBrought)
            rig.answer("OK"); // The app has said where they are.
        rig.open(songIn(copies.older, "Bus"));

        const auto kept = copies.kept();
        const auto row = copies.row(), rowOfCopies = copies.rowOfCopies();
        const auto tram = songIn(copies.older, "Tram");
        rig.askToDelete(tram);
        CHECK(rig.askedText().contains("spare copy"));
        rig.answer("Delete");
        CHECK(rig.recycled == std::vector{tram});
        CHECK(songIn(copies.newer, "Tram").existsAsFile() == wasBrought);
        CHECK(copies.kept() == kept);
        CHECK(copies.songsPutAside() == juce::StringArray{"Tram"});
        CHECK(copies.row() == row); // Nobody has gone back to that copy.
        CHECK(copies.rowOfCopies() == rowOfCopies);
    }
    const Deleting rig{copies, folders};
    CAPTURE(rig.askedText());
    CHECK(rig.asked().isEmpty());
    CHECK(copies.kept().contains("Tram"));
}

TEST_CASE("a song that was deleted in the folder of another copy is still offered from the folder of this one")
{
    TwoCopies copies;
    for (const auto* name : {"Bus", "Tram"})
        copies.saveInNewer(name, name);
    for (const auto* name : {"Bus", "Tram"}) // Somebody has gone back to the older one since then.
        copies.saveInOlder(name, name);
    {
        Deleting rig{copies, copies.in(copies.newer)};
        REQUIRE(rig.asked().isEmpty());
        rig.open(songIn(copies.older, "Bus"));
        rig.askToDelete(songIn(copies.older, "Tram"));
        rig.answer("Delete");
        CHECK_FALSE(songIn(copies.older, "Tram").exists());
        CHECK(songIn(copies.newer, "Tram").existsAsFile());
    }
    REQUIRE(copies.newer.deleteRecursively());
    const auto newest = copies.disk.folder.getChildFile("App 3");
    Deleting rig{copies, copies.in(newest)};
    if (rig.asked().startsWith("Brought over"))
        rig.answer("OK"); // Bus has come from the older one.
    CHECK(rig.asked() == "Bring back " + questions::quoted("Tram") + "?");
    CHECK(rig.askedText().contains("App 2"));
    rig.answer("Bring back");
    CHECK(songIn(newest, "Tram").loadFileAsString() == "Tram");
}

TEST_CASE("to delete a song in the folder of a copy that is not noted here does not note that folder")
{
    TwoCopies copies;
    copies.saveInNewer("Tram", "tram");
    const auto unused = copies.disk.folder.getChildFile("App 3");
    for (const auto* name : {"Bus", "Car"})
        DeskRig::putOnDisk(songIn(unused, name), name);
    REQUIRE_FALSE(giveMark(realDisk(), pathTo(unused)).empty());
    const auto row = copies.row(), rowOfCopies = copies.rowOfCopies();
    {
        Deleting rig{copies, copies.in(copies.newer)};
        rig.open(songIn(unused, "Bus"));
        rig.askToDelete(songIn(unused, "Car"));
        rig.answer("Delete");
        CHECK(rig.recycled == std::vector{songIn(unused, "Car")});
    }
    CHECK(copies.row() == row);
    CHECK(copies.rowOfCopies() == rowOfCopies);
    CHECK(copies.kept() == juce::StringArray{"tram"});
    const Deleting rig{copies, copies.in(copies.newer)};
    CHECK(rig.asked().isEmpty());
    CHECK(copies.songsPutAside().isEmpty());
}

} // namespace iconsequence::test
