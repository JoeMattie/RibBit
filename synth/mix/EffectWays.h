#pragma once

#include "core/model/EffectGoals.h"
#include "core/model/Pattern.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/StereoBlock.h"
#include "synth/voices/Leftovers.h"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace iconsequence {

/// One sound for each four tracks. Those that nothing goes to may be empty.
using GroupBlocks = std::array<StereoBlock, rowCount>;

/// The ways that the sounds of FX 1 to 8 take to Master, to four tracks and into each other. A new way fades in while
/// the one before fades out, so nothing clicks. Safe on the sound thread, apart from the constructor.
class EffectWays {
public:
    using Places = std::array<bool, effectPlaceCount>;
    using Groups = std::array<bool, rowCount>;

    /// No block may be longer than `mostFrames`, and no end of an effect longer than `endFrames`.
    EffectWays(int mostFrames, int endFrames);

    /// Counts for what comes next. `silentEffects` are those that hold no sound. Where nothing comes out, a new way is
    /// there at once. One that would close a circle waits until the ways before it are gone. All ways to `mutedGroups`
    /// are closed. A change takes `moveFrames`.
    ///
    /// The answer is how long the block may be at most. Then this comes again, so that ways change at the same frame
    /// and sounds add up in the same order, whatever size the blocks of the app have.
    int follow(const EffectGoals& goals, const Groups& mutedGroups, const Places& silentEffects, int moveFrames);
    /// The same for a new song, of which nothing sounds yet.
    void jumpTo(const EffectGoals& goals, const Groups& mutedGroups);

    /// Whether any sound goes to these four tracks, also one that is on its way out.
    bool goesToGroup(std::size_t group) const;
    /// Whether anything still comes to them without new sound. `silentEffects` is as for follow().
    bool ringsIntoGroup(std::size_t group, const Places& silentEffects) const;

    /// Whether nothing comes into this place from others without new sound. `silentEffects` is as for follow().
    bool isQuietBefore(std::size_t place, const Places& silentEffects) const;
    /// Whether anything else goes into this place.
    bool hasOthers(std::size_t place) const;

    // For each block: first begin(). Then for each place, in this order: the effect takes in what comes from
    // others(), adds its own sound to soundOf(), and that goes on with sendOn(). addEndsTo() is last.

    /// Those that `change` all of what goes into them get a soundOf() of their own for that, which is never `out`.
    void begin(int frames, const Places& change = {});
    /// Each place after all that go into it, and otherwise from the first to the last.
    std::array<std::size_t, effectPlaceCount> order() const;
    /// Empty when no effect goes into this place.
    std::optional<StereoBlock> others(std::size_t place);
    /// What comes from others is in it already, because all of it goes on. It is `out` itself where nothing does and
    /// everything goes to Master.
    StereoBlock soundOf(std::size_t place, StereoBlock out);
    void sendOn(std::size_t place, StereoBlock out, const GroupBlocks& groups);
    void addEndsTo(StereoBlock out, const GroupBlocks& groups);
    /// Whether anything of one place goes into another one now. Only before sendOn(), which can end the way.
    bool goesTo(std::size_t from, std::size_t to) const { return isOpen(ways[from][to]); }

    /// For an effect that is gone. This short end of its sound still goes where the effect went.
    void end(std::size_t place, StereoBlock last);
    /// For the ends of all effects at once. No other one gets anything of them any more, but they come out where those
    /// go that would have. Only what goes into one that `goesOn` still comes there with the next block.
    void takeEnds(StereoBlock last, const GroupBlocks& lastOfGroups, const Places& goesOn = {});
    /// Nothing that has ended comes into this place any more.
    void forgetEndsInto(std::size_t place) { ends[place].clear(); }
    bool hasEnds() const;

private:
    static constexpr std::size_t master = effectPlaceCount;
    static constexpr std::size_t firstGroup = master + 1;
    static constexpr std::size_t goalCount = firstGroup + rowCount;
    /// To each place, then to Master, and then to each four tracks.
    using Ways = std::array<SmoothGain, goalCount>;

    static std::size_t indexOf(const EffectGoal& goal);
    static std::array<float, goalCount> openWays(const EffectGoal& goal, const Groups& mutedGroups);
    static bool isOpen(const SmoothGain& way) { return !way.isStill() || way.now() > 0; }
    bool leadsTo(std::size_t from, std::size_t to) const;
    bool isQuiet(std::size_t place, const Places& silentEffects) const;
    int framesToNextChange() const;
    StereoBlock passing(std::size_t place);

    int mostFrames;
    int frames = 0;
    std::vector<Ways> ways;
    std::vector<Leftovers> ends; ///< On their way to each goal, as in Ways.
    std::vector<float> ending;   ///< Room for one of them, first the left side and then the right one.
    std::vector<float> sounds;   ///< Of each place with others(), first the left side and then the right one.
    Places getsOthers{};
    Places passesOn{};           ///< It has a sound of its own in `sounds`.
};

} // namespace iconsequence
