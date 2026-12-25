#include "FileWindows.h"
#include "../synth/ToText.h"
#include "songfile/format/FileKind.h"

namespace iconsequence {

FileToWrite withEnding(const juce::String& ending, const juce::File& chosen)
{
    if (chosen.hasFileExtension(ending))
        return {chosen, true};
    return {chosen.getSiblingFile(chosen.getFileName() + ending), false};
}

void SystemFileWindows::chooseSongToOpen(const juce::File& folder, std::function<void(std::optional<juce::File>)> then)
{
    using Browser = juce::FileBrowserComponent;
    show(std::make_unique<juce::FileChooser>("Open a song", folder, "*" + toText(songFile.ending)),
         Browser::openMode | Browser::canSelectFiles, [then = std::move(then)](const juce::File& file) {
             then(file == juce::File{} ? std::nullopt : std::optional{file});
         });
}

void SystemFileWindows::chooseWhereToSave(const juce::String& heading, const juce::File& suggestion,
                                          std::function<void(std::optional<FileToWrite>)> then)
{
    using Browser = juce::FileBrowserComponent;
    const auto ending = suggestion.getFileExtension();
    show(std::make_unique<juce::FileChooser>(heading, suggestion, "*" + ending),
         Browser::saveMode | Browser::canSelectFiles | Browser::warnAboutOverwriting,
         [ending, then = std::move(then)](const juce::File& file) {
             then(file == juce::File{} ? std::nullopt : std::optional{withEnding(ending, file)});
         });
}

void SystemFileWindows::show(std::unique_ptr<juce::FileChooser> window, int flags,
                             std::function<void(const juce::File&)> then)
{
    chooser = std::move(window);
    chooser->launchAsync(flags,
                         [self = juce::WeakReference{this}, then = std::move(then)](const juce::FileChooser& closed) {
                             // Later, because the next step may open another window, which deletes this one.
                             juce::MessageManager::callAsync([self, then, file = closed.getResult()] {
                                 if (self != nullptr)
                                     then(file);
                             });
                         });
}

} // namespace iconsequence
