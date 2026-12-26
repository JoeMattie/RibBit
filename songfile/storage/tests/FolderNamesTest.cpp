#include "songfile/storage/FolderNames.h"
#include "songfile/storage/KeyedHash.h"
#include "songfile/storage/NoteLines.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;

namespace {

namespace fs = std::filesystem;

const fs::path root = fs::path("/").make_preferred(); // Two paths that are compared as text need the same one.
const fs::path users = root / "users";
const fs::path stick = root / "stick";
const UserFolders somebody{users / "Somebody", users / "Somebody" / "Cloud" / "Documents",
                           root / "private" / "Places"};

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
    const fs::path second = root / "volumes" / "users" / "Somebody";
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
    for (const fs::path& folder : {stick / "App", users}) {
        CAPTURE(folder);
        CHECK(names.nameOf(folder) == NotedFolder{textOf(folder), ""});
        CHECK(FolderNames(disk, {{}, {}, stick}).find(names.nameOf(folder)) == folder);
    }
}

TEST_CASE("folder names: a note has no e-mail address and no name of a user, whatever the path is")
{
    const std::vector<fs::path> folders{
        somebody.user / "Cloud" / "Drive-me.myself@example.com" / "App",
        somebody.documents / "me@example.com" / "SOMEBODY's songs" / "App",
        stick / "Drive-me@example.com" / "App",
        stick / "Papers of somebody" / "App",
        users / "Another" / "App",
        users / "me@example.com",
    };
    for (const fs::path& folder : folders) {
        CAPTURE(folder);
        FakeDisk disk = withPrivateFolder();
        for (const fs::path& each : folders)
            REQUIRE(disk.makeFolder(each) == DiskResult::done);
        FolderNames names(disk, somebody);
        REQUIRE(names.makeMark() == DiskResult::done);
        const NotedFolder noted = names.nameOf(folder);
        for (const char* who : {"@", "example", "body", "BODY", "nother"})
            CHECK(noted.name.find(who) == std::string::npos);
        CHECK(names.find(noted) == folder);
        CHECK(FolderNames(disk, somebody).find(noted) == folder); // At the next start.

        // The same name on another account has another fingerprint. Nobody else can try whether a name fits.
        UserFolders there = somebody;
        there.places = root / "private" / "of the other";
        FolderNames others(disk, there);
        REQUIRE(others.makeMark() == DiskResult::done);
        CHECK(others.nameOf(folder).name != noted.name);
        CHECK(!others.find(noted));

        // Nobody finds it while its drive is out, but it keeps its name in the note.
        const auto all = disk.folders;
        std::erase_if(disk.folders, [&](const fs::path& each) { return each != users && each != stick; });
        const auto gone = names.find(noted);
        REQUIRE(gone);
        CHECK(*gone != folder);
        CHECK(disk.look(*gone) != Found::folder);
        CHECK(names.nameOf(*gone) == noted);
        disk.folders = all;
        CHECK(names.find(noted) == folder);
    }
}

TEST_CASE("folder names: a fingerprint is a keyed hash, and the key is long and only in the private folder")
{
    FakeDisk disk = withPrivateFolder();
    const fs::path file = somebody.places / "account";
    const fs::path folder = stick / "Me@example.com" / "App";
    FolderNames(disk, somebody).makeMark();
    std::string key;
    for (const auto& line : linesOfNote(disk.at(file).value_or("")))
        for (const auto& [name, value] : line)
            if (name == "key")
                key = value;
    CHECK(key.size() == 32);
    const NotedFolder noted = FolderNames(disk, somebody).nameOf(folder);
    const std::string fingerprint = "{" + inHex(keyedHashOf(key, "me@example.com")).substr(0, 16) + "}";
    CHECK(noted.name == textOf(stick / pathOf(fingerprint) / "App"));
    CHECK(noted.account.find(key) == std::string::npos);
}

TEST_CASE("folder names: whatever byte of the private file is damaged, no fingerprint is made without a key")
{
    const fs::path file = somebody.places / "account";
    const fs::path folder = stick / "Me@example.com" / "App";
    const std::string withoutKey = inHex(keyedHashOf("", "me@example.com")).substr(0, 16);
    FakeDisk disk = withPrivateFolder();
    REQUIRE(FolderNames(disk, somebody).makeMark() == DiskResult::done);
    const std::string whole = disk.at(file).value_or("");
    const NotedFolder inDocuments = FolderNames(disk, somebody).nameOf(somebody.documents / "App");
    int withOldMark = 0;
    for (std::size_t at = 0; at < whole.size(); ++at) {
        CAPTURE(at);
        FakeDisk damaged = withPrivateFolder();
        std::string text = whole;
        text[at] = '#';
        REQUIRE(damaged.makeFolder(file.parent_path()) == DiskResult::done); // Or else the app cannot read it at first.
        damaged.put(file, text);
        FolderNames names(damaged, somebody);
        REQUIRE(names.makeMark() == DiskResult::done);
        const NotedFolder noted = names.nameOf(folder);
        CHECK(noted.name.find(withoutKey) == std::string::npos);
        CHECK(FolderNames(damaged, somebody).nameOf(folder) == noted); // At the next start.
        withOldMark += names.find(inDocuments).has_value();
    }
    CHECK(withOldMark >= 32 + 3); // A damaged key does not take the mark with it.

    disk.put(file, "{\"mark\":\"abcdefghabcdefgh\"}\n");
    disk.failEvery("append", "account", DiskResult::full);
    CHECK(FolderNames(disk, somebody).makeMark() == DiskResult::full); // Then nothing is noted at all.
}

TEST_CASE("folder names: a person reads no fingerprint and no word of the note")
{
    const auto read = [](const char* path) {
        const auto [folder, isOfOtherAccount, isCut] = readablePartOf(pathOf(path));
        return textOf(folder) + (isOfOtherAccount ? ", other account" : "") + (isCut ? ", cut" : "");
    };
    const auto withSlashes = [&](const char* path) {
        std::string text = read(path);
        std::ranges::replace(text, '\\', '/');
        return text;
    };
    CHECK(withSlashes("/stick/App") == "/stick/App");
    CHECK(withSlashes("/stick/{0123456789abcdef}/App") == "/stick, cut");
    CHECK(withSlashes("/stick/{My songs}/App") == "/stick/{My songs}/App");
    CHECK(withSlashes("{Documents}/App") == "Documents/App, other account");
    CHECK(withSlashes("{User}/Downloads/App") == "Downloads/App, other account");
    CHECK(withSlashes("{User}/{0123456789abcdef}/App") == ", other account, cut");
}

TEST_CASE("folder names: a path that goes back is made straight first")
{
    FakeDisk disk = withPrivateFolder();
    FolderNames names(disk, somebody);
    REQUIRE(names.makeMark() == DiskResult::done);
    const fs::path straight = somebody.user / "Music" / "App";
    CHECK(names.nameOf(somebody.user / ".." / "Somebody" / "Music" / "App") == names.nameOf(straight));
    CHECK(names.nameOf(stick / ".." / "users" / "Somebody" / "Music" / "App").name == "{User}/Music/App");
    CHECK(names.nameOf(somebody.user / ".." / ".." / "stick" / "App").name == textOf(stick / "App"));
}

TEST_CASE("folder names: on Windows, a folder has the same name with / and with the usual separators in its path")
{
    FakeDisk disk = withPrivateFolder();
    FolderNames names(disk, somebody);
    REQUIRE(names.makeMark() == DiskResult::done);
    const UserFolders withSlash{pathOf("/users/Somebody"), pathOf("/users/Somebody/Cloud/Documents"), somebody.places};
    const FolderNames others(disk, withSlash);
    for (const char* text : {"/stick/App", "/stick/Drive-me@example.com/App", "/users/Another/App",
                             "/users/Somebody/Music/App", "/users/Somebody/Cloud/Documents/App", "D:/App", "D:/",
                             "//server/share/App"}) {
        CAPTURE(text);
        const fs::path withSlashes = pathOf(text);
        const fs::path usual = fs::path(withSlashes).make_preferred();
        const NotedFolder noted = names.nameOf(usual);
        CHECK(names.nameOf(withSlashes) == noted);
        CHECK(others.nameOf(withSlashes) == noted);
        CHECK(others.nameOf(usual) == noted);
    }
    CHECK(names.nameOf(pathOf("/users/Somebody/Music/App")).name == "{User}/Music/App");
}

TEST_CASE("folder names: when a folder has several names, the one that was given counts first")
{
    FakeDisk disk = withPrivateFolder();
    const fs::path music = somebody.user / "Music";
    const fs::path second = root / "volumes" / "users" / "Somebody"; // As /System/Volumes/Data on a Mac.
    disk.links[second] = somebody.user;
    disk.links[second / "Tunes"] = music;
    disk.links[second / "Tunes" / "App"] = music / "App";
    disk.links[somebody.user / "Tunes" / "App"] = music / "App";
    disk.links[somebody.user / "Papers" / "App"] = somebody.documents / "App";
    for (const fs::path& each : {music / "App", second / "Tunes" / "App", somebody.user / "Tunes" / "App",
                                 somebody.documents / "App", somebody.user / "Papers" / "App"})
        REQUIRE(disk.makeFolder(each) == DiskResult::done);
    FolderNames names(disk, somebody);
    REQUIRE(names.makeMark() == DiskResult::done);
    CHECK(names.nameOf(somebody.user / "Tunes" / "App").name == "{User}/Tunes/App");
    CHECK(names.nameOf(second / "Tunes" / "App").name == "{User}/Music/App");
    CHECK(names.nameOf(somebody.user / "Papers" / "App").name == "{Documents}/App");
}

TEST_CASE("folder names: another account finds nothing, also if its user has the same name")
{
    FakeDisk disk = withPrivateFolder();
    FolderNames names(disk, somebody);
    CHECK(!names.find(names.nameOf(somebody.documents / "App"))); // Nothing can have been noted here yet.
    REQUIRE(names.makeMark() == DiskResult::done);
    const NotedFolder noted = names.nameOf(somebody.documents / "App");

    UserFolders there = somebody;
    there.places = root / "private" / "of the other";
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
