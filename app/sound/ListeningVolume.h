#pragma once

#include <atomic>

namespace iconsequence {

/// How loud a person hears RibBit. It is the last thing that happens to the sound, after the limiter, so everything
/// that sounds goes through it, and it changes nothing about how a song sounds. It belongs to the person and not to the
/// song: no export, no Undo and no automation note knows of it. Remembered between runs.
class ListeningVolume {
public:
    explicit ListeningVolume(juce::PropertySet& storage);

    // The screen's thread.
    Volume now() const;
    void set(Volume);

    /// Called while no sound is running.
    void prepare(double sampleRate);
    /// The sound thread. Must not allocate, lock, wait, read files or log.
    void process(float* left, float* right, int frameCount) noexcept;

private:
    juce::PropertySet& stored;
    std::atomic<float> wantedGain;
    juce::LinearSmoothedValue<float> gain; // For the sound thread.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ListeningVolume)
};

} // namespace iconsequence
