#pragma once

namespace iconsequence
{

struct AppContext;

class ControlsArea final : public juce::Component
{
public:
    explicit ControlsArea (AppContext&);

    void paint (juce::Graphics&) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ControlsArea)
};

} // namespace iconsequence
