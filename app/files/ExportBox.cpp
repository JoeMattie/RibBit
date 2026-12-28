#include "ExportBox.h"
#include "Card.h"
#include "Question.h"

namespace iconsequence {

namespace {
constexpr int barHeight = 20;
constexpr int percentageWidth = 56;
constexpr int cancelWidth = 136;
constexpr int leftOutHeight = 48; // Two lines, for many tracks and both reasons.
constexpr int refreshesPerSecond = 10;
} // namespace

ExportBox::ExportBox(SoundExport& soundExport) : sound(soundExport), done(sound.fractionDone())
{
    setTitle(questions::exporting(sound.fileName()));
    setDescription(sound.leftOut());
    setWantsKeyboardFocus(true);
    setFocusContainerType(FocusContainerType::keyboardFocusContainer);

    bar.setTitle("Progress");
    bar.setStyle(juce::ProgressBar::Style::linear);
    bar.setPercentageDisplay(false); // It would be on top of the bar's two colours.
    look::setColour(bar, juce::ProgressBar::backgroundColourId, &look::Skin::control);
    look::setColour(bar, juce::ProgressBar::foregroundColourId, &look::Skin::active);
    percentage.setJustificationType(juce::Justification::centredRight);
    percentage.setFont(look::font::readout());
    cancel.onClick = [this] { sound.cancel(); };
    for (auto* component : std::initializer_list<juce::Component*>{&bar, &percentage, &cancel})
        addAndMakeVisible(component);

    refresh();
    startTimerHz(refreshesPerSecond);
}

void ExportBox::refresh()
{
    done = sound.fractionDone();
    percentage.setText(juce::String{static_cast<int>(done * 100)} + "%", juce::dontSendNotification);
}

void ExportBox::takeFocus()
{
    if (isShowing())
        grabKeyboardFocus();
}

bool ExportBox::keyPressed(const juce::KeyPress& key)
{
    if (key != juce::KeyPress::escapeKey)
        return false;
    sound.cancel();
    return true;
}

juce::Rectangle<int> ExportBox::box() const
{
    const auto height = 2 * card::padding + card::titleHeight + look::size::gap +
                        (sound.leftOut().isEmpty() ? 0 : leftOutHeight) + barHeight + card::padding +
                        look::size::touchTarget;
    return getLocalBounds().withSizeKeepingCentre(card::width, height);
}

void ExportBox::paint(juce::Graphics& g)
{
    auto area = card::draw(g, box(), getTitle());
    g.setFont(look::font::body());
    g.drawFittedText(sound.leftOut(), area.removeFromTop(leftOutHeight), juce::Justification::topLeft, 2, 1.0f);
}

void ExportBox::resized()
{
    auto area = box().reduced(card::padding);
    cancel.setBounds(area.removeFromBottom(look::size::touchTarget).removeFromRight(cancelWidth));
    area.removeFromBottom(card::padding);
    auto row = area.removeFromBottom(barHeight);
    percentage.setBounds(row.removeFromRight(percentageWidth));
    row.removeFromRight(look::size::gap);
    bar.setBounds(row);
}

} // namespace iconsequence
