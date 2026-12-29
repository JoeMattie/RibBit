#pragma once

#include "synth/mix/StereoBlock.h"

#include <vector>

namespace iconsequence {

/// The ends of notes whose voices had to start another note before they were done. Each end is worked out
/// at once, and played from here.
class Leftovers {
public:
    /// Has to happen away from the sound thread.
    void prepare(int longest);

    /// Where to add an end that begins now. It must not be longer than the block.
    StereoBlock roomForAnother();

    void addTo(StereoBlock out, float gain = 1);

    void clear() { framesLeft = 0; }
    bool isEmpty() const { return framesLeft == 0; }
    int frames() const { return framesLeft; }

private:
    StereoBlock waiting();

    std::vector<float> left;
    std::vector<float> right;
    int framesLeft = 0; ///< They are at the end of the two lists.
};

} // namespace iconsequence
