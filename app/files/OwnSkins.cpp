#include "OwnSkins.h"
#include "../look/Skins.h"
#include "../synth/OwnPresets.h"
#include "Paths.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/SongFile.h"

namespace iconsequence {

namespace {
// As for sounds: when the app cannot write beside itself, new files go into the folder in Documents.
std::vector<std::filesystem::path> foldersForSkins(const AppFolders& folders)
{
    std::vector<std::filesystem::path> all;
    if (folders.skins == juce::File{})
        return all;
    all.push_back(pathTo(folders.skins));
    if (!folders.homeTakesFiles)
        all.push_back(pathTo(folders.homeInDocuments.getChildFile(folders.skins.getFileName())));
    return all;
}

std::vector<std::string> namesOfSkins(const std::vector<FileInFolder>& files)
{
    struct Named {
        NamePlace place; // Without the ending, or "Night 2" would come before "Night".
        std::string name;
    };
    std::vector<Named> skins;
    for (const auto& file : files)
        if (isNamedLike(look::skinFile, file.name))
            skins.push_back(
                {NamePlace{file.name.substr(0, file.name.size() - look::skinFile.ending.size())}, file.name});
    std::ranges::stable_sort(skins,
                             [](const Named& one, const Named& other) { return one.place.isBefore(other.place); });
    std::vector<std::string> names;
    for (auto& skin : skins)
        names.push_back(std::move(skin.name));
    return names;
}

Result<look::OpenedSkin> readSkin(Disk& disk, const std::filesystem::path& file, Checksum& content)
{
    const auto text = readWholeFile(disk, file, look::skinFile);
    if (!text)
        return text.error();
    content = checksumOf(text.value());
    return look::skinFromText(text.value());
}

bool isNameIn(const std::vector<OwnSkins::Kept>& skins, const juce::String& name)
{
    const auto hasName = [&](const juce::String& other) { return other.equalsIgnoreCase(name); };
    return std::ranges::any_of(look::readyMadeSkins(), hasName, &look::NamedSkin::name) ||
           std::ranges::any_of(skins, [&](const OwnSkins::Kept& kept) { return hasName(kept.skin.name); });
}

// Named like the skin, or with a number after that when something else is there.
std::filesystem::path freeFileFor(Disk& disk, const std::filesystem::path& folder, const juce::String& skinName)
{
    const auto fileFor = [&](const juce::String& name) {
        return folder / pathOf(fileNameFor(name.toStdString(), "Skin") + std::string{look::skinFile.ending});
    };
    const auto isThere = [&](const juce::String& name) {
        const auto there = disk.look(fileFor(name));
        return there == Found::file || there == Found::folder;
    };
    return fileFor(isThere(skinName) ? nextFreeName(skinName, isThere) : skinName);
}

// Nobody has made it before the first skin. One that is away with its drive stays away, and saving says so.
void makeSkinsFolder(Disk& disk, const std::filesystem::path& folder)
{
    if (isDeleted(disk, folder))
        static_cast<void>(disk.makeFolder(folder)); // If that fails, saving fails too.
}

SaveEnd writeSkin(FileSaver& files, OwnSkins::Kept& skin, const std::filesystem::path& file, const Agreed& agreed)
{
    const auto text = skinToText(skin.skin);
    skin.file = file;
    skin.content = checksumOf(text);
    return saveBytes(files, std::as_bytes(std::span{text}), fileOf(file), agreed);
}

Status removeSkinFile(Disk& disk, const OwnSkins::Kept& skin)
{
    if (disk.isLink(skin.file))
        return Error{ErrorKind::refused, "Its file is a link to another place. It can be used, but not deleted."};
    const auto because = [](const char* message) { return Error{ErrorKind::cannotWrite, message}; };
    switch (disk.removeOurs(skin.file, skin.content)) {
    case DiskResult::done:
    case DiskResult::missing:
        return Done{};
    case DiskResult::notOurs:
        return because("Something else has changed its file, which is still there.");
    case DiskResult::inUse:
        return because("Another program uses its file. Close it there and try again.");
    case DiskResult::notAllowed:
        return because("Deleting its file is not allowed.");
    default:
        return because("Its file could not be deleted.");
    }
}
} // namespace

OwnSkins::OwnSkins(const AppFolders& appFolders, Ask askPerson, Disk& usedDisk)
    : ask(std::move(askPerson)),
      disk(usedDisk),
      folders(foldersForSkins(appFolders)),
      saver(appFolders.saves, usedDisk, ask, appFolders.home)
{
}

void OwnSkins::lookAgain(std::function<void()> then)
{
    if (folders.empty())
        return;
    background.run([&usedDisk = disk, all = folders] { return read(usedDisk, all); },
                   [this, then = std::move(then)](Found&& now) {
                       found = std::move(now);
                       changes.sendChangeMessage();
                       then();
                   });
}

OwnSkins::Found OwnSkins::read(Disk& disk, const std::vector<std::filesystem::path>& folders)
{
    Found found;
    const auto isTaken = [&](const juce::String& name) { return isNameIn(found.skins, name); };
    for (const auto& folder : folders) {
        std::vector<FileInFolder> files;
        const auto listed = disk.list(folder, files);
        if (listed == DiskResult::missing || listed == DiskResult::unreachable)
            continue; // Nobody has made a skin yet.
        if (listed != DiskResult::done)
            found.notOpened.push_back({fileOf(folder).getFullPathName(), "This folder could not be read."});
        for (const auto& name : namesOfSkins(files)) {
            Kept kept{.file = folder / pathOf(name)};
            auto opened = readSkin(disk, kept.file, kept.content);
            if (!opened) {
                found.notOpened.push_back({toText(name), toText(opened.error().message)});
                continue;
            }
            kept.skin = opened.value().skin;
            kept.report = opened.value().report;
            if (isTaken(kept.skin.name))
                kept.skin.name = nextFreeName(kept.skin.name, isTaken);
            found.skins.push_back(std::move(kept));
        }
    }
    return found;
}

const OwnSkins::Kept* OwnSkins::find(const juce::String& name) const
{
    const auto kept =
        std::ranges::find_if(all(), [&](const Kept& one) { return one.skin.name.equalsIgnoreCase(name); });
    return kept == all().end() ? nullptr : &*kept;
}

bool OwnSkins::isTaken(const juce::String& name) const
{
    return isNameIn(all(), name);
}

bool OwnSkins::isSaved(const look::OwnSkin& skin) const
{
    const auto* kept = find(skin.name);
    return kept != nullptr && kept->skin == skin;
}

bool OwnSkins::wouldReplace(const juce::String& name) const
{
    const auto* kept = find(name);
    return kept != nullptr && !kept->report.keepOriginal();
}

bool OwnSkins::wouldLose(const look::OwnSkin& skin) const
{
    const auto hasSameValues = [&](look::OwnSkin other) {
        other.name = skin.name;
        return other == skin;
    };
    return !hasSameValues({.madeFrom = skin.madeFrom}) && std::ranges::none_of(all(), hasSameValues, &Kept::skin);
}

void OwnSkins::save(const look::OwnSkin& skin, std::function<void(const look::OwnSkin&)> then)
{
    if (folders.empty())
        return;
    const auto toReplace = wouldReplace(skin.name) ? std::optional{*find(skin.name)} : std::nullopt;
    const auto otherName = nextFreeName(skin.name, [this](const juce::String& name) { return isTaken(name); });
    const auto saved = std::make_shared<Kept>(Kept{.skin = skin});
    if (toReplace)
        saved->file = toReplace->file;
    else if (isTaken(skin.name))
        saved->skin.name = otherName;

    const auto work = [&usedDisk = disk, folder = folders.back(), toReplace, otherName, saved](FileSaver& files) {
        if (toReplace) {
            auto end = writeSkin(files, *saved, toReplace->file, toReplace->content);
            if (end.trouble != SaveTrouble::nameIsTaken)
                return end;
            saved->skin.name = otherName;
        }
        makeSkinsFolder(usedDisk, folder);
        return writeSkin(files, *saved, freeFileFor(usedDisk, folder, saved->skin.name), {});
    };
    saver.save(fileOf(saved->file), work, [this, saved, name = skin.name, then = std::move(then)](const SaveEnd& end) {
        if (!end.saved) {
            if (end.finished) // Or else the saver asks about it.
                ask(questions::skinNotSaved(name, end.error), {});
            return;
        }
        wasSaved(*saved);
        if (saved->skin.name != name)
            ask(questions::skinGotOtherName(name, saved->skin.name), {});
        then(saved->skin);
    });
}

void OwnSkins::rename(const juce::String& name, const juce::String& newName, std::function<void()> then)
{
    const auto* kept = find(name);
    if (kept == nullptr)
        return then();
    const auto renamed = std::make_shared<Kept>(*kept);
    renamed->skin.name = newName;
    renamed->report = {};
    const auto oldOneStays = std::make_shared<bool>(true);
    const auto work = [&usedDisk = disk, old = *kept, renamed, oldOneStays](FileSaver& files) {
        auto end = writeSkin(files, *renamed, freeFileFor(usedDisk, old.file.parent_path(), renamed->skin.name), {});
        if (end.saved && !old.report.keepOriginal())
            *oldOneStays = !removeSkinFile(usedDisk, old);
        return end;
    };
    saver.save({}, work,
               [this, name, renamed, oldOneStays, oldFile = kept->file, then = std::move(then)](const SaveEnd& end) {
                   if (!end.saved) {
                       if (end.finished) // Or else the saver asks about it.
                           ask(questions::skinNotRenamed(name, end.error), {});
                       return;
                   }
                   if (*oldOneStays)
                       ask(questions::oldSkinStays(name, renamed->skin.name), {});
                   else
                       std::erase_if(found.skins, [&](const Kept& one) { return one.file == oldFile; });
                   wasSaved(*renamed);
                   then();
               });
}

void OwnSkins::remove(const juce::String& name, std::function<void()> then)
{
    const auto* kept = find(name);
    if (kept == nullptr)
        return then();
    background.run([&usedDisk = disk, skin = *kept] { return removeSkinFile(usedDisk, skin); },
                   [this, name, file = kept->file, then = std::move(then)](const Status& removed) {
                       if (!removed)
                           return ask(questions::skinNotDeleted(name, removed.error()), {});
                       std::erase_if(found.skins, [&](const Kept& one) { return one.file == file; });
                       changes.sendChangeMessage();
                       then();
                   });
}

void OwnSkins::bring(const juce::File& from, std::function<void(const look::OwnSkin&)> then)
{
    if (folders.empty())
        return;
    const auto file = std::make_shared<std::filesystem::path>();
    const auto work = [&usedDisk = disk, all = folders, from, file](FileSaver& files) -> SaveEnd {
        const auto text = readWholeFile(usedDisk, pathTo(from), look::skinFile);
        if (!text)
            return noFile(from, {SaveTrouble::other, text.error()});
        const auto opened = look::skinFromText(text.value());
        if (!opened)
            return noFile(from, {SaveTrouble::other, opened.error()});
        const auto here = read(usedDisk, all).skins;
        const auto same = std::ranges::find(here, checksumOf(text.value()), &Kept::content);
        if (same != here.end()) {
            *file = same->file;
            return {.saved = true};
        }
        makeSkinsFolder(usedDisk, all.back());
        *file = freeFileFor(usedDisk, all.back(), opened.value().skin.name);
        return saveBytes(files, std::as_bytes(std::span{text.value()}), fileOf(*file), {});
    };
    saver.save({}, work, [this, name = from.getFileName(), file, then = std::move(then)](const SaveEnd& end) {
        if (!end.saved) {
            if (end.finished) // Or else the saver asks about it.
                ask(questions::skinNotOpened(name, end.error), {});
            return;
        }
        lookAgain([this, file, then] { // It has another name here when that of the file is taken.
            const auto kept = std::ranges::find(found.skins, *file, &Kept::file);
            if (kept != found.skins.end())
                then(look::OwnSkin{kept->skin});
        });
    });
}

// The folder can be a slow one, and the page should not say meanwhile that the skin is not saved.
void OwnSkins::wasSaved(Kept saved)
{
    const auto old = std::ranges::find(found.skins, saved.file, &Kept::file);
    if (old != found.skins.end())
        *old = std::move(saved);
    else
        found.skins.push_back(std::move(saved));
    changes.sendChangeMessage();
    lookAgain();
}

} // namespace iconsequence
