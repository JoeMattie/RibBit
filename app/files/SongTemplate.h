#pragma once

#include "SongFiles.h"

#include <string_view>

namespace iconsequence {

inline constexpr std::string_view defaultTemplateFileName = "_template.rib";
inline const juce::String defaultTemplateSetting = "files.defaultTemplate";

// Where the shipped built-in template lives in the default songs folder. Empty without a songs folder.
juce::File shippedTemplateFile(const AppFolders&);

// True only for the unchanged starter in the root Songs folder.
bool isShippedTemplate(Disk&, const std::filesystem::path& folder, const FileInFolder&);

// Writes the built-in starter song as _template.rib when absent. Never overwrites an existing file.
void ensureShippedTemplate(Disk&, const AppFolders&);

// The persisted default template path if set, or empty when unset.
juce::File savedDefaultTemplate(const juce::PropertySet&, const AppFolders&);

// The persisted default template path, falling back to _template.rib in the default songs folder.
juce::File configuredDefaultTemplate(const juce::PropertySet&, const AppFolders&);

void initDefaultTemplateSetting(juce::PropertySet&, const AppFolders&);
void setDefaultTemplateSetting(juce::PropertySet&, const AppFolders&, const juce::File& song);

// Clears title and identity so a song loaded from a template starts as a fresh detached new song.
Song detachedFromTemplate(Song);

// Loads a detached starting song from templateFile, falling back cleanly to makeNewProject() when missing or unreadable.
Song loadStartingSong(Disk&, const juce::File& templateFile);

// Ships _template.rib if enabled, initializes the default template setting when unset, and loads the starting song.
Song prepareStartingSong(juce::PropertySet&, const SongFiles&);

} // namespace iconsequence
