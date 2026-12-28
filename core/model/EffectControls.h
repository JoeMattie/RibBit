#pragma once

#include "core/model/Effects.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace iconsequence {

/// How Glide gets a setting to its new value.
enum class SlideBy {
    jump, ///< Not at all. A time between echoes changes on the step, with a short fade, or their pitch would bend.
    even,
    octaves ///< For a frequency, so that it moves evenly for the ear, as its slider does.
};

/// One setting of an effect that automation notes can change. The song file, the sound and the app all go by these.
struct EffectControl {
    std::string_view kind;    ///< The effect, as the song file calls it: "filter".
    std::string_view setting; ///< The same for the setting: "cutoff".
    int lowest;
    int highest;
    SlideBy slides;
    /// The first version of a song in which a note could change it. A new one gets the number of the next release that
    /// raises it, or an older app would not say that the song is newer.
    int songVersion;

    std::optional<int> (*valueIn)(const Effect&); ///< Empty when no effect of this kind stands there.
    void (*write)(Effect&, int);                  ///< Does nothing then.
};

inline constexpr std::size_t effectControlCount = 13;

/// Their order stays the same while the app runs, and nothing else depends on it.
std::span<const EffectControl, effectControlCount> effectControls();

/// The place in effectControls(). Empty for something that this app does not know.
std::optional<std::size_t> findEffectControl(std::string_view kind, std::string_view setting);

} // namespace iconsequence
