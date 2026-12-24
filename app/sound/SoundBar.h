#pragma once

namespace iconsequence {

struct AppContext;

// Dropouts and delay change without a message, so whatever shows them looks this often.
inline constexpr int statusRefreshesPerSecond = 2;

// One line for the person's reading: what is playing the sound and how well, or what is wrong.
juce::String describe(const SoundStatus&);

// The strip at the bottom of the page: how the sound device is doing, and the way to the mixer and the settings.
class SoundBar final : public juce::Component, private juce::ChangeListener, private juce::Timer {
public:
    explicit SoundBar(AppContext&);
    ~SoundBar() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override { refresh(); }
    void refresh();

    SoundOutput& sound;
    juce::Label status;
    juce::TextButton mixerButton{"Mixer"};
    juce::TextButton settingsButton{"Sound settings"};
    juce::TextButton aboutButton{"About"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundBar)
};

} // namespace iconsequence
