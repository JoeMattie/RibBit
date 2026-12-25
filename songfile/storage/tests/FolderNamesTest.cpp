#include "songfile/storage/FolderNames.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;

namespace {

namespace fs = std::filesystem;

const fs::path users = fs::path("/") / "users";
const fs::path stick = fs::path("/") / "stick";
const UserFolders somebody{users / "Somebody", users / "Somebody" / "Cloud" / "Documents",
                           fs::path("/") / "private" / "Places"};

FakeDisk withPrivateFolder()
{
    FakeDisk disk;
    REQUIRE(disk.makeFolder(somebody.places.parent_path()) == DiskResult::done);
    return disk;
}

} // namespace

TEST_CASE("folder names: a note does not say what the user is called, and the app finds the folder again")
{
    FakeDisk disk = withPrivateFolder();
    disk.links[stick / "Link"] = somebody.user / "App";
    FolderNames names(disk, somebody);
    REQUIRE(names.makeMark() == DiskResult::done);
    const std::vector<std::pair<fs::path, std::string>> folders{
        {somebody.documents / "App", "{Documents}/App"},
        {somebody.documents, "{Documents}"},
        {somebody.user / "Downloads" / "App 23", "{User}/Downloads/App 23"},
        {users / "SOMEBODY" / "Downloads" / "App", "{User}/Downloads/App"},
        {stick / "Link", "{User}/App"},
    };
    for (const auto& [folder, name] : folders) {
        CAPTURE(name);
        const NotedFolder noted = names.nameOf(folder);
        CHECK(noted.name == name);
        CHECK(!noted.account.empty());
        const auto found = names.find(noted);
        REQUIRE(found);
        CHECK(names.nameOf(*found) == noted);
        CHECK(FolderNames(disk, somebody).find(noted) == found); // At the next start.
    }
    CHECK(names.find(names.nameOf(somebody.documents / "App")) == somebody.documents / "App");
    CHECK(names.find(names.nameOf(somebody.documents)) == somebody.documents);
}

TEST_CASE("folder names: a note does not say what the user is called when the folder and the one around it are gone")
{
    FakeDisk disk = withPrivateFolder();
    REQUIRE(disk.makeFolder(somebody.documents) == DiskResult::done);
    REQUIRE(disk.makeFolder(users) == DiskResult::done);
    disk.links[users / "SOMEBO~1"] = somebody.user; // On Windows, folders can have such a name, too.
    disk.links[stick / "Papers of Somebody"] = somebody.documents;
    REQUIRE(disk.makeFolder(stick) == DiskResult::done);
    FolderNames names(disk, somebody);
    REQUIRE(names.makeMark() == DiskResult::done);
    CHECK(names.nameOf(users / "SOMEBO~1" / "Downloads" / "App").name == "{User}/Downloads/App");
    CHECK(names.nameOf(users / "SOMEBO~1").name == "{User}");
    CHECK(names.nameOf(stick / "Papers of Somebody" / "Old" / "App").name == "{Documents}/Old/App");
}

TEST_CASE("folder names: a link leads out of the user's folder, which has a second name with the user in it")
{
    FakeDisk disk = withPrivateFolder();
    REQUIRE(disk.makeFolder(somebody.user) == DiskResult::done);
    REQUIRE(disk.makeFolder(stick / "Out" / "App") == DiskResult::done);
    // On a Mac, all of it also has names that begin with /System/Volumes/Data.
    const fs::path second = fs::path("/") / "volumes" / "users" / "Somebody";
    disk.links[second] = somebody.user;
    disk.links[second / "Out"] = stick / "Out";
    disk.links[second / "Out" / "App"] = stick / "Out" / "App";
    for (const fs::path& link : {second, second / "Out", second / "Out" / "App"})
        REQUIRE(disk.makeFolder(link) == DiskResult::done);
    FolderNames names(disk, somebody);
    REQUIRE(names.makeMark() == DiskResult::done);
    CHECK(names.nameOf(second / "Out" / "App").name == "{User}/Out/App");
    CHECK(names.nameOf(second / "Out" / "Gone").name == "{User}/Out/Gone");
    CHECK(names.nameOf(stick / "Out" / "App").name == textOf(stick / "Out" / "App"));
}

TEST_CASE("folder names: Documents are behind a link, and nobody has made them yet")
{
    FakeDisk disk = withPrivateFolder();
    REQUIRE(disk.makeFolder(somebody.documents.parent_path()) == DiskResult::done);
    REQUIRE(disk.makeFolder(stick / "Cloud") == DiskResult::done);
    disk.links[somebody.documents.parent_path()] = stick / "Cloud";
    FolderNames names(disk, somebody);
    REQUIRE(names.makeMark() == DiskResult::done);
    CHECK(names.nameOf(stick / "Cloud" / "Documents" / "App").name == "{Documents}/App");
}

TEST_CASE("folder names: a folder that belongs to no user has its whole path, and everybody finds it")
{
    FakeDisk disk = withPrivateFolder();
    FolderNames names(disk, somebody);
    REQUIRE(names.makeMark() == DiskResult::done);
    for (const fs::path& folder : {stick / "App", users / "Somebody else" / "App", users}) {
        CAPTURE(folder);
        CHECK(names.nameOf(folder) == NotedFolder{textOf(folder), ""});
        CHECK(FolderNames(disk, {{}, {}, stick}).find(names.nameOf(folder)) == folder);
    }
}

TEST_CASE("folder names: another account finds nothing, also if its user has the same name")
{
    FakeDisk disk = withPrivateFolder();
    FolderNames names(disk, somebody);
    CHECK(!names.find(names.nameOf(somebody.documents / "App"))); // Nothing can have been noted here yet.
    REQUIRE(names.makeMark() == DiskResult::done);
    const NotedFolder noted = names.nameOf(somebody.documents / "App");

    UserFolders there = somebody;
    there.places = fs::path("/") / "private" / "of the other";
    FolderNames others(disk, there);
    CHECK(!others.find(noted));
    REQUIRE(others.makeMark() == DiskResult::done);
    CHECK(!others.find(noted));
    CHECK(others.nameOf(somebody.documents / "App").name == noted.name);
    CHECK(others.nameOf(somebody.documents / "App") != noted);
}

TEST_CASE("folder names: Documents can be moved")
{
    FakeDisk disk = withPrivateFolder();
    FolderNames names(disk, somebody);
    REQUIRE(names.makeMark() == DiskResult::done);
    UserFolders later = somebody;
    later.documents = stick / "Documents";
    CHECK(FolderNames(disk, later).find(names.nameOf(somebody.documents / "App")) == stick / "Documents" / "App");
}

TEST_CASE("folder names: a name that was changed by hand leads nowhere")
{
    FakeDisk disk = withPrivateFolder();
    FolderNames names(disk, somebody);
    REQUIRE(names.makeMark() == DiskResult::done);
    const std::string account = names.nameOf(somebody.user).account;
    for (const std::string name : {"{Documents", "{Documents}App", "{Other}/App", "{}", "{"}) {
        CAPTURE(name);
        CHECK(!names.find({name, account}));
    }
}

TEST_CASE("folder names: two copies of the app make the mark of the account at the same moment")
{
    bool wereTwo = true;
    for (int step = 1; wereTwo; ++step) {
        CAPTURE(step);
        FakeDisk disk = withPrivateFolder();
        FolderNames mine(disk, somebody);
        FolderNames others(disk, somebody);
        disk.restart();
        int calls = 0;
        wereTwo = false;
        disk.beforeCall = [&](const std::string&, const fs::path&) {
            if (wereTwo || ++calls != step)
                return;
            wereTwo = true;
            CHECK(others.makeMark() == DiskResult::done);
        };
        CHECK(mine.makeMark() == DiskResult::done);
        disk.beforeCall = {};
        const NotedFolder noted = mine.nameOf(somebody.user / "App");
        CHECK(FolderNames(disk, somebody).nameOf(somebody.user / "App") == noted);
        if (wereTwo)
            CHECK(others.nameOf(somebody.user / "App") == noted);
    }
}

TEST_CASE("folder names: a failure at any step is told, and the next try makes the mark")
{
    bool hasFailed = true;
    for (int step = 1; hasFailed; ++step) {
        CAPTURE(step);
        FakeDisk disk = withPrivateFolder();
        FolderNames names(disk, somebody);
        disk.restart();
        disk.failFrom(step, DiskResult::full);
        const DiskResult made = names.makeMark();
        hasFailed = disk.calls() >= step;
        disk.repair();
        const auto again = names.find(names.nameOf(somebody.user / "App"));
        CHECK(again.has_value() == (made == DiskResult::done));
        CHECK(names.makeMark() == DiskResult::done);
        CHECK(names.find(names.nameOf(somebody.user / "App")) == somebody.user / "App");
    }
}
