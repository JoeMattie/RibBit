#pragma once

#include "GridLayout.h"
#include "core/model/Column.h"
#include "core/model/Song.h"
#include "synth/instruments/ControlTable.h"

#include <memory>
#include <span>
#include <vector>

namespace iconsequence::grid {

// Leads to an automation note with Glide, from one that something in it slides from.
struct GlideLine {
    std::optional<SlotPosition> from; // Empty when the slide begins before this column, or with the song's own setting.
    SlotPosition to;

    friend bool operator==(const GlideLine&, const GlideLine&) = default;
};
using GlideLines = std::vector<GlideLine>;

// The slides that end in this column of the song, as they play. Several controls that slide between the same two notes
// have one line.
GlideLines glideLinesIn(const Song&, std::span<const InstrumentSound>, int place);

// The lines on screen. They are never saved.
class GlideLinesOnScreen {
public:
    // Works them out only when the song or the column is another one.
    const GlideLines& of(std::shared_ptr<const Song>, std::span<const InstrumentSound>, int place);

private:
    std::shared_ptr<const Song> song;
    int place = 0;
    GlideLines lines;
};

// The lines while something is dragged. The song as it will be after the drag is made anew at each screen refresh, also
// while the pointer rests, so this goes by what the column has in it.
class GlideLinesOfDrag {
public:
    struct Contents {
        SlotGrid slots;
        Automation back;

        friend bool operator==(const Contents&, const Contents&) = default;
    };
    // `after` is the song `before` with a change that anybody can see in this column.
    const GlideLines& of(std::shared_ptr<const Song> before, const Song& after, std::span<const InstrumentSound>,
                         int place, Contents);

    int timesWorkedOut() const { return times; } // So that a test notices when this happens more often than needed.

private:
    std::shared_ptr<const Song> song;
    int place = 0;
    Contents contents;
    GlideLines lines;
    int times = 0;
};

// Along the track of the first note, and just before the second one to the track of that.
juce::RectangleList<float> partsOf(const GridLayout&, const GlideLine&);

// Draw the automation notes after them.
void drawGlideLines(juce::Graphics&, const GridLayout&, const GlideLines&);

} // namespace iconsequence::grid
