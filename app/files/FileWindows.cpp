#include "FileWindows.h"
#include "../synth/ToText.h"
#include "songfile/storage/FileNames.h"

namespace iconsequence {

namespace {
juce::String songPattern()
{
    return "*" + toText(songFile.ending);
}
} // namespace

FileToWrite withSongEnding(const juce::File& chosen)
{
    if (isNamedLike(songFile, chosen.getFileName().toStdString()))
        return {chosen, true};
    return {chosen.getSiblingFile(chosen.getFileName() + toText(songFile.ending)), false};
}

void SystemFileWindows::chooseSongToOpen(const juce::File& folder, std::function<void(std::optional<juce::File>)> then)
{
    using Browser = juce::FileBrowserComponent;
    show(std::make_unique<juce::FileChooser>("Open a song", folder, songPattern()),
         Browser::openMode | Browser::canSelectFiles, [then = std::move(then)](const juce::File& file) {
             then(file == juce::File{} ? std::nullopt : std::optional{file});
         });
}

void SystemFileWindows::chooseWhereToSave(const juce::String& heading, const juce::File& suggestion,
                                          std::function<void(std::optional<FileToWrite>)> then)
{
    using Browser = juce::FileBrowserComponent;
    show(std::make_unique<juce::FileChooser>(heading, suggestion, songPattern()),
         Browser::saveMode | Browser::canSelectFiles | Browser::warnAboutOverwriting,
         [then = std::move(then)](const juce::File& file) {
             then(file == juce::File{} ? std::nullopt : std::optional{withSongEnding(file)});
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
