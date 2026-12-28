#pragma once

namespace iconsequence {

// Where a person wants a file to go.
struct FileToWrite {
    juce::File file;
    bool mayReplace; // The system has asked them, if there was a file with this name.
};

// The system's own windows for choosing where a file goes. Tests put others in their place.
//
// Each answer comes once, later, and is empty when the person cancelled. None comes after this is deleted.
class FileWindows {
public:
    virtual ~FileWindows() = default;

    // The file gets the ending of the suggestion.
    virtual void chooseWhereToSave(const juce::String& heading, const juce::File& suggestion,
                                   std::function<void(std::optional<FileToWrite>)> then) = 0;
    // A folder that is there. The person can also make a new one.
    virtual void chooseFolder(const juce::String& heading, const juce::File& startsIn,
                              std::function<void(std::optional<juce::File>)> then) = 0;
};

class SystemFileWindows final : public FileWindows {
public:
    void chooseWhereToSave(const juce::String& heading, const juce::File& suggestion,
                           std::function<void(std::optional<FileToWrite>)> then) override;
    void chooseFolder(const juce::String& heading, const juce::File& startsIn,
                      std::function<void(std::optional<juce::File>)> then) override;

private:
    // The answer is no file when the person cancelled.
    void open(int flags, std::function<void(const juce::File&)> then);

    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_WEAK_REFERENCEABLE(SystemFileWindows)
};

// The ending, such as ".rib", added where it is missing. The system asked about the name without it, so that says
// nothing about the name with it.
FileToWrite withEnding(const juce::String& ending, const juce::File& chosen);

} // namespace iconsequence
