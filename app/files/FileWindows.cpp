#include "FileWindows.h"

namespace iconsequence {

FileToWrite withEnding(const juce::String& ending, const juce::File& chosen)
{
    if (chosen.hasFileExtension(ending))
        return {chosen, true};
    return {chosen.getSiblingFile(chosen.getFileName() + ending), false};
}

void SystemFileWindows::chooseWhereToSave(const juce::String& heading, const juce::File& suggestion,
                                          std::function<void(std::optional<FileToWrite>)> then)
{
    using Browser = juce::FileBrowserComponent;
    const auto ending = suggestion.getFileExtension();
    chooser = std::make_unique<juce::FileChooser>(heading, suggestion, "*" + ending);
    open(Browser::saveMode | Browser::canSelectFiles | Browser::warnAboutOverwriting,
         [ending, then = std::move(then)](const juce::File& file) {
             then(file == juce::File{} ? std::nullopt : std::optional{withEnding(ending, file)});
         });
}

void SystemFileWindows::chooseFolder(const juce::String& heading, const juce::File& startsIn,
                                     std::function<void(std::optional<juce::File>)> then)
{
    using Browser = juce::FileBrowserComponent;
    chooser = std::make_unique<juce::FileChooser>(heading, startsIn);
    open(Browser::openMode | Browser::canSelectDirectories, [then = std::move(then)](const juce::File& folder) {
        then(folder == juce::File{} ? std::nullopt : std::optional{folder});
    });
}

void SystemFileWindows::open(int flags, std::function<void(const juce::File&)> then)
{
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
