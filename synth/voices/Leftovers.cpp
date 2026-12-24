#include "synth/voices/Leftovers.h"

#include <algorithm>
#include <cstddef>

namespace iconsequence {

void Leftovers::prepare(int longest)
{
    left.assign(static_cast<std::size_t>(longest), 0);
    right.assign(static_cast<std::size_t>(longest), 0);
    framesLeft = 0;
}

StereoBlock Leftovers::waiting()
{
    const auto count = static_cast<std::size_t>(framesLeft);
    return {std::span(left).last(count), std::span(right).last(count)};
}

StereoBlock Leftovers::roomForAnother()
{
    // What is waiting moves to the front, and silence follows it.
    const auto moveToFront = [](std::span<float> samples, std::vector<float>& list) {
        std::fill(std::ranges::copy(samples, list.begin()).out, list.end(), 0.0f);
    };
    const StereoBlock before = waiting();
    moveToFront(before.left, left);
    moveToFront(before.right, right);
    framesLeft = static_cast<int>(left.size());
    return waiting();
}

void Leftovers::addTo(StereoBlock out, float gain)
{
    const int count = std::min(framesLeft, out.frames());
    const StereoBlock next = waiting().part(0, count);
    for (int frame = 0; frame < count; ++frame) {
        out.left[frame] += gain * next.left[frame];
        out.right[frame] += gain * next.right[frame];
    }
    framesLeft -= count;
}

} // namespace iconsequence
