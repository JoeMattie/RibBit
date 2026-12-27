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
    chooser->launchAsync(
        Browser::saveMode | Browser::canSelectFiles | Browser::warnAboutOverwriting,
        [self = juce::WeakReference{this}, ending, then = std::move(then)](const juce::FileChooser& closed) {
            // Later, because the next step may open another window, which deletes this one.
            juce::MessageManager::callAsync([self, ending, then, file = closed.getResult()] {
                if (self != nullptr)
                    then(file == juce::File{} ? std::nullopt : std::optional{withEnding(ending, file)});
            });
        });
}

} // namespace iconsequence
