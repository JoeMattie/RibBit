#include "songfile/format/tests/Environment.h"
#include "songfile/storage/tests/TestApp.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;
using test::songIn;
using test::songNamed;
using test::Stopped;
using test::TestApp;

namespace {

namespace fs = std::filesystem;
using Lane = TestApp::Lane;

const fs::path desktop = fs::path("/") / "desktop";
const fs::path stick = fs::path("/") / "stick";
const std::vector<fs::path> places{desktop / "Song.iconseq", stick / "Song.iconseq"};
const fs::path exported = desktop / "Export.iconseq";
const std::string theirs = "a file that somebody else made";

/// Somebody at work for a while, until the app is killed. What they saw is written down here and not in the app, so
/// that it can be compared with what the next start finds.
class Person {
public:
    explicit Person(unsigned seed) : random(seed)
    {
        disk.folders = {fs::path("/"), desktop, stick, fs::path("/") / "private"};
        disk.put(desktop / "Letter.txt", theirs);
        failing = chance(50);
        start();
        open(newState(), {});
    }

    /// Two lives of the app, so that work also goes on in a folder from before.
    void live()
    {
        workUntilKilled();
        checkWhatIsLeft();
        if (failed)
            return;
        recoverOrOpen();
        workUntilKilled();
        checkWhatIsLeft();
    }

    bool failed = false;
    std::string story;

private:
    bool chance(int percent) { return static_cast<int>(random() % 100) < percent; }
    int upTo(int most) { return static_cast<int>(random() % static_cast<unsigned>(most)) + 1; }

    void start()
    {
        copiesAreWanted = true;
        timeOfSecond.clear();
        app.emplace(disk);
        app->keeper->onChange = [this] { look(); };
        disk.beforeCall = [this](const std::string& kind, const fs::path&) { inBetween(kind); };
    }

    std::string newState() { return "state " + std::to_string(++states); }

    /// Without a dot, everything is in its file.
    void look()
    {
        if (!app->keeper->hasUnsavedChanges())
            timeAllWasSafe = time;
    }

    void note(const std::string& what) { story += what + "; "; }

    void hear(const SaveEnd& end)
    {
        toldAbout.insert(end.leftThere.begin(), end.leftThere.end());
        app->keeper->filesWereShown(end);
    }

    void hearTroubles()
    {
        for (const KeeperTrouble& trouble : std::exchange(app->troubles, {}))
            hear(trouble.save);
    }

    void show(const std::string& state)
    {
        current = state;
        ++time;
        if (inFile.contains(state))
            timeAllWasSafe = time;
    }

    void open(const std::string& state, SongOrigin origin)
    {
        history = {state};
        position = 0;
        inFile = {state};
        show(state);
        app->keeper->songOpened(songNamed(state), std::move(origin));
    }

    void go(int step)
    {
        const int next = position + step;
        if (next < 0 || next >= static_cast<int>(history.size()))
            return;
        position = next;
        show(history[static_cast<std::size_t>(position)]);
        note("to " + current);
        app->keeper->songChanged(songNamed(current));
    }

    void edit()
    {
        history.resize(static_cast<std::size_t>(position) + 1);
        history.push_back(newState());
        go(1);
    }

    void save(bool asCopy)
    {
        if (!asCopy)
            lastSave[current] = time;
        const fs::path file = asCopy ? exported : places[random() % 2];
        const Agreed agreed = chance(80) ? app->agree(file) : Agreed();
        std::erase_if(theirExports, [&](const std::string& text) { return checksumOf(text) == agreed; });
        note(std::string(asCopy ? "export " : "save ") + current + " in " + textOf(file.parent_path()));
        const auto then = [this, asCopy, state = current](const SaveEnd& end) {
            note(end.saved ? "saved" : "not saved");
            hear(end);
            if (asCopy || (end.finished && !end.saved))
                return;
            if (end.saved)
                inFile.clear();
            inFile.insert(state); // Or it may turn out later that it is.
            if (state == current)
                timeAllWasSafe = time;
        };
        if (asCopy)
            app->keeper->saveCopy(app->keeper->songToExport(), file, agreed, then);
        else
            app->keeper->save(file, agreed, then);
    }

    /// Don't save, and then a new song.
    void closeSong()
    {
        note("don't save");
        const std::string next = newState();
        bool gone = false;
        copiesAreWanted = false;
        app->keeper->whenNoSaveRuns([&] { app->keeper->dropCopies([&](bool isGone) { gone = isGone; }); });
        app->finishAll();
        copiesAreWanted = true;
        if (gone) {
            note("closed, new " + next);
            open(next, {});
        }
    }

    void step(Lane lane)
    {
        static_cast<void>(app->step(lane));
        rememberCopies();
    }

    void passTime()
    {
        app->now += std::chrono::seconds(upTo(4));
        timeOfSecond[app->now.count() / 1'000] = ++time;
        app->keeper->tick();
        rememberCopies();
    }

    void disturb()
    {
        if (!failing)
            return;
        if (chance(50)) {
            disk.repair();
            return;
        }
        const std::vector<DiskResult> ways{DiskResult::full, DiskResult::inUse, DiskResult::notAllowed,
                                           DiskResult::unreachable, DiskResult::failed};
        note("failing");
        disk.failFrom(disk.calls() + upTo(30), ways[random() % ways.size()]);
    }

    /// Another program saves a file of its own under the name of our export.
    void otherProgramSaves()
    {
        note("another program saves");
        theirExports.erase(disk.at(exported).value_or("")); // It replaces only what it knows.
        disk.put(exported, *theirExports.insert(theirs + std::to_string(++states)).first);
        othersAreAtWork = true;
    }

    /// What goes on at the same time as a call to the disk. Only at calls that hold up nobody else.
    void inBetween(const std::string& kind)
    {
        rememberCopies();
        const bool isLong = kind == "write" || kind == "flush" || kind == "read back" || kind == "make file";
        if (!isLong || !isWorking || !chance(10))
            return;
        isWorking = false; // Not while this goes on.
        if (chance(50))
            edit();
        else
            go(chance(50) ? -1 : 1);
        isWorking = true;
    }

    void act()
    {
        const int what = upTo(100);
        if (what <= 25)
            edit();
        else if (what <= 33)
            go(-1);
        else if (what <= 37)
            go(1);
        else if (what <= 45)
            save(false);
        else if (what <= 48)
            save(true);
        else if (what <= 63)
            passTime();
        else if (what <= 75)
            step(Lane::saves);
        else if (what <= 85)
            step(Lane::copies);
        else if (what <= 95)
            step(Lane::screen);
        else if (what <= 97)
            disturb();
        else if (what <= 98)
            otherProgramSaves();
        else
            closeSong();
    }

    void workUntilKilled()
    {
        disk.stopAt(disk.calls() + upTo(250), static_cast<FakeDisk::Moment>(upTo(3) - 1));
        isWorking = true;
        try {
            for (int count = upTo(120); count > 0; --count)
                act();
        } catch (const Stopped&) {
        }
        isWorking = false;
        note("killed");
    }

    /// The newest complete copy of the open song.
    void rememberCopies()
    {
        if (!copiesAreWanted)
            newestCopy.reset();
        for (const auto& [path, file] : disk.files) {
            const std::string name = textOf(path.filename());
            if (path.extension() != ".iconseq" || !name.starts_with("copy-"))
                continue;
            const auto number = std::stoull(name.substr(5));
            if (number <= newestNumber)
                continue;
            newestNumber = number;
            if (!copiesAreWanted)
                continue;
            newestCopy = songIn(disk, path);
            timeOfCopy = timeWhenCopied(path);
        }
    }

    /// When the app took the song for this copy, which is before it could write it.
    int timeWhenCopied(fs::path copy) const
    {
        const std::string facts = disk.at(copy.replace_extension(".json")).value_or("");
        const std::string name = "\"written\": ";
        const std::size_t written = facts.find(name);
        REQUIRE(written != std::string::npos);
        const auto known = timeOfSecond.find(std::stoll(facts.substr(written + name.size())));
        return known == timeOfSecond.end() ? 0 : known->second;
    }

    void require(bool isTrue, const std::string& what)
    {
        if (isTrue || failed)
            return;
        failed = true;
        story += "\nWRONG: " + what;
    }

    void checkWhatIsLeft()
    {
        const bool dot = app->keeper->hasUnsavedChanges();
        const fs::path file = app->keeper->file();
        rememberCopies();
        hearTroubles();
        const auto copy = dot && timeOfCopy > timeAllWasSafe ? newestCopy : std::nullopt;

        // Killed: its last moments do not reach the disk.
        const auto files = disk.files;
        const auto folders = disk.folders;
        app->keeper->onChange = {};
        disk.beforeCall = {};
        disk.repair();
        disk.restart();
        app.reset();
        disk.files = files;
        disk.folders = folders;
        disk.killApp();
        start();
        left = app->leftCopies();
        app->wait(11);
        hearTroubles();
        app->finishAll();

        std::vector<std::string> offered;
        for (const LeftCopy& each : left)
            offered.push_back(songIn(disk, each.copy).value_or("a broken file"));
        require(offered.size() <= 1, "more than one song is offered");
        const auto isInFile = [&](const std::string& state) {
            return std::ranges::any_of(places, [&](const fs::path& place) { return songIn(disk, place) == state; });
        };
        if (!dot) {
            require(offered.empty(), "there was no dot, but a song is offered");
            require(file.empty() || songIn(disk, file) == current, "there was no dot, but the file holds another song");
        } else if (copy) {
            for (const std::string& each : offered)
                note("offered " + each);
            for (const fs::path& place : places)
                note(textOf(place) + " holds " + songIn(disk, place).value_or("nothing"));
            const auto isLater = [&](const fs::path& place) {
                const auto held = songIn(disk, place);
                return held && lastSave.contains(*held) && lastSave[*held] >= timeOfCopy;
            };
            require(offered == std::vector{*copy} || isInFile(*copy) || std::ranges::any_of(places, isLater),
                    "the newest copy held " + *copy + ", and it is gone");
        }
        checkFiles();
    }

    void checkFiles()
    {
        require(disk.at(desktop / "Letter.txt") == theirs, "somebody else's file has changed");
        const auto isThere = [this](const std::string& text) {
            return std::ranges::any_of(disk.files, [&](const auto& each) { return each.second.contents == text; });
        };
        require(std::ranges::all_of(theirExports, isThere), "another program's file is gone, and nobody agreed to that");
        for (const fs::path& path : disk.filesIn(fs::path("/"))) {
            const std::string name = textOf(path.filename());
            require(!name.ends_with(".note"), name + " is left");
            const bool isBackup = name.find(" backup") != std::string::npos;
            require(!isBackup || failing || othersAreAtWork, name + " is left, although the disk always worked");
            if (isBackup || name.ends_with(".saving"))
                require(toldAbout.contains(path), name + " is left, and nobody says so");
        }
    }

    void recoverOrOpen()
    {
        note("next start");
        newestNumber = 0;
        if (left.empty()) {
            open(newState(), {});
            return;
        }
        const std::string state = songIn(disk, left[0].copy).value_or("");
        app->recover(left[0]);
        history = {state};
        position = 0;
        inFile.clear();
        show(state);
        rememberCopies();
        timeOfCopy = ++time;
        left.clear();
    }

    std::mt19937 random;
    FakeDisk disk;
    std::optional<TestApp> app;
    bool failing = false;
    bool othersAreAtWork = false;
    bool isWorking = false;
    bool copiesAreWanted = true; ///< Not after Don't save.
    int states = 0;
    int time = 0;
    std::vector<std::string> history;
    int position = 0;
    std::string current;
    std::map<std::string, int> lastSave;   ///< When somebody chose Save for this state.
    std::map<long long, int> timeOfSecond; ///< The app writes down the second when it makes a copy.
    std::set<fs::path> toldAbout;          ///< Files that the app left, and said so.
    std::set<std::string> theirExports;    ///< Another program's files that nobody has agreed to replace.
    std::optional<std::string> newestCopy;
    int timeOfCopy = 0;
    std::set<std::string> inFile; ///< What the song's own file holds, as far as somebody can know.
    int timeAllWasSafe = 0;       ///< When one of these was on the screen last. Copies from before do not matter.
    unsigned long long newestNumber = 0;
    std::vector<LeftCopy> left;
};

} // namespace

TEST_CASE("killed at random: no work is lost, and nothing is offered without a dot")
{
    const auto first = static_cast<unsigned>(test::fromEnvironment("ICONSEQUENCE_KILLED_FIRST", 1));
    const auto runs = static_cast<unsigned>(test::fromEnvironment("ICONSEQUENCE_KILLED_RUNS", 1'000));
    int wrong = 0;
    for (unsigned seed = first; seed < first + runs && wrong < 3; ++seed) {
        Person person(seed);
        person.live();
        CAPTURE(seed);
        CAPTURE(person.story);
        CHECK(!person.failed);
        wrong += person.failed ? 1 : 0;
    }
}
