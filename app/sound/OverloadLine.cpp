#include "OverloadLine.h"
#include "SoundStatusText.h"

namespace iconsequence {

namespace {
constexpr int quietSecondsBeforeRepeating = 60;
constexpr double lowestCloseLoad = 0.5;

juce::String inFewWords(const SoundStatus& status)
{
    if (status.problem.isNotEmpty())
        return "No sound";
    return status.overload == Overload::droppingOut
               ? "Sound is dropping out"
               : "Sound at " + juce::String(juce::roundToInt(100 * status.averageLoad)) + "% of the limit";
}
} // namespace

OverloadLine::OverloadLine(const SoundOutput& output, Room roomForText) : sound(output), room(roomForText)
{
    setInterceptsMouseClicks(room == Room::fewWords, false); // For its tooltip.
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
    const auto isSilent = room == Room::fewWords && now.problem.isNotEmpty();
    const auto text = isSilent ? describe(now) : describeOverload(status);
    if (text != getTitle()) {
        setTitle(text);
        words = room == Room::fewWords ? inFewWords(status) : text;
        const auto isBad = isSilent || now.overload == Overload::droppingOut;
        colour = isBad ? &look::Skin::warning : &look::Skin::text;
        repaint();
    }
    setVisible(text.isNotEmpty());
    announceWhenNew(now.overload);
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
    if (room == Room::fewWords)
        g.fillAll(look::colour::panel);
    g.setColour(look::colourOf(colour));
    g.setFont(room == Room::fewWords ? look::font::heading() : look::font::label());
    g.drawFittedText(words, getLocalBounds(), juce::Justification::centredLeft, room == Room::fewWords ? 1 : 2, 1.0f);
}

std::unique_ptr<juce::AccessibilityHandler> OverloadLine::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::staticText);
}

} // namespace iconsequence
