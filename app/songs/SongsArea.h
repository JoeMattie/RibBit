#pragma once

namespace iconsequence
{

struct AppContext;

class SongsArea final : public juce::Component
{
public:
    explicit SongsArea (AppContext&);

    void paint (juce::Graphics&) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SongsArea)
};

} // namespace iconsequence
