#pragma once

namespace iconsequence
{

struct AppContext;

class OptionsArea final : public juce::Component
{
public:
    explicit OptionsArea (AppContext&);

    void paint (juce::Graphics&) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OptionsArea)
};

} // namespace iconsequence
