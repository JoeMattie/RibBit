#include "songfile/storage/RecoveryFolder.h"

#include "songfile/format/CleanText.h"
#include "songfile/format/JsonTree.h"
#include "songfile/format/JsonWriter.h"
#include "songfile/storage/SafeSave.h"

#include <algorithm>
#include <limits>
#include <map>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

// None of these may change once a release has saved songs, or nobody hears of the unsaved work that an older version left.
constexpr NumberedName songName{"copy-", ".song"};
constexpr NumberedName factsName{"copy-", ".json"};
constexpr NumberedName unfinishedName{"copy-", ".unfinished"};
/// Says in which file a save has put the song. It counts for the copies with higher numbers.
constexpr NumberedName savedFileName{"saved-", ".json"};
constexpr std::size_t longestFacts = 1'000'000;

/// A file in the facts, for a home folder that may have been moved until they are read.
struct FileInFacts {
    fs::path path;
    PlaceInHome place;

    fs::path now(Places& places, const fs::path& otherwise) const
    {
        return place.mark.empty() ? path : places.find(path, place).value_or(otherwise);
    }
};

/// Copies of the app that do not know the place still find the whole path.
void addFile(JsonWriter& json, const std::string& name, const fs::path& file, Places& places)
{
    json.name(name);
    json.text(validText(textOf(file)));
    const auto place = places.placeOf(file);
    if (!place)
        return;
    json.name(name + "Home");
    json.text(place->mark);
    json.name(name + "InHome");
    json.text(validText(place->name));
}

/// Whether the member belongs to the file with this name.
bool readFile(const JsonMember& member, const std::string& name, FileInFacts& file)
{
    const std::string text{member.value.text().value_or("")};
    if (member.name == name)
        file.path = pathOf(text);
    else if (member.name == name + "Home")
        file.place.mark = text;
    else if (member.name == name + "InHome")
        file.place.name = text;
    else
        return false;
    return true;
}

std::string textOfFacts(const CopyFacts& facts, Places& places)
{
    JsonWriter json;
    json.beginObject();
    json.name("title");
    json.text(validText(facts.title));
    addFile(json, "original", facts.original, places);
    if (!facts.renamedFrom.empty())
        addFile(json, "renamedFrom", facts.renamedFrom, places);
    json.name("keepOriginal");
    json.flag(facts.keepOriginal);
    if (!facts.protectedFile.empty())
        addFile(json, "protectedFile", facts.protectedFile, places);
    if (facts.originalUnknown) {
        json.name("originalUnknown");
        json.flag(true);
    }
    if (facts.trackLockWasSwitched) {
        json.name("trackLockWasSwitched");
        json.flag(true);
    }
    if (facts.openAs == WhichSong::b) { // Copies of the app that know only one song leave it out.
        json.name("openAs");
        json.text("B");
    }
    json.name("songBegan");
    json.whole(static_cast<std::int64_t>(facts.songBegan));
    if (facts.isRecovered) {
        json.name("isRecovered");
        json.flag(true);
    }
    json.name("written");
    json.whole(facts.secondsSince1970);
    if (facts.content) {
        json.name("content");
        json.text(facts.content->toText());
    }
    json.endObject();
    return std::move(json).take();
}

std::int64_t wholeNumber(const JsonValue& value)
{
    return static_cast<std::int64_t>(std::clamp(value.number().value_or(0), 0.0, 1e15));
}

std::optional<CopyFacts> factsFromText(std::string_view text, Places& places)
{
    CopyFacts facts;
    FileInFacts original;
    FileInFacts renamedFrom;
    FileInFacts protectedFile;
    JsonProblem problem{};
    const auto tree = JsonTree::read(text, problem);
    if (!tree)
        return std::nullopt;
    bool hasProtectedFile = false;
    for (const JsonMember& member : tree->root().members()) {
        if (member.name == "title")
            facts.title = member.value.text().value_or("");
        static_cast<void>(readFile(member, "original", original));
        static_cast<void>(readFile(member, "renamedFrom", renamedFrom));
        if (member.name == "keepOriginal")
            facts.keepOriginal = member.value.flag().value_or(false);
        hasProtectedFile = readFile(member, "protectedFile", protectedFile) || hasProtectedFile;
        if (member.name == "originalUnknown")
            facts.originalUnknown = member.value.flag().value_or(false);
        if (member.name == "trackLockWasSwitched")
            facts.trackLockWasSwitched = member.value.flag().value_or(false);
        if (member.name == "openAs")
            facts.openAs = member.value.text() == "B" ? WhichSong::b : WhichSong::a;
        if (member.name == "songBegan")
            facts.songBegan = static_cast<std::uint64_t>(wholeNumber(member.value));
        if (member.name == "isRecovered")
            facts.isRecovered = member.value.flag().value_or(false);
        if (member.name == "written")
            facts.secondsSince1970 = wholeNumber(member.value);
        if (member.name == "content")
            facts.content = Checksum::fromText(member.value.text().value_or(""));
    }
    facts.original = original.now(places, {});
    facts.renamedFrom = renamedFrom.now(places, {});
    facts.protectedFile = protectedFile.now(places, protectedFile.path);
    // Facts written before the file that must stay was kept apart have only the suggested file.
    if (facts.keepOriginal && !hasProtectedFile && !facts.originalUnknown && facts.protectedFile.empty())
        facts.protectedFile = facts.original;
    return facts;
}

} // namespace

RecoveryFolder::RecoveryFolder(Disk& usedDisk, std::unique_ptr<RunFolder> itsFolder, fs::path home)
    : disk(usedDisk), places(usedDisk, std::move(home)), folder(std::move(itsFolder))
{
    static_cast<void>(look());
}

bool RecoveryFolder::look()
{
    couldLook = true;
    for (const Kind kind : {Kind::song, Kind::facts, Kind::unfinished, Kind::savedFile}) {
        const auto numbers = numbersOf(kind);
        const std::uint64_t newest = numbers && !numbers->empty() ? *numbers->rbegin() : 0;
        couldLook = couldLook && numbers;
        newestFound = std::max(newestFound, newest);
        if (kind == Kind::song)
            newestComplete = std::max(newestComplete, newest);
    }
    // A save that is settled later must not drop a copy that is made from now on.
    const auto newestInNotes = newestCopyInNotes(disk, notes());
    couldLook = couldLook && newestInNotes;
    newestFound = std::max(newestFound, newestInNotes.value_or(0));
    return couldLook;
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
    if (!wanted || result != DiskResult::done)
        removeFiles(number);
    else
        result = giveItsName(number, checksumOf(songText));
    if (!wanted)
        return Done{};
    if (result != DiskResult::done)
        return cannotStart(result);
    newestComplete = number;
    removeUpTo(number - 1);
    return Done{};
}

/// The older copy goes after this. So it counts only when the new one can be read under its final name.
DiskResult RecoveryFolder::giveItsName(std::uint64_t number, const Checksum& written)
{
    const DiskResult renamed = disk.rename(fileOf(Kind::unfinished, number), fileOf(Kind::song, number));
    Checksum onDisk;
    const DiskResult result = renamed == DiskResult::done ? disk.checksum(fileOf(Kind::song, number), onDisk) : renamed;
    const bool isSpoilt = result == DiskResult::done && onDisk != written;
    // One that only cannot be read just now may be whole. It stays beside the older one, and the next start decides.
    if (renamed != DiskResult::done || isSpoilt)
        removeFiles(number);
    return isSpoilt ? DiskResult::failed : result;
}

void RecoveryFolder::removeFiles(std::uint64_t number)
{
    static_cast<void>(disk.remove(fileOf(Kind::unfinished, number)));
    // While a spoilt copy cannot be removed, its facts show that it is spoilt.
    if (isGone(disk.remove(fileOf(Kind::song, number))))
        static_cast<void>(disk.remove(fileOf(Kind::facts, number)));
}

DiskResult RecoveryFolder::writeFiles(std::uint64_t number, std::string_view songText, CopyFacts facts)
{
    facts.content = checksumOf(songText);
    const DiskResult result = writeNewFile(disk, fileOf(Kind::facts, number), textOfFacts(facts, places));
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

bool RecoveryFolder::saved(std::uint64_t save, const fs::path& file)
{
    const bool isNoted = noteFile(save, {.original = file});
    const bool areDropped = drop(save);
    const std::lock_guard guard(mutex);
    if (isNoted && areGone(0, save)) // A copy of a closed song may still need the older ones.
        removeSavedFiles(save);
    return areDropped && isNoted;
}

bool RecoveryFolder::noteFile(std::uint64_t number, const CopyFacts& itsFile)
{
    const fs::path record = fileOf(Kind::savedFile, number);
    // It may be there from a try that was cut short.
    return isGone(disk.remove(record)) &&
           writeNewFile(disk, record, textOfFacts(itsFile, places)) == DiskResult::done;
}

bool RecoveryFolder::willBeRenamed(std::uint64_t rename, const fs::path& from, const fs::path& to,
                                   const FileOfSong& which)
{
    return noteFile(rename, {.original = which.isOriginal ? to : fs::path{},
                             .protectedFile = which.isProtected ? to : fs::path{},
                             .renamedFrom = from,
                             .songBegan = which.songBegan,
                             .isRecovered = which.isRecovered});
}

/// The later record counts. If it cannot be written, the first one is still right as long as nothing gets the old name.
void RecoveryFolder::renamed(std::uint64_t rename, const fs::path& to, const FileOfSong& which)
{
    if (willBeRenamed(rename + 1, to, to, which))
        notRenamed(rename);
}

void RecoveryFolder::notRenamed(std::uint64_t rename)
{
    static_cast<void>(disk.remove(fileOf(Kind::savedFile, rename)));
}

void RecoveryFolder::removeSavedFiles(std::uint64_t before)
{
    for (const std::uint64_t save : numbersOf(Kind::savedFile).value_or(std::set<std::uint64_t>{}))
        if (save < before)
            static_cast<void>(disk.remove(fileOf(Kind::savedFile, save)));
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
/// would otherwise offer an older song than it could. What is known about a copy goes only after the copy.
void RecoveryFolder::removeUpTo(std::uint64_t number)
{
    std::set<std::uint64_t> stay;
    for (const Kind kind : {Kind::song, Kind::unfinished, Kind::facts}) {
        const auto copies = numbersOf(kind);
        if (!copies)
            return;
        for (const std::uint64_t copy : *copies) {
            if (copy > number)
                break;
            if (stay.contains(copy) || beingWritten.contains(copy) || isGone(disk.remove(fileOf(kind, copy))))
                continue;
            if (copy > newestOfClosedSong)
                return;
            stay.insert(copy);
        }
    }
}

Result<std::optional<RecoveryCopy>> RecoveryFolder::newestCopy(const std::vector<NotedSave>& saves) const
{
    const std::lock_guard guard(mutex);
    const auto numbers = numbersOf(Kind::song);
    if (!numbers)
        return Error{ErrorKind::cannotRead, "The recovery folder could not be read."};
    if (numbers->empty() || *numbers->rbegin() <= newestDropped)
        return std::optional<RecoveryCopy>{};
    std::optional<std::uint64_t> whole;
    std::uint64_t upTo = 0; // Spoilt ones that are newer than the whole one go with it.
    std::vector<std::uint64_t> notReadable;
    for (const std::uint64_t number : *numbers) {
        const Condition condition = number > newestDropped ? conditionOf(number) : Condition::spoilt;
        if (condition == Condition::notReadable)
            notReadable.push_back(number);
        if (condition == Condition::whole) {
            whole = number;
            notReadable.clear();
        }
        if (notReadable.empty())
            upTo = number;
    }
    if (!whole) {
        const std::uint64_t newest = *numbers->rbegin();
        const std::uint64_t chosen = notReadable.empty() ? newest : notReadable.back();
        return std::optional<RecoveryCopy>{
            RecoveryCopy{fileOf(Kind::song, chosen), newest, factsOf(chosen, saves), notReadable.empty(), {}}};
    }
    RecoveryCopy copy{fileOf(Kind::song, *whole), upTo, factsOf(*whole, saves), true, {}};
    for (const std::uint64_t number : notReadable)
        copy.newerNotReadable.push_back(fileOf(Kind::song, number));
    return std::optional<RecoveryCopy>{std::move(copy)};
}

RecoveryFolder::Condition RecoveryFolder::conditionOf(std::uint64_t number) const
{
    Checksum onDisk;
    if (disk.checksum(fileOf(Kind::song, number), onDisk) != DiskResult::done)
        return Condition::notReadable;
    const auto facts = readFacts(Kind::facts, number);
    return facts && facts->content && onDisk != *facts->content ? Condition::spoilt : Condition::whole;
}

Result<fs::path> RecoveryFolder::take(const RecoveryCopy& copy)
{
    CopyFacts facts = copy.facts;
    Checksum content;
    if (disk.checksum(copy.file, content) != DiskResult::done)
        return Error{ErrorKind::cannotRead, "This song could not be read."};
    facts.content = content;

    const std::lock_guard guard(mutex);
    const fs::path file = fileOf(Kind::song, copy.number);
    DiskResult result = writeNewFile(disk, fileOf(Kind::facts, copy.number), textOfFacts(facts, places));
    if (result == DiskResult::done)
        result = disk.rename(copy.file, file);
    if (result != DiskResult::done) {
        removeFiles(copy.number);
        return cannotStart(result);
    }
    newestFound = newestComplete = copy.number;
    return file;
}

/// While a save runs, nobody knows whether the song will get another file. So the newest save of this song that began
/// before the copy counts more than what was written down with the copy.
CopyFacts RecoveryFolder::factsOf(std::uint64_t number, const std::vector<NotedSave>& notedSaves) const
{
    auto facts = readFacts(Kind::facts, number);
    if (!facts)
        return CopyFacts{.keepOriginal = true, .originalUnknown = true};
    std::map<std::uint64_t, NotedSave> saves;
    bool unknownSave = false;
    for (const NotedSave& save : notedSaves) {
        if (save.copyNumber)
            saves[*save.copyNumber] = save;
        else if (save.file.empty())
            unknownSave = true;
    }
    const auto records = numbersOf(Kind::savedFile);
    if (!records)
        facts->original.clear(); // Better none than one that may belong to an older state.
    for (const std::uint64_t save : records.value_or(std::set<std::uint64_t>{})) {
        std::string text;
        const bool isRead = disk.read(fileOf(Kind::savedFile, save), longestFacts, text) == DiskResult::done;
        const auto whole = factsFromText(text, places);
        // The app was stopped while it wrote this. A save tells it again, and of a rename there is another record.
        if (isRead && !whole)
            continue;
        const CopyFacts record = whole.value_or(CopyFacts{});
        const bool isRename = !record.renamedFrom.empty();
        const bool isFromBefore = record.isRecovered && number <= record.songBegan;
        if (isRename && record.songBegan != facts->songBegan && !isFromBefore)
            continue;
        const bool hasOldName = isRename && disk.look(record.renamedFrom) != Found::nothing;
        const auto nameNow = [&](const fs::path& file) {
            return hasOldName && !file.empty() ? record.renamedFrom : file;
        };
        saves[save] = {.copyNumber = save,
                       .file = nameNow(record.original),
                       .saved = true,
                       .isRename = isRename,
                       .protectedFile = nameNow(record.protectedFile)};
    }
    for (const auto& [save, said] : saves) {
        if (save <= facts->songBegan || (save >= number && !said.isRename))
            continue;
        if (said.isRename) {
            if (!said.file.empty())
                facts->original = said.file;
            if (!said.protectedFile.empty())
                facts->protectedFile = said.protectedFile;
        } else if (said.saved) {
            facts->original = said.file;
            facts->keepOriginal = false;
        } else if (!said.finished && said.file != facts->original && !facts->keepOriginal) {
            facts->original.clear();
        }
    }
    if (unknownSave && !facts->keepOriginal)
        facts->original.clear();
    return *facts;
}

std::optional<CopyFacts> RecoveryFolder::readFacts(Kind kind, std::uint64_t number) const
{
    std::string text;
    const bool isRead = disk.read(fileOf(kind, number), longestFacts, text) == DiskResult::done;
    return isRead ? factsFromText(text, places) : std::nullopt;
}

void RecoveryFolder::removeIfEmpty()
{
    const std::lock_guard guard(mutex);
    std::vector<FileInFolder> files;
    if (disk.list(folder->path(), files) != DiskResult::done)
        return;
    std::set<std::uint64_t> songs;
    std::set<std::uint64_t> facts;
    std::set<std::uint64_t> unfinished;
    std::set<std::uint64_t> records;
    for (const FileInFolder& file : files) {
        if (const auto songNumber = songName.numberIn(file.name))
            songs.insert(*songNumber);
        else if (const auto factNumber = factsName.numberIn(file.name))
            facts.insert(*factNumber);
        else if (const auto unfinishedNumber = unfinishedName.numberIn(file.name))
            unfinished.insert(*unfinishedNumber);
        else if (const auto recordNumber = savedFileName.numberIn(file.name))
            records.insert(*recordNumber);
    }
    if (!songs.empty())
        return;
    for (const std::uint64_t number : facts)
        if (disk.look(fileOf(Kind::song, number)) != Found::nothing)
            return; // The song is there, or cannot be looked at. Nothing in the folder is touched.
    for (const std::uint64_t number : unfinished)
        static_cast<void>(disk.remove(fileOf(Kind::unfinished, number)));
    for (const std::uint64_t number : facts)
        static_cast<void>(disk.remove(fileOf(Kind::facts, number)));
    for (const std::uint64_t number : records)
        static_cast<void>(disk.remove(fileOf(Kind::savedFile, number)));
    folder->removeIfEmpty();
}

const NumberedName& RecoveryFolder::nameOf(Kind kind)
{
    switch (kind) {
    case Kind::song: return songName;
    case Kind::facts: return factsName;
    case Kind::unfinished: return unfinishedName;
    case Kind::savedFile: break;
    }
    return savedFileName;
}

/// Nothing when the folder cannot be read.
std::optional<std::set<std::uint64_t>> RecoveryFolder::numbersOf(Kind kind) const
{
    const NumberedName& name = nameOf(kind);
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
    return folder->path() / pathOf(nameOf(kind).with(number));
}

} // namespace iconsequence
