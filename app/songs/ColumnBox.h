#pragma once

#include "core/model/Column.h"

namespace iconsequence::songs {

// What the release does with the pattern that is being dragged.
enum class DropSign { none, copy, swap };

// What one slot of the strip shows.
struct SlotFace {
    OrderSlot slot;
    std::optional<int> number;                   // The pattern's, as people see it. None in an empty slot
    juce::FillType fill = look::colour::pattern; // Of the chip: this grey, or the gradient of the pattern's notes
    bool isInSong = true;                        // False after the last column

    bool isSelected = false;
    bool sharesSelectedPattern = false; // Plays a selected pattern at another place
    bool isGap = false;                 // Kept free for the pattern that is being dragged
    bool isLifted = false;              // The pattern that is being dragged
    DropSign sign = DropSign::none;     // On what is lifted. A pattern that only moves has none

    friend bool operator==(const SlotFace&, const SlotFace&) = default;
};

// What the number above a column shows.
struct NumberFace {
    int place = 0;
    bool isInSong = true;

    bool isShown = false;             // The column is on screen
    bool isSelected = false;          // As a whole
    std::optional<float> playedSoFar; // While it plays, from 0 to 1

    // A bar over neighbouring columns: the selected group, or what Loop repeats.
    enum class Span { none, group, loop };
    Span span = Span::none;
    bool spanStarts = false;
    bool spanEnds = false;

    friend bool operator==(const NumberFace&, const NumberFace&) = default;
};

struct ColumnFace {
    NumberFace number;
    std::array<SlotFace, rowCount> slots;
    bool isLifted = false; // The column that is being dragged

    friend bool operator==(const ColumnFace&, const ColumnFace&) = default;
};

// At least two digits, such as 07.
juce::String patternName(int number);

// Such as "tracks 5 to 8".
juce::String tracksOfRow(int row);

// The boxes only show things. The strip handles the mouse and fingers, because what is dragged can pass over many of
// them.
class SlotBox final : public juce::Component {
public:
    static constexpr int width = 35;
    static constexpr int height = 17;
    static juce::Rectangle<float> chip() { return juce::Rectangle{width, height}.toFloat().reduced(1.0f, 0.5f); }

    SlotBox();

    void show(const SlotFace&);
    const SlotFace& face() const { return shown; }

    std::function<void(OrderSlot)> onAccessiblePress;

    void paint(juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    SlotFace shown;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SlotBox)
};

class NumberBox final : public juce::Component {
public:
    static constexpr int height = 13;

    NumberBox();

    void show(const NumberFace&);
    const NumberFace& face() const { return shown; }

    std::function<void(int place)> onAccessiblePress;

    void paint(juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    NumberFace shown;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NumberBox)
};

// One column of the song: its number, and below it a slot for each row.
class ColumnBox final : public juce::Component {
public:
    static constexpr int width = SlotBox::width;
    static constexpr int height = NumberBox::height + rowCount * SlotBox::height;

    ColumnBox();

    void show(const ColumnFace&);

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;

    NumberBox number;
    std::array<SlotBox, rowCount> slots;

private:
    bool isLifted = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ColumnBox)
};

} // namespace iconsequence::songs
