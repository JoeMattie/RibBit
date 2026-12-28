#pragma once

#include "core/edit/AutomationCommands.h"
#include "core/edit/SlotCommands.h"

#include <variant>

namespace iconsequence {

/// The notes of a pattern are on its front. Its back holds the automation notes, which change the sound while it plays.
enum class PatternSide { notes, automation };

/// What a slot holds on one side. On the back, that is an automation note or nothing.
using SideSlot = std::variant<Empty, Note, Stop, PatternBreak, AutomationNote>;

SideSlot slotOn(PatternSide, const Song&, const Column&, SlotPosition);

/// A copied rectangle of one side.
using SideBlock = std::variant<SlotBlock, AutomationBlock>;

SideBlock copyOf(PatternSide, const Song&, const Column&, const SlotRect&);
int stepsOf(const SideBlock&);
bool isEmpty(const SideBlock&);
/// Whether it holds more than empty slots and END marks.
bool holdsNoteOrStop(const SideBlock&);

/// The edits that both sides have. Each of them changes only its own side.
struct SideCommands {
    Command (*clear)(int place, const SlotRect&);
    Command (*cut)(int place, const SlotRect&);
    Command (*move)(int place, const SlotRect&, SlotDistance);
    Command (*copy)(int place, const SlotRect&, SlotDistance);
    Command (*rotate)(int place, const SlotRect&, int steps);
    Command (*setGlide)(int place, const SlotRect&, bool glide);
};

const SideCommands& commandsOn(PatternSide);

/// Goes to the side that the block comes from.
Command pasteBlock(int place, SlotPosition topLeft, const SideBlock&, PasteOptions);

/// The side of the patterns on which these two songs differ. None when they differ on both, or only in other things.
std::optional<PatternSide> changedSide(const Song& before, const Song& after);

} // namespace iconsequence
