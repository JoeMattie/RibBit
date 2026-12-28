#pragma once

#include "Moved.h"

namespace iconsequence {

// Says in one or two lines how it went when a song was dropped on a folder. A name that does not fit is cut, and never
// the words around it.
class MovedNote final : public juce::Component, public juce::SettableTooltipClient {
public:
    void show(const std::optional<Moved>&); // It is only visible while there is one.

    // One below the other, for this width.
    static juce::StringArray linesFor(const Moved&, int width);

    void paint(juce::Graphics&) override;

private:
    std::optional<Moved> moved;
};

} // namespace iconsequence
