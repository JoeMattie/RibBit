#pragma once

#include "RefusedClicks.h"

namespace iconsequence {

// The one page: every area at its fixed place, scaled as a whole to fit the window. A song file that is dropped
// on it, or on the strips beside it, is opened.
class PageView final : public juce::Component, public juce::FileDragAndDropTarget {
public:
    explicit PageView(AppModel&);
    ~PageView() override;

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray&, int, int) override { showDropHint(true); }
    void fileDragExit(const juce::StringArray&) override { showDropHint(false); }
    void filesDropped(const juce::StringArray& files, int, int) override;

private:
    class Page;

    void showDropHint(bool);

    SongDesk& desk;
    RefusedClicks refused;
    std::unique_ptr<Page> page;
    bool hasDropHint = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PageView)
};

} // namespace iconsequence
