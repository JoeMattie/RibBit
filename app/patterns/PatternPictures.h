#pragma once

#include "PatternMetal.h"
#include "PatternGlass.h"

#include "core/model/Song.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <span>

namespace iconsequence::patterns {

// The gradients of the open song, and what lies over them. Each is worked out when somebody first asks for it, and
// again only when a colour in its pattern has changed, so a long song costs no more than the patterns that are in view.
// Not for paint(), and only for the message thread.
//
// A changed note or automation note counts at once. The tempo, the shuffle, the controls of the sounds and the colours
// of the instruments can change every pattern in view with each movement, so they count only when they rest.
class PatternPictures {
public:
    // The 80 that fit in view, and enough others to scroll through most songs without working any out again. On a Mac
    // each takes about 100 KB, with the copy that the system draws from, so all of them stay at about 25 MB.
    static constexpr size_t mostKept = 256;

    // The song whose patterns count from now on. Costs nothing while it is still the same.
    // Returns whether notes now ring longer or shorter than in the song before, or an instrument has another colour or
    // arpeggio.
    // Then call soundsRest() as soon as that has not happened again for a moment. Another song that was opened does not
    // have to wait.
    [[nodiscard]] bool show(std::shared_ptr<const Song>);
    void soundsRest();
    // The app has another skin. Each picture is drawn again when somebody next asks for it.
    void coloursChanged();

    // Whether a kept picture still waits for the sounds that last rested.
    bool hasWaiting() const;

    // Draws waiting pictures until isTimeUp(), which it asks before each one but the first. Those whose patterns are in
    // inView come first, in that order; then the other kept ones. Returns whether any picture still waits.
    bool drawWaiting(std::span<const PatternId> inView, const std::function<bool()>& isTimeUp);

    // The very same image until the pattern looks different. None for a pattern without a note, and for one that is not
    // in the song. A waiting picture gives the one that it had before, until drawWaiting() draws its new one.
    juce::Image of(PatternId);

    // The same for the metal of its chip.
    PatternMetal metalOf(PatternId);
    // And for its automation notes.
    PatternGlass glassOf(PatternId);

private:
    struct Kept {
        ColouredPattern colours;
        juce::Image picture;
        PatternMetal metal;
        PatternGlass glass;
        bool isUpToDate = false;
        bool isWaiting = false;
        std::uint64_t lastAsked = 0;
    };

    const Kept* ask(PatternId); // None for a pattern that is not in the song.
    void draw(PatternId, Kept&);

    std::shared_ptr<const Song> song;
    SongSounds soundsNow;    // Of the song.
    SongSounds soundsAtRest; // What the pictures go by.
    std::map<PatternId, Kept> kept;
    std::uint64_t timesAsked = 0;
};

} // namespace iconsequence::patterns
