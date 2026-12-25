#pragma once

namespace iconsequence {

// Where a person wants a file to go.
struct FileToWrite {
    juce::File file;
    bool mayReplace; // The system has asked them, if there was a file with this name.
};

// The system's own windows for choosing a file. Tests put another one in its place.
//
// Each answer comes once, later, and is empty when the person cancelled. None comes after this is deleted.
class FileWindows {
public:
    virtual ~FileWindows() = default;

    virtual void chooseSongToOpen(const juce::File& folder, std::function<void(std::optional<juce::File>)> then) = 0;
    // The file gets the ending of the suggestion.
    virtual void chooseWhereToSave(const juce::String& heading, const juce::File& suggestion,
                                   std::function<void(std::optional<FileToWrite>)> then) = 0;
};

class SystemFileWindows final : public FileWindows {
public:
    void chooseSongToOpen(const juce::File& folder, std::function<void(std::optional<juce::File>)> then) override;
    void chooseWhereToSave(const juce::String& heading, const juce::File& suggestion,
                           std::function<void(std::optional<FileToWrite>)> then) override;

private:
    void show(std::unique_ptr<juce::FileChooser>, int flags, std::function<void(const juce::File&)> then);

    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_WEAK_REFERENCEABLE(SystemFileWindows)
};

// The ending, such as ".rib", added where it is missing. The system asked about the name without it, so that says
// nothing about the name with it.
FileToWrite withEnding(const juce::String& ending, const juce::File& chosen);

} // namespace iconsequence
