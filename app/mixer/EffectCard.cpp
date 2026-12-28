#include "EffectCard.h"

namespace iconsequence::mixer {

namespace {
constexpr int insideEdge = 6;
constexpr int headerHeight = 24;
constexpr int spaceBetweenBoxes = 3;
constexpr int onWidth = 30;
constexpr int removeWidth = 22;
constexpr int besideName = 6;
constexpr int placeNameWidth = 34;
} // namespace

EffectCard::PlusButton::PlusButton(const juce::String& placeName) : Button(placeName)
{
    setTitle("Add a delay to " + placeName);
    setTooltip("Adds a delay to " + placeName + ". Turn up " + placeName + " on a track to hear it.");
}

void EffectCard::PlusButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    look::drawButtonBody(g, *this, getLocalBounds(), look::colour::panel, look::colour::divider, isHovered, isPressed);
    g.setColour(look::colour::textQuiet);
    const auto words = getLocalBounds().withSizeKeepingCentre(getWidth(), 48);
    g.setFont(look::font::readout());
    g.drawText("+", words.withHeight(24), juce::Justification::centred, false);
    g.setFont(look::font::label());
    g.drawText(getName(), words.withTrimmedTop(24), juce::Justification::centred, false);
}

EffectCard::EffectCard(int number) : plus("FX " + juce::String(number))
{
    setName("FX " + juce::String(number));
    setTitle(getName());
    setFocusContainerType(FocusContainerType::focusContainer);

    for (const auto& setting : delaySettings()) {
        const SliderBox::Range range{setting.lowest, setting.highest, setting.read(Delay{})};
        auto* box = settings.add(new SliderBox(setting.name, range, setting.text));
        const auto usual = box->getTextFromValue(box->getDoubleClickReturnValue());
        box->setTitle(getName() + " " + setting.name);
        box->setTooltip(juce::String(setting.explanation) + ".\nDrag to change. Double-click to return to " + usual +
                        ".");
        box->onValueChange = [this, &setting, box] { changeWith(setting, *box); };
        addChildComponent(box);
    }
    onButton.setTitle(getName() + " on");
    onButton.setTooltip("Off, you hear the song without the effect. Its settings and what the tracks send here stay.");
    onButton.setToggleable(true); // Screen readers say whether it is on.
    onButton.onClick = [this] { onSwitch(); };
    takeOut.setTitle("Remove " + getName());
    takeOut.setTooltip("Takes the effect out. What the tracks send here stays as it is.");
    takeOut.onClick = [this] { onReplace(NoEffect{}); };
    for (auto* button : {&onButton, &takeOut}) {
        look::setSmallWords(*button);
        button->setMouseClickGrabsKeyboardFocus(false);
        addChildComponent(button);
    }
    plus.onClick = [this] { onReplace(Delay{}); };
    addAndMakeVisible(plus);
}

void EffectCard::changeWith(const DelaySetting& setting, SliderBox& box)
{
    const auto* delay = std::get_if<Delay>(&shown);
    if (delay == nullptr)
        return; // It was taken out while a hand held the box.
    Delay changed = *delay;
    setting.write(changed, box.amount());
    onChange(box, changed);
}

void EffectCard::show(const Effect& effect)
{
    const bool isOtherKind = std::exchange(shown, effect).index() != effect.index();
    const auto* delay = std::get_if<Delay>(&effect);
    plus.setVisible(delay == nullptr);
    onButton.setVisible(delay != nullptr);
    onButton.setToggleState(isSwitchedOn(effect), juce::dontSendNotification);
    takeOut.setVisible(delay != nullptr);
    for (int index = 0; index < settings.size(); ++index) {
        settings[index]->setVisible(delay != nullptr);
        if (delay != nullptr)
            settings[index]->showAmount(delaySettings()[static_cast<size_t>(index)].read(*delay));
        else
            settings[index]->endDrag();
    }
    if (isOtherKind)
        repaint();
}

void EffectCard::forgetInput()
{
    for (auto* box : settings)
        box->endDrag();
}

void EffectCard::paint(juce::Graphics& g)
{
    if (plus.isVisible())
        return;
    g.setColour(look::colour::divider);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), look::size::corner, 1.0f);
    g.setColour(look::colour::text);
    g.setFont(look::font::heading());
    auto words = onButton.getBounds().withLeft(onButton.getRight() + besideName).withRight(takeOut.getX());
    g.drawText(getName(), words.removeFromLeft(placeNameWidth), juce::Justification::centredLeft, false);
    g.setFont(look::font::label());
    g.drawText(nameOf(shown), words, juce::Justification::centredLeft, false);
}

void EffectCard::resized()
{
    plus.setBounds(getLocalBounds());
    auto area = getLocalBounds().reduced(insideEdge, 5);
    auto header = area.removeFromTop(headerHeight);
    onButton.setBounds(header.removeFromLeft(onWidth));
    takeOut.setBounds(header.removeFromRight(removeWidth));
    const int boxHeight = area.getHeight() / settings.size() - spaceBetweenBoxes;
    for (auto* box : settings) {
        area.removeFromTop(spaceBetweenBoxes);
        box->setBounds(area.removeFromTop(boxHeight));
    }
}

} // namespace iconsequence::mixer
