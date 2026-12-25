#pragma once

namespace iconsequence {

// What to tell the person about the computer keeping up with the sound, or nothing while it does.
juce::String describeOverload(const SoundStatus&);

// Shows that text. Out of sight while there is none. Two lines of label text fit in.
class OverloadLine final : public juce::Component, private juce::Timer {
public:
    static constexpr int height = 30;

    explicit OverloadLine(const SoundOutput&);

    // For screen readers: gets each text once when it appears, and again only after all has been well for a minute.
    std::function<void(const juce::String&)> announce;

    // The line comes and goes. What stands in the same place has to make room.
    std::function<void(bool isShown)> onComeOrGo;

    // Runs by itself once a second, no faster, so that the number can be read.
    void show(const SoundStatus&);

    void paint(juce::Graphics&) override;

private:
    void visibilityChanged() override;
    void timerCallback() override { show(sound.status()); }
    void announceWhenNew(Overload);
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    const SoundOutput& sound;
    juce::Colour colour;
    bool announcedClose = false;
    bool announcedDroppingOut = false;
    int secondsWithoutOverload = 0;
    double lastCloseLoad = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OverloadLine)
};

} // namespace iconsequence
