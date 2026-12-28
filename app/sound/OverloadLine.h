#pragma once

namespace iconsequence {

// Says when the computer cannot keep up with the sound. Out of sight while it can.
class OverloadLine final : public juce::Component, public juce::TooltipClient, private juce::Timer {
public:
    enum class Room {
        sentence, // Two lines of label text.
        fewWords // One line, which covers what is behind it. The sentence is its tooltip. It also says when there is no
                 // sound at all.
    };
    static constexpr int height = 30; // For a sentence.

    explicit OverloadLine(const SoundOutput&, Room = Room::sentence);

    // For screen readers: gets each text once when it appears, and again only after all has been well for a minute.
    std::function<void(const juce::String&)> announce;

    // Runs by itself once a second, no faster, so that the number can be read.
    void show(const SoundStatus&);

    void paint(juce::Graphics&) override;
    juce::String getTooltip() override { return room == Room::fewWords ? getTitle() : juce::String{}; }

private:
    void timerCallback() override { show(sound.status()); }
    void announceWhenNew(Overload);
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    const SoundOutput& sound;
    const Room room;
    juce::String words; // What is drawn. The title is the whole sentence.
    look::ColourName colour = &look::Skin::text;
    bool announcedClose = false;
    bool announcedDroppingOut = false;
    int secondsWithoutOverload = 0;
    double lastCloseLoad = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OverloadLine)
};

} // namespace iconsequence
