#include "OptionsArea.h"

#include <algorithm>
#include <array>

namespace iconsequence {

namespace {

constexpr int columns = 4;
constexpr int gap = 4;
constexpr int side = 79;

Icon iconOf(Toggle toggle)
{
    switch (toggle) {
    case Toggle::moveCursorAfterNote:
        return Icon::cursorMovesOn;
    case Toggle::pastedGapsErase:
        return Icon::gapsErase;
    case Toggle::playFromPatternStart:
        return Icon::fromPatternStart;
    case Toggle::hearTappedNote:
        return Icon::hearTap;
    case Toggle::hearStep:
        return Icon::hearStep;
    case Toggle::velocityChangesSelection:
        return Icon::velocityToAll;
    case Toggle::tapMovesPlayhead:
        return Icon::tapJumps;
    }
    return Icon::clear;
}

struct StyleInfo {
    PlayheadStyle style;
    Icon icon;
    const char* fullName;
};

// The playhead square steps through these.
constexpr std::array styles{
    StyleInfo{PlayheadStyle::line, Icon::playheadLine, "Playhead: line"},
    StyleInfo{PlayheadStyle::box, Icon::playheadBox, "Playhead: box"},
    StyleInfo{PlayheadStyle::dash, Icon::playheadDash, "Playhead: dash above"},
};

std::size_t indexOf(PlayheadStyle style)
{
    const auto found = std::ranges::find(styles, style, &StyleInfo::style);
    return static_cast<std::size_t>(std::distance(styles.begin(), found));
}

} // namespace

OptionsArea::OptionsArea(AppContext& context) : toggles(context.toggles), playhead(Icon::playheadLine, "", "")
{
    setTitle("Options");
    setFocusContainerType(FocusContainerType::focusContainer);

    for (const ToggleInfo& info : toggleTable()) {
        auto* square = squares.add(new ToolButton(iconOf(info.toggle), info.label, info.label, info.explanation));
        square->onClick = [this, toggle = info.toggle] { toggles.set(toggle, !toggles.isOn(toggle)); };
        addAndMakeVisible(square);
    }
    playhead.onClick = [this] {
        toggles.setPlayheadStyle(styles[(indexOf(toggles.playheadStyle()) + 1) % styles.size()].style);
    };
    addAndMakeVisible(playhead);

    toggles.addListener(this);
    togglesChanged();

    const int rows = (squares.size() + 1 + columns - 1) / columns;
    const auto lengthOf = [](int count) { return count * (side + gap) - gap + 2 * look::size::gap; };
    setSize(lengthOf(columns), lengthOf(rows));
}

OptionsArea::~OptionsArea()
{
    toggles.removeListener(this);
}

void OptionsArea::togglesChanged()
{
    for (int index = 0; index < squares.size(); ++index)
        squares[index]->setOn(toggles.isOn(toggleTable()[static_cast<std::size_t>(index)].toggle));
    const StyleInfo& style = styles[indexOf(toggles.playheadStyle())];
    playhead.change(style.icon, "Playhead", style.fullName, "Press for the next style");
}

void OptionsArea::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

void OptionsArea::resized()
{
    juce::Array<juce::Component*> all;
    for (auto* square : squares)
        all.add(square);
    all.add(&playhead);
    for (int index = 0; index < all.size(); ++index)
        all[index]->setBounds(look::size::gap + index % columns * (side + gap),
                              look::size::gap + index / columns * (side + gap), side, side);
}

} // namespace iconsequence
