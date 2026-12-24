#pragma once

namespace iconsequence
{

struct AppContext;

class SynthArea final : public juce::Component
{
public:
    explicit SynthArea (AppContext&);

    void paint (juce::Graphics&) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthArea)
};

} // namespace iconsequence
