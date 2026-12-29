#include "songfile/storage/OwnSounds.h"

#include "songfile/format/CleanText.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/SongFile.h"

#include <algorithm>
#include <set>
#include <span>
#include <string_view>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

std::string withNumber(std::string_view name, int number, int mostCharacters)
{
    const std::string end = " " + std::to_string(number);
    return std::string(firstCharacters(name, mostCharacters - static_cast<int>(end.size()))) + end;
}

/// The name, or the first one with a number that nobody has.
std::string nameNotIn(const std::set<std::string>& taken, const std::string& name)
{
    std::string free = name;
    for (int number = 2; taken.contains(withSmallLetters(free)); ++number)
        free = withNumber(name, number, longestInstrumentName);
    return free;
}

template <typename Content>
Result<OwnFileOf<Content>> readOwnSound(Disk& disk, const fs::path& file, const RulesFor<Content>& rules)
{
    using Kind = KindOfOwnFile<Content>;
    const auto text = readWholeFile(disk, file, Kind::file);
    if (!text)
        return text.error();
    OwnFileOf<Content> own{{}, {}, file, checksumOf(text.value())};
    if (const Status opened = Kind::fromText(text.value(), rules, own.sound, own.report); !opened)
        return opened.error();
    return own;
}

SaveEnd writeSound(FileSaver& saver, const std::string& text, const fs::path& file, MayReplace mayReplace)
{
    return saver.save({.target = file,
                       .mayReplace = mayReplace,
                       .write = [&](const WriteBytes& write) { return write(std::as_bytes(std::span(text))); }});
}

/// `ending` is that of the file.
SaveEnd writeNewSound(Disk& disk, FileSaver& saver, const std::string& text, const fs::path& folder,
                      const std::string& soundName, std::string_view ending)
{
    const std::string name = fileNameFor(soundName);
    SaveEnd end;
    for (int number = 1; number < 1'000; ++number) {
        const std::string numbered = number == 1 ? name : name + " " + std::to_string(number);
        const fs::path file = folder / pathOf(numbered + std::string(ending));
        if (disk.look(file) != Found::nothing && number < 999)
            continue;
        saver.wasNotTold(end);
        end = writeSound(saver, text, file, {});
        // Another program may have taken the name just now.
        if (end.trouble != SaveTrouble::nameIsTaken)
            break;
    }
    return end;
}

/// Nothing when the file holds something else, or when that is not sure to be on the disk.
template <typename Content>
std::optional<SavedFileOf<Content>> writtenBefore(Disk& disk, const OwnFileOf<Content>& earlier, const Content& sound,
                                                  const RulesFor<Content>& rules)
{
    const auto text = KindOfOwnFile<Content>::toText(sound, rules);
    const Checksum content = text ? checksumOf(text.value()) : Checksum{};
    if (!text || disk.flush(earlier.file) != DiskResult::done || contentNow(disk, earlier.file) != content)
        return std::nullopt;
    return SavedFileOf<Content>{
        .end = {.saved = true, .file = disk.resolved(earlier.file), .content = content},
        .sound = OwnFileOf<Content>{KindOfOwnFile<Content>::finished(sound, rules), {}, earlier.file, content}};
}

/// Only call this when the new file is complete. False when the old one is still there.
template <typename Content>
bool removeOldFile(Disk& disk, const OwnFileOf<Content>& old, const fs::path& newFile)
{
    const auto isSame = disk.isSameFile(newFile, old.file);
    if (isSame == true)
        return true;
    if (!isSame && disk.look(old.file) == Found::file)
        return false;
    return !old.report.keepOriginal() && !whyItMustStay(disk, old.file) &&
           isGone(disk.removeOurs(old.file, old.content));
}

} // namespace

template <typename Content>
Result<OwnFilesInFolder<Content>> readOwnSounds(Disk& disk, const fs::path& folder, const RulesFor<Content>& rules)
{
    static constexpr const FileKind& kind = KindOfOwnFile<Content>::file;
    OwnFilesInFolder<Content> found;
    std::vector<FileInFolder> files;
    const DiskResult listed = disk.list(folder, files);
    if (listed == DiskResult::missing || listed == DiskResult::unreachable)
        return found;
    if (listed != DiskResult::done)
        return Error{ErrorKind::cannotRead, "The folder with your own " + nounOf<Content>() + "s could not be read."};

    std::erase_if(files, [](const FileInFolder& file) { return !isNamedLike(kind, file.name); });
    // Without the ending, or "Bass 2" would come before "Bass".
    std::ranges::sort(files, {}, [](const FileInFolder& file) {
        return withSmallLetters(file.name.substr(0, file.name.size() - kind.ending.size()));
    });
    std::set<std::string> names;
    for (const FileInFolder& file : files) {
        auto sound = readOwnSound<Content>(disk, folder / pathOf(file.name), rules);
        if (!sound) {
            found.notOpened.push_back({folder / pathOf(file.name), sound.error()});
            continue;
        }
        found.sounds.push_back(std::move(sound).value());
        std::string& name = found.sounds.back().sound.name;
        name = nameNotIn(names, name);
        names.insert(withSmallLetters(name));
    }
    std::vector<std::string> links; // These are not among the files.
    static_cast<void>(disk.listLinksToMissingDrives(folder, links));
    for (const std::string& name : links)
        if (isNamedLike(kind, name))
            found.notOpened.push_back({folder / pathOf(name), whyNotRead(DiskResult::unreachable, kind)});
    return found;
}

template <typename Content>
Status makeSoundFolder(Disk& disk, const fs::path& folder)
{
    const auto because = [](const std::string& message) { return Error{ErrorKind::cannotWrite, message}; };
    const std::string itsFolder = "folder with your own " + nounOf<Content>() + "s";
    switch (disk.makeFolder(folder)) {
    case DiskResult::done: return Done{};
    case DiskResult::full: return cannotSave(DiskResult::full);
    case DiskResult::notAllowed: return because("Saving in the " + itsFolder + " is not allowed.");
    case DiskResult::missing:
    case DiskResult::unreachable:
        return because("The " + itsFolder + " cannot be found. Its drive may have been taken out.");
    default: return because("There may be a file with this name. Choose another name.");
    }
}

template <typename Content>
SavedFileOf<Content> saveOwnSound(Disk& disk, FileSaver& saver, const fs::path& folder, const Content& sound,
                                  const RulesFor<Content>& rules,
                                  const std::type_identity_t<OwnFileOf<Content>>* inPlaceOf)
{
    using Kind = KindOfOwnFile<Content>;
    const auto text = Kind::toText(sound, rules);
    if (!text)
        return {.end = {.trouble = SaveTrouble::other, .error = text.error()}};
    static_cast<void>(makeSoundFolder<Content>(disk, folder)); // If that fails, saving says why.

    SavedFileOf<Content> saved;
    const bool sameFile = inPlaceOf && !inPlaceOf->report.keepOriginal();
    if (sameFile)
        saved.end = writeSound(saver, text.value(), inPlaceOf->file, {.known = inPlaceOf->content});
    const bool mustStay =
        saved.end.trouble == SaveTrouble::nameIsTaken || saved.end.trouble == SaveTrouble::mayNotBeChanged;
    if (!sameFile || mustStay) {
        saver.wasNotTold(saved.end);
        saved.end = writeNewSound(disk, saver, text.value(), folder, sound.name, Kind::file.ending);
    }
    if (saved.end.saved) {
        const fs::path file = sameFile && !mustStay ? inPlaceOf->file : saved.end.file;
        saved.sound = OwnFileOf<Content>{Kind::finished(sound, rules), {}, file, checksumOf(text.value())};
    }
    return saved;
}

template <typename Content>
SavedFileOf<Content> renameOwnSound(Disk& disk, FileSaver& saver, const fs::path& folder,
                                    const OwnFileOf<Content>& sound, const std::string& newName,
                                    const RulesFor<Content>& rules,
                                    const std::type_identity_t<OwnFileOf<Content>>* earlierTry)
{
    // Otherwise the sound would move to the new name, and the link would go or still lead to the old one.
    if (disk.isLink(sound.file))
        return {.end = {.file = sound.file,
                        .trouble = SaveTrouble::other,
                        .error = {ErrorKind::refused,
                                  "This " + nounOf<Content>()
                                      + " is a link to a file in another place. It can be used, but not renamed."}}};
    if (auto whyNot = whyItMustStay(disk, sound.file)) // Before there is a third file on that drive.
        return {.end = {.file = sound.file, .trouble = whyNot->trouble, .error = std::move(whyNot->error)}};
    Content renamed = sound.sound;
    renamed.name = newName;
    // On most drives "Bass" and "bass" are the same file.
    const bool sameName =
        isSameFileName(fileNameFor(newName) + std::string(KindOfOwnFile<Content>::file.ending),
                       textOf(sound.file.filename()));
    const bool sameFile = sameName && disk.isSameFile(folder, sound.file.parent_path()).value_or(false);
    const OwnFileOf<Content>* inPlaceOf = sameFile ? &sound : earlierTry;
    auto before = !sameFile && earlierTry ? writtenBefore(disk, *earlierTry, renamed, rules) : std::nullopt;
    SavedFileOf<Content> saved =
        before ? std::move(*before) : saveOwnSound(disk, saver, folder, renamed, rules, inPlaceOf);
    if (saved.sound)
        saved.oldOneStays = !removeOldFile(disk, sound, saved.sound->file);
    return saved;
}

template <typename Content>
Status removeOwnSound(Disk& disk, const OwnFileOf<Content>& sound)
{
    const std::string noun = nounOf<Content>();
    if (disk.isLink(sound.file))
        return Error{ErrorKind::refused,
                     "This " + noun + " is a link to a file in another place. It can be used, but not deleted."};
    if (auto whyNot = whyItMustStay(disk, sound.file))
        return std::move(whyNot->error);
    const auto because = [](const std::string& message) { return Error{ErrorKind::cannotWrite, message}; };
    switch (disk.removeOurs(sound.file, sound.content)) {
    case DiskResult::done:
    case DiskResult::missing: return Done{};
    case DiskResult::notOurs: return because("It has changed since the app asked. The file is still there.");
    case DiskResult::inUse:
        return because("This " + noun + " is in use by another program. Close it there and try again.");
    case DiskResult::notAllowed: return because("Deleting this " + noun + " is not allowed.");
    default: return because("The " + noun + " could not be deleted.");
    }
}

template Result<OwnFilesInFolder<Instrument>> readOwnSounds<Instrument>(Disk&, const fs::path&,
                                        const RulesFor<Instrument>&);
template Status makeSoundFolder<Instrument>(Disk&, const fs::path&);
template SavedFileOf<Instrument> saveOwnSound(Disk&, FileSaver&, const fs::path&, const Instrument&,
                                       const RulesFor<Instrument>&, const OwnFileOf<Instrument>*);
template SavedFileOf<Instrument> renameOwnSound(Disk&, FileSaver&, const fs::path&, const OwnFileOf<Instrument>&,
                                         const std::string&, const RulesFor<Instrument>&,
                                         const OwnFileOf<Instrument>*);
template Status removeOwnSound(Disk&, const OwnFileOf<Instrument>&);

template Result<OwnFilesInFolder<NamedEffect>> readOwnSounds<NamedEffect>(Disk&, const fs::path&,
                                        const RulesFor<NamedEffect>&);
template Status makeSoundFolder<NamedEffect>(Disk&, const fs::path&);
template SavedFileOf<NamedEffect> saveOwnSound(Disk&, FileSaver&, const fs::path&, const NamedEffect&,
                                       const RulesFor<NamedEffect>&, const OwnFileOf<NamedEffect>*);
template SavedFileOf<NamedEffect> renameOwnSound(Disk&, FileSaver&, const fs::path&, const OwnFileOf<NamedEffect>&,
                                         const std::string&, const RulesFor<NamedEffect>&,
                                         const OwnFileOf<NamedEffect>*);
template Status removeOwnSound(Disk&, const OwnFileOf<NamedEffect>&);

} // namespace iconsequence
