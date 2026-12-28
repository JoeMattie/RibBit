#include "ControlLayout.h"

#include <algorithm>
#include <array>

namespace iconsequence::synthpage {

namespace {
constexpr int mostTilesOnTopOfEachOther = 3;
constexpr int headingHeight = 15;
constexpr int columnsOfWaves = 2;
constexpr int columnsOfOscillators = 2;

// The sections from left to right. Tab and screen readers go the same way. "Wave" also stands for the display beside it
// and for any other controls that show all their choices. A group that is not here comes last, where the table has it.
constexpr std::array<std::string_view, 10> sectionsFromLeft{
    "All four", "Arpeggiator", oscillatorHeading, "Output", "Wave", "Envelope", "Sound", "Filter", "Sweep", "LFO"};

int divideUp(int count, int by)
{
    return (count + by - 1) / by;
}

int widthOf(int columns)
{
    return columns * (buttonWidth + gapInBlock) - gapInBlock;
}

// Blocks that share a place from left to right. Most stacks hold one block. Only the blocks of buttons
// stand on top of each other.
struct Stack {
    std::vector<ControlBlock> blocks;
    std::vector<int> rows; // Of each block.
    int columns = 0;
    bool hasButtons = false;
};

// Without the drawn wave, so that the columns stay as they are when there is one. It comes last in a list that scrolls.
int buttonCount(const ControlInfo& control)
{
    const auto choices = static_cast<int>(control.choices.size());
    return choices - (control.choices.back().id == drawnWaveform ? 1 : 0);
}

int buttonCount(const ControlBlock& block)
{
    return buttonCount(*block.places.front().control);
}

bool hasOnlyWaves(const Stack& stack)
{
    return stack.blocks.size() == 1 && stack.blocks.front().places.front().control->control == Control::waveform;
}

int placeOfSection(std::string_view section)
{
    return static_cast<int>(std::ranges::find(sectionsFromLeft, section) - sectionsFromLeft.begin());
}

int placeFromLeft(const Stack& stack)
{
    return placeOfSection(stack.hasButtons ? "Wave" : stack.blocks.front().heading);
}

int rowsForFingers(int height)
{
    return std::max(1, height / look::size::touchTarget);
}

std::vector<Stack> stackBlocks(const std::vector<const ControlInfo*>& controls)
{
    std::vector<Stack> stacks;
    const auto addStack = [&](bool hasButtons) -> Stack& {
        return stacks.emplace_back(Stack{.blocks = {}, .rows = {}, .columns = 0, .hasButtons = hasButtons});
    };
    for (const auto* control : controls) {
        if (control->choicesInView) {
            const auto found = std::ranges::find(stacks, true, &Stack::hasButtons);
            auto& stack = found != stacks.end() ? *found : addStack(true);
            stack.blocks.push_back({control->group, {}, {{control, {}}}, {}});
            continue;
        }
        const auto continuesBlock =
            !stacks.empty() && !stacks.back().hasButtons && stacks.back().blocks.back().heading == control->group;
        auto& stack = continuesBlock ? stacks.back() : addStack(false);
        if (!continuesBlock)
            stack.blocks.push_back({control->group, {}, {}, {}});
        stack.blocks.back().places.push_back({control, {}});
    }
    if (controls.empty())
        return stacks;
    stacks.push_back({.blocks = {{oscillatorHeading, {}, {}, {}}}, .rows = {}, .columns = 0, .hasButtons = false});
    std::ranges::stable_sort(stacks, {}, placeFromLeft);
    return stacks;
}

// Hands out the rows that a finger can hit, one by one, to the block with the longest rows.
void shareRowsOfButtons(Stack& stack, int height)
{
    const auto count = static_cast<int>(stack.blocks.size());
    const auto rowsThatFit = rowsForFingers(height - count * headingHeight);
    stack.rows.assign(stack.blocks.size(), 1);
    const auto inRow = [&](size_t block) { return divideUp(buttonCount(stack.blocks[block]), stack.rows[block]); };
    const auto longest = [&] {
        size_t found = 0;
        for (size_t block = 1; block < stack.blocks.size(); ++block)
            if (inRow(block) > inRow(found))
                found = block;
        return found;
    };
    for (int row = count; row < rowsThatFit; ++row)
        ++stack.rows[longest()];
    stack.columns = inRow(longest());
}

void chooseRowsAndColumns(Stack& stack, int height)
{
    if (stack.hasButtons) {
        shareRowsOfButtons(stack, height);
        if (hasOnlyWaves(stack))
            stack.columns = std::min(stack.columns, columnsOfWaves); // The others are further down in their list.
        return;
    }
    const auto count = static_cast<int>(stack.blocks.front().places.size());
    if (count == 0) {
        stack.columns = columnsOfOscillators;
        stack.rows = {1};
        return;
    }
    stack.columns = divideUp(count, mostTilesOnTopOfEachOther);
    stack.rows = {divideUp(count, stack.columns)};
}

// The last row is stretched when it is not full, so that a block has no holes.
void placeTiles(ControlBlock& block, juce::Rectangle<int> area, int columns, int rows)
{
    const auto count = static_cast<int>(block.places.size());
    const auto height = (area.getHeight() + gapInBlock) / rows;
    for (int index = 0; index < count; ++index) {
        const auto row = index / columns;
        const auto inThisRow = std::min(columns, count - row * columns);
        const auto width = (area.getWidth() + gapInBlock) / inThisRow;
        block.places[static_cast<size_t>(index)].bounds = {
            area.getX() + index % columns * width, area.getY() + row * height, width - gapInBlock, height - gapInBlock};
    }
}

void placeStack(Stack& stack, juce::Rectangle<int> area)
{
    int allRows = 0;
    for (const auto rows : stack.rows)
        allRows += rows;
    const auto headings = static_cast<int>(stack.blocks.size()) * headingHeight;
    const auto rowHeight = (area.getHeight() - headings + gapInBlock) / allRows;
    for (size_t index = 0; index < stack.blocks.size(); ++index) {
        auto& block = stack.blocks[index];
        block.headingBounds = area.removeFromTop(headingHeight);
        const auto blockArea = area.removeFromTop(stack.rows[index] * rowHeight).withTrimmedBottom(gapInBlock);
        block.bounds = blockArea;
        if (stack.hasButtons) {
            block.places.front().bounds = blockArea;
            const auto toShowAll = divideUp(buttonCount(block), stack.rows[index]);
            block.places.front().choicesInRow = std::min(stack.columns, toShowAll);
        } else {
            placeTiles(block, blockArea, stack.columns, stack.rows[index]);
        }
    }
}
} // namespace

int sectionFromLeft(const ControlInfo& control)
{
    return placeOfSection(control.choicesInView ? "Wave" : control.group);
}

std::vector<ControlBlock> layOut(const std::vector<const ControlInfo*>& controls, juce::Rectangle<int> area)
{
    auto stacks = stackBlocks(controls);
    auto widthLeft = area.getWidth() + gapBetweenBlocks;
    for (auto& stack : stacks) {
        chooseRowsAndColumns(stack, area.getHeight());
        widthLeft -= gapBetweenBlocks + (stack.hasButtons ? 0 : widthOf(stack.columns));
    }

    std::vector<ControlBlock> blocks;
    for (auto& stack : stacks) {
        placeStack(stack, area.removeFromLeft(stack.hasButtons ? widthLeft : widthOf(stack.columns)));
        area.removeFromLeft(gapBetweenBlocks);
        for (auto& block : stack.blocks)
            blocks.push_back(std::move(block));
    }
    return blocks;
}

WavesAndDisplay makeRoomForDisplay(const ControlPlace& waves, int wavesInList)
{
    const auto count = buttonCount(*waves.control);
    const auto inRow = waves.choicesInRow;
    const auto rowsInView = std::min(divideUp(count, inRow), rowsForFingers(waves.bounds.getHeight() + gapInBlock));
    const auto height = (waves.bounds.getHeight() + gapInBlock) / rowsInView;

    WavesAndDisplay places{.list = waves.bounds.withWidth(widthOf(inRow) + gapInBlock + scrollBarOfWaves),
                           .display = {},
                           .wavesInRow = inRow,
                           .heightOfAllWaves = divideUp(wavesInList, inRow) * height - gapInBlock};
    places.display = waves.bounds.withLeft(places.list.getRight() + gapBetweenBlocks);
    return places;
}

} // namespace iconsequence::synthpage
