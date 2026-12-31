#pragma once

#include "SongRig.h"

namespace iconsequence::test {

struct SeenBox {
    songs::PatternBlock block;
    songs::BlockFrame::Look look;
    friend bool operator==(const SeenBox&, const SeenBox&) = default;
};

// A song with gaps, and what draws a box in it.
struct BoxRig : SongRig {
    explicit BoxRig(const std::vector<ColumnNumbers>& columns = {{0, 1, 2}, {3, 4}, {5, -1, 6, 7}, {8}})
        : SongRig(columns)
    {
    }

    using SongRig::press;
    void press(int button, juce::Point<float> point)
    {
        mouse.held = juce::ModifierKeys{button};
        mouse.press(point);
    }
    void letGo()
    {
        mouse.release();
        mouse.held = juce::ModifierKeys{juce::ModifierKeys::leftButtonModifier};
        deliverChanges();
    }
    // The pen still draws a box to the left from a pattern.
    void draw(OrderSlot from, OrderSlot to, int button = juce::ModifierKeys::rightButtonModifier)
    {
        if (button == juce::ModifierKeys::rightButtonModifier)
            mouse.usePen();
        press(button, middleOf(from));
        mouse.dragTo(middleOf(from).translated(-6, 0));
        mouse.dragTo(middleOf(to));
        letGo();
        mouse.source = juce::Desktop::getInstance().getMainMouseSource();
    }
    std::optional<SeenBox> box()
    {
        for (auto* child : strip.getChildren())
            for (auto* columns : child->getChildren())
                for (auto* holder : columns->getChildren())
                    for (auto* part : holder->getChildren())
                        if (auto* frame = dynamic_cast<songs::BlockFrame*>(part); frame && frame->isVisible())
                            return SeenBox{frame->block(), frame->look()};
        return std::nullopt;
    }
    juce::String deleteSays() { return find(area, "Delete").getButtonText(); }
};

} // namespace iconsequence::test
