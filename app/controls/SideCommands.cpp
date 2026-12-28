#include "SideCommands.h"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

namespace iconsequence {

namespace {

const Pattern* find(const Song& song, Identity pattern)
{
    const auto found = std::ranges::find(song.patterns, pattern, &Pattern::identity);
    return found == song.patterns.end() ? nullptr : &*found;
}

// Such as one that CLONE has put beside the other. That takes both sides along.
bool isCopy(const Song& song, const Pattern& pattern)
{
    return std::ranges::any_of(song.patterns, [&](const Pattern& other) {
        return other.identity != pattern.identity && other.slots == pattern.slots &&
               other.automation == pattern.automation;
    });
}

// Those of a song that stand where the other one has an empty slot, and that the other one does not have at all.
std::vector<const Pattern*> patternsInEmptySlots(const Song& song, const Song& other)
{
    std::vector<const Pattern*> added;
    if (song.order.size() != other.order.size())
        return added; // Whole columns have come or gone.
    for (std::size_t place = 0; place < song.order.size(); ++place) {
        const auto &here = song.order[place].patterns, &there = other.order[place].patterns;
        for (std::size_t row = 0; row < here.size(); ++row)
            if (const auto* pattern = here[row] && !there[row] ? song.findPattern(*here[row]) : nullptr)
                if (!find(other, pattern->identity))
                    added.push_back(pattern);
    }
    return added;
}

} // namespace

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
    const auto compare = [&](const Pattern& one, const Pattern& other) {
        isFrontChanged = isFrontChanged || one.slots != other.slots;
        isBackChanged = isBackChanged || one.automation != other.automation;
    };
    for (const Pattern& now : after.patterns)
        if (const Pattern* then = find(before, now.identity))
            compare(*then, now);
    // The first note in an empty slot of the song has made the pattern as well.
    for (const auto& [song, other] : {std::pair{&before, &after}, std::pair{&after, &before}})
        for (const Pattern* pattern : patternsInEmptySlots(*song, *other))
            if (!isCopy(*song, *pattern))
                compare(*pattern, Pattern{});
    if (isFrontChanged == isBackChanged)
        return std::nullopt;
    return isFrontChanged ? PatternSide::notes : PatternSide::automation;
}

} // namespace iconsequence
