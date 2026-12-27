#pragma once

#include "PatternGradient.h"

#include "core/model/Song.h"

#include <map>
#include <memory>

namespace iconsequence::patterns {

// The gradients of the open song. Each is worked out when somebody first asks for it, and again only when a colour in
// its pattern has changed, so a long song costs no more than the patterns that are in view. Not for paint(), and only
// for the message thread.
//
// A changed note counts at once. The tempo, the shuffle and the controls of the sounds can change every pattern in view
// with each movement, so they count only when they rest.
class PatternPictures {
public:
    // The 80 that fit in view, and enough others to scroll through most songs without working any out again. On a Mac
    // each takes about 100 KB, with the copy that the system draws from, so all of them stay at about 25 MB.
    static constexpr size_t mostKept = 256;

    // The song whose patterns count from now on. Costs nothing while it is still the same.
    // Returns whether notes now ring longer or shorter than in the song before. Then call soundsRest() as soon as that
    // has not happened again for a moment. Another song that was opened does not have to wait.
    [[nodiscard]] bool show(std::shared_ptr<const Song>);
    void soundsRest();

    // The very same image until the pattern looks different. None for a pattern without a note, and for one that is not
    // in the song.
    juce::Image of(PatternId);

private:
    struct Kept {
        ColouredPattern colours;
        juce::Image picture;
        bool isUpToDate = false;
        std::uint64_t lastAsked = 0;
    };

    std::shared_ptr<const Song> song;
    SongSounds soundsNow;    // Of the song.
    SongSounds soundsAtRest; // What the pictures go by.
    std::map<PatternId, Kept> kept;
    std::uint64_t timesAsked = 0;
};

} // namespace iconsequence::patterns
