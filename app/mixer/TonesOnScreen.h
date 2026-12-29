#pragma once

#include "HeardTones.h"

namespace iconsequence::mixer {

// How loud each tone is that comes out of the effect in one place of a rack, while its large view is open or its pedal
// is in view.
class TonesOnScreen final : private juce::ChangeListener {
public:
    // For a large view, or for the pedal with this number on the shelf, which counts from 0.
    explicit TonesOnScreen(AppContext&, std::optional<int> pedal = {});
    ~TonesOnScreen() override;

    void open(int place);
    void close();
    std::optional<int> place() const { return watched().place(); } // Empty while it is closed.
    bool update(); // For each picture. Returns true when a tone has moved.

    const HeardTones::Levels& levels() const { return tones.levels(); }
    const HeardTones::Levels& justHeard() const { return tones.justHeard(); }
    double sampleRate() const { return rate; } // Of the sound device.

    std::function<void()> onNewDevice; // The sample rate may be another one, and no tone is heard any more.

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void askForRate();
    WatchedSound& watched() const; // Of the song in view now.

    AppContext& context;
    const std::optional<int> pedal;
    double rate = 48000; // Until there is a sound device.
    HeardTones tones;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TonesOnScreen)
};

} // namespace iconsequence::mixer
