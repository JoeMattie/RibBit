#pragma once

#include <atomic>

namespace iconsequence {

/// How loud a person hears RibBit. It is the last thing that happens to the sound, after the limiter, so everything
/// that sounds goes through it, and it changes nothing about how a song sounds. It belongs to the person and not to the
/// song: no export, no Undo and no automation note knows of it. Remembered between runs.
class ListeningVolume {
public:
    /// While it is muted, the amount from before stays here for the way back.
    struct Setting {
        Volume volume;
        bool isMuted = false;

        Volume heard() const { return isMuted ? Volume{Volume::lowest} : volume; }
        /// What a double click makes of it. Nothing is kept for a hand that went down to 0, so that one gets the
        /// highest amount.
        Setting mutedOrBack() const;

        friend bool operator==(const Setting&, const Setting&) = default;
    };

    explicit ListeningVolume(juce::PropertySet& storage);

    // The screen's thread.
    Volume now() const { return current.heard(); }
    /// Another amount than now ends a mute, and nothing is left of what it has kept.
    void set(Volume);

    Setting setting() const { return current; }
    void put(const Setting&);

    /// The loudest sample that came out since the last call, so after the volume. 1 is the full level.
    float takeLevel() { return loudest.exchange(0, std::memory_order_relaxed); }

    /// Called while no sound is running.
    void prepare(double sampleRate);
    /// The sound thread. Must not allocate, lock, wait, read files or log.
    void process(float* left, float* right, int frameCount) noexcept;

private:
    void turnDown(float* left, float* right, int frameCount) noexcept;

    juce::PropertySet& stored; // Has the amount without the mute, so RibBit never starts muted.
    Setting current;
    std::atomic<float> wantedGain, loudest = 0;
    juce::LinearSmoothedValue<float> gain; // For the sound thread.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ListeningVolume)
};

} // namespace iconsequence
