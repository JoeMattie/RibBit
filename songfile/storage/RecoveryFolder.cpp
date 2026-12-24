#include "songfile/storage/RecoveryFolder.h"

#include "songfile/format/CleanText.h"
#include "songfile/format/FileKind.h"
#include "songfile/format/JsonTree.h"
#include "songfile/format/JsonWriter.h"
#include "songfile/storage/NumberedName.h"
#include "songfile/storage/SafeSave.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

constexpr NumberedName songName{"copy-", songFile.ending};
constexpr NumberedName factsName{"copy-", ".json"};
constexpr NumberedName unfinishedName{"copy-", ".unfinished"};
constexpr std::size_t longestFacts = 1'000'000;

std::string textOfFacts(const CopyFacts& facts)
{
    JsonWriter json;
    json.beginObject();
    json.name("title");
    json.text(validText(facts.title));
    json.name("original");
    json.text(validText(textOf(facts.original)));
    json.name("keepOriginal");
    json.flag(facts.keepOriginal);
    json.name("written");
    json.whole(facts.secondsSince1970);
    json.endObject();
    return std::move(json).take();
}

CopyFacts factsFromText(std::string_view text)
{
    CopyFacts facts;
    JsonProblem problem{};
    const auto tree = JsonTree::read(text, problem);
    if (!tree)
        return facts;
    for (const JsonMember& member : tree->root().members()) {
        if (member.name == "title")
            facts.title = member.value.text().value_or("");
        if (member.name == "original")
            facts.original = pathOf(member.value.text().value_or(""));
        if (member.name == "keepOriginal")
            facts.keepOriginal = member.value.flag().value_or(false);
        if (member.name == "written")
            facts.secondsSince1970 = static_cast<std::int64_t>(std::clamp(member.value.number().value_or(0), 0.0, 1e15));
    }
    return facts;
}

} // namespace

RecoveryFolder::RecoveryFolder(Disk& usedDisk, std::unique_ptr<RunFolder> itsFolder)
    : disk(usedDisk), folder(std::move(itsFolder))
{
    for (const Kind kind : {Kind::song, Kind::facts, Kind::unfinished}) {
        const auto numbers = numbersOf(kind);
        const std::uint64_t newest = numbers && !numbers->empty() ? *numbers->rbegin() : 0;
        couldLook = couldLook && numbers;
        newestFound = std::max(newestFound, newest);
        if (kind == Kind::song)
            newestComplete = newest;
    }
    // A save that is settled later must not drop a copy that is made from now on.
    const auto newestInNotes = newestCopyInNotes(disk, notes());
    couldLook = couldLook && newestInNotes;
    newestFound = std::max(newestFound, newestInNotes.value_or(0));
}

Status RecoveryFolder::write(std::uint64_t number, std::string_view songText, const CopyFacts& facts)
{
    {
        const std::lock_guard guard(mutex);
        beingWritten.insert(number);
    }
    // The slow part does not hold up drop().
    DiskResult result = writeFiles(number, songText, facts);

    // From the look at the number until the copy has its name, nobody can drop it.
    const std::lock_guard guard(mutex);
    beingWritten.erase(number);
    const bool wanted = canGetItsName(number);
    if (wanted && result == DiskResult::done)
        result = disk.rename(fileOf(Kind::unfinished, number), fileOf(Kind::song, number));
    if (!wanted || result != DiskResult::done) {
        static_cast<void>(disk.remove(fileOf(Kind::unfinished, number)));
        static_cast<void>(disk.remove(fileOf(Kind::facts, number)));
        return wanted ? Status(cannotStart(result)) : Status(Done{});
    }
    newestComplete = number;
    removeUpTo(number - 1);
    return Done{};
}

DiskResult RecoveryFolder::writeFiles(std::uint64_t number, std::string_view songText, const CopyFacts& facts)
{
    const DiskResult result = writeNewFile(disk, fileOf(Kind::facts, number), textOfFacts(facts));
    return result == DiskResult::done ? writeNewFile(disk, fileOf(Kind::unfinished, number), songText) : result;
}

bool RecoveryFolder::canGetItsName(std::uint64_t number) const
{
    return number > newestDropped && number > newestComplete;
}

bool RecoveryFolder::drop(std::uint64_t newest)
{
    const std::lock_guard guard(mutex);
    newestDropped = std::max(newestDropped, newest);
    removeUpTo(newestDropped);
    return areGone(newestOfClosedSong, newestDropped);
}

bool RecoveryFolder::dropClosedSong(std::uint64_t newestOfSong)
{
    const std::lock_guard guard(mutex);
    newestOfClosedSong = std::max(newestOfClosedSong, newestOfSong);
    newestDropped = std::max(newestDropped, newestOfClosedSong);
    removeUpTo(newestOfClosedSong);
    return areGone(0, newestOfClosedSong);
}

bool RecoveryFolder::areGone(std::uint64_t after, std::uint64_t upTo) const
{
    const auto left = numbersOf(Kind::song);
    return left && std::ranges::none_of(*left, [&](std::uint64_t copy) { return copy > after && copy <= upTo; });
}

/// Removes the oldest first. When that fails, the newer ones of the same song stay too, because the next start
/// would otherwise offer an older song than it could.
void RecoveryFolder::removeUpTo(std::uint64_t number)
{
    for (const Kind kind : {Kind::song, Kind::unfinished, Kind::facts})
        for (const std::uint64_t copy : numbersOf(kind).value_or(std::set<std::uint64_t>{})) {
            if (copy > number)
                break;
            if (beingWritten.contains(copy) || isGone(disk.remove(fileOf(kind, copy))))
                continue;
            if (copy > newestOfClosedSong)
                return;
        }
}

std::optional<RecoveryCopy> RecoveryFolder::newestCopy() const
{
    const std::lock_guard guard(mutex);
    const auto numbers = numbersOf(Kind::song);
    if (!numbers || numbers->empty() || *numbers->rbegin() <= newestDropped)
        return std::nullopt;
    const std::uint64_t number = *numbers->rbegin();
    std::string text;
    static_cast<void>(disk.read(fileOf(Kind::facts, number), longestFacts, text));
    return RecoveryCopy{fileOf(Kind::song, number), number, factsFromText(text)};
}

void RecoveryFolder::removeIfEmpty()
{
    const std::lock_guard guard(mutex);
    const auto songs = numbersOf(Kind::song);
    if (!songs || !songs->empty())
        return;
    removeUpTo(std::numeric_limits<std::uint64_t>::max()); // Unfinished copies, and facts without a copy.
    folder->removeIfEmpty();
}

/// Nothing when the folder cannot be read.
std::optional<std::set<std::uint64_t>> RecoveryFolder::numbersOf(Kind kind) const
{
    const NumberedName& name = kind == Kind::song ? songName : kind == Kind::facts ? factsName : unfinishedName;
    std::vector<FileInFolder> files;
    if (disk.list(folder->path(), files) != DiskResult::done)
        return std::nullopt;
    std::set<std::uint64_t> numbers;
    for (const FileInFolder& file : files)
        if (const auto number = name.numberIn(file.name))
            numbers.insert(*number);
    return numbers;
}

fs::path RecoveryFolder::fileOf(Kind kind, std::uint64_t number) const
{
    const NumberedName& name = kind == Kind::song ? songName : kind == Kind::facts ? factsName : unfinishedName;
    return folder->path() / pathOf(name.with(number));
}

} // namespace iconsequence
