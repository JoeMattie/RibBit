#pragma once

#include "app.h"

namespace iconsequence::test {

// Remembers what a component wants to draw again.
class WantsDrawing final : public juce::CachedComponentImage {
public:
    explicit WantsDrawing(juce::Rectangle<int>& toKeepItIn) : area(toKeepItIn) {}

    void paint(juce::Graphics&) override {}
    bool invalidateAll() override { return invalidate({1000, 1000}); }
    bool invalidate(const juce::Rectangle<int>& more) override
    {
        area = area.getUnion(more);
        return false;
    }
    void releaseResources() override {}

private:
    juce::Rectangle<int>& area;
};

} // namespace iconsequence::test
