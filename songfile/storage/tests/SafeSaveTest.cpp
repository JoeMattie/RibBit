#include "songfile/storage/FolderNote.h"
#include "songfile/storage/NoteLines.h"
#include "songfile/storage/SafeSave.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;
using test::Stopped;

namespace {

namespace fs = std::filesystem;
using Moment = FakeDisk::Moment;

const fs::path songs = fs::path("/") / "songs";
const fs::path notes = fs::path("/") / "private" / "saves";
const fs::path target = songs / "Song.rib";
const fs::path other = songs / "Other.rib";

const std::string oldSong = "the old song, which is complete";
const std::string newSong = "the new song, which is complete too";
const std::string strange = "a file that somebody else put there";

const std::vector<Moment> moments{Moment::before, Moment::during, Moment::after};
const std::vector<DiskResult> failures{DiskResult::full, DiskResult::inUse, DiskResult::notAllowed,
                                       DiskResult::unreachable, DiskResult::failed};

/// A disk with a folder for songs, and what a test needs to save into it.
struct Rig {
    explicit Rig(bool withOldSong, bool onStick = false) : hadOldSong(withOldSong), isOnStick(onStick)
    {
        disk.folders = {fs::path("/"), songs, fs::path("/") / "private"};
        if (isOnStick)
            disk.drivesThatRenameInSteps = {songs};
        if (withOldSong)
            disk.put(target, oldSong);
        disk.put(other, strange);
    }

    FileToSave file() const
    {
        const auto there = hadOldSong ? disk.at(target) : std::nullopt;
        return {.target = target,
                .mayReplace = {.agreed = there ? std::optional(checksumOf(*there)) : std::nullopt},
                .write = [](const WriteBytes& write) -> Status {
                    const auto bytes = std::as_bytes(std::span(newSong));
                    const Status first = write(bytes.first(10));
                    return first ? write(bytes.subspan(10)) : first;
                },
                .newestCopy = 7};
    }

    /// Saves in a new run of the app. Nothing comes back when the app was stopped.
    std::optional<SaveEnd> save() { return save(file()); }
    std::optional<SaveEnd> save(const FileToSave& what)
    {
        SafeSave saver = newRun();
        savedTo = what.target;
        try {
            const SaveEnd end = saver.save(what);
            told(end);
            return end;
        } catch (const Stopped&) {
            return std::nullopt;
        }
    }

    /// What the next start of the app does. Nothing comes back when it was stopped again.
    std::optional<std::vector<SaveEnd>> start()
    {
        SafeSave saver = newRun();
        try {
            auto ends = saver.settle().value_or(std::vector<SaveEnd>{});
            for (const SaveEnd& end : ends)
                told(end);
            return ends;
        } catch (const Stopped&) {
            return std::nullopt;
        }
    }
    /// The person hears where files are, and then the app forgets about them.
    void told(const SaveEnd& end)
    {
        reported.insert(reported.end(), end.leftThere.begin(), end.leftThere.end());
        if (!end.finished || end.leftThere.empty())
            return;
        const bool forgotten = forgetSave(disk, end).ok(); // Not inside CHECK, which would hold back a Stopped.
        CHECK(forgotten);
    }
    void startAgain()
    {
        disk.restart();
        REQUIRE(start());
    }

    SafeSave newRun()
    {
        SafeSave saver(disk, notes, home);
        saver.dropCopies = [this](std::uint64_t copy, const fs::path& file) {
            CHECK(copy == 7);
            CHECK(file == savedTo);
            // This is what gives a person their song back. It may go only when the song is in its file, or when
            // somebody has replaced or deleted that in the app.
            CHECK((isInItsFile(file) || isNoted(&SaveNote::mayGo)));
            copyIsThere = false;
            return true;
        };
        return saver;
    }

    bool isAnyNote(const std::function<bool(const SaveNote&)>& like) const
    {
        return std::ranges::any_of(disk.filesIn(notes), [&](const fs::path& path) {
            const auto note = noteFromText(*disk.at(path));
            return note && like(*note);
        });
    }
    bool isNoted(bool SaveNote::*what) const
    {
        return isAnyNote([&](const SaveNote& note) { return note.*what; });
    }
    /// Whether a save has written what is there now.
    bool isInItsFile(const fs::path& file) const
    {
        const auto there = disk.at(file);
        return there && isAnyNote([&](const SaveNote& note) {
                   return note.file() == file && note.checksum == checksumOf(*there);
               });
    }

    fs::path nameWith(std::string_view part) const
    {
        for (const fs::path& path : disk.filesIn(songs))
            if (textOf(path.filename()).find(part) != std::string::npos)
                return path;
        return {};
    }
    fs::path temporary() const { return whole().empty() ? nameWith(".saving") : whole(); }
    fs::path whole() const { return nameWith(" new.rib"); } ///< Only on a stick.
    fs::path backup() const { return nameWith(" backup"); }

    bool wasReported(const fs::path& path) const { return std::ranges::find(reported, path) != reported.end(); }

    /// What must be true at every moment, however bad the disk is.
    void checkNothingIsLost() const
    {
        CHECK(disk.at(other) == strange);
        const bool oldIsThere = !hadOldSong || disk.at(target) == oldSong || disk.at(backup()) == oldSong;
        const bool newIsBeside = isOnStick && disk.at(whole()) == newSong; // Under a name that a person can open.
        CHECK((oldIsThere || newIsBeside || disk.at(target) == newSong));
        CHECK((copyIsThere || disk.at(target) == newSong));
        CHECK((whole().empty() || disk.at(whole()) == newSong)); // Whoever opens it gets a song.
    }

    /// What must be true once everything has been settled on a disk that works.
    void checkSettled() const
    {
        checkNothingIsLost();
        const auto own = disk.at(target);
        CHECK((own == newSong || own == (hadOldSong ? std::optional(oldSong) : std::nullopt)));
        CHECK(copyIsThere == (own != newSong));
        CHECK(disk.filesIn(notes).empty());
        CHECK(backup().empty());
        if (const fs::path left = temporary(); !left.empty())
            CHECK(wasReported(left));
    }

    /// The new song is in place of the old one, but its save could not finish. The one after that could not read its
    /// note, and was killed between its two renames, so that no file has the name now.
    void leaveTwoOpenNotes()
    {
        bool isSwapped = false;
        disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (!isSwapped && kind == "look" && path == target && disk.at(target) == newSong) {
                isSwapped = true;
                disk.failEvery("read", "Song.rib", DiskResult::inUse);
            }
        };
        CHECK(!save()->finished);
        REQUIRE(isSwapped);
        REQUIRE(disk.at(backup()) == oldSong);
        disk.repair();
        disk.failEvery("read", "save-1.note", DiskResult::inUse);

        FileToSave third = file();
        third.write = [](const WriteBytes& write) { return write(std::as_bytes(std::span(strange))); };
        disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind == "rename" && path == target)
                throw Stopped{};
        };
        CHECK(!save(third));
        CHECK(!disk.has(target));
        disk.beforeCall = {};
        disk.repair();
        disk.killApp();
    }

    FakeDisk disk;
    bool hadOldSong;
    bool isOnStick; ///< In ExFAT or FAT32 format, on a Mac.
    bool copyIsThere = true;
    fs::path home;             ///< The app does not know one if this is empty.
    fs::path savedTo = target; ///< Of the last save.
    std::vector<fs::path> reported;
};

using Names = std::vector<std::string>;

/// The names and contents of the files next to the song.
Names contentsIn(const FakeDisk& disk)
{
    Names names;
    for (const fs::path& path : disk.filesIn(songs))
        names.push_back(textOf(path) + ": " + *disk.at(path));
    return names;
}

/// How many calls one save makes.
int callsOfSave(bool replaces, bool onStick = false)
{
    Rig rig(replaces, onStick);
    REQUIRE(rig.save());
    return rig.disk.calls();
}

/// Moves one of the two open notes into another folder, where its number says it is the newest.
fs::path separateNotesWithMisleadingNumbers(Rig& rig, bool laterNoteHasHighNumber = false)
{
    const fs::path second = fs::path("/") / "private" / "saves-two";
    REQUIRE(rig.disk.makeFolder(second) == DiskResult::done);
    const fs::path moved = laterNoteHasHighNumber ? notes / "save-2.note" : notes / "save-1.note";
    REQUIRE(rig.disk.rename(moved, second / "save-1000002.note") == DiskResult::done);
    return second;
}

/// Settles the notes in one folder, with the notes in the other folder in view.
std::optional<std::vector<SaveEnd>> settleBeside(FakeDisk& disk, const fs::path& folder, const fs::path& otherFolder)
{
    SafeSave saver(disk, folder);
    saver.otherNotes = [otherFolder] { return std::vector<fs::path>{otherFolder}; };
    return saver.settle();
}

/// Settles both folders in the chosen order, twice.
void settleBothTwice(FakeDisk& disk, const fs::path& second, bool otherFirst)
{
    for (int round = 0; round < 2; ++round)
        if (otherFirst) {
            REQUIRE(settleBeside(disk, second, notes));
            REQUIRE(settleBeside(disk, notes, second));
        } else {
            REQUIRE(settleBeside(disk, notes, second));
            REQUIRE(settleBeside(disk, second, notes));
        }
}

/// A to B in place with an open note, which the next save cannot read. Then B to A stopped between its renames.
void leaveTwoOpenNotesThatComeBack(Rig& rig)
{
    bool isSwapped = false;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (!isSwapped && kind == "look" && path == target && rig.disk.at(target) == newSong) {
            isSwapped = true;
            rig.disk.failEvery("read", "Song.rib", DiskResult::inUse);
        }
    };
    CHECK(!rig.save()->finished);
    REQUIRE(isSwapped);
    REQUIRE(rig.disk.at(rig.backup()) == oldSong);
    rig.disk.repair();
    rig.disk.failEvery("read", "save-1.note", DiskResult::inUse);

    FileToSave back = rig.file();
    back.write = [](const WriteBytes& write) { return write(std::as_bytes(std::span(oldSong))); };
    rig.disk.beforeCall = [](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && path == target)
            throw Stopped{};
    };
    CHECK(!rig.save(back));
    CHECK(!rig.disk.has(target));
    rig.disk.beforeCall = {};
    rig.disk.repair();
    rig.disk.killApp();
}

/// Both saves still have their temporary file, or neither has. Either way the two say nothing about the order.
void giveBothTemporaries(Rig& rig, bool theyAreThere)
{
    REQUIRE(!rig.temporary().empty());
    if (theyAreThere)
        rig.disk.put(noteFromText(rig.disk.at(notes / "save-1.note").value()).value().temporaryFile(), newSong);
    else
        rig.disk.takeAway(rig.temporary());
}

/// Settles both folders in the chosen order and tells the person where files stay. Nothing when the app was stopped.
std::optional<std::vector<fs::path>> settleBothAndTellUnlessStopped(Rig& rig, const fs::path& second, bool otherFirst)
{
    std::vector<fs::path> left;
    const auto settleOne = [&](const fs::path& folder, const fs::path& otherFolder) {
        const auto ends = settleBeside(rig.disk, folder, otherFolder);
        REQUIRE(ends);
        for (const SaveEnd& end : *ends) {
            left.insert(left.end(), end.leftThere.begin(), end.leftThere.end());
            rig.told(end);
        }
    };
    try {
        if (otherFirst) {
            settleOne(second, notes);
            settleOne(notes, second);
        } else {
            settleOne(notes, second);
            settleOne(second, notes);
        }
    } catch (const Stopped&) {
        return std::nullopt;
    }
    return left;
}

/// Settles both folders in the chosen order and tells the person where files stay.
std::vector<fs::path> settleBothAndTell(Rig& rig, const fs::path& second, bool otherFirst)
{
    const auto left = settleBothAndTellUnlessStopped(rig, second, otherFirst);
    REQUIRE(left);
    return *left;
}

/// How many calls settling both folders in the unknown order takes.
int callsOfUncertainSettling(bool otherFirst, bool laterNoteHasHighNumber)
{
    Rig rig(true);
    leaveTwoOpenNotesThatComeBack(rig);
    const fs::path second = separateNotesWithMisleadingNumbers(rig, laterNoteHasHighNumber);
    REQUIRE(!rig.temporary().empty());
    rig.disk.takeAway(rig.temporary());
    rig.disk.restart();
    static_cast<void>(settleBothAndTell(rig, second, otherFirst));
    return rig.disk.calls();
}

} // namespace

TEST_CASE("a first save and saving over a file leave the new file and nothing else")
{
    for (const bool replaces : {false, true}) {
        Rig rig(replaces);
        const auto end = rig.save();
        REQUIRE(end);
        CHECK(end->saved);
        CHECK(end->finished);
        CHECK(end->trouble == SaveTrouble::none);
        CHECK(end->file == target);
        CHECK(end->content == checksumOf(newSong));
        CHECK(end->leftThere.empty());
        CHECK(!rig.copyIsThere);
        CHECK(rig.disk.filesIn(songs).size() == 2);
        rig.checkSettled();
    }
}

TEST_CASE("only the file that the person agreed to replace is replaced")
{
    Rig rig(true);
    FileToSave file = rig.file();
    file.mayReplace = {};
    CHECK(rig.save(file)->trouble == SaveTrouble::nameIsTaken);
    file.mayReplace = {.known = checksumOf("another song")};
    CHECK(rig.save(file)->trouble == SaveTrouble::nameIsTaken);
    CHECK(rig.disk.at(target) == oldSong);
    CHECK(rig.disk.filesIn(songs).size() == 2);
    CHECK(rig.copyIsThere);

    file.mayReplace = {.known = checksumOf(oldSong), .agreed = checksumOf("another song")};
    CHECK(rig.save(file)->saved);
    rig.checkSettled();
}

TEST_CASE("the song's own file is written again when it is gone")
{
    Rig rig(false);
    FileToSave file = rig.file();
    file.mayReplace = {.known = checksumOf(oldSong)};
    CHECK(rig.save(file)->saved);
    rig.checkSettled();
}

TEST_CASE("nothing is written where a file cannot go")
{
    Rig rig(true);
    const auto troubleOf = [&](const fs::path& path) {
        FileToSave file = rig.file();
        file.target = path;
        const auto end = rig.save(file);
        CHECK(!end->saved);
        CHECK(!end->error.message.empty());
        CHECK(whyNotSave(rig.disk, path, 0)->trouble == end->trouble);
        CHECK(whyNotSave(rig.disk, path, 0)->error.message == end->error.message);
        return end->trouble;
    };
    CHECK(troubleOf(songs) == SaveTrouble::other);
    CHECK(troubleOf(fs::path("/") / "missing" / "Song.rib") == SaveTrouble::other);
    rig.disk.readOnly.insert(target);
    CHECK(troubleOf(target) == SaveTrouble::mayNotBeChanged);
    rig.disk.drivesThatCannotRename.insert(songs);
    CHECK(troubleOf(target) == SaveTrouble::driveIsNotSafe);
    CHECK(troubleOf(songs / "New.rib") == SaveTrouble::driveIsNotSafe);

    CHECK(rig.disk.filesIn(songs).size() == 2);
    CHECK(rig.disk.filesIn(notes).empty());
}

TEST_CASE("whether there is enough space is known before the work starts")
{
    Rig rig(false);
    CHECK(!whyNotSave(rig.disk, target, 1'000'000'000));
    rig.disk.space = 119'000'000;
    CHECK(!whyNotSave(rig.disk, target, 119'000'000));
    const auto problem = whyNotSave(rig.disk, target, 120'400'000);
    REQUIRE(problem);
    CHECK(problem->trouble == SaveTrouble::driveIsFull);
    CHECK(problem->error.message == "Not enough space on this drive. This export needs about 120 MB.");

    FileToSave file = rig.file();
    file.expectedBytes = 120'400'000;
    rig.disk.failEvery("write", ".saving", DiskResult::full);
    const auto end = rig.save(file);
    CHECK(end->trouble == SaveTrouble::driveIsFull);
    CHECK(end->error.message == problem->error.message);
    rig.checkSettled();
    CHECK(rig.temporary().empty());
}

TEST_CASE("stopped anywhere: the app is killed at any point of a save and of the start after it")
{
    for (const bool replaces : {false, true}) {
        const int calls = callsOfSave(replaces);
        for (int call = 1; call <= calls; ++call)
            for (const Moment moment : moments)
                // 0 stands for a start that is not stopped.
                for (int second = 0; second == 0 || second < 40; ++second) {
                    Rig rig(replaces);
                    rig.disk.stopAt(call, moment);
                    REQUIRE(!rig.save());
                    rig.checkNothingIsLost();
                    const bool wasChecked = rig.disk.filesIn(notes).size() == 1 &&
                                            rig.disk.at(rig.disk.filesIn(notes)[0])->find("\"checked\"") !=
                                                std::string::npos;
                    rig.disk.restart();
                    rig.disk.stopAt(second, moment);
                    const bool stoppedAgain = !rig.start();
                    if (stoppedAgain)
                        rig.checkNothingIsLost();
                    rig.startAgain();
                    CAPTURE(call);
                    CAPTURE(second);
                    rig.checkSettled();
                    // A cut line in the note counts as none, so only a complete one makes the file go for sure.
                    if (wasChecked && moment != Moment::during)
                        CHECK(rig.temporary().empty());
                    if (second > 0 && !stoppedAgain)
                        break;
                }
    }
}

TEST_CASE("another stick has the letter at the next start: the save waits for its own one")
{
    using Stick = std::map<fs::path, test::FakeFile>;
    struct Case {
        std::string songOnOther; ///< Under the same name. Empty for none.
        bool hadMark = true;     ///< If not, this is the first save in that home folder.
    };
    const std::vector<Case> cases{{""}, {strange}, {newSong}, {"", false}, {strange, false}, {newSong, false}};
    for (const Case& now : cases) {
        bool wasStopped = true;
        int waited = 0;
        for (int call = 1; wasStopped; ++call)
            for (const Moment moment : moments) {
                CAPTURE(now.songOnOther);
                CAPTURE(now.hadMark);
                CAPTURE(call);
                Rig rig(true);
                rig.home = songs;
                if (now.hadMark)
                    REQUIRE(!giveMark(rig.disk, songs).empty());
                rig.disk.restart();
                rig.disk.stopAt(call, moment);
                wasStopped = !rig.save();
                rig.disk.restart();
                const auto exchange = [&](const Stick& next) {
                    Stick last;
                    for (const fs::path& path : rig.disk.filesIn(songs)) {
                        last[path] = rig.disk.files.at(path);
                        rig.disk.takeAway(path);
                    }
                    rig.disk.files.insert(next.begin(), next.end());
                    return last;
                };
                const Stick first = exchange({});
                REQUIRE(!giveMark(rig.disk, songs).empty());
                if (!now.songOnOther.empty())
                    rig.disk.put(target, now.songOnOther);
                const Names second = contentsIn(rig.disk);
                rig.startAgain();
                CHECK(contentsIn(rig.disk) == second);
                waited += !rig.disk.filesIn(notes).empty();

                exchange(first);
                rig.startAgain();
                rig.checkSettled();
            }
        CHECK(waited > 20);
    }
}

TEST_CASE("a save on another stick does not hold up one on the stick that is there")
{
    Rig rig(true);
    rig.leaveTwoOpenNotes(); // Both are for the same file.
    const fs::path newest = notes / "save-2.note";
    SaveNote note = noteFromText(*rig.disk.at(newest)).value();
    REQUIRE(!giveMark(rig.disk, songs).empty());
    note.home = songs;
    note.mark = "of the other stick";
    rig.disk.put(newest, firstLine(note));
    for (const fs::path& file : {note.temporaryFile(), note.backupFile()})
        rig.disk.takeAway(file);
    rig.disk.restart();
    const auto ends = rig.start();
    REQUIRE(ends);
    REQUIRE(ends->size() == 2);
    CHECK(!ends->at(0).finished);
    CHECK(ends->at(0).leftThere == std::vector<fs::path>{note.temporaryFile(), note.backupFile()});
    CHECK(ends->at(1).finished);
    CHECK(rig.disk.at(target) == oldSong);
}

TEST_CASE("the mark of a home folder is gone, but a save that was stopped there is put right")
{
    Rig rig(true);
    REQUIRE(!giveMark(rig.disk, songs).empty());
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && path == target && !rig.disk.has(target))
            throw Stopped{};
    };
    REQUIRE(!rig.save());
    rig.disk.beforeCall = {};
    rig.disk.killApp();
    REQUIRE(!rig.disk.has(target));
    rig.disk.takeAway(noteIn(songs));
    rig.startAgain();
    rig.checkSettled();
    CHECK(rig.disk.at(target) == oldSong);
}

TEST_CASE("only the last line of a complete save is missing, and then the mark of the home folder is another one")
{
    Rig rig(false);
    rig.disk.driveNumbers[songs] = "1";
    REQUIRE(!giveMark(rig.disk, songs).empty());
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path&) {
        if (kind == "append" && rig.disk.has(target))
            throw Stopped{};
    };
    REQUIRE(!rig.save());
    rig.disk.beforeCall = {};
    rig.disk.killApp();
    REQUIRE(rig.disk.at(target) == newSong);
    SUBCASE("it is gone, and the next start finds that the save is complete")
    {
        rig.disk.takeAway(noteIn(songs));
    }
    SUBCASE("somebody has copied the home folder, and this one has a mark of its own now")
    {
        const std::string old = markOf(rig.disk, songs);
        REQUIRE(giveNewMark(rig.disk, songs, old) != old);
    }
    SUBCASE("it is gone, and the song is saved again before the next start")
    {
        rig.disk.takeAway(noteIn(songs));
        FileToSave again = rig.file();
        again.mayReplace.agreed = checksumOf(newSong);
        again.write = [](const WriteBytes& write) { return write(std::as_bytes(std::span(oldSong))); };
        const auto end = rig.save(again);
        REQUIRE(end);
        CHECK(end->finished);
        CHECK(rig.disk.at(target) == oldSong);
    }
    const auto ends = rig.start();
    REQUIRE(ends);
    for (const SaveEnd& end : *ends) {
        CHECK(end.saved);
        CHECK(end.finished);
        CHECK(end.leftThere.empty());
    }
    CHECK(rig.disk.filesIn(notes).empty());
}

TEST_CASE("an earlier save that ends with the next one is told by the next look")
{
    Rig rig(false);
    FileToSave again = rig.file();
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path&) {
        if (kind == "rename") // The song gets its name, and then nothing can be noted.
            rig.disk.failEvery("append", "save-", DiskResult::full);
    };
    const SaveEnd first = SafeSave(rig.disk, notes).save(again);
    rig.disk.beforeCall = {};
    rig.disk.repair();
    REQUIRE(rig.disk.at(target) == newSong);
    REQUIRE(!first.finished);
    again.mayReplace.agreed = checksumOf(newSong);
    SafeSave later(rig.disk, notes);
    const SaveEnd second = later.save(again);
    CHECK(second.finished);
    CHECK(second.number != first.number);
    const auto ends = later.settle();
    REQUIRE(ends);
    REQUIRE(ends->size() == 1);
    CHECK(ends->front().number == first.number);
    CHECK(ends->front().finished);
    CHECK(later.settle()->empty());
}

TEST_CASE("only the note of a save could not be removed, and then the song is saved again in a folder without its mark")
{
    bool hasNumber = true; // The drive.
    SUBCASE("on the same drive") {}
    SUBCASE("on a drive without a number: nobody can say whether it is the same one") { hasNumber = false; }
    Rig rig(true);
    if (hasNumber)
        rig.disk.driveNumbers[songs] = "1";
    REQUIRE(!giveMark(rig.disk, songs).empty());
    FileToSave again = rig.file();
    again.newestCopy = {};
    rig.disk.failEvery("remove", "save-", DiskResult::inUse);
    const SaveEnd first = SafeSave(rig.disk, notes).save(again);
    REQUIRE(first.saved);
    REQUIRE(!first.finished);
    REQUIRE(rig.backup().empty());
    rig.disk.repair();
    rig.disk.takeAway(noteIn(songs));

    again.mayReplace.agreed = checksumOf(newSong);
    again.write = [](const WriteBytes& write) { return write(std::as_bytes(std::span(strange))); };
    SafeSave later(rig.disk, notes);
    CHECK(later.save(again).finished);
    const auto ends = later.settle();
    REQUIRE(ends);
    REQUIRE(ends->size() == 1);
    CHECK(ends->front().number == first.number);
    CHECK(ends->front().saved);
    CHECK(ends->front().finished == hasNumber);
    CHECK(rig.disk.at(target) == strange);
    CHECK(rig.disk.filesIn(notes).empty() == hasNumber);
}

TEST_CASE("the note of a save has the mark of a home folder that is up to five folders above that of the song")
{
    fs::path folder = fs::path("/") / "home";
    for (int up = 0; up <= 6; ++up) {
        CAPTURE(up);
        FakeDisk disk;
        disk.folders = {fs::path("/"), fs::path("/") / "home", fs::path("/") / "private"};
        for (fs::path path = folder; path != path.root_path(); path = path.parent_path())
            disk.folders.insert(path);
        const std::string mark = giveMark(disk, fs::path("/") / "home");
        REQUIRE(!mark.empty());
        disk.beforeCall = [&](const std::string& kind, const fs::path&) {
            if (kind == "rename")
                throw Stopped{};
        };
        Rig rig(false);
        FileToSave file = rig.file();
        file.target = folder / "Song.rib";
        CHECK_THROWS_AS(static_cast<void>(SafeSave(disk, notes).save(file)), Stopped);
        disk.beforeCall = {};
        disk.killApp();
        REQUIRE(disk.filesIn(notes).size() == 1);
        const std::string text = *disk.at(disk.filesIn(notes).front());
        CHECK((text.find(mark) != std::string::npos) == (up <= 5));
        folder /= std::to_string(up);
    }
}

TEST_CASE("a save looks only a few folders up for its home folder, and never at the computer in the network itself")
{
    for (const char* folder : {"/songs/1/2/3", "/songs/1/2/3/4/5/6/7/8/9", "//server/share/Songs", "D:/", "/"}) {
        CAPTURE(folder);
        FakeDisk disk;
        const fs::path song = pathOf(folder) / "Song.rib";
        disk.folders = {fs::path("/"), fs::path("/") / "private"};
        for (fs::path path = song.parent_path(); path != path.root_path(); path = path.parent_path())
            disk.folders.insert(path);
        disk.folders.insert(song.root_path());
        std::vector<fs::path> looks;
        disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind == "look" && path.filename() == noteIn({}).filename())
                looks.push_back(path);
        };
        Rig rig(false);
        FileToSave file = rig.file();
        file.target = song;
        CHECK(SafeSave(disk, notes).save(file).saved);
        CHECK(!looks.empty());
        CHECK(looks.size() <= 6);
        const bool isInNetwork = textOf(song.root_name()).size() > 2; // Only on Windows.
        CHECK((!isInNetwork || std::ranges::find(looks, noteIn(song.root_path())) == looks.end()));
    }
}

namespace {

void checkEveryFailure(bool onStick)
{
    for (const bool replaces : {false, true}) {
        const int calls = callsOfSave(replaces, onStick);
        for (const DiskResult failure : failures)
            for (int call = 1; call <= calls + 10; ++call) {
                Rig rig(replaces, onStick);
                rig.disk.failFrom(call, failure);
                const auto end = rig.save();
                REQUIRE(end);
                CAPTURE(call);
                CAPTURE(rig.disk.call(std::min(call, rig.disk.calls())));
                CHECK((!end->saved || rig.disk.at(target) == newSong));
                CHECK((end->saved && end->finished) == end->error.message.empty());
                rig.checkNothingIsLost();
                for (int start = 1; start <= 2; ++start) {
                    REQUIRE(rig.start());
                    rig.checkNothingIsLost();
                }
                rig.disk.repair();
                rig.startAgain();
                rig.checkSettled();
            }
    }
}

} // namespace

TEST_CASE("a step fails: every call goes on failing until the third start")
{
    checkEveryFailure(false);
}

TEST_CASE("others at work: another program changes or deletes files after every stop")
{
    enum class What { own, temporary, backup };
    for (const bool replaces : {false, true}) {
        const int calls = callsOfSave(replaces);
        for (int call = 1; call <= calls; ++call)
            for (const Moment moment : moments)
                for (const What what : {What::own, What::temporary, What::backup})
                    for (const bool deletes : {false, true}) {
                        Rig rig(replaces);
                        rig.disk.stopAt(call, moment);
                        REQUIRE(!rig.save());
                        const fs::path path = what == What::own         ? target
                                              : what == What::temporary ? rig.temporary()
                                                                        : rig.backup();
                        if (path.empty())
                            continue;
                        const bool wasThere = rig.copyIsThere;
                        if (deletes)
                            rig.disk.takeAway(path);
                        else
                            rig.disk.put(path, strange);
                        rig.startAgain();
                        CAPTURE(call);

                        CHECK(rig.disk.at(other) == strange);
                        CHECK(rig.disk.filesIn(notes).empty());
                        CHECK((rig.copyIsThere || !wasThere || rig.disk.at(target) == newSong));
                        if (deletes)
                            continue;
                        const auto isTheirs = [&](const fs::path& each) { return each != other && rig.disk.at(each) == strange; };
                        const auto all = rig.disk.filesIn(songs);
                        CHECK(std::ranges::any_of(all, isTheirs));
                        for (const fs::path& each : all)
                            if (each != target && isTheirs(each))
                                CHECK(rig.wasReported(each));
                    }
    }
}

TEST_CASE("name taken at the last moment: a file that appears right before a rename stays")
{
    const std::string backupName = " backup";
    // Before the first rename in place of the old file, before it under the backup name, before the second one.
    struct Case {
        bool replaces;
        std::string renameTo;
        bool takesNewName;
    };
    for (const Case& each : {Case{true, backupName, false}, Case{true, backupName, true}, Case{true, "Song.rib", true},
                             Case{false, "Song.rib", true}}) {
        Rig rig(each.replaces);
        fs::path theirs;
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind != "rename" || !theirs.empty() || textOf(path.filename()).find(each.renameTo) == std::string::npos)
                return;
            theirs = each.takesNewName ? path : target;
            rig.disk.put(theirs, strange);
        };
        const auto end = rig.save();
        REQUIRE(end);
        CHECK(!end->saved);
        CHECK(end->finished);
        CHECK(end->trouble == SaveTrouble::nameIsTaken);
        CHECK(rig.disk.at(theirs) == strange);
        CHECK(rig.copyIsThere);
        CHECK(rig.temporary().empty());
        CHECK(rig.disk.filesIn(notes).empty());
        if (each.replaces && each.takesNewName) {
            const fs::path old = each.renameTo == backupName ? target : rig.backup();
            CHECK(rig.disk.at(old) == oldSong);
            CHECK(std::ranges::count(end->leftThere, old) == (old == target ? 0 : 1));
        }
    }
}

namespace {

/// A save over the old song was stopped, and then the old song and its backup are both gone.
struct OnlyTheNewFile : Rig {
    enum class Way {
        /// Some drives take the old name of a file away before they write the new one, such as a stick in FAT32 format.
        /// It was pulled out just when the old song got its backup name.
        stickPulledOut,
        /// The app was stopped between the two renames. Then somebody has deleted the backup, or renamed it.
        backupDeleted,
        backupRenamed
    };

    explicit OnlyTheNewFile(Way way = Way::stickPulledOut) : Rig(true)
    {
        disk.beforeCall = [way](const std::string& kind, const fs::path& path) {
            if (kind == "rename" && (way == Way::stickPulledOut || path == target))
                throw Stopped{};
        };
        CHECK(!save());
        disk.beforeCall = {};
        newFile = temporary();
        REQUIRE(disk.at(newFile) == newSong);
        if (way == Way::backupRenamed)
            disk.put(renamed, *disk.at(backup()));
        disk.takeAway(way == Way::stickPulledOut ? target : backup());
        REQUIRE(!disk.has(target));
        REQUIRE(backup().empty());
    }

    bool isWholeSomewhere() const { return disk.at(target) == newSong || disk.at(newFile) == newSong; }

    /// The new song has the name, and nothing else has changed.
    void checkSaved() const
    {
        CHECK(disk.at(target) == newSong);
        CHECK(!disk.has(newFile));
        CHECK(!copyIsThere);
        CHECK(disk.filesIn(notes).empty());
        CHECK(reported.empty());
    }

    const fs::path renamed = songs / "Renamed by hand.rib";
    fs::path newFile;
};

} // namespace

TEST_CASE("the song and its backup are gone after a stop: the only whole file gets the name of the song")
{
    using Way = OnlyTheNewFile::Way;
    for (const Way way : {Way::stickPulledOut, Way::backupDeleted, Way::backupRenamed}) {
        CAPTURE(static_cast<int>(way));
        OnlyTheNewFile rig(way);
        rig.startAgain();
        rig.checkSaved();
        CHECK(rig.disk.at(rig.renamed) == (way == Way::backupRenamed ? std::optional(oldSong) : std::nullopt));
        CHECK(rig.disk.filesIn(songs).size() == (way == Way::backupRenamed ? 3 : 2));
    }
}

TEST_CASE("the song and its backup are gone after a stop: a new file that is not whole stays, and the person hears where")
{
    for (const std::string& there : {newSong.substr(0, 10), strange, std::string()}) {
        OnlyTheNewFile rig;
        rig.disk.put(rig.newFile, there);
        rig.startAgain();
        CHECK(!rig.disk.has(target));
        CHECK(rig.disk.at(rig.newFile) == there);
        CHECK(rig.reported == std::vector{rig.newFile});
        CHECK(rig.copyIsThere);
        CHECK(rig.disk.filesIn(notes).empty());
    }
}

TEST_CASE("the song and its backup are gone after a stop: wherever the next start is stopped or fails, the only whole file stays")
{
    const int calls = [] {
        OnlyTheNewFile rig;
        rig.startAgain();
        return rig.disk.calls();
    }();
    for (int call = 1; call <= calls; ++call) {
        CAPTURE(call);
        for (const Moment moment : moments) {
            OnlyTheNewFile rig;
            rig.disk.restart();
            rig.disk.stopAt(call, moment);
            REQUIRE(!rig.start());
            CHECK(rig.isWholeSomewhere());
            rig.startAgain();
            rig.checkSaved();
        }
        for (const DiskResult failure : failures) {
            OnlyTheNewFile rig;
            rig.disk.restart();
            rig.disk.failFrom(call, failure);
            for (int start = 1; start <= 2; ++start) {
                REQUIRE(rig.start());
                CHECK(rig.isWholeSomewhere());
            }
            rig.disk.repair();
            rig.reported.clear(); // As long as the drive fails, the person hears where the file is.
            rig.startAgain();
            rig.checkSaved();
        }
    }
}

TEST_CASE("the song and its backup are gone after a stop: a file that takes the name just then stays, and so does the only whole one")
{
    OnlyTheNewFile rig;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && path == target)
            rig.disk.put(target, strange);
    };
    rig.startAgain();
    CHECK(rig.disk.at(target) == strange);
    CHECK(rig.disk.at(rig.newFile) == newSong);
    CHECK(rig.reported == std::vector{rig.newFile});
    CHECK(rig.copyIsThere);
    CHECK(rig.disk.filesIn(notes).empty());
}

TEST_CASE("the song and its backup are gone after a stop: the only whole file also stays when RibBit looks again "
          "before the person knows")
{
    for (const bool wasThereBefore : {true, false}) {
        CAPTURE(wasThereBefore);
        OnlyTheNewFile rig;
        rig.disk.restart();
        if (wasThereBefore) // Such as an older copy that somebody has put on the stick.
            rig.disk.put(target, strange);
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind == "rename" && path == target)
                rig.disk.put(target, strange);
        };
        SafeSave saver = rig.newRun();
        for (int look = 1; look <= 3; ++look) {
            const auto ends = saver.settle();
            REQUIRE(ends);
            REQUIRE(ends->size() == 1);
            CHECK(ends->front().finished);
            CHECK(!ends->front().saved);
            CHECK(ends->front().leftThere == std::vector{rig.newFile});
            CHECK(rig.disk.at(rig.newFile) == newSong);
            CHECK(rig.disk.at(target) == strange);
        }
        rig.startAgain(); // Here the person hears it.
        CHECK(rig.disk.at(rig.newFile) == newSong);
        CHECK(rig.copyIsThere);
        CHECK(rig.disk.filesIn(notes).empty());
    }
}

TEST_CASE("another program changes the old file while the new one is written: nothing is left, because the person is "
          "asked at once")
{
    Rig rig(true);
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path&) {
        if (kind == "read back")
            rig.disk.put(target, strange);
    };
    const auto end = rig.save();
    REQUIRE(end);
    CHECK(end->trouble == SaveTrouble::nameIsTaken);
    CHECK(end->finished);
    CHECK(end->leftThere.empty());
    CHECK(rig.disk.at(target) == strange);
    CHECK(rig.temporary().empty());
    CHECK(rig.copyIsThere);
    CHECK(rig.disk.filesIn(notes).empty());
}

TEST_CASE("the drive goes out at any call of a save, and its empty folder is still there: the save goes on when it is "
          "back")
{
    for (const bool onStick : {false, true})
        for (const bool replaces : {false, true}) {
            const int calls = callsOfSave(replaces, onStick);
            for (int call = 2; call <= calls; ++call) { // When it is out before the first one, no save begins.
                CAPTURE(onStick);
                CAPTURE(replaces);
                CAPTURE(call);
                Rig rig(replaces, onStick);
                rig.disk.driveNumbers = {{songs, "4711"}};
                rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
                    if (rig.disk.calls() + 1 == call)
                        rig.disk.takeOutOf(songs);
                };
                const auto end = rig.save();
                rig.disk.beforeCall = {};
                REQUIRE(end);
                if (!end->saved) {
                    CHECK(!end->finished);
                    CHECK(end->trouble == SaveTrouble::other); // And not that another program has changed the song.
                }
                const auto later = rig.start(); // As every ten seconds while the app runs.
                REQUIRE(later);
                CHECK(std::ranges::none_of(*later, &SaveEnd::finished));
                CHECK(rig.disk.filesIn(songs).empty());
                rig.disk.putBackIn(songs);
                rig.checkNothingIsLost();
                rig.reported.clear();
                rig.startAgain();
                rig.checkSettled();
            }
        }
}

TEST_CASE("the drive goes out at any call while a stopped save is settled, and its empty folder is still there: that "
          "goes on when it is back")
{
    for (const bool onStick : {false, true})
        for (const bool backupIsThere : {true, false}) {
            bool wasOut = true;
            for (int call = 1; wasOut; ++call) {
                CAPTURE(onStick);
                CAPTURE(backupIsThere);
                CAPTURE(call);
                Rig rig(true, onStick);
                rig.disk.driveNumbers = {{songs, "4711"}};
                rig.disk.beforeCall = [](const std::string& kind, const fs::path& path) {
                    if (kind == "rename" && path == target)
                        throw Stopped{};
                };
                REQUIRE(!rig.save());
                if (!backupIsThere)
                    rig.disk.takeAway(rig.backup());
                rig.disk.restart();
                rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
                    if (rig.disk.calls() + 1 == call)
                        rig.disk.takeOutOf(songs);
                };
                REQUIRE(rig.start());
                wasOut = rig.disk.calls() >= call;
                rig.disk.beforeCall = {};
                if (wasOut)
                    rig.disk.putBackIn(songs);
                rig.startAgain();
                rig.checkSettled();
                CHECK(rig.disk.at(target) == (backupIsThere ? oldSong : newSong));
                CHECK(rig.disk.filesIn(songs).size() == 2);
            }
        }
}

TEST_CASE("a stick: before the old song is put aside, the new one gets a name that a person can open, and nothing else "
          "is left")
{
    for (const bool replaces : {false, true}) {
        Rig rig(replaces, true);
        fs::path whole;
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind == "rename" && textOf(path.filename()).ends_with(" backup.rib"))
                whole = rig.whole();
        };
        const auto end = rig.save();
        REQUIRE(end);
        CHECK(end->saved);
        CHECK(end->finished);
        CHECK(whole.empty() != replaces); // A first save has nothing to put aside.
        CHECK(rig.disk.filesIn(songs).size() == 2);
        CHECK(!rig.copyIsThere);
        rig.checkSettled();
    }
}

TEST_CASE("a stick: the app is killed at any point of a save, also within a rename, and a whole song is there after "
          "the next start")
{
    for (const bool replaces : {false, true}) {
        const int calls = callsOfSave(replaces, true);
        for (int call = 1; call <= calls; ++call)
            for (const Moment moment : moments)
                for (int second = 0; second == 0 || second < 80; ++second) { // 0 as in the test for any other drive.
                    Rig rig(replaces, true);
                    CAPTURE(call);
                    CAPTURE(second);
                    rig.disk.stopAt(call, moment);
                    REQUIRE(!rig.save());
                    rig.checkNothingIsLost();
                    rig.disk.restart();
                    rig.disk.stopAt(second, moment);
                    const bool stoppedAgain = !rig.start();
                    // The start after that also has to rename the only whole file. When it is stopped within that as
                    // well, the recovery copy is what is left.
                    const bool wasInRename =
                        stoppedAgain && moment == Moment::during && rig.disk.call(second).starts_with("rename ");
                    if (stoppedAgain && !wasInRename)
                        rig.checkNothingIsLost();
                    rig.startAgain();
                    CHECK(rig.whole().empty());
                    if (wasInRename && !rig.disk.has(target)) {
                        CHECK(rig.copyIsThere);
                        CHECK(rig.disk.filesIn(notes).empty());
                    } else {
                        rig.checkSettled();
                        CHECK((!replaces || rig.disk.has(target)));
                    }
                    if (second > 0 && !stoppedAgain)
                        break;
                }
    }
}

TEST_CASE("a stick: every call goes on failing until the third start")
{
    checkEveryFailure(true);
}

TEST_CASE("a stick: it is taken out in the middle of a save, and the person hears that")
{
    const std::string sentence =
        "The drive was taken out during the save, so put it back and save again, or save somewhere else.";
    for (const bool onStick : {true, false})
        for (const char* step : {"make file", "write", "flush", "read back", "rename"}) {
            CAPTURE(step);
            Rig rig(true, onStick);
            rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
                if (kind == step && path.parent_path() == songs)
                    rig.disk.removedDrives = {songs};
            };
            const auto end = rig.save();
            REQUIRE(end);
            CHECK(!end->saved);
            CHECK(!end->finished);
            CHECK((end->error.message == sentence) == onStick);
            CHECK(rig.copyIsThere);
            rig.disk.beforeCall = {};
            rig.disk.removedDrives.clear();
            rig.startAgain();
            rig.checkSettled();
            CHECK(rig.disk.at(target) == oldSong);
        }
}

namespace {

/// A stick was pulled out within a rename of a save, and it has kept both names of that file.
struct BothNames : Rig {
    BothNames(bool withOldSong, int stoppedAt) : Rig(withOldSong, true)
    {
        disk.keepsBothNames = true;
        disk.stopAt(stoppedAt, Moment::during);
        REQUIRE(!save());
        disk.restart();
        for (const fs::path& one : disk.filesIn(songs))
            for (const fs::path& another : disk.filesIn(songs))
                if (one != another && disk.isSameFile(one, another) == true)
                    names.push_back(one);
    }

    /// Stops the first start at this call, if there is one, and says whether that has happened.
    bool startTwice(int stoppedAt, Moment moment)
    {
        disk.stopAt(stoppedAt, moment);
        const bool isStopped = !start();
        startAgain();
        return isStopped;
    }

    void checkEveryFileIsWhole() const
    {
        for (const fs::path& file : disk.filesIn(songs))
            CHECK((disk.at(file) == oldSong || disk.at(file) == newSong || disk.at(file) == strange));
    }

    std::vector<fs::path> names; ///< The two that lead to one file. None when no rename was under way.
};

/// Does this for each rename of a save.
void forEachRename(const std::function<void(bool replaces, int call)>& work)
{
    int renames = 0;
    for (const bool replaces : {false, true}) {
        const int calls = callsOfSave(replaces, true);
        for (int call = 1; call <= calls; ++call)
            if (BothNames(replaces, call).names.size() == 2) {
                CAPTURE(replaces);
                CAPTURE(call);
                work(replaces, call);
                ++renames;
            }
    }
    CHECK(renames == 4);
}

} // namespace

TEST_CASE("a stick keeps both names of a file: every file of the save stays as it is, and the person hears of them")
{
    forEachRename([](bool replaces, int call) {
        for (const Moment moment : moments)
            for (int second = 0; second == 0 || second < 80; ++second) {
                CAPTURE(second);
                BothNames rig(replaces, call);
                const auto before = contentsIn(rig.disk);
                const bool stoppedAgain = rig.startTwice(second, moment);
                rig.checkNothingIsLost();
                CHECK(contentsIn(rig.disk) == before);
                CHECK(rig.disk.filesIn(notes).empty());
                for (const fs::path& name : rig.disk.filesIn(songs))
                    CHECK((name == target || name == other || rig.wasReported(name)));
                if (second > 0 && !stoppedAgain)
                    break;
            }
    });
}

TEST_CASE("a stick keeps both names of a file: the message says so, and nothing more is written under either name")
{
    forEachRename([](bool replaces, int call) {
        BothNames rig(replaces, call);
        const auto ends = rig.start();
        REQUIRE(ends);
        REQUIRE(ends->size() == 1);
        CHECK(ends->front().finished);
        const std::string newest = rig.disk.at(target) == newSong ? "Song.rib" : textOf(rig.whole().filename());
        CHECK(ends->front().error.message ==
              "The drive was taken out in the middle of a save, and now two names on it lead to the same data. The "
              "newest version is " + newest + ". Save or copy it to your computer first, and then let Disk Utility "
              "check the drive.");

        const auto before = contentsIn(rig.disk);
        FileToSave next = rig.file();
        for (const fs::path& name : rig.names) {
            next.target = name;
            next.mayReplace.agreed = checksumOf(*rig.disk.at(name));
            const auto end = rig.save(next);
            REQUIRE(end);
            CHECK(!end->saved);
            CHECK(end->trouble == SaveTrouble::driveIsNotSafe);
            CHECK(end->error.message ==
                  "The drive was taken out in the middle of a save, and now two names on it lead to the same data. Save "
                  "on your computer instead, and then let Disk Utility check the drive.");
            CHECK(whyNotSave(rig.disk, name, 1).has_value());
        }
        CHECK(contentsIn(rig.disk) == before);

        next.target = songs / "Another name.rib";
        CHECK(rig.save(next)->saved);
        rig.checkEveryFileIsWhole();
    });
}

TEST_CASE("a stick kept both names of a file, and macOS has made one of them empty: the song has its name, and nothing "
          "else is left")
{
    forEachRename([](bool replaces, int call) {
        for (const bool toTheFirst : {true, false})
            for (const Moment moment : {Moment::before, Moment::after})
                for (int second = 0; second == 0 || second < 80; ++second) {
                    CAPTURE(toTheFirst);
                    CAPTURE(second);
                    BothNames rig(replaces, call);
                    rig.disk.giveDataToOneName(toTheFirst);
                    const bool stoppedAgain = rig.startTwice(second, moment);
                    rig.checkSettled();
                    rig.checkEveryFileIsWhole();
                    CHECK((rig.disk.has(target) || !replaces));
                    CHECK(rig.disk.filesIn(songs).size() == (rig.disk.has(target) ? 2U : 1U));
                    CHECK(rig.reported.empty());
                    if (second > 0 && !stoppedAgain)
                        break;
                }
    });
}

TEST_CASE("a stick kept both names of a file, and macOS makes one of them empty only after a start that nobody has "
          "answered: the song has its name, and the version that was called the newest is still there")
{
    forEachRename([](bool replaces, int call) {
        for (const bool toTheFirst : {true, false}) {
            CAPTURE(toTheFirst);
            BothNames rig(replaces, call);
            REQUIRE(rig.newRun().settle());
            CHECK(rig.copyIsThere);
            rig.checkNothingIsLost();
            rig.disk.restart();
            rig.disk.giveDataToOneName(toTheFirst);
            rig.startAgain();
            rig.checkSettled();
            rig.checkEveryFileIsWhole();
            const bool hasNewSong = rig.disk.at(target) == newSong;
            CHECK(rig.disk.has(target));
            CHECK(rig.disk.filesIn(songs).size() == (hasNewSong ? 2U : 3U));
            CHECK(rig.reported.size() == (hasNewSong ? 0U : 1U));
            for (const fs::path& file : rig.reported)
                CHECK(rig.disk.at(file) == newSong);
        }
    });
}

namespace {

/// What the note of a save says.
enum class Noted { whole, saved, replacedLater };

/// A stick with one letter for each name that a save can leave: the song's own, the two of the new file, and the
/// backup's. o is the old song, n the new one, e an empty file, s something else, and - nothing. Two capital letters
/// stand for two names of one file.
struct Stick : Rig {
    Stick(bool replaces, Noted noted) : Rig(replaces, true)
    {
        disk.keepsBothNames = true;
        SaveNote note;
        note.folder = songs;
        note.name = textOf(target.filename());
        note.temporary = textOf(names[1].filename());
        note.backup = textOf(names[3].filename());
        note.newestCopy = 7;
        if (replaces) {
            note.whole = textOf(names[2].filename());
            note.replaced = checksumOf(oldSong);
        }
        std::string text = firstLine(note) + checkedLine(checksumOf(newSong));
        if (noted != Noted::whole)
            text += savedLine();
        if (noted == Noted::replacedLater)
            text += mayGoLine();
        disk.folders.insert(notes);
        disk.put(notes / "save-1.note", text);
    }

    void lay(const std::string& state)
    {
        std::map<char, fs::path> shared;
        for (std::size_t i = 0; i < names.size(); ++i) {
            const char letter = state.at(i);
            disk.takeAway(names[i]);
            if (letter == '-')
                continue;
            if (const auto first = shared.find(letter); first != shared.end())
                disk.files[names[i]] = disk.files.at(first->second);
            else
                disk.put(names[i], contents.at(small(letter)));
            if (small(letter) != letter)
                shared[letter] = names[i];
        }
    }

    std::string state() const
    {
        std::string letters;
        for (const fs::path& name : names) {
            const auto isIt = [&](const auto& each) { return disk.at(name) == each.second; };
            const auto found = std::ranges::find_if(contents, isIt);
            const auto isSame = [&](const fs::path& other) {
                return other != name && disk.has(name) && disk.has(other) &&
                       disk.files.at(other).identity == disk.files.at(name).identity;
            };
            const char letter = !disk.has(name) ? '-' : found == contents.end() ? '?' : found->first;
            letters += std::ranges::any_of(names, isSame) ? static_cast<char>(letter - 'a' + 'A') : letter;
        }
        return letters;
    }

    static bool isDamaged(const std::string& state) { return std::ranges::any_of(state, isShared); }
    static bool isShared(char letter) { return small(letter) != letter; }

    /// Something else in the song's own file came after the save.
    const fs::path& newest(const std::string& state) const
    {
        for (const std::size_t i : {0U, 2U, 1U})
            if (small(state.at(i)) == 'n' || (i == 0 && small(state.at(i)) == 's'))
                return names[i];
        return names[0];
    }

    /// Whichever of two names for the same data somebody chooses, that file is not deleted, moved or renamed.
    void checkWhatMayGo()
    {
        const std::string before = state();
        for (std::size_t i = 0; i < names.size(); ++i) {
            if (before.at(i) == '-')
                continue;
            CAPTURE(i);
            const auto whyNot = whyItMustStay(disk, names[i]);
            const RenameEnd moved = newRun().rename(names[i], songs / "Another name.rib", std::nullopt);
            CHECK(whyNot.has_value() == isShared(before.at(i)));
            CHECK(!moved.renamed);
            if (whyNot) {
                CHECK(whyNot->trouble == SaveTrouble::dataHasTwoNames);
                CHECK(moved.trouble == SaveTrouble::dataHasTwoNames);
                CHECK(moved.error.message == whyNot->error.message);
            }
        }
        CHECK(state() == before);
    }

    void checkEverythingIsNamed() const
    {
        for (std::size_t i = 1; i < names.size(); ++i)
            CHECK((!disk.has(names[i]) || wasReported(names[i])));
        CHECK(disk.filesIn(notes).empty());
    }

    static char small(char letter)
    {
        return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
    }

    const std::vector<fs::path> names{target, songs / "Song x.saving", songs / "Song x new.rib",
                                      songs / "Song x backup.rib"};
    const std::map<char, std::string> contents{{'o', oldSong}, {'n', newSong}, {'e', ""}, {'s', strange}};
};

struct StickRow {
    bool replaces;
    Noted noted;
    std::string before;
    std::string afterFirstStart;
    bool isAnswered = true;     ///< Then the note is gone, and the second start does nothing.
    std::string repaired = {};  ///< What macOS has made of the stick before the second start. Empty for nothing.
    std::string atEnd = {};     ///< Empty when the second start changes nothing.
};

const std::vector<StickRow>& stickTable()
{
    constexpr bool first = false; // Under a name that was free.
    constexpr bool over = true;   // Over the old song.
    constexpr bool answered = true;
    constexpr bool notAnswered = false;
    using enum Noted;
    static const std::vector<StickRow> rows{
        {first, whole, "-n--", "n---"},
        {first, whole, "n---", "n---"},
        {first, whole, "en--", "n---"},
        {first, whole, "ne--", "n---"},
        {first, whole, "sn--", "sn--"},
        {first, whole, "-s--", "-s--"},
        {first, whole, "----", "----"},
        {first, whole, "NN--", "NN--", notAnswered},
        {first, whole, "NN--", "NN--", notAnswered, "en--", "n---"}, // From this one, the song was lost.
        {first, whole, "NN--", "NN--", notAnswered, "ne--", "n---"},
        {first, whole, "NN--", "NN--", answered, "en--", "en--"},
        {first, whole, "NN--", "NN--", answered, "ne--", "ne--"},

        {first, saved, "-n--", "n---"},
        {first, saved, "n---", "n---"},
        {first, saved, "en--", "n---"},
        {first, saved, "sn--", "sn--"},
        {first, saved, "e---", "e---"},
        {first, saved, "----", "----"},
        {first, saved, "NN--", "NN--", notAnswered, "en--", "n---"},
        {first, saved, "NN--", "NN--", notAnswered, "ne--", "n---"},

        {over, whole, "on--", "o---"},
        {over, whole, "o-n-", "o---"},
        {over, whole, "o---", "o---"},
        {over, whole, "--no", "o---"},
        {over, whole, "---o", "o---"},
        {over, whole, "n--o", "n---"},
        {over, whole, "n-eo", "n---"},
        {over, whole, "e-no", "o---"},
        {over, whole, "--n-", "n---"}, // The old song has lost both of its names.
        {over, whole, "e-n-", "n---"},
        {over, whole, "s-n-", "s-n-"},
        {over, whole, "s-no", "s-no"},
        {over, whole, "--ns", "s-n-"}, // Something has changed the backup.
        {over, whole, "oNN-", "oNN-", notAnswered, "oen-", "o-n-"},
        {over, whole, "oNN-", "oNN-", notAnswered, "one-", "on--"},
        {over, whole, "oNN-", "oNN-", answered, "oen-", "oen-"},
        {over, whole, "sNN-", "sNN-", notAnswered}, // Something has changed the song since then.
        {over, whole, "O-nO", "O-nO", notAnswered}, // Here the new song went, and nobody heard of it.
        {over, whole, "O-nO", "O-nO", notAnswered, "e-no", "o-n-"},
        {over, whole, "O-nO", "O-nO", notAnswered, "o-ne", "o-n-"},
        {over, whole, "O-nO", "O-nO", answered, "e-no", "e-no"},
        {over, whole, "N-No", "N-No", notAnswered},
        {over, whole, "N-No", "N-No", notAnswered, "e-no", "o-n-"},
        {over, whole, "N-No", "N-No", notAnswered, "n-eo", "n---"},
        {over, whole, "N-No", "N-No", answered, "e-no", "e-no"},

        {over, saved, "n--o", "n---"},
        {over, saved, "---o", "---o"},
        {over, saved, "e--o", "e--o"},
        {over, saved, "s--o", "s--o"},
        {over, saved, "o--o", "o---"},
        {over, saved, "s-no", "s-no"},
        {over, saved, "e-n-", "n---"},
        {over, saved, "N-No", "N-No", notAnswered, "e-no", "o-n-"},
        {over, saved, "N-No", "N-No", notAnswered, "n-eo", "n---"},
        {over, saved, "N-N-", "N-N-", notAnswered, "e-n-", "n---"},

        {first, replacedLater, "sn--", "s---"},
        {first, replacedLater, "-n--", "----"},
        {over, replacedLater, "s-no", "s---"},
        {over, replacedLater, "---o", "----"},
    };
    return rows;
}

} // namespace

TEST_CASE("a stick: a file of a save goes only while the whole song has its own name in another file, for every state")
{
    for (const StickRow& row : stickTable()) {
        CAPTURE(row.replaces);
        CAPTURE(static_cast<int>(row.noted));
        CAPTURE(row.before);
        CAPTURE(row.isAnswered);
        CAPTURE(row.repaired);
        Stick stick(row.replaces, row.noted);
        stick.lay(row.before);
        REQUIRE(stick.state() == row.before);
        const auto ends = stick.newRun().settle();
        REQUIRE(ends);
        REQUIRE(ends->size() == 1);
        CHECK(ends->front().finished);
        CHECK(stick.state() == row.afterFirstStart);
        if (Stick::isDamaged(row.before)) {
            CHECK(row.afterFirstStart == row.before);
            CHECK(!ends->front().saved);
            const std::string newest = textOf(stick.newest(row.before).filename());
            CHECK(ends->front().error.message.find("The newest version is " + newest + ". ") != std::string::npos);
        }
        stick.checkWhatMayGo();
        const bool canGo = row.noted == Noted::replacedLater;
        CHECK(stick.copyIsThere == (!canGo && row.afterFirstStart.front() != 'n'));
        if (row.isAnswered) {
            stick.told(ends->front());
            stick.checkEverythingIsNamed();
        }

        stick.disk.restart();
        if (!row.repaired.empty())
            stick.lay(row.repaired);
        stick.startAgain();
        const std::string atEnd = row.atEnd.empty() ? row.afterFirstStart : row.atEnd;
        CHECK(stick.state() == atEnd);
        CHECK((stick.copyIsThere || canGo || atEnd.front() == 'n'));
        if (!row.isAnswered)
            CHECK(stick.copyIsThere == (atEnd.front() != 'n'));
        stick.checkEverythingIsNamed();
    }
}

TEST_CASE("a stick: wherever a start is stopped, the one after it leaves the same, for every state")
{
    for (const StickRow& row : stickTable())
        for (const Moment moment : {Moment::before, Moment::after}) {
            bool isStopped = true;
            for (int call = 1; isStopped; ++call) {
                CAPTURE(row.replaces);
                CAPTURE(static_cast<int>(row.noted));
                CAPTURE(row.before);
                CAPTURE(call);
                Stick stick(row.replaces, row.noted);
                stick.lay(row.before);
                stick.disk.stopAt(call, moment);
                isStopped = !stick.start();
                stick.startAgain();
                CHECK(stick.state() == row.afterFirstStart);
                CHECK(stick.copyIsThere == (row.noted != Noted::replacedLater && row.afterFirstStart.front() != 'n'));
                stick.checkEverythingIsNamed();
            }
        }
}

TEST_CASE("a stick: a name from another save leads to the data of the song, so this save does not count as over")
{
    Stick stick(true, Noted::whole);
    stick.lay("n--o");
    const fs::path fromOther = songs / "Song y new.rib";
    stick.disk.files[fromOther] = stick.disk.files.at(target);
    const auto ends = stick.start();
    REQUIRE(ends);
    REQUIRE(ends->size() == 1);
    CHECK(ends->front().finished);
    CHECK(!ends->front().saved);
    CHECK(ends->front().leftThere == std::vector{fromOther});
    CHECK(stick.state() == "n---");
    CHECK(stick.disk.at(fromOther) == newSong);
    CHECK(stick.copyIsThere);
}

TEST_CASE("a stick: somebody gives up a save whose song has two names, and its recovery copy stays")
{
    Stick stick(true, Noted::saved);
    stick.lay("N-N-");
    const auto end = stick.newRun().giveUp({.note = notes / "save-1.note", .number = 1});
    REQUIRE(end);
    CHECK(!end->saved);
    CHECK(stick.copyIsThere);
    CHECK(stick.state() == "N-N-");
}

TEST_CASE("a stick: empty files with one number are no two names for the same data in a save either")
{
    Stick stick(true, Noted::whole);
    stick.disk.emptyFilesHaveOneNumber = true;
    stick.lay("e-ne");
    REQUIRE(stick.disk.isSameFile(target, stick.names[3]) == true);
    REQUIRE(stick.start());
    CHECK(stick.state() == "n---");
}

TEST_CASE("a stick: an empty file never counts as a second name")
{
    Rig rig(true, true);
    rig.disk.emptyFilesHaveOneNumber = true;
    const fs::path alsoEmpty = songs / "Also empty.rib";
    rig.disk.put(target, "");
    rig.disk.put(alsoEmpty, "");
    REQUIRE(rig.disk.isSameFile(target, alsoEmpty) == true);
    CHECK(!whyItMustStay(rig.disk, target));
    CHECK(!whyNotSave(rig.disk, target, 1));
    const auto end = rig.save();
    REQUIRE(end);
    CHECK(end->saved);
    CHECK(end->finished);
    CHECK(end->leftThere.empty());
    CHECK(rig.disk.at(target) == newSong);
    CHECK(rig.disk.at(alsoEmpty) == "");
    CHECK(rig.disk.filesIn(songs).size() == 3);
}

TEST_CASE("a stick: the song's name is empty after a repair, and so was the file that the save replaced: the new one stays")
{
    Rig rig(true, true);
    rig.disk.put(target, "");
    rig.disk.beforeCall = [](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && path == target)
            throw Stopped{};
    };
    REQUIRE(!rig.save());
    rig.disk.beforeCall = {};
    rig.disk.put(target, "");
    const fs::path newFile = rig.whole();
    rig.startAgain();
    CHECK(rig.disk.at(newFile) == newSong);
    CHECK(rig.wasReported(newFile));
    CHECK(rig.copyIsThere);
}

TEST_CASE("a stick is out and back within the last rename of a save, with both names: the answer says what to do")
{
    Rig rig(true, true);
    rig.disk.keepsBothNames = true;
    rig.disk.beforeCall = [&rig](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && path == target)
            rig.disk.files[target] = rig.disk.files.at(rig.whole());
    };
    const auto end = rig.save();
    rig.disk.beforeCall = {};
    REQUIRE(end);
    CHECK(!end->saved);
    CHECK(end->finished);
    CHECK(end->trouble == SaveTrouble::dataHasTwoNames);
    CHECK(end->error.message.find("The newest version is Song.rib. ") != std::string::npos);
    CHECK(rig.disk.at(target) == newSong);
    CHECK(rig.disk.at(rig.whole()) == newSong);
    CHECK(rig.disk.at(rig.backup()) == oldSong);
    CHECK(rig.copyIsThere);
}

TEST_CASE("another name leads to the same data: the file must stay, and that can only be so on a stick")
{
    Rig rig(true, true);
    rig.disk.keepsBothNames = true;
    const fs::path second = songs / "Song x new.rib";
    rig.disk.files[second] = rig.disk.files.at(target);
    for (const fs::path& name : {target, second}) {
        const auto whyNot = whyItMustStay(rig.disk, name);
        REQUIRE(whyNot);
        CHECK(whyNot->trouble == SaveTrouble::dataHasTwoNames);
        CHECK(whyNot->error.message ==
              "The drive was taken out in the middle of a save, and now two names on it lead to the same data. The file "
              "is still whole, but deleting, moving or renaming one of them would damage it. Save or copy it to your "
              "computer first, and then let Disk Utility check the drive.");
    }
    CHECK(!whyItMustStay(rig.disk, other));

    const fs::path link = songs / "Link.rib";
    rig.disk.links[link] = target;
    CHECK(!whyItMustStay(rig.disk, link));

    rig.disk.failEvery("list", "", DiskResult::notAllowed);
    CHECK(whyItMustStay(rig.disk, target)->reason == DiskResult::unreachable);
    rig.disk.repair();

    rig.disk.drivesThatRenameInSteps.clear(); // There, a file can have two names, and one of them can go.
    CHECK(!whyItMustStay(rig.disk, target));
    rig.disk.drivesThatCannotRename = {songs};
    CHECK(!whyItMustStay(rig.disk, target));
}

TEST_CASE("a stick: an empty file that somebody else has made keeps its name")
{
    SUBCASE("without a save before")
    {
        Rig rig(false, true);
        rig.disk.put(target, "");
        CHECK(rig.save()->trouble == SaveTrouble::nameIsTaken);
        CHECK(rig.disk.at(target) == "");
    }
    SUBCASE("after a save that was stopped before its new file was whole")
    {
        Rig rig(false, true);
        rig.disk.beforeCall = [](const std::string& kind, const fs::path&) {
            if (kind == "read back")
                throw Stopped{};
        };
        CHECK(!rig.save());
        rig.disk.beforeCall = {};
        rig.disk.put(target, "");
        rig.startAgain();
        CHECK(rig.disk.at(target) == "");
    }
    SUBCASE("after a complete save that could not tidy up")
    {
        Rig rig(true, true);
        rig.disk.failEvery("remove", " backup", DiskResult::inUse);
        CHECK(!rig.save()->finished);
        rig.disk.repair();
        const fs::path backup = rig.backup();
        rig.disk.put(target, "");
        rig.startAgain();
        CHECK(rig.disk.at(target) == "");
        CHECK(rig.disk.at(backup) == oldSong);
        CHECK(rig.wasReported(backup));
    }
}

TEST_CASE("a stick: the new file of a save is told from a song by the note, and only as long as there is one")
{
    Rig rig(true, true);
    rig.disk.beforeCall = [](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && path == target)
            throw Stopped{};
    };
    REQUIRE(!rig.save());
    rig.disk.beforeCall = {};
    rig.disk.restart();
    const fs::path newFile = rig.whole();
    REQUIRE(rig.disk.at(newFile) == newSong);
    const fs::path theirs = songs / "Something new.rib";
    rig.disk.put(theirs, strange);
    const std::vector<fs::path> folders{fs::path("/") / "none", notes};
    const auto isOfSave = [&](const fs::path& file) { return isNewFileOfSave(rig.disk, folders, file); };
    CHECK(isOfSave(newFile));
    CHECK(!isOfSave(theirs));
    CHECK(!isOfSave(rig.backup())); // The old song. It is shown, because it can be opened.
    CHECK(!isOfSave(target));
    CHECK(!isNewFileOfSave(rig.disk, {}, newFile));

    REQUIRE(rig.start());
    rig.disk.put(newFile, newSong); // Somebody has copied it before.
    CHECK(!isOfSave(newFile));
}

TEST_CASE("temporary file without a checksum: it stays, whoever it belongs to")
{
    for (const bool replaced : {false, true}) {
        Rig rig(false);
        const int calls = callsOfSave(false);
        int call = 1;
        for (; call <= calls; ++call) {
            Rig trial(false);
            trial.disk.stopAt(call, Moment::before);
            REQUIRE(!trial.save());
            if (trial.disk.call(call).starts_with("append"))
                break;
        }
        rig.disk.stopAt(call, Moment::before);
        REQUIRE(!rig.save());
        const fs::path left = rig.temporary();
        REQUIRE(rig.disk.at(left) == newSong);
        if (replaced)
            rig.disk.put(left, strange);
        rig.startAgain();
        CHECK(rig.disk.at(left) == (replaced ? strange : newSong));
        CHECK(rig.wasReported(left));
        CHECK(rig.copyIsThere);
        CHECK(rig.disk.filesIn(notes).empty());
    }
}

TEST_CASE("cancel: nothing new is left, and the older file is unchanged")
{
    // The first two while it is written, the third while it is read back.
    for (int cancelAt = 1; cancelAt <= 4; ++cancelAt)
        for (const bool somebodyElse : {false, true}) {
            Rig rig(true);
            FileToSave file = rig.file();
            int asked = 0;
            fs::path theirs;
            file.shouldCancel = [&] { return ++asked >= cancelAt; };
            rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
                if (somebodyElse && kind == "discard") {
                    theirs = path;
                    rig.disk.put(path, strange);
                }
            };
            const auto end = rig.save(file);
            CHECK(end->trouble == SaveTrouble::cancelled);
            CHECK(end->error.kind == ErrorKind::cancelled);
            CHECK(end->finished);
            CHECK(rig.disk.at(target) == oldSong);
            CHECK(rig.copyIsThere);
            CHECK(rig.disk.at(theirs) == (somebodyElse ? std::optional(strange) : std::nullopt));
            CHECK(end->leftThere == (somebodyElse ? std::vector{theirs} : std::vector<fs::path>{}));
            CHECK(rig.disk.filesIn(songs).size() == (somebodyElse ? 3 : 2));
        }
}

TEST_CASE("an error while a file is made reaches the person, and nothing of it stays")
{
    Rig rig(true);
    FileToSave file = rig.file();
    file.write = [](const WriteBytes& write) -> Status {
        static_cast<void>(write(std::as_bytes(std::span(newSong))));
        return Error{ErrorKind::cannotWrite, "Making the MP3 failed. Try WAV."};
    };
    const auto end = rig.save(file);
    CHECK(end->trouble == SaveTrouble::other);
    CHECK(end->error.message == "Making the MP3 failed. Try WAV.");
    CHECK(rig.disk.at(target) == oldSong);
    CHECK(rig.disk.filesIn(songs).size() == 2);
}

TEST_CASE("a drive that changes what was written is noticed")
{
    Rig rig(true);
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "read back" && textOf(path).ends_with(".saving"))
            rig.disk.files[path].contents[3] = '#';
    };
    const auto end = rig.save();
    CHECK(!end->saved);
    CHECK(end->error.message == "The drive did not keep the file as it was written.");
    CHECK(rig.disk.at(target) == oldSong);
    CHECK(rig.temporary().empty());
}

TEST_CASE("two open notes for one file: the older one waits, so that it cannot bring back a song from before")
{
    Rig rig(true);
    rig.leaveTwoOpenNotes();
    rig.disk.failEvery("rename", "Song.rib", DiskResult::inUse);
    const auto ends = rig.start();
    REQUIRE(ends->size() == 2);
    CHECK((*ends)[0].number == 2);
    CHECK(!(*ends)[0].finished);
    CHECK(!(*ends)[1].finished);
    CHECK(!rig.disk.has(target));

    rig.disk.repair();
    rig.startAgain();
    CHECK(rig.disk.at(target) == newSong);
    CHECK(rig.disk.filesIn(notes).empty());
    CHECK(rig.disk.filesIn(songs).size() == 2);
}

TEST_CASE("two open notes for one file, and only the newer one cannot be read: the older one waits")
{
    Rig rig(true);
    rig.leaveTwoOpenNotes();
    rig.disk.failEvery("read", "save-2.note", DiskResult::inUse);
    REQUIRE(rig.start());
    CHECK(!rig.disk.has(target));

    rig.disk.repair();
    rig.startAgain();
    CHECK(rig.disk.at(target) == newSong);
    CHECK(rig.disk.filesIn(notes).empty());
    CHECK(rig.disk.filesIn(songs).size() == 2);
}

TEST_CASE("two open notes in two folders with misleading numbers: the content from right before comes back")
{
    for (const bool otherFirst : {false, true}) {
        CAPTURE(otherFirst);
        Rig rig(true);
        rig.leaveTwoOpenNotes();
        const fs::path second = separateNotesWithMisleadingNumbers(rig);
        settleBothTwice(rig.disk, second, otherFirst);
        CHECK(rig.disk.at(target) == newSong);
        CHECK(rig.backup().empty());
        CHECK(rig.temporary().empty());
        CHECK(rig.disk.filesIn(notes).empty());
        CHECK(rig.disk.filesIn(second).empty());
    }
}

/// What is left of the old file cannot be deleted. Somebody deletes the song in Explorer and then presses Give up.
TEST_CASE("somebody gives up tidying up after a save, and the song is gone: the recovery copy stays")
{
    Rig rig(true);
    rig.disk.failEvery("remove", " backup", DiskResult::inUse);
    const auto end = rig.save();
    REQUIRE(end);
    REQUIRE(end->saved);
    REQUIRE(!end->finished);
    REQUIRE(rig.copyIsThere);
    rig.disk.takeAway(target);
    static_cast<void>(rig.newRun().giveUp(*end));
    CHECK(rig.copyIsThere);
}

TEST_CASE("the newer of two open notes says that its save is done, but its new file is still beside: the content from "
          "right before comes back")
{
    for (const bool otherFirst : {false, true}) {
        CAPTURE(otherFirst);
        Rig rig(true);
        rig.leaveTwoOpenNotes();
        const fs::path newer = notes / "save-2.note";
        rig.disk.put(newer, rig.disk.at(newer).value() + savedLine());
        const fs::path second = separateNotesWithMisleadingNumbers(rig);
        REQUIRE(rig.disk.has(rig.temporary()));
        settleBothTwice(rig.disk, second, otherFirst);
        CHECK(rig.disk.at(target) == newSong);
        CHECK(rig.backup().empty());
        CHECK(rig.temporary().empty());
        CHECK(rig.disk.filesIn(notes).empty());
        CHECK(rig.disk.filesIn(second).empty());
    }
}

TEST_CASE("two open notes in two folders with misleading numbers and no temporary file: the checksums decide")
{
    for (const bool otherFirst : {false, true}) {
        CAPTURE(otherFirst);
        Rig rig(true);
        rig.leaveTwoOpenNotes();
        const fs::path second = separateNotesWithMisleadingNumbers(rig);
        const fs::path temporary = rig.temporary();
        REQUIRE(!temporary.empty());
        rig.disk.takeAway(temporary);
        settleBothTwice(rig.disk, second, otherFirst);
        CHECK(rig.disk.at(target) == newSong);
        CHECK(rig.backup().empty());
        CHECK(rig.temporary().empty());
        CHECK(rig.disk.filesIn(notes).empty());
        CHECK(rig.disk.filesIn(second).empty());
    }
}

TEST_CASE("two open notes in two folders with misleading numbers and contents that come back: the newer content comes back")
{
    for (const bool otherFirst : {false, true}) {
        CAPTURE(otherFirst);
        Rig rig(true);
        leaveTwoOpenNotesThatComeBack(rig);
        const fs::path second = separateNotesWithMisleadingNumbers(rig);
        settleBothTwice(rig.disk, second, otherFirst);
        CHECK(rig.disk.at(target) == newSong);
        CHECK(rig.backup().empty());
        CHECK(rig.temporary().empty());
        CHECK(rig.disk.filesIn(notes).empty());
        CHECK(rig.disk.filesIn(second).empty());
    }
}

TEST_CASE("two open notes with contents that come back and misleading numbers, temporary files or not: neither backup is deleted")
{
    // Each of the two notes gets the high number once.
    const auto check = [](bool laterNoteHasHighNumber, bool otherFirst, bool withTemporaries) {
        CAPTURE(laterNoteHasHighNumber);
        CAPTURE(otherFirst);
        CAPTURE(withTemporaries);
        Rig rig(true);
        leaveTwoOpenNotesThatComeBack(rig);
        giveBothTemporaries(rig, withTemporaries);
        const fs::path second = separateNotesWithMisleadingNumbers(rig, laterNoteHasHighNumber);

        std::vector<fs::path> left;
        for (int round = 0; round < 2; ++round) {
            const std::vector<fs::path> named = settleBothAndTell(rig, second, otherFirst);
            left.insert(left.end(), named.begin(), named.end());
        }
        const auto own = rig.disk.at(target);
        REQUIRE(own);
        CHECK(*own == (laterNoteHasHighNumber ? newSong : oldSong));
        const std::string otherContent = *own == oldSong ? newSong : oldSong;
        std::vector<fs::path> others;
        for (const fs::path& path : rig.disk.filesIn(songs))
            if (path != target && rig.disk.at(path) == otherContent)
                others.push_back(path);
        REQUIRE(others.size() == 1);
        CHECK(textOf(others[0].filename()).find(" backup 2") != std::string::npos);
        CHECK(std::ranges::count(left, others[0]) == 1);
        CHECK(rig.disk.filesIn(songs).size() == 3);

        std::map<fs::path, std::string> before;
        for (const auto& [path, file] : rig.disk.files)
            before[path] = file.contents;
        for (int round = 0; round < 2; ++round) {
            const std::vector<fs::path> named = settleBothAndTell(rig, second, otherFirst);
            CHECK(named.empty());
        }
        std::map<fs::path, std::string> after;
        for (const auto& [path, file] : rig.disk.files)
            after[path] = file.contents;
        CHECK(after == before);
    };
    for (const bool laterNoteHasHighNumber : {false, true})
        for (const bool otherFirst : {false, true})
            for (const bool withTemporaries : {false, true})
                check(laterNoteHasHighNumber, otherFirst, withTemporaries);
}

TEST_CASE("nobody knows which of two versions is newer: every start says so until the person was told")
{
    const auto check = [](bool withTemporaries) {
        CAPTURE(withTemporaries);
        Rig rig(true);
        leaveTwoOpenNotesThatComeBack(rig);
        giveBothTemporaries(rig, withTemporaries);
        const fs::path second = separateNotesWithMisleadingNumbers(rig, true);
        settleBothTwice(rig.disk, second, false);

        std::vector<SaveEnd> left;
        for (const auto& [folder, otherFolder] : {std::pair{notes, second}, std::pair{second, notes}}) {
            const auto ends = settleBeside(rig.disk, folder, otherFolder);
            REQUIRE(ends);
            left.insert(left.end(), ends->begin(), ends->end());
        }
        REQUIRE(left.size() == 1);
        CHECK(left[0].finished);
        CHECK(left[0].file == target);
        REQUIRE(left[0].leftThere.size() == 1);
        CHECK(rig.disk.at(left[0].leftThere[0]) != rig.disk.at(target));
        CHECK(left[0].error.message ==
              "The app was stopped while it saved this file, and another version of it is still there under another "
              "name. The app cannot tell which one is newer. Compare both before you delete one.");
    };
    check(false);
    check(true);
}

TEST_CASE("two open notes with contents that come back, misleading numbers and no temporary file: a kill at any step keeps both backups")
{
    for (const bool laterNoteHasHighNumber : {false, true})
        for (const bool otherFirst : {false, true}) {
            const int calls = callsOfUncertainSettling(otherFirst, laterNoteHasHighNumber);
            for (int call = 1; call <= calls; ++call)
                for (const Moment moment : moments) {
                    CAPTURE(laterNoteHasHighNumber);
                    CAPTURE(otherFirst);
                    CAPTURE(call);
                    CAPTURE(moment);
                    Rig rig(true);
                    leaveTwoOpenNotesThatComeBack(rig);
                    const fs::path second = separateNotesWithMisleadingNumbers(rig, laterNoteHasHighNumber);
                    REQUIRE(!rig.temporary().empty());
                    rig.disk.takeAway(rig.temporary());
                    rig.disk.restart();
                    rig.disk.stopAt(call, moment);
                    bool stopped = false;
                    for (int round = 0; round < 3; ++round) {
                        if (settleBothAndTellUnlessStopped(rig, second, otherFirst))
                            continue;
                        stopped = true;
                        rig.disk.restart();
                        rig.disk.killApp();
                    }
                    CHECK(stopped);
                    const auto own = rig.disk.at(target);
                    REQUIRE(own);
                    CHECK(*own == (laterNoteHasHighNumber ? newSong : oldSong));
                    const std::string otherContent = *own == oldSong ? newSong : oldSong;
                    std::vector<fs::path> others;
                    for (const fs::path& path : rig.disk.filesIn(songs))
                        if (path != target && rig.disk.at(path) == otherContent)
                            others.push_back(path);
                    REQUIRE(others.size() == 1);
                    CHECK(rig.wasReported(others[0]));
                }
        }
}

TEST_CASE("two open notes with contents that come back and no temporary file: a failed keep or look is tried again and deletes neither backup")
{
    for (const std::string trouble : {"rename", "look"})
        for (const bool otherFirst : {false, true}) {
            CAPTURE(trouble);
            CAPTURE(otherFirst);
            Rig rig(true);
            leaveTwoOpenNotesThatComeBack(rig);
            const fs::path second = separateNotesWithMisleadingNumbers(rig);
            REQUIRE(!rig.temporary().empty());
            rig.disk.takeAway(rig.temporary());
            bool armed = true;
            rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
                if (!armed || kind != trouble || textOf(path.filename()).find(" backup 2") == std::string::npos)
                    return;
                armed = false;
                rig.disk.failEvery(kind, " backup 2", DiskResult::inUse);
            };
            for (int round = 0; round < 2; ++round)
                static_cast<void>(settleBothAndTell(rig, second, otherFirst));
            const auto has = [&](const std::string& text) {
                return std::ranges::any_of(rig.disk.filesIn(songs), [&](const fs::path& path) {
                    return rig.disk.at(path) == text;
                });
            };
            CHECK(has(oldSong));
            CHECK(has(newSong));
            rig.disk.beforeCall = {};
            rig.disk.repair();
            std::vector<fs::path> left;
            for (int round = 0; round < 2; ++round) {
                const std::vector<fs::path> named = settleBothAndTell(rig, second, otherFirst);
                left.insert(left.end(), named.begin(), named.end());
            }
            const auto own = rig.disk.at(target);
            REQUIRE(own);
            CHECK(*own == oldSong);
            std::vector<fs::path> others;
            for (const fs::path& path : rig.disk.filesIn(songs))
                if (path != target && rig.disk.at(path) == newSong)
                    others.push_back(path);
            REQUIRE(others.size() == 1);
            CHECK(textOf(others[0].filename()).find(" backup 2") != std::string::npos);
            CHECK(std::ranges::find(left, others[0]) != left.end());
        }
}

TEST_CASE("two open notes with contents that come back and a saved first note: the order is known and nothing is left behind")
{
    for (const bool otherFirst : {false, true}) {
        CAPTURE(otherFirst);
        Rig rig(true);
        leaveTwoOpenNotesThatComeBack(rig);
        const fs::path firstNote = notes / "save-1.note";
        REQUIRE(rig.disk.has(firstNote));
        rig.disk.put(firstNote, rig.disk.at(firstNote).value() + savedLine());
        const fs::path second = separateNotesWithMisleadingNumbers(rig);
        REQUIRE(!rig.temporary().empty());
        rig.disk.takeAway(rig.temporary());
        for (int round = 0; round < 2; ++round)
            static_cast<void>(settleBothAndTell(rig, second, otherFirst));
        CHECK(rig.disk.at(target) == newSong);
        CHECK(rig.backup().empty());
        CHECK(rig.temporary().empty());
        CHECK(rig.disk.filesIn(notes).empty());
        CHECK(rig.disk.filesIn(second).empty());
        CHECK(rig.disk.filesIn(songs).size() == 2);
    }
}

TEST_CASE("two open notes in two folders with misleading numbers in a known order: nothing is left behind")
{
    for (const bool otherFirst : {false, true}) {
        CAPTURE(otherFirst);
        Rig rig(true);
        rig.leaveTwoOpenNotes();
        const fs::path second = separateNotesWithMisleadingNumbers(rig);
        const fs::path temporary = rig.temporary();
        REQUIRE(!temporary.empty());
        rig.disk.takeAway(temporary);
        std::vector<fs::path> left;
        for (int round = 0; round < 2; ++round) {
            const std::vector<fs::path> named = settleBothAndTell(rig, second, otherFirst);
            left.insert(left.end(), named.begin(), named.end());
        }
        for (const fs::path& path : left)
            CHECK(!rig.disk.has(path));
        CHECK(rig.disk.at(target) == newSong);
        CHECK(rig.backup().empty());
        CHECK(rig.temporary().empty());
        CHECK(rig.disk.filesIn(notes).empty());
        CHECK(rig.disk.filesIn(second).empty());
        CHECK(rig.disk.filesIn(songs).size() == 2);
    }
}

TEST_CASE("the backup cannot be read right after its rename: that is a problem of the disk, and nobody took the name")
{
    for (const bool staysBlocked : {true, false}) {
        CAPTURE(staysBlocked);
        Rig rig(true);
        int reads = 0;
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind != "read" || textOf(path.filename()).find(" backup") == std::string::npos)
                return;
            rig.disk.repair();
            if (++reads == 1 || staysBlocked)
                rig.disk.failEvery("read", " backup", DiskResult::inUse);
        };
        const auto end = rig.save();
        REQUIRE(end);
        CHECK(!end->saved);
        CHECK(end->finished == !staysBlocked);
        CHECK(end->trouble == SaveTrouble::other);
        CHECK(end->error.message == cannotSave(DiskResult::inUse).message);
        rig.disk.beforeCall = {};
        rig.disk.repair();
        rig.startAgain();
        CHECK(rig.disk.at(target) == oldSong);
        rig.checkSettled();
    }
}

TEST_CASE("a save that is complete, but not noted, also counts when another copy of the app saves the file next")
{
    Rig rig(true);
    const std::string newest = "the song after that";
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path&) {
        if (kind == "append" && rig.disk.at(target) == newSong)
            throw Stopped{};
    };
    REQUIRE(!rig.save());
    rig.disk.beforeCall = {};
    SUBCASE("the first copy was killed") { rig.disk.killApp(); }
    SUBCASE("the first copy still runs") {}
    REQUIRE(rig.disk.at(rig.backup()) == oldSong);

    const fs::path second = fs::path("/") / "private" / "saves-two";
    SafeSave secondCopy(rig.disk, second);
    secondCopy.otherNotes = [] { return std::vector<fs::path>{notes}; };
    FileToSave later = rig.file();
    later.write = [&](const WriteBytes& write) { return write(std::as_bytes(std::span(newest))); };
    later.newestCopy.reset();
    REQUIRE(secondCopy.save(later).saved);

    const auto ends = settleBeside(rig.disk, notes, second);
    REQUIRE(ends);
    REQUIRE(ends->size() == 1);
    CHECK(ends->front().saved);
    CHECK(ends->front().finished);
    CHECK(ends->front().leftThere.empty());
    CHECK(contentsIn(rig.disk) == Names{textOf(other) + ": " + strange, textOf(target) + ": " + newest});
}

TEST_CASE("a new file that is complete, but not noted, counts for another copy of the app on the same drive")
{
    struct Case {
        bool hasMark;
        bool hasNumber; ///< The drive.
    };
    for (const Case& now : {Case{true, true}, Case{false, true}, Case{true, false}, Case{false, false}}) {
        CAPTURE(now.hasMark);
        CAPTURE(now.hasNumber);
        Rig rig(false);
        if (now.hasMark)
            REQUIRE(!giveMark(rig.disk, songs).empty());
        if (now.hasNumber)
            rig.disk.driveNumbers[songs] = "1";
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind == "append" && path.parent_path() == notes && rig.disk.at(target) == newSong)
                throw Stopped{};
        };
        REQUIRE(!rig.save());
        rig.disk.beforeCall = {};
        REQUIRE(rig.disk.at(target) == newSong);

        const fs::path second = fs::path("/") / "private" / "saves-two";
        SafeSave secondCopy(rig.disk, second);
        secondCopy.otherNotes = [] { return std::vector<fs::path>{notes}; };
        const FileToSave later{.target = target,
                               .mayReplace = {.agreed = checksumOf(newSong)},
                               .write = [](const WriteBytes& write) {
                                   return write(std::as_bytes(std::span(strange)));
                               }};
        REQUIRE(secondCopy.save(later).saved);

        const auto ends = settleBeside(rig.disk, notes, second);
        REQUIRE(ends);
        REQUIRE(ends->size() == 1);
        CHECK(ends->front().saved == now.hasNumber); // Or else its recovery copy is offered.
        CHECK(ends->front().finished);
        CHECK(rig.disk.at(target) == strange);
    }
}

namespace {

/// It writes this also when the song is on another stick with the same letter.
std::string savedLineOfOldRelease()
{
    return NoteLine().add("result", "saved").finish();
}

FileToSave laterSave()
{
    return {.target = target,
            .mayReplace = {.agreed = checksumOf(newSong)},
            .write = [](const WriteBytes& write) { return write(std::as_bytes(std::span(strange))); }};
}

void saveInAnotherCopy(Rig& rig)
{
    SafeSave secondCopy(rig.disk, fs::path("/") / "private" / "saves-two");
    secondCopy.otherNotes = [] { return std::vector<fs::path>{notes}; };
    REQUIRE(secondCopy.save(laterSave()).saved);
}

/// A save is stopped on one stick. Then the app saves over the same song on another stick, which has the same letter.
struct TwoSticks : Rig {
    enum class Second { withoutMark, withItsMark, copiedWithMark };
    struct Case {
        bool replaces;
        Second second;
        bool haveNumbers; ///< The two drives.
        bool isSameRun;   ///< Or else another copy of the app saves on the second stick.
    };
    static std::vector<Case> cases()
    {
        std::vector<Case> all;
        for (const bool replaces : {true, false})
            for (const Second second : {Second::withoutMark, Second::withItsMark, Second::copiedWithMark})
                for (const bool haveNumbers : {true, false})
                    for (const bool isSameRun : {true, false})
                        all.push_back({replaces, second, haveNumbers, isSameRun});
        return all;
    }

    TwoSticks(const Case& now, int call, Moment moment) : Rig(now.replaces)
    {
        const Second second = now.second;
        if (second != Second::withoutMark)
            REQUIRE(!giveMark(disk, songs).empty());
        const auto mark = disk.at(noteIn(songs));
        if (now.haveNumbers)
            disk.driveNumbers[songs] = "1";
        disk.restart();
        disk.stopAt(call, moment);
        wasStopped = !save();
        disk.restart();
        exchange();
        disk.put(target, newSong);
        if (second == Second::withItsMark)
            REQUIRE(!giveMark(disk, songs).empty());
        if (second == Second::copiedWithMark)
            disk.put(noteIn(songs), *mark);
        if (now.isSameRun)
            REQUIRE(newRun().save(laterSave()).saved);
        else
            saveInAnotherCopy(*this);
    }
    /// The files on the stick that is out come back, and the others go.
    void exchange()
    {
        std::map<fs::path, test::FakeFile> last;
        for (const fs::path& path : disk.filesIn(songs)) {
            last[path] = disk.files.at(path);
            disk.takeAway(path);
        }
        disk.files.insert(stickThatIsOut.begin(), stickThatIsOut.end());
        stickThatIsOut = std::move(last);
        if (!disk.driveNumbers.empty())
            disk.driveNumbers[songs].swap(numberOfOther);
    }

    bool noteAsOldReleaseDoes()
    {
        bool isNoted = false;
        for (const fs::path& path : disk.filesIn(notes))
            if (const auto note = noteFromText(*disk.at(path)); note && note->checksum && !note->wasRead) {
                REQUIRE(disk.append(path, savedLineOfOldRelease()) == DiskResult::done);
                isNoted = true;
            }
        return isNoted;
    }

    std::map<fs::path, test::FakeFile> stickThatIsOut;
    std::string numberOfOther = "2";
    bool wasStopped = false;
};

} // namespace

TEST_CASE("another copy of the app saves the same song on a stick with the same letter: the first stick loses nothing")
{
    for (const TwoSticks::Case& now : TwoSticks::cases()) {
        CAPTURE(now.replaces);
        CAPTURE(static_cast<int>(now.second));
        CAPTURE(now.haveNumbers);
        int notedWrongly = 0;
        bool wasStopped = true;
        for (int call = 1; wasStopped; ++call)
            for (const Moment moment : moments)
                for (int stopAgainAt = 0; stopAgainAt == 0 || stopAgainAt < 40; ++stopAgainAt) {
                    CAPTURE(call);
                    CAPTURE(stopAgainAt);
                    TwoSticks rig(now, call, moment);
                    wasStopped = rig.wasStopped;
                    rig.exchange();
                    notedWrongly += rig.noteAsOldReleaseDoes() && rig.disk.at(target) != newSong;
                    rig.disk.restart();
                    rig.disk.stopAt(stopAgainAt, moment);
                    const bool stoppedAgain = !rig.start();
                    rig.checkNothingIsLost();
                    rig.startAgain();
                    rig.checkSettled();
                    if (stopAgainAt > 0 && !stoppedAgain)
                        break;
                }
        CHECK(notedWrongly > 10);
    }
}

TEST_CASE("the wrong stick is still in when the app starts again: the recovery copies stay")
{
    for (const TwoSticks::Case& now : TwoSticks::cases()) {
        CAPTURE(now.replaces);
        CAPTURE(static_cast<int>(now.second));
        CAPTURE(now.haveNumbers);
        bool wasStopped = true;
        for (int call = 1; wasStopped; ++call)
            for (const Moment moment : moments) {
                for (const bool isNotedWrongly : {false, true}) {
                    CAPTURE(call);
                    CAPTURE(isNotedWrongly);
                    TwoSticks rig(now, call, moment);
                    wasStopped = rig.wasStopped;
                    if (isNotedWrongly)
                        rig.noteAsOldReleaseDoes();
                    rig.startAgain();
                    CHECK(rig.disk.at(target) == strange);
                    rig.exchange();
                    rig.startAgain();
                    rig.checkNothingIsLost();
                    if (now.haveNumbers) // Then the save has waited for its own stick.
                        rig.checkSettled();
                }
            }
    }
}

TEST_CASE("an earlier release has noted a save as complete on the wrong stick, and nothing else shows it")
{
    for (const bool hasNumber : {true, false}) { // The note of that release has none.
        CAPTURE(hasNumber);
        Rig rig(true);
        REQUIRE(!giveMark(rig.disk, songs).empty());
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind == "rename" && path == target)
                throw Stopped{};
        };
        REQUIRE(!rig.save());
        rig.disk.beforeCall = {};
        rig.disk.killApp();
        REQUIRE(rig.disk.append(notes / "save-1.note", savedLineOfOldRelease()) == DiskResult::done);
        // The other stick: with the same mark, another song under the name, and no trace of the save.
        rig.disk.takeAway(rig.temporary());
        rig.disk.takeAway(rig.backup());
        rig.disk.put(target, strange);
        if (hasNumber)
            rig.disk.driveNumbers[songs] = "2";
        rig.startAgain();
        CHECK(rig.copyIsThere);
        CHECK(rig.disk.at(target) == strange);
    }
}

TEST_CASE("two open notes, and an earlier release has noted the newer save as complete: the checksums decide")
{
    for (const bool otherFirst : {false, true}) {
        CAPTURE(otherFirst);
        Rig rig(true);
        rig.leaveTwoOpenNotes();
        REQUIRE(rig.disk.append(notes / "save-2.note", savedLineOfOldRelease()) == DiskResult::done);
        const fs::path second = separateNotesWithMisleadingNumbers(rig);
        const fs::path temporary = rig.temporary();
        REQUIRE(!temporary.empty());
        rig.disk.takeAway(temporary);
        settleBothTwice(rig.disk, second, otherFirst);
        CHECK(rig.disk.at(target) == newSong);
        CHECK(rig.backup().empty());
        CHECK(rig.temporary().empty());
        CHECK(rig.disk.filesIn(notes).empty());
        CHECK(rig.disk.filesIn(second).empty());
    }
}

TEST_CASE("a copy of the home folder on another drive has the equal song: the save waits for its own drive")
{
    for (const bool replaces : {true, false}) {
        CAPTURE(replaces);
        Rig rig(replaces);
        rig.disk.driveNumbers[songs] = "1";
        REQUIRE(!giveMark(rig.disk, songs).empty());
        const auto mark = rig.disk.at(noteIn(songs));
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind == "rename" && path == target)
                throw Stopped{};
        };
        REQUIRE(!rig.save());
        rig.disk.beforeCall = {};
        rig.disk.killApp();
        std::map<fs::path, test::FakeFile> first;
        for (const fs::path& path : rig.disk.filesIn(songs)) {
            first[path] = rig.disk.files.at(path);
            rig.disk.takeAway(path);
        }
        rig.disk.put(noteIn(songs), *mark);
        rig.disk.put(target, newSong);
        rig.disk.driveNumbers[songs] = "2";
        rig.startAgain();
        CHECK(rig.copyIsThere);
        CHECK(!rig.disk.filesIn(notes).empty());

        for (const fs::path& path : rig.disk.filesIn(songs))
            rig.disk.takeAway(path);
        rig.disk.files.insert(first.begin(), first.end());
        rig.disk.driveNumbers[songs] = "1";
        rig.startAgain();
        rig.checkSettled();
    }
}

namespace {

/// A save that is complete is stopped before it has tidied up.
struct AfterTheRename : Rig {
    struct Case {
        bool replaces;
        bool hasMark;
        bool hasNumber; ///< The drive.
    };
    /// Calls it for each way to stop there.
    static void forEach(const std::function<void(AfterTheRename&, const Case&)>& check)
    {
        for (const bool replaces : {true, false})
            for (const bool hasMark : {true, false})
                for (const bool hasNumber : {true, false}) {
                    int found = 0;
                    bool wasStopped = true;
                    for (int call = 1; wasStopped; ++call)
                        for (const Moment moment : moments) {
                            CAPTURE(replaces);
                            CAPTURE(hasMark);
                            CAPTURE(hasNumber);
                            CAPTURE(call);
                            const Case now{replaces, hasMark, hasNumber};
                            AfterTheRename rig(now);
                            rig.disk.stopAt(call, moment);
                            wasStopped = !rig.save();
                            rig.disk.restart();
                            if (rig.disk.at(target) != newSong || rig.disk.filesIn(notes).empty())
                                continue;
                            ++found;
                            check(rig, now);
                        }
                    CHECK(found > 0);
                }
    }

    explicit AfterTheRename(const Case& now) : Rig(now.replaces)
    {
        if (now.hasMark)
            REQUIRE(!giveMark(disk, songs).empty());
        if (now.hasNumber)
            disk.driveNumbers[songs] = "1";
        disk.restart();
    }
    /// Nothing else of the save is left.
    void checkOnly(const std::optional<std::string>& own)
    {
        CHECK(disk.at(target) == own);
        CHECK(temporary().empty());
        CHECK(backup().empty());
        CHECK(disk.filesIn(notes).empty());
    }
};

} // namespace

TEST_CASE("a save is noted as complete, and outside the app the song is deleted or changed: its recovery copy stays")
{
    for (const bool isDeleted : {true, false})
        for (const bool byOldRelease : {true, false}) {
            CAPTURE(isDeleted);
            CAPTURE(byOldRelease);
            AfterTheRename::forEach([&](AfterTheRename& rig, const AfterTheRename::Case&) {
                if (!rig.isNoted(&SaveNote::wasRead))
                    return;
                const auto noted = rig.disk.filesIn(notes).front();
                if (byOldRelease) {
                    auto text = *rig.disk.at(noted);
                    text.replace(text.find(savedLine()), savedLine().size(), savedLineOfOldRelease());
                    rig.disk.put(noted, text);
                }
                const bool wasThere = rig.copyIsThere; // It can have gone while the song was still in its file.
                const fs::path backup = rig.backup();
                const bool hasOld = !backup.empty();
                isDeleted ? rig.disk.takeAway(target) : rig.disk.put(target, strange);
                const auto ends = rig.start();
                REQUIRE(ends);
                REQUIRE(ends->size() == 1);
                CHECK(ends->front().finished);
                CHECK(ends->front().saved == !byOldRelease);
                CHECK(rig.copyIsThere == wasThere);
                if (!byOldRelease) {
                    CHECK(rig.disk.at(target) == (isDeleted ? std::nullopt : std::optional(strange)));
                    CHECK(rig.temporary().empty());
                    CHECK(rig.disk.filesIn(notes).empty());
                    // It is the last state of the song that is known, and the person hears where it is.
                    if (hasOld)
                        CHECK((rig.disk.at(backup) == oldSong && rig.wasReported(backup)));
                } else if (hasOld) { // Nobody knows on which stick that was. So the state before stays, too.
                    CHECK((rig.disk.at(target) == oldSong || rig.disk.at(rig.backup()) == oldSong));
                }
            });
        }
}

TEST_CASE("a save is complete, and then the song is deleted or saved again in the app: nobody is asked about its copy")
{
    enum class Then { deleted, deletedAlready, savedByAnotherCopy, savedInTheSameRun };
    for (const Then then : {Then::deleted, Then::deletedAlready, Then::savedByAnotherCopy, Then::savedInTheSameRun}) {
        CAPTURE(static_cast<int>(then));
        AfterTheRename::forEach([&](AfterTheRename& rig, const AfterTheRename::Case& now) {
            const bool wasThere = rig.copyIsThere;
            const bool wasRead = rig.isNoted(&SaveNote::wasRead);
            const bool isSurelyThisDrive = !rig.backup().empty() || (now.hasNumber && (!now.replaces || wasRead));
            const bool isDeleted = then == Then::deleted || then == Then::deletedAlready;
            if (then == Then::deletedAlready)
                rig.disk.takeAway(target);
            if (isDeleted)
                noteThatItIsSaved(rig.disk, {notes}, target, checksumOf(newSong));
            if (then == Then::deleted)
                rig.disk.takeAway(target);
            if (isDeleted)
                noteThatItMayGo(rig.disk, {notes}, target, checksumOf(newSong));
            if (then == Then::savedByAnotherCopy)
                saveInAnotherCopy(rig);
            if (then == Then::savedInTheSameRun)
                REQUIRE(rig.newRun().save(laterSave()).saved);
            rig.startAgain();
            // When the file went first, only a save that had been noted before is known as complete.
            if (isSurelyThisDrive && (wasRead || then != Then::deletedAlready)) {
                CHECK(!rig.copyIsThere);
                rig.checkOnly(isDeleted ? std::nullopt : std::optional(strange));
            } else {
                CHECK(rig.copyIsThere == wasThere);
            }
        });
    }
}

namespace {

/// The first copy of the app was stopped when its save was complete. A second one saves the song again.
struct SavedAgain : Rig {
    SavedAgain() : Rig(true)
    {
        disk.driveNumbers[songs] = "1";
        disk.beforeCall = [this](const std::string& kind, const fs::path& path) {
            if (kind == "remove" && path == backup())
                throw Stopped{};
        };
        REQUIRE(!save());
        disk.beforeCall = {};
        disk.restart();
        REQUIRE(disk.at(target) == newSong);
        REQUIRE(isNoted(&SaveNote::wasRead));
        REQUIRE(copyIsThere);
    }
    SafeSave second()
    {
        SafeSave copy(disk, notesOfSecond);
        copy.otherNotes = [] { return std::vector<fs::path>{notes}; };
        return copy;
    }
    /// False when it was stopped or could not save.
    bool saveInSecond()
    {
        try {
            return second().save(laterSave()).saved;
        } catch (const Stopped&) {
            return false;
        }
    }
    void startSecond()
    {
        const auto ends = second().settle();
        REQUIRE(ends);
        for (const SaveEnd& end : *ends)
            told(end);
    }
    static int callsOfSecond()
    {
        SavedAgain rig;
        REQUIRE(rig.saveInSecond());
        return rig.disk.calls();
    }

    const fs::path notesOfSecond = fs::path("/") / "private" / "saves-two";
};

} // namespace

TEST_CASE("the song cannot be saved again, and then it is lost outside the app: its recovery copy stays")
{
    const int calls = SavedAgain::callsOfSecond();
    int found = 0;
    for (int call = 1; call <= calls; ++call)
        for (const bool isKilled : {false, true}) {
            CAPTURE(call);
            CAPTURE(isKilled);
            SavedAgain rig;
            isKilled ? rig.disk.stopAt(call, Moment::before) : rig.disk.failFrom(call, DiskResult::notAllowed);
            const bool isSaved = rig.saveInSecond();
            rig.disk.repair();
            rig.disk.restart();
            if (isSaved || rig.disk.at(target) != newSong)
                continue;
            ++found;
            rig.disk.takeAway(target);
            rig.startAgain();
            CHECK(rig.copyIsThere);
            CHECK(rig.disk.filesIn(notes).empty());
        }
    CHECK(found > 10);
}

TEST_CASE("the song is saved again, and the app is stopped anywhere: rather one question too many than a copy too few")
{
    const int calls = SavedAgain::callsOfSecond();
    int askedAfterTheSave = 0;
    for (int call = 1; call <= calls; ++call)
        for (const Moment moment : moments)
            for (const bool secondFirst : {true, false}) {
                CAPTURE(call);
                CAPTURE(secondFirst);
                SavedAgain rig;
                rig.disk.stopAt(call, moment);
                static_cast<void>(rig.saveInSecond());
                rig.disk.restart();
                if (secondFirst)
                    rig.startSecond();
                REQUIRE(rig.start());
                if (!secondFirst)
                    rig.startSecond();
                const auto own = rig.disk.at(target);
                CHECK((own == newSong || own == strange));
                CHECK(rig.disk.filesIn(notes).empty());
                CHECK(rig.disk.filesIn(rig.notesOfSecond).empty());
                if (secondFirst)
                    CHECK(!rig.copyIsThere); // Both saves are settled, and nobody is asked.
                else if (own == strange && rig.copyIsThere)
                    ++askedAfterTheSave;
            }
    CHECK(askedAfterTheSave > 0);
}

namespace {

/// The song is in its file, but what was there before could not go yet. Returns where that is.
fs::path leaveOldFile(Rig& rig, bool hasCopy, DiskResult why)
{
    FileToSave file = rig.file();
    if (!hasCopy) // As for a sound, and for a song that was saved before its first recovery copy.
        file.newestCopy.reset();
    rig.disk.failEvery("remove", " backup", why);
    const auto end = rig.save(file);
    REQUIRE(end);
    REQUIRE(end->saved);
    REQUIRE(!end->finished);
    REQUIRE(rig.isNoted(&SaveNote::wasRead));
    rig.disk.repair();
    rig.disk.restart();
    REQUIRE(rig.disk.at(target) == newSong);
    REQUIRE(rig.disk.at(rig.backup()) == oldSong);
    rig.reported.clear();
    return rig.backup();
}

} // namespace

TEST_CASE("only the old file of a complete save could not go yet, and then the new one is gone: the old one stays")
{
    for (const bool hasCopy : {true, false})
        for (const bool isSomethingElseThere : {false, true})
            for (const DiskResult why : {DiskResult::inUse, DiskResult::notAllowed}) {
                CAPTURE(hasCopy);
                CAPTURE(isSomethingElseThere);
                CAPTURE(static_cast<int>(why));
                Rig rig(true);
                const fs::path old = leaveOldFile(rig, hasCopy, why);
                isSomethingElseThere ? rig.disk.put(target, strange) : rig.disk.takeAway(target);
                for (int starts = 0; starts < 2; ++starts) { // The second one knows that the person was told.
                    CAPTURE(starts);
                    rig.startAgain();
                    CHECK(rig.wasReported(old));
                    CHECK(rig.disk.at(old) == oldSong);
                    CHECK(rig.disk.at(target) == (isSomethingElseThere ? std::optional(strange) : std::nullopt));
                    CHECK(rig.copyIsThere);
                }
            }
}

TEST_CASE("only the old file of a complete save could not go yet, and the app deletes or replaces the song: it goes")
{
    for (const bool hasCopy : {true, false})
        for (const bool isReplaced : {false, true}) {
            CAPTURE(hasCopy);
            CAPTURE(isReplaced);
            Rig rig(true);
            leaveOldFile(rig, hasCopy, DiskResult::inUse);
            if (isReplaced) {
                saveInAnotherCopy(rig);
            } else {
                REQUIRE(rig.disk.append(rig.disk.filesIn(notes).front(), mayGoLine()) == DiskResult::done);
                rig.disk.takeAway(target);
            }
            rig.startAgain();
            CHECK(rig.backup().empty());
            CHECK(rig.disk.at(target) == (isReplaced ? std::optional(strange) : std::nullopt));
            CHECK(rig.disk.filesIn(notes).empty());
            CHECK(rig.reported.empty());
        }
}

TEST_CASE("a complete save cannot be tidied up while nobody can read its song: it stays saved, and its copy stays")
{
    Rig rig(true);
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "remove" && path == rig.backup())
            throw Stopped{};
    };
    REQUIRE(!rig.save());
    rig.disk.beforeCall = {};
    rig.disk.killApp();
    rig.disk.failEvery("read", "Song.rib", DiskResult::inUse);
    const auto ends = rig.start();
    REQUIRE(ends);
    REQUIRE(ends->size() == 1);
    CHECK(ends->front().saved);
    CHECK(!ends->front().finished);
    CHECK(rig.copyIsThere);
    rig.disk.repair();
    rig.startAgain();
    rig.checkSettled();
    CHECK(rig.disk.at(target) == newSong);
}

TEST_CASE("another home folder is in the place of that of a save, on the same drive: an equal song does not end it")
{
    Rig rig(false);
    rig.disk.driveNumbers[songs] = "1";
    REQUIRE(!giveMark(rig.disk, songs).empty());
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path&) {
        if (kind == "append" && rig.disk.has(target))
            throw Stopped{};
    };
    REQUIRE(!rig.save());
    rig.disk.beforeCall = {};
    rig.disk.killApp();
    rig.disk.takeAway(noteIn(songs)); // Somebody has given the folder another name, and this one its old name.
    REQUIRE(!giveMark(rig.disk, songs).empty());
    REQUIRE(rig.disk.at(target) == newSong);
    SUBCASE("saved over by the same run") { REQUIRE(rig.newRun().save(laterSave()).saved); }
    SUBCASE("saved over by another copy of the app") { saveInAnotherCopy(rig); }
    CHECK(rig.copyIsThere);
    rig.startAgain();
    CHECK(rig.copyIsThere);
    CHECK(rig.disk.at(target) == strange);
}

TEST_CASE("nobody can look on the stick whether a save is complete, as its note says: nothing goes")
{
    Rig rig(true);
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && path == target && !rig.disk.has(target))
            throw Stopped{};
    };
    REQUIRE(!rig.save());
    rig.disk.beforeCall = {};
    rig.disk.killApp();
    REQUIRE(rig.disk.append(notes / "save-1.note", savedLineOfOldRelease()) == DiskResult::done);
    const Names before = contentsIn(rig.disk);
    std::string name;
    SUBCASE("the temporary file") { name = textOf(rig.temporary().filename()); }
    SUBCASE("the song") { name = "Song.rib"; }
    rig.disk.failEvery("look", name, DiskResult::unreachable);
    const auto ends = rig.start();
    REQUIRE(ends);
    REQUIRE(ends->size() == 1);
    CHECK(!ends->front().finished);
    CHECK(!rig.newRun().giveUp(ends->front())->saved);
    CHECK(rig.copyIsThere);
    CHECK(contentsIn(rig.disk) == before);

    rig.disk.repair();
    rig.startAgain();
    rig.checkSettled();
    CHECK(rig.disk.at(target) == oldSong);
}

TEST_CASE("giving up a save deletes only its note")
{
    Rig rig(true);
    rig.disk.failEvery("rename", "Song.rib", DiskResult::inUse);
    const auto end = rig.save();
    REQUIRE(!end->finished);
    CHECK(end->leftThere.size() == 2);
    const auto before = rig.disk.filesIn(songs);
    CHECK(forgetSave(rig.disk, *end));
    CHECK(rig.disk.filesIn(songs) == before);
    CHECK(rig.disk.filesIn(notes).empty());
    CHECK(rig.start()->empty());
}

TEST_CASE("a save that is not for the open song drops no recovery copies")
{
    Rig rig(true);
    FileToSave file = rig.file();
    file.newestCopy = {};
    CHECK(rig.save(file)->saved);
    CHECK(rig.copyIsThere);
    CHECK(!rig.save(file)->newestCopy);
}

TEST_CASE("a note that cannot be read stays, and the person hears about it")
{
    Rig rig(true);
    rig.disk.failEvery("rename", "Song.rib", DiskResult::inUse);
    CHECK(!rig.save()->finished);
    rig.disk.repair();
    rig.disk.failEvery("read", ".note", DiskResult::notAllowed);
    const auto ends = rig.start();
    REQUIRE(ends->size() == 1);
    CHECK(!(*ends)[0].finished);
    rig.disk.repair();
    rig.startAgain();
    rig.checkSettled();
}

TEST_CASE("names with any letters get short names for the two files next to them")
{
    Rig rig(false);
    std::string name;
    for (int count = 0; count < 60; ++count)
        name += "😀";
    FileToSave file = rig.file();
    file.target = songs / pathOf(name + ".rib");
    rig.disk.beforeCall = [&](const std::string&, const fs::path& path) {
        CHECK(textOf(path.filename()).size() <= 255);
    };
    CHECK(rig.save(file)->saved);
    CHECK(rig.disk.at(file.target) == newSong);
}
