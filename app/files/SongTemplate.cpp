#include "SongTemplate.h"
#include "NewProject.h"
#include "Paths.h"
#include "SynthRules.h"
#include "songfile/format/SongText.h"
#include "songfile/storage/SongFile.h"

namespace iconsequence {

juce::File shippedTemplateFile(const AppFolders& folders)
{
    if (folders.songs == juce::File{})
        return {};
    auto songs = folders.songs;
    if (!folders.homeTakesFiles && folders.home != juce::File{} && folders.homeInDocuments != juce::File{} &&
        liesIn(songs, folders.home))
        songs = folders.homeInDocuments.getChildFile(songs.getRelativePathFrom(folders.home));
    return songs.getChildFile(toText(defaultTemplateFileName));
}

bool isShippedTemplate(Disk& disk, const std::filesystem::path& folder, const FileInFolder& file)
{
    if (file.name != defaultTemplateFileName || file.isLink)
        return false;
    const auto path = folder / pathOf(file.name);
    if (disk.isLink(path) || disk.isOnlyInCloud(path))
        return false;
    const auto starter = songToText(makeNewProject(), soundRulesOf(controlTable()));
    std::string contents;
    return starter && disk.read(path, starter.value().size(), contents) == DiskResult::done &&
           contents == starter.value();
}

void ensureShippedTemplate(Disk& disk, const AppFolders& folders)
{
    const auto file = shippedTemplateFile(folders);
    if (file == juce::File{})
        return;
    const auto target = pathTo(file);
    if (!isFileDeleted(disk, target))
        return;
    const auto folder = target.parent_path();
    if (disk.makeFolder(folder) != DiskResult::done && disk.look(folder) != Found::folder)
        return;
    const auto text = songToText(makeNewProject(), soundRulesOf(controlTable()));
    if (!text)
        return;
    const auto temp = folder / pathOf("_template-" + juce::Uuid{}.toString().toStdString() + ".tmp");
    if (writeNewFile(disk, temp, text.value()) != DiskResult::done)
        return;
    const auto moved = disk.rename(temp, target);
    if (moved == DiskResult::done)
        return;
    static_cast<void>(disk.remove(temp));
    if (moved != DiskResult::taken && !disk.canRenameSafely(folder))
        static_cast<void>(writeNewFile(disk, target, text.value()));
}

juce::File savedDefaultTemplate(const juce::PropertySet& settings, const AppFolders& folders)
{
    const auto raw = settings.getValue(defaultTemplateSetting).trim();
    if (juce::File::isAbsolutePath(raw))
        return juce::File{raw};
    if (raw.isEmpty() || folders.home == juce::File{})
        return {};
    const auto file = folders.home.getChildFile(raw);
    return liesIn(file, folders.home) ? file : juce::File{};
}

juce::File configuredDefaultTemplate(const juce::PropertySet& settings, const AppFolders& folders)
{
    if (const auto saved = savedDefaultTemplate(settings, folders); saved != juce::File{})
        return saved;
    return shippedTemplateFile(folders);
}

void initDefaultTemplateSetting(juce::PropertySet& settings, const AppFolders& folders)
{
    if (settings.getValue(defaultTemplateSetting).trim().isNotEmpty())
        return;
    setDefaultTemplateSetting(settings, folders, shippedTemplateFile(folders));
}

void setDefaultTemplateSetting(juce::PropertySet& settings, const AppFolders& folders, const juce::File& song)
{
    if (song != juce::File{})
        settings.setValue(defaultTemplateSetting, liesIn(song, folders.home)
                                                      ? song.getRelativePathFrom(folders.home).replaceCharacter('\\', '/')
                                                      : song.getFullPathName());
}

Song detachedFromTemplate(Song song)
{
    song.name = "New song";
    song.identity = Identity{};
    return song;
}

Song loadStartingSong(Disk& disk, const juce::File& templateFile)
{
    if (templateFile == juce::File{} || disk.isOnlyInCloud(pathTo(templateFile)))
        return makeNewProject();
    auto opened = openSongFile(disk, pathTo(templateFile), soundRulesOf(controlTable()));
    if (!opened)
        return makeNewProject();
    return detachedFromTemplate(std::move(opened.value().song));
}

Song prepareStartingSong(juce::PropertySet& settings, const SongFiles& files)
{
    if (files.shipDefaultTemplate) {
        ensureShippedTemplate(files.disk, files.folders);
        initDefaultTemplateSetting(settings, files.folders);
    }
    const auto saved = savedDefaultTemplate(settings, files.folders);
    if (!files.shipDefaultTemplate && saved == juce::File{})
        return makeNewProject();
    return loadStartingSong(files.disk, saved != juce::File{} ? saved : shippedTemplateFile(files.folders));
}

} // namespace iconsequence
