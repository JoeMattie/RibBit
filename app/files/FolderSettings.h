#pragma once

#include "SongDesk.h"

namespace iconsequence {

// The section of the settings for the folders in which new files go. A row shows a folder and lets the person choose
// another one or go back to the usual one.
class FolderSettings final : public juce::Component {
public:
    explicit FolderSettings(SongDesk&);
    ~FolderSettings() override;

    void resized() override;

private:
    class Row;

    std::unique_ptr<Row> exports;
    juce::Label explanation;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FolderSettings)
};

} // namespace iconsequence
