#pragma once

#include "HeardTones.h"

namespace iconsequence::mixer {

// How loud each tone is that comes out of the EQ or the filter in one place of the rack, while its large view is open.
class TonesOnScreen final : private juce::ChangeListener {
public:
    explicit TonesOnScreen(AppContext&);
    ~TonesOnScreen() override;

    void open(int place);
    void close();
    bool update(); // For each picture. Returns true when a tone has moved.

    const HeardTones::Levels& levels() const { return tones.levels(); }
    double sampleRate() const { return rate; } // Of the sound device.

    std::function<void()> onNewDevice; // The sample rate may be another one, and no tone is heard any more.

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void askForRate();

    AppContext& context;
    double rate = 48000; // Until there is a sound device.
    HeardTones tones;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TonesOnScreen)
};

} // namespace iconsequence::mixer
