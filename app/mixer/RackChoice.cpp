#include "RackChoice.h"

namespace iconsequence::mixer {

namespace {
// Row by row, two in each.
constexpr std::array racksInRows{Rack::tracks, Rack::master, Rack::group1, Rack::group2, Rack::group3, Rack::group4};
constexpr int rackCount = static_cast<int>(racksInRows.size());
static_assert(racksInRows.size() == allRacks.size());
constexpr int buttonsInRow = 2, rowsOfButtons = rackCount / buttonsInRow;
constexpr int widthOfButton = 48, betweenButtons = 4;
constexpr int groupOfRacks = 1; // Only tells screen readers that one of the buttons is on at a time.
} // namespace

RackChoice::RackChoice()
{
    setTitle("Racks of effects");
    setFocusContainerType(FocusContainerType::focusContainer);
    for (const auto rack : racksInRows) {
        auto* button = buttons.add(new juce::TextButton(rack == Rack::tracks ? "SENDS" : nameOf(rack)));
        button->setTitle(titleOf(rack));
        button->setTooltip(tooltipOf(rack));
        button->setRadioGroupId(groupOfRacks, juce::dontSendNotification);
        button->setMouseClickGrabsKeyboardFocus(false);
        look::setSmallWords(*button);
        button->onClick = [this, rack] { onChoose(rack); };
        addAndMakeVisible(button);
    }
    show(chosen);
}

juce::String RackChoice::titleOf(Rack rack)
{
    return (rowOfGroup(rack) ? "Tracks " : "") + nameOf(rack) + " rack";
}

juce::String RackChoice::tooltipOf(Rack rack)
{
    if (rack == Rack::tracks)
        return "Shows " + nameOf(rack) + ", which tracks send to.";
    if (rack == Rack::master)
        return "Shows the effects of Master. The whole song goes through them.";
    return "Shows the effects of tracks " + nameOf(rack) + ". These four go through them together.";
}

void RackChoice::show(Rack rack)
{
    chosen = rack;
    for (int number = 0; number < rackCount; ++number)
        buttons[number]->setToggleState(racksInRows[static_cast<size_t>(number)] == rack, juce::dontSendNotification);
}

void RackChoice::focusChosen()
{
    for (auto* button : buttons)
        if (button->getToggleState())
            button->grabKeyboardFocus();
}

std::optional<Rack> RackChoice::rackAt(juce::Point<int> point) const
{
    for (int number = 0; number < rackCount; ++number)
        if (buttons[number]->getBounds().contains(point))
            return racksInRows[static_cast<size_t>(number)];
    return {};
}

int RackChoice::width()
{
    return buttonsInRow * (widthOfButton + betweenButtons) - betweenButtons;
}

void RackChoice::resized()
{
    const int step = (getHeight() + betweenButtons) / rowsOfButtons;
    for (int number = 0; number < rackCount; ++number)
        buttons[number]->setBounds(number % buttonsInRow * (widthOfButton + betweenButtons),
                                   number / buttonsInRow * step, widthOfButton, step - betweenButtons);
}

} // namespace iconsequence::mixer
