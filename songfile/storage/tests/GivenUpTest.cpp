#include "songfile/storage/GivenUp.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <optional>
#include <set>

using namespace iconsequence;
using test::FakeDisk;
using Why = GivenUp::Why;

namespace {

const std::filesystem::path place = std::filesystem::path("/") / "c" / "private";
const Checksum bus = checksumOf("bus");
const Checksum tram = checksumOf("tram");

struct Rig {
    Rig()
    {
        for (std::filesystem::path path = place; path != path.root_path(); path = path.parent_path())
            disk.folders.insert(path);
        disk.folders.insert(place.root_path());
    }
    /// What the next start of the app reads.
    GivenUp read()
    {
        GivenUp given(disk, place / "given-up");
        CHECK(given.read());
        return given;
    }

    FakeDisk disk;
};

} // namespace

TEST_CASE("given up: a deleted song counts for every home folder that nobody has used since then")
{
    Rig rig;
    CHECK(!rig.read().why(bus, 1));
    CHECK(rig.read().add({bus, tram}, Why::deleted, 3));
    CHECK(rig.read().why(bus, 2) == Why::deleted);
    CHECK(rig.read().why(tram, 3) == Why::deleted);
    CHECK(!rig.read().why(bus, 4)); // Somebody has gone back to this folder.
    CHECK(!rig.read().why(checksumOf("car"), 1));

    CHECK(rig.read().add({bus}, Why::deleted, 2)); // An older folder changes nothing.
    CHECK(rig.read().why(bus, 3) == Why::deleted);
    CHECK(rig.read().add({bus}, Why::deleted, 5));
    CHECK(rig.read().why(bus, 5) == Why::deleted);
    CHECK(rig.read().add({checksumOf("car")}, Why::deleted, 0)); // From a folder that nobody has used here.
    CHECK(!rig.read().why(checksumOf("car"), 0));
}

TEST_CASE("given up: deleted in the app is more certain than missing")
{
    Rig rig;
    CHECK(rig.read().add({bus}, Why::missing, 3));
    CHECK(rig.read().why(bus, 3) == Why::missing);
    CHECK(rig.read().add({bus}, Why::deleted, 2));
    CHECK(rig.read().why(bus, 3) == Why::missing);
    CHECK(rig.read().why(bus, 2) == Why::deleted);
    CHECK(rig.read().add({bus}, Why::missing, 4));
    CHECK(rig.read().why(bus, 2) == Why::deleted);
    CHECK(rig.read().why(bus, 4) == Why::missing);
}

TEST_CASE("given up: a song that is there again is not given up any more")
{
    Rig rig;
    CHECK(rig.read().add({bus}, Why::missing, 3));
    CHECK(rig.read().add({bus, tram}, Why::deleted, 3));
    CHECK(rig.read().isBack(bus));
    CHECK(!rig.read().why(bus, 1));
    CHECK(rig.read().why(tram, 1) == Why::deleted);
    CHECK(rig.read().add({bus}, Why::deleted, 1)); // And then somebody deletes it again.
    CHECK(rig.read().why(bus, 1) == Why::deleted);
}

TEST_CASE("given up: nothing counts that could not be noted, and a list that cannot be read is not empty")
{
    Rig rig;
    GivenUp given = rig.read();
    rig.disk.failEvery("append", "given-up", DiskResult::full);
    rig.disk.failEvery("make file", "given-up", DiskResult::full);
    CHECK(!given.add({bus}, Why::deleted, 1));
    CHECK(!given.why(bus, 1));
    rig.disk.repair();
    CHECK(given.add({bus}, Why::deleted, 1));
    rig.disk.failEvery("append", "given-up", DiskResult::full);
    CHECK(!given.isBack(bus));
    CHECK(given.why(bus, 1) == Why::deleted);
    rig.disk.repair();

    rig.disk.failEvery("read", "given-up", DiskResult::inUse);
    CHECK(!GivenUp(rig.disk, place / "given-up").read());
    rig.disk.repair();
    CHECK(rig.read().why(bus, 1) == Why::deleted);

    // A line that somebody has changed counts for nothing.
    rig.disk.put(place / "given-up", "\n{\"turn\":\"x\",\"deleted\":\"" + bus.toText() + "\"}\n{\"deleted\":\"no\"}\n");
    CHECK(!rig.read().why(bus, 1));
}
