#include "SideCommands.h"

#include <algorithm>

namespace iconsequence {

SideSlot slotOn(PatternSide side, const Song& song, const Column& column, SlotPosition position)
{
    if (side == PatternSide::notes)
        return std::visit([](const auto& contents) -> SideSlot { return contents; }, slotAt(song, column, position));
    const Automation back = automationOf(song, column);
    const auto note = back.find(position);
    return note == back.end() ? SideSlot{Empty{}} : SideSlot{note->second};
}

SideBlock copyOf(PatternSide side, const Song& song, const Column& column, const SlotRect& rect)
{
    if (side == PatternSide::notes)
        return copySlots(slotsOf(song, column), rect);
    return copyAutomation(automationOf(song, column), rect);
}

int stepsOf(const SideBlock& block)
{
    return std::visit([](const auto& each) { return each.steps; }, block);
}

bool isEmpty(const SideBlock& block)
{
    if (const auto* back = std::get_if<AutomationBlock>(&block))
        return back->notes.empty();
    return std::ranges::all_of(std::get<SlotBlock>(block).slots,
                               [](const Slot& slot) { return std::holds_alternative<Empty>(slot); });
}

bool holdsNoteOrStop(const SideBlock& block)
{
    if (const auto* back = std::get_if<AutomationBlock>(&block))
        return !back->notes.empty();
    return std::ranges::any_of(std::get<SlotBlock>(block).slots, [](const Slot& slot) {
        return std::holds_alternative<Note>(slot) || std::holds_alternative<Stop>(slot);
    });
}

const SideCommands& commandsOn(PatternSide side)
{
    static constexpr SideCommands front{.clear = clearSlots,
                                        .cut = cutSlots,
                                        .move = moveSlots,
                                        .copy = copySlots,
                                        .rotate = rotateSlots,
                                        .setGlide = setGlide};
    static constexpr SideCommands back{.clear = clearAutomation,
                                       .cut = cutAutomation,
                                       .move = moveAutomation,
                                       .copy = copyAutomation,
                                       .rotate = rotateAutomation,
                                       .setGlide = setGlideOfAutomation};
    return side == PatternSide::notes ? front : back;
}

Command pasteBlock(int place, SlotPosition topLeft, const SideBlock& block, PasteOptions options)
{
    if (const auto* back = std::get_if<AutomationBlock>(&block))
        return pasteAutomation(place, topLeft, *back, options);
    return pasteSlots(place, topLeft, std::get<SlotBlock>(block), options);
}

std::optional<PatternSide> changedSide(const Song& before, const Song& after)
{
    bool isFrontChanged = false, isBackChanged = false;
    for (const Pattern& now : after.patterns) {
        const auto then = std::ranges::find(before.patterns, now.identity, &Pattern::identity);
        if (then == before.patterns.end())
            continue;
        isFrontChanged = isFrontChanged || then->slots != now.slots;
        isBackChanged = isBackChanged || then->automation != now.automation;
    }
    if (isFrontChanged == isBackChanged)
        return std::nullopt;
    return isFrontChanged ? PatternSide::notes : PatternSide::automation;
}

} // namespace iconsequence
