#pragma once

#include "OverloadLine.h"

namespace iconsequence {

// The section of the settings for choosing the sound device and its buffer, with the numbers that matter for a
// sound check. Every choice takes effect at once.
class SoundSettings final : public juce::Component, private juce::ChangeListener, private juce::Timer {
public:
    explicit SoundSettings(SoundOutput&);
    ~SoundSettings() override;

    void resized() override;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override { refresh(); }

    void refresh();
    void showDevices();
    void showBufferSizes(const SoundStatus&);
    void choose(const std::function<void(SoundChoice&)>& change);

    SoundOutput& sound;
    juce::StringArray devicesInMenu; // An empty name is the system's own choice.
    juce::Array<int> buffersInMenu;  // In frames. 0 is Automatic.
    juce::Label deviceLabel, bufferLabel, status;
    juce::ComboBox device, buffer;
    juce::ToggleButton lowLatency{"Shorter delay"};
    juce::TextButton resetDropouts{"Reset dropouts"};
    OverloadLine overload; // The page has only room for a few words.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundSettings)
};

} // namespace iconsequence
