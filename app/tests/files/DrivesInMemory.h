#pragma once

#include "app.h"
#include "songfile/storage/FolderWork.h"
#include "songfile/storage/SongKeeper.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <condition_variable>
#include <deque>
#include <limits>
#include <map>
#include <mutex>
#include <set>
#include <vector>

namespace iconsequence::test {

// Drives with folders and songs that are nowhere but here. Each drive can be slow, dead or out. Nothing can be written.
class DrivesInMemory final : public Disk {
public:
    using Path = std::filesystem::path;

    // Stays until the program ends, because a thread that still waits when its test is over needs its disk.
    static DrivesInMemory& make()
    {
        static auto& all = *new std::deque<DrivesInMemory>;
        return all.emplace_back();
    }

    void addDrive(const Path& drive)
    {
        const std::lock_guard guard(mutex);
        allDrives.push_back(drive);
        addWithFoldersAround(drive);
    }
    void addFolder(const Path& folder)
    {
        const std::lock_guard guard(mutex);
        addWithFoldersAround(folder);
    }
    void addSong(const Path& song, int daysAgo = 0) { addFile(song, daysAgo, ++newestFile); }
    // Another name for the same file. It is no link, and both count as much.
    void addHardLink(const Path& song, const Path& other) { addFile(song, 0, things.at(other).file); }
    void addLink(const Path& name, const Path& leadsTo)
    {
        const std::lock_guard guard(mutex);
        addWithFoldersAround(name.parent_path());
        links[name] = leadsTo;
    }
    // A second way to the same drive, such as another name of a server. Nobody can tell that from the path.
    void addOtherWay(const Path& name, const Path& drive)
    {
        const std::lock_guard guard(mutex);
        otherWays[name] = drive;
    }
    void takeAway(const Path& path) // As another program does. A folder goes with everything in it.
    {
        const std::lock_guard guard(mutex);
        std::erase_if(things, [&](const auto& each) { return isIn(each.first, path); });
        links.erase(path);
    }
    void giveName(const Path& from, const Path& to)
    {
        const std::lock_guard guard(mutex);
        std::map<Path, Thing> moved;
        for (const auto& [path, thing] : things)
            moved[isIn(path, from) ? (path == from ? to : to / path.lexically_relative(from)) : path] = thing;
        things = std::move(moved);
    }

    void takeOut(const Path& drive) { set(drive, State::out); }
    void refuse(const Path& folder) { set(folder, State::refuses); }
    void fail(const Path& folder) { set(folder, State::fails); }
    // Whoever asks for anything there waits until letAnswer().
    void stopAnswering(const Path& folder) { set(folder, State::waits); }
    void letAnswer(const Path& folder)
    {
        const std::lock_guard guard(mutex);
        states.erase(folder);
        answers.notify_all();
    }
    // Whoever waits by now goes on waiting.
    void letNewOnesAnswer()
    {
        const std::lock_guard guard(mutex);
        lastThatWaits = questionsAsked;
    }
    // As the system tells it. Without this, nobody knows it.
    void setNumber(const Path& drive, const std::string& number)
    {
        const std::lock_guard guard(mutex);
        numbers[drive] = number;
    }
    // Whoever asks what is in it makes the system fetch it.
    void keepOnlyInCloud(const Path& song)
    {
        const std::lock_guard guard(mutex);
        inCloud.insert(song);
    }
    int timesFetched() const { return fetched; }
    // Two songs that hold the same. Without this, no two do.
    void copyContent(const Path& from, const Path& to)
    {
        const std::lock_guard guard(mutex);
        things.at(to).content = things.at(from).content;
    }
    // What the app knows of a song after it has read or saved it.
    SeenFile seen(const Path& song)
    {
        const std::lock_guard guard(mutex);
        const auto found = things.find(real(song));
        const auto file = follow(song, links);
        return {file, found == things.end() ? std::nullopt : std::optional{found->second.content}, numberOf(file)};
    }
    // A drive that cannot say whether two names lead to the same file.
    void cannotTellSameFile()
    {
        const std::lock_guard guard(mutex);
        cannotCompare = true;
    }
    bool isAsked() // And has not answered yet.
    {
        const std::lock_guard guard(mutex);
        return waiting > 0;
    }
    bool hasFile(const Path& path)
    {
        const std::lock_guard guard(mutex);
        const auto found = things.find(real(path));
        return found != things.end() && found->second.file != 0;
    }

    int timesAskedByScreen() const { return askedByScreen; } // It must never wait for a drive.

    std::vector<Path> drives() override
    {
        const std::lock_guard guard(mutex);
        return allDrives;
    }
    Path resolved(const Path& path) override
    {
        return ask(path, [&] { return follow(path, links); });
    }
    Found look(const Path& path) override
    {
        return ask(path, [&] {
            const auto place = real(path);
            const auto isOut = stateOf(place) == State::out;
            if (const auto thing = things.find(place); thing != things.end() && !isOut)
                return thing->second.file == 0 ? Found::folder : Found::file;
            if (links.contains(path)) // One that leads nowhere is there all the same.
                return Found::file;
            return things.contains(place.parent_path()) && !isOut ? Found::nothing : Found::unreachable;
        });
    }
    DiskResult browse(const Path& folder, const std::function<bool(std::string_view)>& isWanted, const GoOn&,
                      std::vector<NameToShow>& found) override
    {
        return ask(folder, [&] {
            const auto place = real(folder);
            if (const auto state = stateOf(place); state != State::answers)
                return state == State::out     ? DiskResult::unreachable
                       : state == State::fails ? DiskResult::failed
                                               : DiskResult::notAllowed;
            const auto atPlace = things.find(place);
            if (atPlace == things.end() || atPlace->second.file != 0)
                return DiskResult::missing;
            const auto add = [&](const Path& name, const Thing& what, bool isLink) {
                const auto text = textOf(name.filename());
                if (name.parent_path() == place && name != place && (what.file == 0 || isWanted(text)))
                    found.push_back({text, what.file == 0, what.changed, isLink});
            };
            std::vector<Path> names;
            for (const auto& [name, what] : things)
                if (name.parent_path() == place)
                    names.push_back(name);
            for (const auto& [name, leadsTo] : links)
                if (name.parent_path() == place)
                    names.push_back(name);
            std::ranges::sort(names);
            for (const Path& name : names) {
                if (const auto foundThing = things.find(name); foundThing != things.end()) {
                    add(name, foundThing->second, false);
                } else if (const auto target = things.find(real(name)); target != things.end()) {
                    add(name, target->second, true);
                }
            }
            return DiskResult::done;
        });
    }
    std::string numberOfDrive(const Path& folder) override
    {
        return ask(folder, [&] { return numberOf(follow(folder, links)); });
    }
    bool isOnlyInCloud(const Path& path) override
    {
        return ask(path, [&] { return inCloud.contains(real(path)); });
    }
    DiskResult checksum(const Path& path, Checksum& content) override
    {
        return ask(path, [&] {
            fetched += inCloud.contains(real(path)) ? 1 : 0;
            const auto found = things.find(real(path));
            if (found == things.end() || found->second.file == 0 || stateOf(real(path)) == State::out)
                return DiskResult::failed;
            content = found->second.content;
            return DiskResult::done;
        });
    }
    std::optional<bool> isSameFile(const Path& one, const Path& other) override
    {
        ask(other, [] { return true; });
        return ask(one, [&]() -> std::optional<bool> {
            const auto isOut = [&](const Path& path) { return stateOf(real(path)) == State::out; };
            if (cannotCompare || isOut(one) || isOut(other))
                return std::nullopt;
            const auto first = things.find(real(one)), second = things.find(real(other));
            if (first == things.end() || second == things.end())
                return std::nullopt;
            return first == second || (first->second.file != 0 && first->second.file == second->second.file);
        });
    }
    bool isLink(const Path& path) override
    {
        return ask(path, [&] { return links.contains(path); });
    }
    DiskResult listLinksToMissingDrives(const Path&, std::vector<std::string>&) override { return DiskResult::done; }

    // Nobody who only looks around needs these.
    bool canChange(const Path&) override { return unexpected(false); }
    DiskResult read(const Path&, std::size_t, std::string&) override { return unexpected(DiskResult::failed); }
    std::optional<std::uint64_t> sizeOf(const Path&) override { return unexpected(std::optional<std::uint64_t>{}); }
    DiskResult list(const Path&, std::vector<FileInFolder>&) override { return unexpected(DiskResult::failed); }
    DiskResult listFolders(const Path&, std::vector<std::string>&) override { return unexpected(DiskResult::failed); }
    bool canRenameSafely(const Path&) override { return unexpected(false); }
    std::optional<std::uint64_t> freeSpace(const Path&) override { return unexpected(std::optional<std::uint64_t>{}); }
    DiskResult makeFile(const Path&, std::unique_ptr<NewFile>&) override { return unexpected(DiskResult::failed); }
    DiskResult append(const Path&, std::string_view) override { return unexpected(DiskResult::failed); }
    DiskResult flush(const Path&) override { return unexpected(DiskResult::failed); }
    DiskResult setChanged(const Path&, std::filesystem::file_time_type) override
    {
        return unexpected(DiskResult::failed);
    }
    DiskResult rename(const Path&, const Path&) override { return unexpected(DiskResult::failed); }
    DiskResult remove(const Path&) override { return unexpected(DiskResult::failed); }
    DiskResult removeOurs(const Path&, const Checksum&) override { return unexpected(DiskResult::failed); }
    DiskResult makeFolder(const Path&) override { return unexpected(DiskResult::failed); }
    DiskResult removeEmptyFolder(const Path&) override { return unexpected(DiskResult::failed); }
    DiskResult lock(const Path&, std::unique_ptr<FolderLock>&) override { return unexpected(DiskResult::failed); }
    int unexpectedCalls() const { return othersCalled; }

private:
    enum class State { answers, waits, out, refuses, fails };
    struct Thing {
        int file = 0; // Its number. A folder has none.
        std::optional<std::filesystem::file_time_type> changed = {};
        Checksum content = {};
    };

    static bool isIn(const Path& path, const Path& folder)
    {
        return path == folder || (path.native().size() > folder.native().size() &&
                                  std::ranges::mismatch(path, folder).in2 == folder.end());
    }
    void addWithFoldersAround(const Path& folder)
    {
        for (auto each = folder; !things.contains(each); each = each.parent_path())
            things[each] = {};
    }
    void addFile(const Path& path, int daysAgo, int number)
    {
        const std::lock_guard guard(mutex);
        addWithFoldersAround(path.parent_path());
        things[path] = {number, now - std::chrono::hours(24 * daysAgo), checksumOf(std::to_string(number))};
    }
    void set(const Path& folder, State state)
    {
        const std::lock_guard guard(mutex);
        states[folder] = state;
    }
    State stateOf(const Path& path) const
    {
        const auto found = std::ranges::find_if(states, [&](const auto& each) { return isIn(path, each.first); });
        return found == states.end() ? State::answers : found->second;
    }
    std::string numberOf(const Path& path) const
    {
        const auto found = std::ranges::find_if(numbers, [&](const auto& each) { return isIn(path, each.first); });
        return found == numbers.end() || stateOf(path) == State::out ? std::string{} : found->second;
    }
    Path real(const Path& path) const
    {
        auto all = links;
        all.insert(otherWays.begin(), otherWays.end());
        return follow(path, all);
    }
    static Path follow(const Path& path, const std::map<Path, Path>& names)
    {
        Path at = withoutSeparatorAtEnd(path); // To a real disk, both ways to write a folder are the same.
        for (std::set<Path> seen; seen.insert(at).second;) {
            bool stepped = false;
            for (const auto& [name, leadsTo] : names)
                if (isIn(at, name)) {
                    at = at == name ? leadsTo : leadsTo / at.lexically_relative(name);
                    stepped = true;
                    break;
                }
            if (!stepped)
                break;
        }
        return at;
    }
    template <typename Work>
    std::invoke_result_t<Work> ask(const Path& path, Work work)
    {
        const auto isScreen = juce::MessageManager::existsAndIsCurrentThread();
        if (isScreen)
            ++askedByScreen;
        std::unique_lock guard(mutex);
        const auto number = ++questionsAsked;
        ++waiting;
        // The screen's thread is wrong here. Its test can only say so if it does not wait for ever.
        answers.wait(guard, [&] { return isScreen || number > lastThatWaits || stateOf(real(path)) != State::waits; });
        --waiting;
        return work();
    }
    template <typename Answer>
    Answer unexpected(Answer answer)
    {
        ++othersCalled;
        return answer;
    }

    const std::filesystem::file_time_type now = std::filesystem::file_time_type::clock::now();
    std::mutex mutex;
    std::vector<Path> allDrives;
    std::map<Path, Thing> things;
    std::map<Path, Path> links;
    std::map<Path, Path> otherWays;
    std::set<Path> inCloud;
    std::map<Path, State> states;
    std::map<Path, std::string, std::greater<>> numbers; // Of a drive before the one that it is in.
    std::condition_variable answers;
    int newestFile = 0;
    int questionsAsked = 0;
    int waiting = 0;
    int lastThatWaits = std::numeric_limits<int>::max();
    bool cannotCompare = false;
    std::atomic<int> askedByScreen = 0, othersCalled = 0, fetched = 0;
};

} // namespace iconsequence::test
