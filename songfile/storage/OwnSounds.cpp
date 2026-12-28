#include "songfile/storage/OwnSounds.h"

#include "songfile/format/CleanText.h"
#include "songfile/format/FileKind.h"
#include "songfile/format/SoundText.h"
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

Result<OwnSound> readOwnSound(Disk& disk, const fs::path& file, const SoundRules& rules)
{
    const auto text = readWholeFile(disk, file, soundFile);
    if (!text)
        return text.error();
    auto opened = soundFromText(text.value(), rules);
    if (!opened)
        return opened.error();
    OpenedSound sound = std::move(opened).value();
    return OwnSound{std::move(sound.sound), std::move(sound.report), file, checksumOf(text.value())};
}

SaveEnd writeSound(FileSaver& saver, const std::string& text, const fs::path& file, MayReplace mayReplace)
{
    return saver.save({.target = file,
                       .mayReplace = mayReplace,
                       .write = [&](const WriteBytes& write) { return write(std::as_bytes(std::span(text))); }});
}

SaveEnd writeNewSound(Disk& disk, FileSaver& saver, const std::string& text, const fs::path& folder,
                      const std::string& soundName)
{
    const std::string name = fileNameFor(soundName);
    SaveEnd end;
    for (int number = 1; number < 1'000; ++number) {
        const std::string numbered = number == 1 ? name : name + " " + std::to_string(number);
        const fs::path file = folder / pathOf(numbered + std::string(soundFile.ending));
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
std::optional<SavedSound> writtenBefore(Disk& disk, const OwnSound& earlier, const Instrument& sound,
                                        const SoundRules& rules)
{
    const auto text = soundToText(sound, rules);
    const Checksum content = text ? checksumOf(text.value()) : Checksum{};
    if (!text || disk.flush(earlier.file) != DiskResult::done || contentNow(disk, earlier.file) != content)
        return std::nullopt;
    return SavedSound{.end = {.saved = true, .file = disk.resolved(earlier.file), .content = content},
                      .sound = OwnSound{finishedSound(sound, rules), {}, earlier.file, content}};
}

/// Only call this when the new file is complete. False when the old one is still there.
bool removeOldFile(Disk& disk, const OwnSound& old, const fs::path& newFile)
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

Result<SoundsInFolder> readOwnSounds(Disk& disk, const fs::path& folder, const SoundRules& rules)
{
    SoundsInFolder found;
    std::vector<FileInFolder> files;
    const DiskResult listed = disk.list(folder, files);
    if (listed == DiskResult::missing || listed == DiskResult::unreachable)
        return found;
    if (listed != DiskResult::done)
        return Error{ErrorKind::cannotRead, "The folder with your own sounds could not be read."};

    std::erase_if(files, [](const FileInFolder& file) { return !isNamedLike(soundFile, file.name); });
    // Without the ending, or "Bass 2" would come before "Bass".
    std::ranges::sort(files, {}, [](const FileInFolder& file) {
        return withSmallLetters(file.name.substr(0, file.name.size() - soundFile.ending.size()));
    });
    std::set<std::string> names;
    for (const FileInFolder& file : files) {
        auto sound = readOwnSound(disk, folder / pathOf(file.name), rules);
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
        if (isNamedLike(soundFile, name))
            found.notOpened.push_back({folder / pathOf(name), whyNotRead(DiskResult::unreachable, soundFile)});
    return found;
}

Status makeSoundFolder(Disk& disk, const fs::path& folder)
{
    const auto because = [](const char* message) { return Error{ErrorKind::cannotWrite, message}; };
    switch (disk.makeFolder(folder)) {
    case DiskResult::done: return Done{};
    case DiskResult::full: return cannotSave(DiskResult::full);
    case DiskResult::notAllowed: return because("Saving in the folder with your own sounds is not allowed.");
    case DiskResult::missing:
    case DiskResult::unreachable:
        return because("The folder with your own sounds cannot be found. Its drive may have been taken out.");
    default: return because("There may be a file with this name. Choose another name.");
    }
}

SavedSound saveOwnSound(Disk& disk, FileSaver& saver, const fs::path& folder, const Instrument& sound,
                        const SoundRules& rules, const OwnSound* inPlaceOf)
{
    const auto text = soundToText(sound, rules);
    if (!text)
        return {.end = {.trouble = SaveTrouble::other, .error = text.error()}};
    static_cast<void>(makeSoundFolder(disk, folder)); // If that fails, saving says why.

    SavedSound saved;
    const bool sameFile = inPlaceOf && !inPlaceOf->report.keepOriginal();
    if (sameFile)
        saved.end = writeSound(saver, text.value(), inPlaceOf->file, {.known = inPlaceOf->content});
    const bool mustStay =
        saved.end.trouble == SaveTrouble::nameIsTaken || saved.end.trouble == SaveTrouble::mayNotBeChanged;
    if (!sameFile || mustStay) {
        saver.wasNotTold(saved.end);
        saved.end = writeNewSound(disk, saver, text.value(), folder, sound.name);
    }
    if (saved.end.saved) {
        const fs::path file = sameFile && !mustStay ? inPlaceOf->file : saved.end.file;
        saved.sound = OwnSound{finishedSound(sound, rules), {}, file, checksumOf(text.value())};
    }
    return saved;
}

SavedSound renameOwnSound(Disk& disk, FileSaver& saver, const fs::path& folder, const OwnSound& sound,
                          const std::string& newName, const SoundRules& rules, const OwnSound* earlierTry)
{
    // Otherwise the sound would move to the new name, and the link would go or still lead to the old one.
    if (disk.isLink(sound.file))
        return {.end = {.file = sound.file,
                        .trouble = SaveTrouble::other,
                        .error = {ErrorKind::refused,
                                  "This sound is a link to a file in another place. It can be used, but not renamed."}}};
    if (auto whyNot = whyItMustStay(disk, sound.file)) // Before there is a third file on that drive.
        return {.end = {.file = sound.file, .trouble = whyNot->trouble, .error = std::move(whyNot->error)}};
    Instrument renamed = sound.sound;
    renamed.name = newName;
    // On most drives "Bass" and "bass" are the same file.
    const bool sameName =
        isSameFileName(fileNameFor(newName) + std::string(soundFile.ending), textOf(sound.file.filename()));
    const bool sameFile = sameName && disk.isSameFile(folder, sound.file.parent_path()).value_or(false);
    const OwnSound* inPlaceOf = sameFile ? &sound : earlierTry;
    auto before = !sameFile && earlierTry ? writtenBefore(disk, *earlierTry, renamed, rules) : std::nullopt;
    SavedSound saved = before ? std::move(*before) : saveOwnSound(disk, saver, folder, renamed, rules, inPlaceOf);
    if (saved.sound)
        saved.oldOneStays = !removeOldFile(disk, sound, saved.sound->file);
    return saved;
}

Status removeOwnSound(Disk& disk, const OwnSound& sound)
{
    if (disk.isLink(sound.file))
        return Error{ErrorKind::refused, "This sound is a link to a file in another place. It can be used, but not deleted."};
    if (auto whyNot = whyItMustStay(disk, sound.file))
        return std::move(whyNot->error);
    const auto because = [](const char* message) { return Error{ErrorKind::cannotWrite, message}; };
    switch (disk.removeOurs(sound.file, sound.content)) {
    case DiskResult::done:
    case DiskResult::missing: return Done{};
    case DiskResult::notOurs: return because("It has changed since the app asked. The file is still there.");
    case DiskResult::inUse: return because("This sound is in use by another program. Close it there and try again.");
    case DiskResult::notAllowed: return because("Deleting this sound is not allowed.");
    default: return because("The sound could not be deleted.");
    }
}

} // namespace iconsequence
