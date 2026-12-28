#pragma once

#include <cstdint>
#include <vector>

namespace iconsequence {

// One stroke of the mouse or of a finger, and the wave that it makes.
//
// Between two places that the mouse reports, it goes straight. However quick it is, it has no gaps. Where it goes back
// over itself, the last height counts.
class WaveStroke {
public:
    static constexpr int columns = 512; // As many as the wave gets points.

    // A place goes from 0 to 1 to the right and from 0 to 1 upwards. One beside that counts as one at the edge.
    explicit WaveStroke(juce::Point<float> start);
    void goTo(juce::Point<float> place);

    // As it is drawn so far, from left to right, in places like the above.
    std::vector<juce::Point<float>> line() const;

    // From edge to edge, and as high and as low as a drawn wave can be. What the stroke has left open is a straight
    // line from its end over the edge to its start. When it reaches both edges, it keeps its jump there.
    // Without any points when the stroke is flat, because nobody would hear that.
    std::vector<std::int16_t> wave() const;

private:
    void put(int column, float height);
    float heightAt(int column) const { return heights[static_cast<size_t>(column)]; }

    juce::Point<float> last; // Its x counts columns.
    std::vector<float> heights;
    int firstColumn, lastColumn; // That it has been to.
};

} // namespace iconsequence
