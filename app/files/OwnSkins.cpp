#include "OwnSkins.h"
#include "../synth/OwnPresets.h"
#include "Paths.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/SongFile.h"

namespace iconsequence {

namespace {
// On a Mac there is only one. The names come from the first one first, so every release has the same names for those in
// Documents.
std::vector<std::filesystem::path> foldersForSkins(const AppFolders& folders)
{
    if (folders.skins == juce::File{})
        return {};
    const auto own = pathTo(folders.skins);
    if (folders.homeInDocuments == juce::File{})
        return {own};
    const auto inDocuments = pathTo(folders.homeInDocuments.getChildFile(folders.skins.getFileName()));
    if (folders.found.isOnOtherAccount && folders.homeTakesFiles) // The next usual start has other Documents.
        return {own, inDocuments};
    return {inDocuments, own};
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

enum class Now { itself, gone, changed };
struct FileNow {
    Now now = Now::gone;
    std::filesystem::path file;
};

// Whether a skin has no file any more. When the app has said so before, what is there now is of no interest.
bool isAlone(const FileNow& found, bool wasKnown)
{
    return found.now == Now::gone || (found.now == Now::changed && !wasKnown);
}

// One that nobody can read now counts as itself. The work on it then says what is wrong.
FileNow lookFor(Disk& disk, const std::vector<std::filesystem::path>& folders, const look::FileOfSkin& wanted)
{
    FileNow found;
    for (const auto& folder : folders) {
        const auto file = folder / pathOf(wanted.name.toStdString());
        Checksum content;
        const auto wasRead = disk.checksum(file, content) == DiskResult::done;
        if (wasRead && content == wanted.content)
            return {Now::itself, file};
        if (found.now == Now::gone && !isFileDeleted(disk, file))
            found = {wasRead ? Now::changed : Now::itself, file};
    }
    return found;
}

// A drive can give a name with an accent back in another spelling than the one that the file was saved with.
template <typename Skins>
auto keptIn(Skins& skins, const std::filesystem::path& file)
{
    const auto exact = std::ranges::find(skins, file, &OwnSkins::Kept::file);
    return exact != skins.end() ? exact : std::ranges::find_if(skins, [&](const OwnSkins::Kept& kept) {
        return kept.file.parent_path() == file.parent_path() && haveSameName(kept.file, file);
    });
}

const Error changedByOther{ErrorKind::cannotWrite, "Something else has changed its file, which is still there."};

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

// Something in it would be lost.
bool mustStay(Disk& disk, const std::filesystem::path& file)
{
    Checksum content;
    const auto opened = readSkin(disk, file, content);
    return opened && opened.value().report.keepOriginal();
}

Status removeSkinFile(Disk& disk, const std::filesystem::path& file, const Checksum& content)
{
    if (disk.isLink(file))
        return Error{ErrorKind::refused, "Its file is a link to another place. It can be used, but not deleted."};
    if (auto whyNot = whyItMustStay(disk, file))
        return std::move(whyNot->error);
    const auto because = [](const char* message) { return Error{ErrorKind::cannotWrite, message}; };
    switch (disk.removeOurs(file, content)) {
    case DiskResult::done:
    case DiskResult::missing:
        return Done{};
    case DiskResult::notOurs:
        return changedByOther;
    case DiskResult::inUse:
        return because("Another program uses its file. Close it there and try again.");
    case DiskResult::notAllowed:
        return because("Deleting its file is not allowed.");
    default:
        return because("Its file could not be deleted.");
    }
}
} // namespace

OwnSkins::OwnSkins(const AppFolders& appFolders, juce::PropertySet& settingsToUse, Ask askPerson, Disk& usedDisk)
    : settings(settingsToUse),
      ask(std::move(askPerson)),
      disk(usedDisk),
      folders(foldersForSkins(appFolders)),
      saver(appFolders.saves, usedDisk, ask, appFolders.home)
{
}

look::OwnSkinWithFile OwnSkins::Kept::withFile() const
{
    return {skin, look::FileOfSkin{toText(textOf(file.filename())), content}};
}

bool OwnSkins::Kept::isIn(const look::FileOfSkin& other) const
{
    return content == other.content && haveSameName(file, pathOf(other.name.toStdString()));
}

// The one of the chosen skin comes first. It is in the settings, so it holds after a new start too.
std::vector<OwnSkins::Named> OwnSkins::namesSoFar() const
{
    std::vector<Named> names;
    if (const auto chosen = look::chosenOwnSkin(settings); chosen && chosen->file)
        names.push_back({*chosen->file, chosen->skin.name});
    for (const auto& kept : all())
        names.push_back({*kept.withFile().file, kept.skin.name});
    return names;
}

void OwnSkins::lookAgain(std::function<void()> then)
{
    if (folders.empty())
        return;
    background.run([&usedDisk = disk, all = folders, names = namesSoFar()] { return read(usedDisk, all, names); },
                   [this, then = std::move(then)](Found&& now) {
                       found = std::move(now);
                       changes.sendChangeMessage();
                       then();
                   });
}

OwnSkins::Found OwnSkins::read(Disk& disk, const std::vector<std::filesystem::path>& folders,
                               const std::vector<Named>& names)
{
    Found found;
    for (const auto& folder : folders) {
        if (&folder != &folders.front() && isOneFolder(disk, folder, folders.front()))
            continue; // Also when both have one name.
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
            const auto isSame = [&](const Kept& one) {
                return one.isIn(*kept.withFile().file) && one.file.parent_path() != folder;
            };
            if (const auto same = std::ranges::find_if(found.skins, isSame); same != found.skins.end()) {
                same->alsoIn = folder;
                continue;
            }
            kept.skin = opened.value().skin;
            kept.report = opened.value().report;
            found.skins.push_back(std::move(kept));
        }
    }
    giveNames(found.skins, names);
    return found;
}

// A file that has a name here already keeps it. The others get the one that is in them, or the next free one.
void OwnSkins::giveNames(std::vector<Kept>& skins, const std::vector<Named>& names)
{
    std::vector<Kept> named;
    std::vector<bool> hasName(skins.size());
    const auto isTaken = [&](const juce::String& name) { return isNameIn(named, name); };
    const auto give = [&](size_t index, const juce::String& name) {
        skins[index].skin.name = isTaken(name) ? nextFreeName(name, isTaken) : name;
        hasName[index] = true;
        named.push_back(skins[index]);
    };
    for (const auto& [file, name] : names)
        for (size_t index = 0; index < skins.size(); ++index)
            if (!hasName[index] && skins[index].isIn(file)) {
                give(index, name);
                break;
            }
    for (size_t index = 0; index < skins.size(); ++index)
        if (!hasName[index])
            give(index, skins[index].skin.name);
}

const OwnSkins::Kept* OwnSkins::find(const std::optional<look::FileOfSkin>& file) const
{
    const auto kept = std::ranges::find_if(all(), [&](const Kept& one) { return file && one.isIn(*file); });
    return kept == all().end() ? nullptr : &*kept;
}

const OwnSkins::Kept* OwnSkins::find(const std::filesystem::path& file) const
{
    const auto kept = keptIn(all(), file);
    return kept == all().end() ? nullptr : &*kept;
}

bool OwnSkins::isTaken(const juce::String& name) const
{
    return isNameIn(all(), name);
}

bool OwnSkins::isSaved(const look::OwnSkinWithFile& own) const
{
    const auto* kept = find(own.file);
    return kept != nullptr && kept->skin == own.skin;
}

bool OwnSkins::wouldReplace(const look::OwnSkinWithFile& own) const
{
    const auto* kept = find(own.file);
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

void OwnSkins::save(const look::OwnSkinWithFile& own, std::function<void(const look::OwnSkinWithFile&)> then)
{
    if (folders.empty())
        return;
    const auto saved = std::make_shared<Kept>(Kept{.skin = own.skin});
    const auto oldFile = std::make_shared<std::optional<Now>>(); // When there was one, and the skin has another now.
    const auto work = [&usedDisk = disk, all = folders, names = namesSoFar(), own, saved,
                       oldFile](FileSaver& files) -> SaveEnd {
        if (own.file) {
            const auto old = lookFor(usedDisk, all, *own.file);
            if (old.now == Now::itself && !mustStay(usedDisk, old.file)) {
                auto end = writeSkin(files, *saved, old.file, own.file->content);
                if (end.trouble != SaveTrouble::nameIsTaken)
                    return end;
            }
            *oldFile = old.now;
        }
        const auto here = read(usedDisk, all, names).skins;
        const auto isTaken = [&](const juce::String& name) { return isNameIn(here, name); };
        if (isTaken(own.skin.name))
            saved->skin.name = nextFreeName(own.skin.name, isTaken);
        makeSkinsFolder(usedDisk, all.front());
        return writeSkin(files, *saved, freeFileFor(usedDisk, all.front(), saved->skin.name), {});
    };
    const auto* kept = find(own.file);
    const auto file = kept != nullptr ? fileOf(kept->file) : juce::File{};
    saver.save(file, work, [this, own, saved, oldFile, then = std::move(then)](const SaveEnd& end) {
        const auto& name = own.skin.name;
        if (!end.saved) {
            if (end.finished) // Or else the saver asks about it.
                ask(questions::skinNotSaved(name, end.error), {});
            return;
        }
        const auto now = saved->withFile();
        isNow(own, now);
        wasSaved(*saved);
        if (*oldFile == Now::gone)
            ask(questions::skinGotNewFile(name, now.skin.name), {});
        else if (*oldFile)
            ask(questions::oldFileOfSkinStays(name, now.skin.name), {});
        else if (now.skin.name != name)
            ask(questions::skinGotOtherName(name, now.skin.name), {});
        then(now);
    });
}

void OwnSkins::rename(const look::OwnSkinWithFile& own, const juce::String& newName,
                      std::function<void(const look::OwnSkinWithFile&)> then)
{
    auto withoutFile = [this, own, newName, then] {
        look::OwnSkinWithFile now{own.skin, std::nullopt};
        now.skin.name = newName;
        isNow(own, now);
        then(now);
    };
    if (!own.file || folders.empty())
        return withoutFile();
    struct Renamed {
        FileNow old;
        Kept skin;
        bool oldOneStays = true;
    };
    const auto renamed = std::make_shared<Renamed>();
    const auto work = [&usedDisk = disk, all = folders, file = *own.file, newName,
                       renamed](FileSaver& files) -> SaveEnd {
        auto& [old, skin, oldOneStays] = *renamed;
        old = lookFor(usedDisk, all, file);
        if (old.now != Now::itself)
            return noFile({}, {SaveTrouble::other, changedByOther});
        if (const auto whyNot = whyItMustStay(usedDisk, old.file)) // Before there is a third file on that drive.
            return noFile({}, *whyNot);
        const auto opened = readSkin(usedDisk, old.file, skin.content);
        if (!opened)
            return noFile({}, {SaveTrouble::other, opened.error()});
        skin.skin = opened.value().skin;
        skin.skin.name = newName;
        auto end = writeSkin(files, skin, freeFileFor(usedDisk, old.file.parent_path(), newName), {});
        if (end.saved && !opened.value().report.keepOriginal())
            oldOneStays = !removeSkinFile(usedDisk, old.file, file.content);
        return end;
    };
    const auto isKnown = find(own.file) != nullptr;
    saver.save({}, work, [this, own, renamed, isKnown, withoutFile, then = std::move(then)](const SaveEnd& end) {
        const auto& name = own.skin.name;
        if (isAlone(renamed->old, isKnown))
            return withoutFile();
        if (!end.saved) {
            if (end.finished) // Or else the saver asks about it.
                ask(questions::skinNotRenamed(name, end.error), {});
            return lookAgain();
        }
        if (renamed->oldOneStays)
            ask(questions::oldSkinStays(name, renamed->skin.skin.name), {});
        else
            isGone(*own.file);
        const auto now = renamed->skin.withFile();
        isNow(own, now);
        wasSaved(renamed->skin);
        then(now);
    });
}

void OwnSkins::remove(const look::OwnSkinWithFile& own, std::function<void()> then)
{
    if (!own.file || folders.empty())
        return then();
    struct Removed {
        FileNow old;
        Status end;
    };
    const auto work = [&usedDisk = disk, all = folders, file = *own.file]() -> Removed {
        const auto old = lookFor(usedDisk, all, file);
        if (old.now == Now::gone)
            return {old, Done{}};
        return {old, old.now == Now::changed ? changedByOther : removeSkinFile(usedDisk, old.file, file.content)};
    };
    const auto isKnown = find(own.file) != nullptr;
    background.run(work, [this, own, isKnown, then = std::move(then)](const Removed& removed) {
        if (!removed.end && !isAlone(removed.old, isKnown)) {
            ask(questions::skinNotDeleted(own.skin.name, removed.end.error()), {});
            return lookAgain();
        }
        isGone(*own.file);
        changes.sendChangeMessage();
        then();
    });
}

void OwnSkins::bring(const juce::File& from, std::function<void(const std::filesystem::path&)> then)
{
    if (folders.empty())
        return;
    const auto brought = std::make_shared<Kept>();
    const auto now = std::make_shared<Found>();
    const auto work = [&usedDisk = disk, all = folders, names = namesSoFar(), chosen = look::chosenOwnSkin(settings),
                       from, brought, now](FileSaver& files) -> SaveEnd {
        const auto text = readWholeFile(usedDisk, pathTo(from), look::skinFile);
        if (!text)
            return noFile(from, {SaveTrouble::other, text.error()});
        const auto opened = look::skinFromText(text.value());
        if (!opened)
            return noFile(from, {SaveTrouble::other, opened.error()});
        *now = read(usedDisk, all, names);
        const auto& here = now->skins;
        const auto same = std::ranges::find(here, checksumOf(text.value()), &Kept::content);
        if (same != here.end()) {
            *brought = *same;
            return {.saved = true};
        }
        const auto isOnlyInSettings = chosen && std::ranges::none_of(here, [&](const Kept& kept) {
                                          return chosen->file && kept.isIn(*chosen->file);
                                      });
        const auto isTaken = [&](const juce::String& name) {
            return isNameIn(here, name) || (isOnlyInSettings && chosen->skin.name.equalsIgnoreCase(name));
        };
        *brought = {opened.value().skin, opened.value().report, {}, checksumOf(text.value())};
        if (isTaken(brought->skin.name))
            brought->skin.name = nextFreeName(brought->skin.name, isTaken);
        makeSkinsFolder(usedDisk, all.front());
        brought->file = freeFileFor(usedDisk, all.front(), brought->skin.name);
        return saveBytes(files, std::as_bytes(std::span{text.value()}), fileOf(brought->file), {});
    };
    saver.save({}, work, [this, name = from.getFileName(), brought, now, then = std::move(then)](const SaveEnd& end) {
        if (!end.saved) {
            if (end.finished) // Or else the saver asks about it.
                ask(questions::skinNotOpened(name, end.error), {});
            return;
        }
        found = std::move(*now); // Nobody may have looked before, and `then` asks whether the old skin is saved.
        wasSaved(*brought);      // With the name that it has here, which can be another one than in its file.
        then(brought->file);
    });
}

// From then on, the same file in another folder has the card.
void OwnSkins::isGone(const look::FileOfSkin& file)
{
    const auto* kept = find(file);
    if (kept == nullptr)
        return;
    const auto old = *kept;
    std::erase_if(found.skins, [&](const Kept& one) { return one.file == old.file; });
    if (old.alsoIn.empty())
        return;
    ask(questions::sameSkinStays(old.skin.name, old.alsoIn), {});
    lookAgain();
}

// The folder can be a slow one, and the page should not say meanwhile that the skin is not saved.
void OwnSkins::wasSaved(Kept saved)
{
    const auto old = keptIn(found.skins, saved.file);
    if (old != found.skins.end())
        *old = std::move(saved);
    else
        found.skins.push_back(std::move(saved));
    changes.sendChangeMessage();
    lookAgain();
}

// The page of the skin can have closed since, and the skin can have changed.
void OwnSkins::isNow(const look::OwnSkinWithFile& before, const look::OwnSkinWithFile& now)
{
    auto chosen = look::chosenOwnSkin(settings);
    if (!chosen || chosen->file != before.file || chosen->skin.name != before.skin.name)
        return; // Somebody has chosen another one.
    chosen->skin.name = now.skin.name;
    chosen->file = now.file;
    look::remember(*chosen, settings);
}

} // namespace iconsequence
