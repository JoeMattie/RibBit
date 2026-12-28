#include "FinishedChips.h"

#include <algorithm>

namespace iconsequence::songs {

juce::Image FinishedChips::get(const Kind& kind, const std::function<juce::Image(const juce::ImageType&)>& make)
{
    auto known = std::ranges::find(kept, kind, &Kept::kind);
    if (known == kept.end()) {
        if (kept.size() >= mostKept)
            kept.erase(std::ranges::min_element(kept, {}, &Kept::lastUsed));
        known = kept.insert(kept.end(), Kept{kind, make(*type), 0});
    }
    known->lastUsed = ++timesUsed;
    return known->picture;
}

} // namespace iconsequence::songs
