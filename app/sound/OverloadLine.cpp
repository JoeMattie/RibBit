#include "OverloadLine.h"

namespace iconsequence {

namespace {
constexpr int quietSecondsBeforeRepeating = 60;
constexpr double lowestCloseLoad = 0.5;
} // namespace

juce::String describeOverload(const SoundStatus& status)
{
    switch (status.overload) {
    case Overload::none:
        return {};
    case Overload::closeToLimit:
        return "Sound is at " + juce::String(juce::roundToInt(100 * status.averageLoad)) +
               "% of what this computer can do.";
    case Overload::droppingOut:
        return "Sound is dropping out. Try a larger buffer in Sound settings, or use fewer notes at once.";
    }
    return {};
}

OverloadLine::OverloadLine(const SoundOutput& output) : sound(output)
{
    setInterceptsMouseClicks(false, false);
    startTimerHz(1);
    show(sound.status());
}

void OverloadLine::show(const SoundStatus& now)
{
    auto status = now;
    if (status.overload == Overload::closeToLimit) {
        if (status.averageLoad >= lowestCloseLoad)
            lastCloseLoad = status.averageLoad;
        status.averageLoad = lastCloseLoad >= lowestCloseLoad ? lastCloseLoad : lowestCloseLoad;
    } else {
        lastCloseLoad = 0;
    }
    const auto text = describeOverload(status);
    if (text != getTitle()) {
        setTitle(text);
        colour = now.overload == Overload::droppingOut ? look::colour::warning : look::colour::text;
        repaint();
    }
    setVisible(text.isNotEmpty());
    announceWhenNew(now.overload);
}

void OverloadLine::visibilityChanged()
{
    if (onComeOrGo)
        onComeOrGo(isVisible());
}

void OverloadLine::announceWhenNew(Overload overload)
{
    secondsWithoutOverload = overload == Overload::none ? secondsWithoutOverload + 1 : 0;
    if (secondsWithoutOverload >= quietSecondsBeforeRepeating) {
        announcedClose = false;
        announcedDroppingOut = false;
    }

    auto announced = overload == Overload::closeToLimit ? &announcedClose
                    : overload == Overload::droppingOut ? &announcedDroppingOut
                                                        : nullptr;
    if (announced == nullptr || *announced)
        return;

    *announced = true;
    if (announce)
        announce(getTitle());
}

void OverloadLine::paint(juce::Graphics& g)
{
    g.setColour(colour);
    g.setFont(look::font::label());
    g.drawFittedText(getTitle(), getLocalBounds(), juce::Justification::centredLeft, 2, 1.0f);
}

std::unique_ptr<juce::AccessibilityHandler> OverloadLine::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::staticText);
}

} // namespace iconsequence
