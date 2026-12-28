#pragma once

#include "Skin.h"
#include "core/model/Song.h"

#include <array>
#include <map>
#include <memory>
#include <mutex>
#include <optional>

namespace iconsequence::look {

// One colour for every number of an instrument, from the lowest up.
using InstrumentColours = std::array<juce::Colour, InstrumentNumber::highest>;

// A skin with the colours of its notes and instruments, which take about a millisecond to work out. It never changes,
// so a thread that draws a picture can go on with it while the app gets another skin.
class Palette {
public:
    explicit Palette(const Skin&);

    const Skin skin;

    // These are the same as the functions with these names in Look.h.
    juce::Colour noteFill(Pitch, juce::Colour ofInstrument) const;
    juce::Colour noteFill(Pitch) const;
    juce::Colour instrumentColour(int instrumentNumber) const;
    juce::Colour instrumentColour(const Song&, InstrumentNumber) const;
    InstrumentColours instrumentColours(const Song&) const;

private:
    using NoteFills = std::array<juce::Colour, Pitch::highest - Pitch::lowest + 1>;
    static NoteFills workOutNoteFills(const ColourRule&, std::optional<int> hueOfInstrument);

    NoteFills noteFills;
    InstrumentColours defaults;

    // With an instrument in the notes, by its hue. Each is worked out when somebody first asks for it, on any thread.
    mutable std::mutex mixing;
    mutable std::map<int, NoteFills> mixedFills;
};

// The one of the skin that the app has now. Ask for it on the message thread, and hand it to the other one.
std::shared_ptr<const Palette> palette();

} // namespace iconsequence::look
