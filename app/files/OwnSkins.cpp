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
} // namespace

OwnSkins::OwnSkins(const AppFolders& appFolders, Disk& usedDisk) : disk(usedDisk), folders(foldersForSkins(appFolders))
{
}

void OwnSkins::lookAgain()
{
    if (folders.empty())
        return;
    background.run([&usedDisk = disk, all = folders] { return read(usedDisk, all); },
                   [this](Found&& now) {
                       found = std::move(now);
                       changes.sendChangeMessage();
                   });
}

OwnSkins::Found OwnSkins::read(Disk& disk, const std::vector<std::filesystem::path>& folders)
{
    Found found;
    const auto isTaken = [&](const juce::String& name) {
        const auto hasName = [&](const juce::String& other) { return other.equalsIgnoreCase(name); };
        return std::ranges::any_of(look::readyMadeSkins(), hasName, &look::NamedSkin::name) ||
               std::ranges::any_of(found.skins, [&](const Kept& kept) { return hasName(kept.skin.name); });
    };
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

} // namespace iconsequence
