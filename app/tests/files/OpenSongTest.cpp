#include "DrivesInMemory.h"
#include "files/OpenSong.h"

using namespace iconsequence;
using Path = std::filesystem::path;

namespace {
std::string text(LeadsToOpenSong leads)
{
    switch (leads) {
    case LeadsToOpenSong::no:
        return "no";
    case LeadsToOpenSong::yes:
        return "yes";
    case LeadsToOpenSong::nobodyKnows:
        break;
    }
    return "nobody knows";
}

// The open song is on a stick, and a song with the same name is on the drive of the computer.
struct TwoDrives {
    TwoDrives()
    {
        for (const auto& drive : {computer, stick})
            disk.addDrive(drive);
        disk.setNumber(computer, "1");
        disk.setNumber(stick, "2");
        disk.addSong(open);
        disk.addSong(other);
        seen = disk.seen(open);
    }

    std::string first(const Path& file) { return text(lookForOpenSong(disk, file, seen).leads); }
    std::string whole(const Path& file) { return text(leadsToOpenSong(disk, file, seen)); }

    const Path computer{"/Computer"}, stick{"/Stick"}, stickLater{"/Stick 1"};
    const Path open = stick / "Band/Bus.rib", other = computer / "Songs/Bus.rib";
    test::DrivesInMemory& disk = test::DrivesInMemory::make();
    SeenFile seen;
};
} // namespace

TEST_CASE("open song: while its drive answers, that drive decides, whatever the numbers say")
{
    TwoDrives rig;
    CHECK(rig.whole(rig.open) == "yes");
    CHECK(rig.whole(rig.other) == "no");
    CHECK(rig.whole(rig.computer / "Songs/Tram.rib") == "no");
    rig.disk.copyContent(rig.open, rig.other); // Such as a spare copy that somebody has made.
    CHECK(rig.whole(rig.other) == "no");

    // Two ways to the same drive, each with a number of its own.
    rig.disk.addOtherWay(rig.stickLater, rig.stick);
    rig.disk.setNumber(rig.stickLater, "3");
    CHECK(rig.first(rig.stickLater / "Band/Bus.rib") == "nobody knows");
    CHECK(rig.whole(rig.stickLater / "Band/Bus.rib") == "yes");

    rig.seen = {};
    CHECK(rig.whole(rig.open) == "no");
}

TEST_CASE("open song: when its drive is out, only another number and another content together say that a song is another")
{
    TwoDrives rig;
    auto expected = "nobody knows";
    SUBCASE("both")
    {
        expected = "no";
    }
    SUBCASE("a copy of it")
    {
        rig.disk.copyContent(rig.open, rig.other);
    }
    SUBCASE("a number that nobody knew when the song was opened")
    {
        rig.seen.drive.clear();
    }
    SUBCASE("a drive that does not tell its number")
    {
        rig.disk.setNumber(rig.computer, "");
    }
    SUBCASE("a content that nobody knew when the song was opened")
    {
        rig.seen.content.reset();
    }
    SUBCASE("a file that is only in the cloud, which nobody fetches for this")
    {
        rig.disk.keepOnlyInCloud(rig.other);
    }
    SUBCASE("the same number")
    {
        rig.disk.setNumber(rig.computer, "2");
    }
    rig.disk.takeOut(rig.stick);
    CHECK(rig.first(rig.other) == expected);
    CHECK(rig.whole(rig.other) == expected);
    CHECK(rig.whole(rig.open) == "yes");
    CHECK(rig.disk.timesFetched() == 0);
}

TEST_CASE("open song: its drive comes back in another place, and nobody takes it for a strange song")
{
    TwoDrives rig;
    const auto back = rig.stickLater / "Band/Bus.rib";
    rig.disk.addSong(back);
    rig.disk.copyContent(rig.open, back);
    auto number = "2";
    SUBCASE("with its number") {}
    SUBCASE("with a new number")
    {
        number = "3";
    }
    rig.disk.setNumber(rig.stickLater, number);
    SUBCASE("and nothing is in its old place")
    {
        rig.disk.takeAway(rig.stick);
        CHECK(rig.whole(back) == "nobody knows");
    }
    SUBCASE("and another stick with such a song is in its old place")
    {
        rig.disk.setNumber(rig.stick, "4");
        CHECK(rig.whole(back) == "nobody knows");
        CHECK(rig.whole(rig.other) == "no"); // This one holds something else.
    }
}
