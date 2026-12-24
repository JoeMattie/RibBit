#include "OptionsArea.h"

#include <algorithm>
#include <array>

namespace iconsequence {

namespace {

constexpr int columns = 4;
constexpr int gap = 4;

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
    case Toggle::recordingWipes:
        return Icon::recordingWipes;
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
    StyleInfo{PlayheadStyle::box, Icon::playheadBox, "Playhead: box"},
    StyleInfo{PlayheadStyle::lineBehindNotes, Icon::playheadLineBehind, "Playhead: line behind the notes"},
    StyleInfo{PlayheadStyle::lineInFrontOfNotes, Icon::playheadLineInFront, "Playhead: line in front of the notes"},
    StyleInfo{PlayheadStyle::dash, Icon::playheadDash, "Playhead: dash above"},
};

std::size_t indexOf(PlayheadStyle style)
{
    const auto found = std::ranges::find(styles, style, &StyleInfo::style);
    return static_cast<std::size_t>(std::distance(styles.begin(), found));
}

} // namespace

OptionsArea::OptionsArea(AppContext& context) : toggles(context.toggles), playhead(Icon::playheadBox, "", "")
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

    const auto area = getLocalBounds().reduced(look::size::gap);
    const int rows = (all.size() + columns - 1) / columns;
    const auto sideOf = [](int length, int count) { return (length - (count - 1) * gap) / count; };
    const int side = juce::jmin(sideOf(area.getWidth(), columns), sideOf(area.getHeight(), rows));

    const auto block = area.withSizeKeepingCentre(columns * (side + gap) - gap, rows * (side + gap) - gap);
    for (int index = 0; index < all.size(); ++index)
        all[index]->setBounds(block.getX() + index % columns * (side + gap),
                              block.getY() + index / columns * (side + gap), side, side);
}

} // namespace iconsequence
