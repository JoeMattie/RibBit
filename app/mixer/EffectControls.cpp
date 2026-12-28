#include "EffectControls.h"

namespace iconsequence::mixer {

namespace {
constexpr int spaceBetweenRows = 3;
constexpr int buttonWidth = 36;
} // namespace

EffectControls::EffectControls(const EffectKind& kindToShow, const juce::String& title, int rowsInHeightToUse)
    : kind(kindToShow),
      rowsInHeight(rowsInHeightToUse),
      pedal(pedalOf(kind)),
      parts(pedal != nullptr && pedal->makeParts != nullptr ? pedal->makeParts() : nullptr)
{
    setTitle(title);
    setDescription(kind.note);
    setInterceptsMouseClicks(pedal == nullptr, true); // They cover all of a pedal, and its card has the hint.
    if (parts != nullptr)
        addAndMakeVisible(*parts);
    size_t placeOnPedal = 0;
    for (const auto& row : kind.rows) {
        for (const auto& setting : row.settings)
            add(setting, placeOnPedal);
        placeOnPedal += row.settings.empty() ? 0 : 1;
        for (const auto& button : row.buttons)
            add(button);
    }
}

// JUCE gives the keyboard from a control that goes away to the next one, which would tell the parts of a pedal about
// it. They still know both. Nothing in here gets the keyboard once all of it is hidden.
EffectControls::~EffectControls()
{
    setVisible(false);
}

std::unique_ptr<SliderBox> EffectControls::boxFor(const EffectSetting& setting, size_t placeOnPedal) const
{
    const SliderBox::Range range{setting.lowest, setting.highest, setting.read(kind.usual), setting.perNotch,
                                 setting.skew};
    if (parts != nullptr)
        return parts->boxFor(setting.name, range, setting.text, placeOnPedal);
    if (pedal != nullptr)
        return std::make_unique<PedalSlider>(setting.name, range, setting.text, pedal, placeOnPedal);
    return std::make_unique<SliderBox>(setting.name, range, setting.text);
}

void EffectControls::add(const EffectSetting& setting, size_t placeOnPedal)
{
    auto* box = sliders.add(boxFor(setting, placeOnPedal));
    const auto usual = box->getTextFromValue(box->getDoubleClickReturnValue());
    box->setTitle(getTitle() + " " + setting.name);
    juce::String how;
    if (parts != nullptr) {
        how = parts->howToChange(usual);
    } else {
        const char* way = "";
        if (pedal != nullptr)
            way = pedal->sliders[placeOnPedal].isUpright() ? " up or down" : " left or right";
        how = juce::String("Drag") + way + " to change. Double-click to return to " + usual + ".";
    }
    box->explain(juce::String(setting.explanation) + ".\n" + how);
    box->setExplicitFocusOrder(getNumChildComponents() + 1); // As in the rows, wherever it stands on a pedal.
    addChildComponent(box);
}

void EffectControls::add(const EffectButton& button)
{
    const auto placeOnPedal = static_cast<size_t>(buttons.size());
    const bool isOneOfSeveral = button.choice.has_value();
    auto* added = buttons.add(
        pedal != nullptr ? new PedalButton(button.text, button.explanation, isOneOfSeveral, pedal, placeOnPedal)
                         : new RackButton(button.text, button.explanation, isOneOfSeveral));
    added->setTitle(getTitle() + " " + button.name);
    if (button.id == nullptr) {
        added->placeNow = [] { return SwitchPlace{}; };
        added->onClick = [this, &button] { press(button); };
    }
    added->setExplicitFocusOrder(getNumChildComponents() + 1);
    addAndMakeVisible(added);
}

std::vector<BoxOfSetting> EffectControls::boxes() const
{
    std::vector<BoxOfSetting> all;
    for (const auto& row : kind.rows)
        for (const auto& setting : row.settings)
            all.push_back({*sliders[static_cast<int>(all.size())], kind, setting});
    return all;
}

void EffectControls::changeEffectAsWhole()
{
    for (const auto& each : boxes())
        connect(each.setting, each.box);
}

std::vector<ButtonOfSetting> EffectControls::rackButtons() const
{
    std::vector<ButtonOfSetting> all;
    for (const auto& row : kind.rows)
        for (const auto& button : row.buttons)
            all.push_back({*buttons[static_cast<int>(all.size())], button});
    return all;
}

// Automation notes cannot change this setting, so the box changes the effect as a whole.
void EffectControls::connect(const EffectSetting& setting, SliderBox& box)
{
    box.onValueChange = box.onSetAgain = [this, &setting, &box] { changeWith(setting, box); };
    box.onPress = [this, &box] { beforeDrag[&box] = shown; };
    if (setting.copy != nullptr)
        box.onTakeBack = [this, &setting, &box](double) { takeBack(setting, box); };
}

void EffectControls::changeWith(const EffectSetting& setting, SliderBox& box)
{
    if (!isHere())
        return; // The effect was taken out while a hand held the box.
    Effect changed = shown;
    setting.write(changed, box.amount());
    if (changed == shown)
        return;
    shown = changed; // Another setting can change before the next show(), and must not bring back this one.
    onChange(box, changed);
}

// Exactly, where the box itself can only go to the nearest of its amounts.
void EffectControls::takeBack(const EffectSetting& setting, SliderBox& box)
{
    const Effect& before = beforeDrag[&box];
    if (!isHere() || before.index() != shown.index())
        return;
    Effect changed = shown;
    setting.copy(changed, before);
    if (changed == shown)
        return;
    show(changed);
    onChange(box, changed);
}

void EffectControls::press(const EffectButton& button)
{
    beforePress();
    if (isHere())
        onPress(button);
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
        handOverKeyboard(row, nextBox);
        for (const auto& setting : row.settings) {
            auto* box = sliders[nextBox++];
            box->setVisible(setting.isShown(effect));
            if (!box->isVisible())
                box->endDrag();
            box->setEnabled(setting.counts(effect));
            box->showAmount(setting.read(effect));
            if (setting.exactText != nullptr)
                box->showExactly(setting.exactText(effect));
        }
        for (const auto& button : row.buttons)
            buttons[nextButton++]->setToggleState(isLit(button, effect), juce::dontSendNotification);
    }
    if (parts != nullptr)
        parts->show(effect);
}

// The settings of a row take turns in one place, such as the gap of a reverb in milliseconds and in steps. When one
// hides, JUCE would give the keyboard to the first setting of the effect, and the next arrow key would change that.
void EffectControls::handOverKeyboard(const EffectRow& row, int firstBox)
{
    const SliderBox* leaves = nullptr;
    SliderBox* comes = nullptr;
    int next = firstBox;
    for (const auto& setting : row.settings) {
        auto* box = sliders[next++];
        if (setting.isShown(shown))
            comes = box;
        else if (box->hasKeyboardFocus(true))
            leaves = box;
    }
    if (leaves == nullptr || comes == nullptr)
        return;
    comes->setVisible(true);
    comes->grabKeyboardFocus();
}

void EffectControls::showHint(const juce::String& hintToShow)
{
    hint = hintToShow;
    repaint();
}

void EffectControls::forgetInput()
{
    for (auto* box : sliders)
        box->endDrag();
    if (parts != nullptr)
        parts->forgetInput();
}

int EffectControls::rowHeight() const
{
    return getHeight() / rowsInHeight;
}

void EffectControls::paint(juce::Graphics& g)
{
    if (pedal != nullptr)
        return;
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    const auto underRows = getLocalBounds().withTrimmedTop(static_cast<int>(kind.rows.size()) * rowHeight());
    const auto text = hint.isNotEmpty() ? hint : juce::String{kind.note};
    const int lines = hint.isNotEmpty() ? 5 : 2;
    g.drawFittedText(text, underRows.reduced(2, spaceBetweenRows), juce::Justification::centredLeft, lines, 1.0f);
}

void EffectControls::resized()
{
    if (pedal != nullptr) {
        if (parts != nullptr)
            parts->setBounds(getLocalBounds()); // The boxes have their places already.
        else
            for (auto* each : sliders)
                each->setBounds(static_cast<PedalSlider*>(each)->place().field);
        for (int button = 0; button < buttons.size(); ++button)
            buttons[button]->setBounds(pedal->buttons[static_cast<size_t>(button)].field);
        return;
    }
    auto area = getLocalBounds();
    int nextBox = 0, nextButton = 0;
    for (const auto& row : kind.rows) {
        auto place = area.removeFromTop(rowHeight()).withTrimmedTop(spaceBetweenRows);
        const int count = static_cast<int>(row.buttons.size());
        for (int left = count; left > 0; --left) {
            const int shared = (place.getWidth() - (left - 1) * spaceBetweenRows) / left;
            const int width = row.settings.empty() ? shared : buttonWidth;
            buttons[nextButton + left - 1]->setBounds(place.removeFromRight(width));
            place.removeFromRight(spaceBetweenRows);
        }
        nextButton += count;
        for (auto left = row.settings.size(); left > 0; --left)
            sliders[nextBox++]->setBounds(place);
    }
}

} // namespace iconsequence::mixer
