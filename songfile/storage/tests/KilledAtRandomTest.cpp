#include "songfile/format/SongText.h"
#include "songfile/format/tests/Environment.h"
#include "songfile/format/tests/TestSongs.h"
#include "songfile/storage/tests/TestApp.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdio>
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
const fs::path exported = desktop / "Export.rib";
const std::string theirs = "a file that somebody else made";
const std::string spoilt = "not what was written";

/// Somebody at work for a while, until the app is killed. What they saw is written down here and not in the app, so
/// that it can be compared with what the next start finds.
class Person {
public:
    explicit Person(unsigned seed, bool alsoRenames = false, bool hasRealStick = false)
        : random(seed), renames(alsoRenames)
    {
        if (renames)
            places.push_back(desktop / "Night Song.rib");
        if (hasRealStick) // The other tests have one that renames in one step.
            disk.drivesThatRenameInSteps = {stick};
        disk.folders = {fs::path("/"), desktop, stick, fs::path("/") / "private"};
        disk.put(desktop / "Letter.txt", theirs);
        failing = chance(50);
        if (failing && chance(20))
            disk.failEvery("make folder", "", DiskResult::notAllowed); // At first, the app gets no folder of its own.
        start();
        open(newState(), {});
    }
    /// The app still uses the disk while it closes, when most of what is below is gone.
    ~Person() { disk.beforeCall = {}; }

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
        disk.beforeCall = [this](const std::string& kind, const fs::path& path) { inBetween(kind, path); };
    }

    std::string newState() { return "state " + std::to_string(++states); }

    /// Without a dot, everything is in its file.
    void look()
    {
        if (app->keeper->hasUnsavedChanges())
            return;
        timeAllWasSafe = time;
        if (isWorking && !isDeleting)
            checkDot();
    }

    void note(const std::string& what) { story += what + "; "; }

    void hear(const SaveEnd& end)
    {
        toldAbout.insert(end.leftThere.begin(), end.leftThere.end());
        app->keeper->filesWereShown(end);
    }

    void hearTroubles()
    {
        for (const KeeperTrouble& trouble : std::exchange(app->troubles, {})) {
            hear(trouble.save);
            if (!isWorking || trouble.number == 0 || !chance(30))
                continue;
            note("give up");
            hasGivenUp = true;
            app->keeper->giveUp(trouble.number);
        }
    }

    /// Nobody has changed the new song yet, so there is nothing to lose.
    void lookIfUntouched()
    {
        if (current == untouched)
            timeAllWasSafe = time;
    }

    void show(const std::string& state)
    {
        lookIfUntouched();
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
        untouched = state;
        ownFiles = {origin.file};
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
            chooseSave(current);
        const fs::path file = asCopy ? exported : places[random() % places.size()];
        const Agreed agreed = chance(80) ? app->agree(file) : Agreed();
        const bool mustGetName = !asCopy && isFree(file, agreed);
        std::erase_if(theirExports, [&](const std::string& text) { return checksumOf(text) == agreed; });
        note(std::string(asCopy ? "export " : "save ") + current + " in " + textOf(file.parent_path()));
        if (!asCopy) {
            beingSaved.insert(file);
            ++savesChosen;
        }
        const auto then = [this, asCopy, mustGetName, file, state = current](const SaveEnd& end) {
            require(!mustGetName || end.trouble != SaveTrouble::nameIsTaken, "nobody took the name, but the app says so");
            if (asCopy) {
                note(end.saved ? "saved" : "not saved");
                hear(end);
            } else {
                hearOwnSave(file, state, end);
            }
        };
        if (asCopy)
            app->keeper->saveCopy(app->keeper->songToExport(), file, agreed, then);
        else
            app->keeper->save(file, agreed, then);
    }

    void chooseSave(const std::string& state)
    {
        lastSave[state] = time;
        chosen.push_back(state);
    }

    void hearOwnSave(const fs::path& file, const std::string& state, const SaveEnd& end)
    {
        note(end.saved ? "saved" : "not saved");
        hear(end);
        beingSaved.erase(beingSaved.find(file));
        if (end.finished && !end.saved)
            return;
        if (end.saved) {
            inFile.clear();
            untouched.clear();
            ownFiles.clear();
        }
        inFile.insert(state); // Or it may turn out later that it is.
        ownFiles.insert(whereIs(end.file)); // It can have been renamed since then.
        if (state == current)
            timeAllWasSafe = time;
    }

    void rename()
    {
        const fs::path from = app->keeper->file();
        const fs::path to = places[random() % places.size()];
        if (from.empty()) // First, the song needs a file.
            return save(false);
        const bool isMove = states % 2 == 0 && chance(50);
        const bool mustWork = !failing && from != to && disk.has(from) && !disk.has(to) && isFree(from, {}) &&
                              app->keeper->nextSave() == NextSave::goesAhead;
        const bool isSaving = !beingSaved.empty();
        const auto hearRename = [this, isMove, isSaving, mustWork, before = savesChosen](const RenameEnd& end) {
            note(end.renamed ? "renamed" : "not renamed");
            const bool hasOtherFile = savesChosen != before; // The person chose Save as between the two steps.
            require(end.renamed || !mustWork || hasOtherFile, "nothing was in the way of a rename, but the app says so");
            // A move is about the file. By then, the song can have got another one from Save as.
            const bool mustFollow = end.renamed && !(isMove && (isSaving || hasOtherFile));
            require(app->keeper->file() == end.file || !mustFollow, "the song has not followed its file");
        };
        if (isMove || chance(50)) {
            note((isMove ? "move " : "rename ") + textOf(from) + " to " + textOf(to));
            if (isMove)
                app->keeper->moveFile(from, to, hearRename);
            else
                app->keeper->renameFile(to, hearRename);
            return;
        }
        note("save " + current + " and rename " + textOf(from) + " to " + textOf(to));
        chooseSave(current);
        beingSaved.insert(from);
        app->keeper->rename(to, chance(80) ? app->agree(from) : Agreed(),
                            [this, from, hearRename, state = current](const SaveEnd& save, const RenameEnd& end) {
                                hearOwnSave(from, state, save);
                                if (save.saved)
                                    hearRename(end);
                            });
    }

    /// The app hears of a rename a little later than the disk.
    fs::path whereIs(fs::path file) const
    {
        for (std::size_t most = places.size(); most > 0 && !disk.has(file) && movedTo.contains(file); --most)
            file = movedTo.at(file);
        return file;
    }

    /// Whether nothing stands in the way of a save that starts now, if the disk works.
    bool isFree(const fs::path& file, const Agreed& agreed) const
    {
        const auto there = disk.at(file);
        const bool isAgreed = agreed == (there ? Agreed(checksumOf(*there)) : Agreed());
        const bool isOwn = app->keeper->file() == file && app->keeper->nextSave() == NextSave::goesAhead;
        // One that is not finished can still give the file another content.
        const bool hasNotes = std::ranges::any_of(
            disk.files, [](const auto& each) { return textOf(each.first.filename()).ends_with(".note"); });
        return (isAgreed || isOwn) && !hasNotes && !hasGivenUp && !app->keeper->isSaving();
    }

    /// Without a dot, the person closes the song without a question.
    void checkDot()
    {
        const fs::path file = whereIs(app->keeper->file());
        require(app->keeper->hasUnsavedChanges() || file.empty() || songIn(disk, file) == current,
                "there is no dot, but the file holds another song");
    }

    void deleteOwnFile()
    {
        if (chance(70)) { // Most people do that when everything is saved.
            save(false);
            app->finishAll();
        }
        const fs::path file = app->keeper->file();
        if (!disk.has(file) || app->keeper->isSaving())
            return;
        note("delete " + textOf(file));
        if (isLaterThanCopy(file))
            newestCopy.reset(); // The save dropped it, and now the person has deleted what took its place.
        disk.takeAway(file);
        lastHeld.erase(file);
        inFile.clear();
        isDeleting = true;
        app->keeper->fileWasDeleted(file, [this] { checkDot(); });
        app->keeper->whenNoSaveRuns([this] { checkDot(); });
        for (int count = upTo(6); count > 0; --count)
            step(static_cast<Lane>(upTo(3) - 1)); // Each thread goes at its own speed.
        app->finishAll();
        isDeleting = false;
    }

    /// Don't save, and then a new song.
    void closeSong()
    {
        note("don't save");
        const std::string next = newState();
        bool gone = false;
        copiesAreWanted = false;
        app->keeper->whenNoSaveRuns([&] {
            checkDot();
            app->keeper->dropCopies([&](bool isGone) { gone = isGone; });
        });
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
        if (chance(50)) {
            failOneThing();
            return;
        }
        const std::vector<DiskResult> ways{DiskResult::full, DiskResult::inUse, DiskResult::notAllowed,
                                           DiskResult::unreachable, DiskResult::failed};
        note("failing");
        // Not both in one call: compilers do that in different orders, and a seed must do the same on every system.
        const DiskResult way = ways[random() % ways.size()];
        disk.failFrom(disk.calls() + upTo(30), way);
    }

    /// Everything else goes on, so that the app gets further than on a disk that is gone.
    void failOneThing()
    {
        const std::vector<std::pair<std::string, std::string>> things{
            {"list", "saves"}, {"read", ".note"}, {"read", "save-" + std::to_string(upTo(6)) + ".note"},
            {"read", " backup"}, {"read", "Song.rib"}, {"rename", "Song.rib"}, {"remove", "copy-"}};
        const auto& [kind, name] = things[random() % things.size()];
        note("no " + kind + " of " + name);
        disk.failEvery(kind, name, DiskResult::inUse);
    }

    /// The drive says that all is well, but the new copy cannot be read any more.
    void spoilNewCopy(const std::string& kind, const fs::path& path)
    {
        const fs::path copy = std::exchange(newestRenamed, {});
        if (failing && isWorking && disk.has(copy) && chance(5)) {
            note("spoil a copy");
            disk.files[copy].contents = spoilt;
        }
        if (kind == "rename" && textOf(path.filename()).starts_with("copy-"))
            newestRenamed = path;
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
    void inBetween(const std::string& kind, const fs::path& path)
    {
        spoilNewCopy(kind, path);
        rememberCopies();
        rememberPlaces();
        if (kind == "rename")
            newestTarget = path;
        const bool isSong = path.extension() == ".rib" || path.extension() == ".song"; // A recovery copy, too.
        if (diesBetweenRenames && kind == "rename" && isSong && !disk.has(path))
            throw Stopped{};
        const bool isPlace = std::ranges::find(places, path) != places.end();
        if (failing && isWorking && kind == "rename" && isPlace && chance(10)) {
            note("busy after its rename");
            disk.failEvery("read", "Song.rib", DiskResult::inUse); // By a virus scanner, for example.
        }
        if (failing && isWorking && chance(3))
            disk.repair(); // Many troubles are over in a moment.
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
        if (renames && chance(15))
            return rename();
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
        else if (what <= 93)
            step(Lane::screen);
        else if (what <= 96)
            disturb();
        else if (what <= 97)
            hearTroubles();
        else if (what <= 98 && chance(50))
            otherProgramSaves();
        else if (what <= 98)
            deleteOwnFile();
        else
            closeSong();
    }

    void workUntilKilled()
    {
        const auto moment = static_cast<FakeDisk::Moment>(upTo(3) - 1);
        disk.stopAt(disk.calls() + upTo(250), moment);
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
            if (path.extension() != ".song" || !name.starts_with("copy-"))
                continue;
            const auto number = std::stoull(name.substr(5));
            if (number <= newestNumber || file.contents == spoilt)
                continue;
            newestNumber = number;
            if (!copiesAreWanted)
                continue;
            newestCopy = songIn(disk, path);
            timeOfCopy = timeWhenCopied(path);
        }
    }

    /// After a call that gave a file this name. No save does that with a file that was in one of the places.
    void followRename(const fs::path& to)
    {
        const auto isMoved = [&](const auto& held) {
            return held.first != to && !disk.has(held.first) && disk.at(to) == held.second;
        };
        const auto held = std::ranges::find_if(lastHeld, isMoved);
        if (std::ranges::find(places, to) == places.end() || held == lastHeld.end())
            return;
        const fs::path from = held->first;
        movedTo[from] = to;
        movedTo.erase(to);
        lastHeld.erase(held);
        if (ownFiles.erase(from) > 0 || beingSaved.contains(from)) // From now on, its recovery copy is for the new name.
            ownFiles.insert(to);
    }

    void rememberPlaces()
    {
        followRename(std::exchange(newestTarget, {}));
        for (const fs::path& place : places)
            if (const auto held = disk.at(place))
                lastHeld[place] = *held;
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
        rememberCopies();
        rememberPlaces();
        const fs::path file = whereIs(app->keeper->file());
        hearTroubles();
        lookIfUntouched();
        const auto copy = dot && timeOfCopy > timeAllWasSafe ? newestCopy : std::nullopt;
        // The app may not have come to the answer of a save that has its file.
        ownFiles.insert(beingSaved.begin(), beingSaved.end());
        beingSaved.clear();

        killAndStart();
        if (failing && chance(30)) {
            failOneThing();
            static_cast<void>(app->leftCopies());
            app->wait(11);
            hearTroubles();
            if (chance(50))
                saveAnotherSong();
            killAndStart();
        }
        left = app->leftCopies();
        app->wait(11);
        hearTroubles();
        app->finishAll();

        std::vector<std::string> offered;
        for (const LeftCopy& each : left)
            offered.push_back(disk.at(each.copy) == spoilt ? "a spoilt copy" : songIn(disk, each.copy).value_or(""));
        require(offered.size() <= 1, "more than one song is offered");
        for (const LeftCopy& each : left)
            require(ownFiles.contains(each.original), "a song is offered for " + textOf(each.original) +
                                                          ", but it has been saved somewhere else since");
        const auto isInFile = [&](const std::string& state) {
            return std::ranges::any_of(ownFiles, [&](const fs::path& place) { return songIn(disk, place) == state; });
        };
        if (!dot && !isDeleting) {
            require(offered.empty(), "there was no dot, but a song is offered");
            require(file.empty() || file == overwritten || songIn(disk, file) == current,
                    "there was no dot, but the file holds another song");
        } else if (copy) {
            for (const std::string& each : offered)
                note("offered " + each);
            for (const fs::path& place : places)
                note(textOf(place) + " holds " + songIn(disk, place).value_or("nothing"));
            const auto isLater = [this](const fs::path& place) { return isLaterThanCopy(place); };
            require(offered == std::vector{*copy} || isInFile(*copy) || std::ranges::any_of(places, isLater),
                    "the newest copy held " + *copy + ", and it is gone");
        }
        checkFiles();
        hasGivenUp = false;
        isDeleting = false;
        overwritten.clear();
        lastHeld.clear();
        movedTo.clear();
    }

    /// Somebody goes on, although the app does not know yet how its earlier saves ended, and is killed again.
    void saveAnotherSong()
    {
        const bool isOnStick = std::ranges::any_of(disk.filesIn(stick), [](const fs::path& path) {
            return textOf(path.filename()).find(" backup") != std::string::npos;
        });
        const fs::path file = places[isOnStick || chance(30) ? 1 : 0]; // Where an earlier save may not be finished.
        const std::string state = newState();
        note("save another song, " + state + ", in " + textOf(file.parent_path()));
        chooseSave(state);
        overwritten = file;
        copiesAreWanted = false;
        diesBetweenRenames = chance(50);
        disk.stopAt(disk.calls() + upTo(100), FakeDisk::Moment::before);
        try {
            app->open(state);
            app->keeper->save(file, app->agree(file), [this](const SaveEnd& end) { hear(end); });
            app->finishAll();
        } catch (const Stopped&) {
        }
        diesBetweenRenames = false;
    }

    /// Whether this place holds a song that was saved after the newest copy was made.
    bool isLaterThanCopy(const fs::path& place) const
    {
        const auto held = songIn(disk, place);
        const auto save = held ? lastSave.find(*held) : lastSave.end();
        return save != lastSave.end() && save->second >= timeOfCopy;
    }

    /// Its last moments do not reach the disk.
    void killAndStart()
    {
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
    }

    /// When the app is killed within a rename on a stick, the next start can go on with that save.
    bool isLaterSaveOnStick(const fs::path& place, const std::string& held) const
    {
        const auto now = songIn(disk, place);
        const auto before = songFromText(held, test::synthRules());
        if (!disk.drivesThatRenameInSteps.contains(place.parent_path()) || !now || !before)
            return false;
        const auto first = std::ranges::find(chosen, before.value().song.name);
        return std::find(first, chosen.end(), *now) != chosen.end();
    }

    void checkFiles()
    {
        for (const auto& [place, held] : lastHeld)
            require(hasGivenUp || disk.at(place) == held || isLaterSaveOnStick(place, held),
                    textOf(place) + " does not hold its newest song any more");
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
            if (isBackup || name.ends_with(".saving") || name.ends_with(" new.rib"))
                require(toldAbout.contains(path), name + " is left, and nobody says so");
        }
    }

    void recoverOrOpen()
    {
        note("next start");
        newestNumber = 0;
        if (!left.empty() && disk.at(left[0].copy) == spoilt) { // There was no older one, so nothing can be recovered.
            note("delete the spoilt copy");
            app->keeper->deleteCopy(left[0], [this](bool isGone) { require(isGone, "a spoilt copy cannot be deleted"); });
            app->finishAll();
            left.clear();
        }
        if (left.empty()) {
            open(newState(), {});
            return;
        }
        const std::string state = songIn(disk, left[0].copy).value_or("");
        app->recover(left[0]);
        history = {state};
        position = 0;
        inFile.clear();
        untouched.clear();
        show(state);
        rememberCopies();
        timeOfCopy = ++time;
        left.clear();
    }

    std::mt19937 random;
    const bool renames;
    std::vector<fs::path> places{desktop / "Song.rib", stick / "Song.rib"};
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
    std::string untouched;                   ///< The new song as it was opened. Empty once a file holds it or another.
    std::set<fs::path> ownFiles;             ///< What the song's own file can be, as far as somebody can know.
    std::multiset<fs::path> beingSaved;      ///< Where Save has been chosen and no answer has come yet.
    std::map<fs::path, std::string> lastHeld; ///< The newest content of each of the places.
    std::map<fs::path, fs::path> movedTo;     ///< Since the last start, by the old names.
    fs::path newestTarget;                    ///< Of a rename in the call before this one.
    int savesChosen = 0;
    fs::path newestRenamed;                  ///< The copy that got its name in the call before this one.
    bool hasGivenUp = false;                 ///< Then a file can stay where a save has put it aside.
    bool isDeleting = false;                 ///< The dot is not right yet.
    bool diesBetweenRenames = false;         ///< The app is killed when no file has the song's name.
    fs::path overwritten;                    ///< Another song was saved in this place since the last crash.
    std::map<std::string, int> lastSave;   ///< When somebody chose Save for this state.
    std::vector<std::string> chosen;       ///< The same states, one after the other.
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

void checkPersons(bool alsoRename, bool hasRealStick = false)
{
    const auto first = static_cast<unsigned>(test::fromEnvironment("ICONSEQUENCE_KILLED_FIRST", 1));
    const auto runs = static_cast<unsigned>(test::fromEnvironment("ICONSEQUENCE_KILLED_RUNS", 200));
    const bool showsProgress = test::showsProgress();
    int wrong = 0;
    for (unsigned seed = first; seed < first + runs && wrong < 3; ++seed) {
        if (showsProgress) // Before the run, so that the last number is the one that a crash came from.
            std::fprintf(stderr, "%u ", seed);
        std::fflush(stderr);
        Person person(seed, alsoRename, hasRealStick);
        person.live();
        CAPTURE(seed);
        CAPTURE(person.story);
        CHECK(!person.failed);
        wrong += person.failed ? 1 : 0;
    }
}

} // namespace

TEST_CASE("killed at random: no work is lost, and nothing is offered without a dot")
{
    checkPersons(false);
}

TEST_CASE("killed at random: also when the person renames the song")
{
    checkPersons(true);
}

TEST_CASE("killed at random: also with a stick on which a rename is not one step")
{
    checkPersons(false, true);
}
