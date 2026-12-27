#pragma once

#include "app.h"
#include "songfile/storage/Disk.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

namespace iconsequence::test {

// The real disk, on which another program can do something right before one of the app's renames, or on which
// renaming fails.
class DiskWithOthers final : public Disk {
    using Path = std::filesystem::path;

public:
    // Called on any thread before the drive answers anything about this path. It can take as long as it likes.
    std::function<void(const Path&)> beforeAnswer = [](const Path&) {};
    // Called on the thread that saves. An answer takes the place of what the app wanted to do.
    std::function<std::optional<DiskResult>(const Path& from, const Path& to)> beforeRename;
    std::function<std::optional<DiskResult>(const Path&)> beforeRead;
    std::function<std::optional<DiskResult>(const Path&)> beforeChecksum;
    std::function<std::optional<DiskResult>(const Path&)> beforeRemoveOurs;
    std::function<void(const Path&)> beforeMakeFile;
    std::function<std::optional<DiskResult>(const Path&)> insteadOfMakeFile;
    std::function<std::optional<DiskResult>(const Path&)> insteadOfAppend;
    std::function<std::optional<DiskResult>(const Path&)> insteadOfList;
    std::function<std::optional<DiskResult>(const Path&)> insteadOfListFolders;
    std::function<std::optional<DiskResult>(const Path&, std::vector<std::string>& names)> insteadOfListLinks;
    std::function<std::optional<bool>(const Path&, const Path&)> insteadOfIsSameFile;
    std::function<bool(const Path&)> cannotCompare;
    std::function<bool(const Path&)> isOut;                     // On a drive that somebody has taken out.
    std::function<std::string(const Path&)> driveNow;           // Its number. Or else the real one.
    std::function<bool(const Path&)> isInCloud;                 // And nowhere else.
    std::function<std::uint64_t(const Path& folder)> bytesFree; // Or else the real number.
    std::optional<int> writesUntilFull;                         // Into each new file. Or else it never gets full.
    bool isSafe = true;                                         // Or else it is a drive that cannot rename safely.
    bool canSeeLinks = true;

    Path resolved(const Path& path) override
    {
        beforeAnswer(path);
        return real.resolved(path);
    }
    Found look(const Path& path) override
    {
        beforeAnswer(path);
        return isOut && isOut(path) ? Found::unreachable : real.look(path);
    }
    bool isLink(const Path& path) override { return canSeeLinks && real.isLink(path); }
    bool isOnlyInCloud(const Path& path) override { return isInCloud ? isInCloud(path) : real.isOnlyInCloud(path); }
    std::string numberOfDrive(const Path& folder) override
    {
        if (isOut && isOut(folder))
            return {};
        return driveNow ? driveNow(folder) : real.numberOfDrive(folder);
    }
    bool canChange(const Path& path) override { return real.canChange(path); }
    DiskResult read(const Path& path, std::size_t mostBytes, std::string& contents) override
    {
        beforeAnswer(path);
        if (isOut && isOut(path))
            return DiskResult::unreachable;
        const auto answer = beforeRead ? beforeRead(path) : std::nullopt;
        return answer ? *answer : real.read(path, mostBytes, contents);
    }
    DiskResult checksum(const Path& path, Checksum& result) override
    {
        beforeAnswer(path);
        const auto answer = beforeChecksum ? beforeChecksum(path) : std::nullopt;
        return answer ? *answer : real.checksum(path, result);
    }
    std::optional<std::uint64_t> sizeOf(const Path& path) override { return real.sizeOf(path); }
    DiskResult list(const Path& folder, std::vector<FileInFolder>& files) override
    {
        const auto answer = insteadOfList ? insteadOfList(folder) : std::nullopt;
        return answer ? *answer : asOnWindows(real.list(folder, files));
    }
    DiskResult listFolders(const Path& folder, std::vector<std::string>& names) override
    {
        const auto answer = insteadOfListFolders ? insteadOfListFolders(folder) : std::nullopt;
        return answer ? *answer : asOnWindows(real.listFolders(folder, names));
    }
    DiskResult listLinksToMissingDrives(const Path& folder, std::vector<std::string>& names) override
    {
        const auto answer = insteadOfListLinks ? insteadOfListLinks(folder, names) : std::nullopt;
        return answer ? *answer : asOnWindows(real.listLinksToMissingDrives(folder, names));
    }
    DiskResult browse(const Path& folder, const std::function<bool(std::string_view)>& isWanted, const GoOn& goOn,
                      std::vector<NameToShow>& found) override
    {
        return real.browse(folder, isWanted, goOn, found);
    }
    std::vector<Path> drives() override { return real.drives(); }
    bool canRenameSafely(const Path& folder) override { return isSafe && real.canRenameSafely(folder); }
    std::optional<std::uint64_t> freeSpace(const Path& folder) override
    {
        return bytesFree ? std::optional{bytesFree(folder)} : real.freeSpace(folder);
    }
    std::optional<bool> isSameFile(const Path& one, const Path& other) override
    {
        beforeAnswer(one);
        beforeAnswer(other);
        if (const auto answer = insteadOfIsSameFile ? insteadOfIsSameFile(one, other) : std::nullopt)
            return answer;
        // The real one does not ask the system about two equal names.
        const auto isUnknown = one != other && cannotCompare && (cannotCompare(one) || cannotCompare(other));
        return isUnknown ? std::nullopt : real.isSameFile(one, other);
    }
    DiskResult makeFile(const Path& path, std::unique_ptr<NewFile>& file) override
    {
        if (beforeMakeFile)
            beforeMakeFile(path);
        if (const auto answer = insteadOfMakeFile ? insteadOfMakeFile(path) : std::nullopt)
            return *answer;
        const auto made = real.makeFile(path, file);
        if (made == DiskResult::done && writesUntilFull)
            file = std::make_unique<FileThatGetsFull>(std::move(file), *writesUntilFull);
        return made;
    }
    DiskResult append(const Path& path, std::string_view contents) override
    {
        const auto answer = insteadOfAppend ? insteadOfAppend(path) : std::nullopt;
        return answer ? *answer : real.append(path, contents);
    }
    DiskResult flush(const Path& path) override { return real.flush(path); }
    DiskResult setChanged(const Path& path, std::filesystem::file_time_type time) override
    {
        return real.setChanged(path, time);
    }
    DiskResult rename(const Path& from, const Path& to) override
    {
        const auto answer = beforeRename ? beforeRename(from, to) : std::nullopt;
        return answer ? *answer : real.rename(from, to);
    }
    DiskResult remove(const Path& path) override { return real.remove(path); }
    DiskResult removeOurs(const Path& path, const Checksum& content) override
    {
        const auto answer = beforeRemoveOurs ? beforeRemoveOurs(path) : std::nullopt;
        return answer ? *answer : real.removeOurs(path, content);
    }
    DiskResult makeFolder(const Path& folder) override { return real.makeFolder(folder); }
    DiskResult removeEmptyFolder(const Path& folder) override { return real.removeEmptyFolder(folder); }
    DiskResult lock(const Path& file, std::unique_ptr<FolderLock>& lock) override { return real.lock(file, lock); }

private:
    // It says the same about a folder that is not there and about a drive that is out.
    static DiskResult asOnWindows(DiskResult listed)
    {
        return listed == DiskResult::missing ? DiskResult::unreachable : listed;
    }

    class FileThatGetsFull final : public NewFile {
    public:
        FileThatGetsFull(std::unique_ptr<NewFile> realFile, int writes) : file(std::move(realFile)), writesLeft(writes)
        {
        }
        DiskResult write(std::string_view bytes) override
        {
            return writesLeft-- > 0 ? file->write(bytes) : DiskResult::full;
        }
        DiskResult flush() override { return file->flush(); }
        DiskResult readBack(Checksum& result, const GoOn& goOn) override { return file->readBack(result, goOn); }
        DiskResult discard() override { return file->discard(); }

    private:
        std::unique_ptr<NewFile> file;
        int writesLeft;
    };

    Disk& real = realDisk();
};

// A folder whose drive can stop answering, and the disk with that drive. It stays until the program ends, because a
// thread that still waits when its test is over needs its disk.
class DriveThatHangs {
public:
    DriveThatHangs() : all(*lasting().emplace_back(std::make_unique<Lasting>()))
    {
        all.disk.beforeAnswer = [&state = all](const auto& path) { state.waitFor(path); };
    }
    ~DriveThatHangs() { letAnswer(); }
    DriveThatHangs(const DriveThatHangs&) = delete;
    DriveThatHangs& operator=(const DriveThatHangs&) = delete;

    // From now on, whoever asks for anything in this folder waits, after so many more answers.
    void stopAnswering(const std::filesystem::path& folder, int answersBefore = 0)
    {
        const std::lock_guard guard(all.mutex);
        all.dead = folder;
        all.answersBefore = answersBefore;
        all.holdsNewOnes = true;
    }
    void letAnswer()
    {
        const std::lock_guard guard(all.mutex);
        all.dead.clear();
        all.changed.notify_all();
    }
    // Whoever waits by now goes on waiting.
    void letNewOnesAnswer()
    {
        const std::lock_guard guard(all.mutex);
        all.holdsNewOnes = false;
    }
    bool isAsked() const // And has not answered yet.
    {
        const std::lock_guard guard(all.mutex);
        return all.waiting > 0;
    }
    DiskWithOthers& disk() const { return all.disk; }
    // For what does not go through the disk, such as the Recycle Bin.
    void waitFor(const std::filesystem::path& path) const { all.waitFor(path); }

private:
    struct Lasting {
        void waitFor(const std::filesystem::path& path)
        {
            std::unique_lock guard(mutex);
            const auto isDead = [&] {
                return !dead.empty() && std::ranges::mismatch(path, dead).in2 == dead.end();
            };
            if (!isDead() || !holdsNewOnes || answersBefore-- > 0)
                return;
            ++waiting;
            changed.wait(guard, [&] { return !isDead(); });
            --waiting;
        }

        DiskWithOthers disk;
        std::mutex mutex;
        std::condition_variable changed;
        std::filesystem::path dead;
        bool holdsNewOnes = true;
        int answersBefore = 0;
        int waiting = 0;
    };
    static std::vector<std::unique_ptr<Lasting>>& lasting()
    {
        static auto& every = *new std::vector<std::unique_ptr<Lasting>>;
        return every;
    }

    Lasting& all;
};

// Stops the thread that is about to make a file in this folder, until the test lets it go on.
class Hold {
public:
    Hold(DiskWithOthers& disk, std::filesystem::path folder)
    {
        disk.beforeMakeFile = [state = state, folder = std::move(folder)](const auto& path) {
            if (path.parent_path() != folder)
                return;
            state->isHeld = true;
            state->mayGo.wait();
        };
    }
    ~Hold() { letGo(); }
    Hold(const Hold&) = delete;
    Hold& operator=(const Hold&) = delete;

    bool isHeld() const { return state->isHeld; }
    void letGo() { state->mayGo.signal(); }

private:
    struct State {
        std::atomic<bool> isHeld = false;
        juce::WaitableEvent mayGo{true};
    };
    std::shared_ptr<State> state = std::make_shared<State>(); // The other thread can need it for longer than this.
};

// The drive needs a while to read this file, such as one that is only in the cloud. The test lets it go on.
class HeldFile {
public:
    // atTime 2 is the second time that the app reads it.
    HeldFile(DiskWithOthers& disk, const std::filesystem::path& file, int atTime = 1)
    {
        disk.beforeChecksum =
            disk.beforeRead = [state = state, file, atTime](const auto& path) -> std::optional<DiskResult> {
            if (path != file || ++state->times < atTime)
                return std::nullopt;
            state->isHeld = true;
            state->mayGo.wait();
            return state->fails ? std::optional{DiskResult::unreachable} : std::nullopt;
        };
    }
    ~HeldFile() { letGo(); }
    HeldFile(const HeldFile&) = delete;
    HeldFile& operator=(const HeldFile&) = delete;

    bool isHeld() const { return state->isHeld; }
    void letGo() { state->mayGo.signal(); }
    void fail()
    {
        state->fails = true;
        letGo();
    }

private:
    struct State {
        std::atomic<int> times = 0;
        std::atomic<bool> isHeld = false;
        std::atomic<bool> fails = false;
        juce::WaitableEvent mayGo{true};
    };
    std::shared_ptr<State> state = std::make_shared<State>(); // The other thread can need it for longer than this.
};

} // namespace iconsequence::test
