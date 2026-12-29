#pragma once

#include "core/model/EffectGoals.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/StereoBlock.h"
#include "synth/voices/Leftovers.h"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace iconsequence {

/// The ways that the sounds of FX 1 to 8 take to Master and into each other. A new way fades in while the one before
/// fades out, so nothing clicks. Safe on the sound thread, apart from the constructor.
class EffectWays {
public:
    using Places = std::array<bool, effectPlaceCount>;

    /// No block may be longer than `mostFrames`, and no end of an effect longer than `endFrames`.
    EffectWays(int mostFrames, int moveFrames, int endFrames);

    /// Counts for what comes next. `silentEffects` are those that hold no sound. Where nothing comes out, a new way is
    /// there at once. One that would close a circle waits until the ways before it are gone.
    ///
    /// The answer is how long the block may be at most. Then this comes again, so that ways change at the same frame
    /// and sounds add up in the same order, whatever size the blocks of the app have.
    int follow(const EffectGoals& goals, const Places& silentEffects);
    /// The same for a new song, of which nothing sounds yet.
    void jumpTo(const EffectGoals& goals);

    // For each block: first begin(). Then for each place, in this order: the effect takes in what comes from
    // others(), adds its own sound to soundOf(), and that goes on with sendOn(). addEndsTo() is last.
    void begin(int frames);
    /// Each place after all that go into it, and otherwise from the first to the last.
    std::array<std::size_t, effectPlaceCount> order() const;
    /// Empty when no effect goes into this place.
    std::optional<StereoBlock> others(std::size_t place);
    /// What comes from others is in it already, because all of it goes on. It is `out` itself where nothing does and
    /// everything goes to Master.
    StereoBlock soundOf(std::size_t place, StereoBlock out);
    void sendOn(std::size_t place, StereoBlock out);
    void addEndsTo(StereoBlock out) { ends.back().addTo(out); }
    /// Whether anything of one place goes into another one now. Only before sendOn(), which can end the way.
    bool goesTo(std::size_t from, std::size_t to) const { return isOpen(ways[from][to]); }

    /// For an effect that is gone. This short end of its sound still goes where the effect went.
    void end(std::size_t place, StereoBlock last);
    /// For the ends of all effects at once. No other one gets anything of them any more.
    void takeEnds(StereoBlock last);
    bool hasEnds() const;

private:
    static constexpr std::size_t master = effectPlaceCount;
    /// To each place, and then to Master.
    using Ways = std::array<SmoothGain, effectPlaceCount + 1>;

    static std::size_t indexOf(const EffectGoal& goal);
    static bool isOpen(const SmoothGain& way) { return !way.isStill() || way.now() > 0; }
    bool leadsTo(std::size_t from, std::size_t to) const;
    bool isQuiet(std::size_t place, const Places& silentEffects) const;
    int framesToNextChange() const;
    bool hasOthers(std::size_t place) const;
    StereoBlock passing(std::size_t place);

    int mostFrames;
    int moveFrames;
    int frames = 0;
    std::vector<Ways> ways;
    std::vector<Leftovers> ends; ///< On their way to each place, and then to Master.
    std::vector<float> sounds;   ///< Of each place with others(), first the left side and then the right one.
    Places getsOthers{};
    Places passesOn{};           ///< It has a sound of its own in `sounds`.
};

} // namespace iconsequence
