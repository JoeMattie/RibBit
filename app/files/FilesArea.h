#pragma once

namespace iconsequence
{

struct AppContext;

class FilesArea final : public juce::Component
{
public:
    explicit FilesArea (AppContext&);

    void paint (juce::Graphics&) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilesArea)
};

} // namespace iconsequence
