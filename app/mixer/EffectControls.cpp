#include "EffectControls.h"

namespace iconsequence::mixer {

namespace {
constexpr int rowsInCard = 5;
constexpr int spaceBetweenRows = 3;
constexpr int buttonWidth = 36;
} // namespace

EffectControls::EffectControls(const EffectKind& kindToShow, const juce::String& title) : kind(kindToShow)
{
    setTitle(title);
    for (const auto& row : kind.rows) {
        for (const auto& setting : row.settings)
            add(setting);
        for (const auto& button : row.buttons)
            add(button);
    }
}

void EffectControls::add(const EffectSetting& setting)
{
    const SliderBox::Range range{setting.lowest, setting.highest, setting.read(kind.usual)};
    auto* box = sliders.add(new SliderBox(setting.name, range, setting.text));
    const auto usual = box->getTextFromValue(box->getDoubleClickReturnValue());
    box->setTitle(getTitle() + " " + setting.name);
    box->setTooltip(juce::String(setting.explanation) + ".\nDrag to change. Double-click to return to " + usual + ".");
    box->onValueChange = [this, &setting, box] { changeWith(setting, *box); };
    addChildComponent(box);
}

void EffectControls::add(const EffectButton& button)
{
    auto* added = buttons.add(new juce::TextButton(button.text));
    added->setTitle(getTitle() + " " + button.name);
    added->setTooltip(button.explanation);
    added->setToggleable(true); // Screen readers say whether it is on.
    added->setMouseClickGrabsKeyboardFocus(false);
    look::setSmallWords(*added);
    added->onClick = [this, &button] { press(button); };
    addAndMakeVisible(added);
}

void EffectControls::changeWith(const EffectSetting& setting, SliderBox& box)
{
    if (!isHere())
        return; // The effect was taken out while a hand held the box.
    Effect changed = shown;
    setting.write(changed, box.amount());
    onChange(box, changed);
}

void EffectControls::press(const EffectButton& button)
{
    beforePress();
    if (!isHere())
        return;
    Effect changed = shown;
    button.press(changed);
    onPress(changed);
}

void EffectControls::show(const Effect& effect)
{
    shown = effect;
    setVisible(isHere());
    if (!isHere()) {
        forgetInput();
        return;
    }
    int nextBox = 0, nextButton = 0;
    for (const auto& row : kind.rows) {
        for (const auto& setting : row.settings) {
            auto* box = sliders[nextBox++];
            box->setVisible(setting.isShown(effect));
            if (!box->isVisible())
                box->endDrag();
            box->showAmount(setting.read(effect));
        }
        for (const auto& button : row.buttons)
            buttons[nextButton++]->setToggleState(button.isOn(effect), juce::dontSendNotification);
    }
}

void EffectControls::forgetInput()
{
    for (auto* box : sliders)
        box->endDrag();
}

void EffectControls::resized()
{
    auto area = getLocalBounds();
    const int rowHeight = area.getHeight() / rowsInCard;
    int nextBox = 0, nextButton = 0;
    for (const auto& row : kind.rows) {
        auto place = area.removeFromTop(rowHeight).withTrimmedTop(spaceBetweenRows);
        for (auto left = row.buttons.size(); left > 0; --left) {
            buttons[nextButton++]->setBounds(place.removeFromRight(buttonWidth));
            place.removeFromRight(spaceBetweenRows);
        }
        for (auto left = row.settings.size(); left > 0; --left)
            sliders[nextBox++]->setBounds(place);
    }
}

} // namespace iconsequence::mixer
