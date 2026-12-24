#pragma once

namespace iconsequence
{

class MainWindow final : public juce::DocumentWindow
{
public:
    explicit MainWindow (std::unique_ptr<juce::Component> page);

    void closeButtonPressed() override;

private:
    juce::ComponentBoundsConstrainer pageShape;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
};

} // namespace iconsequence
