#pragma once

namespace iconsequence
{

struct AppContext;

class KeyboardArea final : public juce::Component
{
public:
    explicit KeyboardArea (AppContext&);

    void paint (juce::Graphics&) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeyboardArea)
};

} // namespace iconsequence
