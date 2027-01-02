#pragma once

#include "core/edit/Command.h"
#include "core/edit/Selection.h"
#include "core/edit/SlotCommands.h"

#include <optional>

namespace iconsequence {

/// What stands on the back of all tracks in one column. The tracks count through all rows, and so do the numbers of the
/// controls: an own name of a pattern becomes the control that it means in its row. So a note shows what it changes here.
Automation automationOf(const Song& song, const Column& column);

/// A copied rectangle of the back. It is what the clipboard holds there.
struct AutomationBlock {
    int tracks = 0;
    int steps = 0;
    Automation notes; ///< Their positions count from the top left of the block. The controls are as in automationOf().
    SlotHoles holes{};
};

/// Fills the clipboard. It changes nothing in the song.
AutomationBlock copyAutomation(const Automation& grid, const SlotRect& rect);

// These change the backs of the patterns of one column, counted from 0, and nothing on their fronts. They work like the
// ones for slots in SlotCommands.h. An automation note that goes to another place still changes the same controls there,
// also in another row. In Instrument Track Lock Mode, the controls that belong to the tracks of its pattern get their own
// names, so that they go along when the pattern moves to another row.

/// Puts a note there, in place of the one that there was.
Command setAutomationNote(int place, SlotPosition position, AutomationNote note);

/// Gives a value to one control in the note that is there, and leaves everything else in it. Refused without a note, and
/// for a value that the control cannot have, because no file keeps that. What a setting of an instrument can have is not
/// known here, except that it is a number or a word. An own name counts for the row in which the note stands.
Command setInAutomationNote(int place, SlotPosition position, const ControlName& control, ControlValue value);

/// Creates or updates one control. With a source step, moves it along the same track.
Command setAutomationPoint(int place, SlotPosition position, const ControlName& control, ControlValue value,
    std::optional<int> sourceStep = std::nullopt);

/// The note does not change this control any more, or none of these. An own name counts as above.
Command takeOutOfAutomationNote(int place, SlotPosition position, const ControlName& control);
Command takeOutOfAutomationNote(int place, SlotPosition position, const std::vector<ControlName>& controls);

/// What a person does who sets this control by hand: it changes the settings of the song. Refused like the above, and
/// when the song has no such control. Own names belong to patterns, so nothing is known by them here.
Command setControl(const ControlName& control, const ControlValue& value);

Command clearAutomation(int place, const SlotRect& rect);
Command cutAutomation(int place, const SlotRect& rect);
Command pasteAutomation(int place, SlotPosition topLeft, AutomationBlock block, PasteOptions options = {});
Command moveAutomation(int place, const SlotRect& rect, SlotDistance distance);
Command copyAutomation(int place, const SlotRect& rect, SlotDistance distance);
Command rotateAutomation(int place, const SlotRect& rect, int steps);

/// Changes every automation note in the rectangle.
Command setGlideOfAutomation(int place, const SlotRect& rect, bool glide);

} // namespace iconsequence
