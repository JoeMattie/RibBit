#include "EffectControls.h"

namespace iconsequence::mixer {

namespace {
constexpr int spaceBetweenRows = 3;
constexpr int buttonWidth = 36;
constexpr int rowsInHeight = 5;

// All that the picture of a button on a pedal can cover.
juce::Rectangle<int> around(const PedalDesign::Button& button)
{
    constexpr int widestShadow = 8;
    return button.field.expanded(widestShadow);
}
} // namespace

EffectControls::EffectControls(const EffectKind& kindToShow, const juce::String& title)
    : kind(kindToShow),
      pedal(pedalOf(kind)),
      parts(pedal != nullptr && pedal->makeParts != nullptr ? pedal->makeParts() : nullptr)
{
    setTitle(title);
    setInterceptsMouseClicks(pedal == nullptr, true); // They cover all of a pedal, and its card has the hint.
    if (parts != nullptr)
        addAndMakeVisible(*parts);
    if (kind.bandCount > 0)
        addChoiceOfBand();
    const auto addListsAt = [&](bool withArrows) {
        if (pedal == nullptr || pedal->lists.size() != kind.lists.size())
            return;
        for (size_t place = 0; place < kind.lists.size(); ++place)
            if ((pedal->lists[place].back.has_value() || pedal->lists[place].next.has_value()) == withArrows)
                addList(place);
    };
    addListsAt(true);
    size_t placeOnPedal = kind.bandCount > 0 ? 1 : 0;
    size_t buttonOnPedal = 0;
    for (const auto& row : kind.rows) {
        for (size_t place = 0; place < row.settings.size(); ++place) {
            const auto ofBand = kind.bandCount > 0 ? " Band " + juce::String(kind.bandOf(place) + 1) : juce::String{};
            add(row.settings[place], getTitle() + ofBand + " " + row.settings[place].name, placeOnPedal);
        }
        placeOnPedal += row.settings.empty() ? 0 : 1;
        for (size_t place = 0; place < row.buttons.size(); ++place) {
            const auto ofBand = kind.bandCount > 0 ? " Band " + juce::String(kind.bandOf(place) + 1) : juce::String{};
            add(row.buttons[place], getTitle() + ofBand + " " + row.buttons[place].name, buttonOnPedal);
            if (kind.bandCount == 0)
                ++buttonOnPedal;
        }
        if (kind.bandCount > 0 && !row.buttons.empty())
            ++buttonOnPedal;
    }
    addListsAt(false);
    if (kind.outputVolume) {
        const auto& setting = *kind.outputVolume;
        const int usual = setting.read(kind.usual);
        outputVolume = std::make_unique<SliderBox>(setting.name, SliderBox::Range{setting.lowest, setting.highest, usual},
                                                   setting.text);
        outputVolume->setTitle(getTitle() + " " + setting.name);
        outputVolume->explain(juce::String{setting.explanation} + ".\nDrag to change. Double-click to return to "
                              + setting.text(usual) + ".");
    }
}

void EffectControls::addList(size_t placeOnPedal)
{
    const auto& setting = kind.lists[placeOnPedal];
    const auto usual = setting.afterDoubleClick.value_or(setting.read(kind.usual));
    const SliderBox::Range range{setting.lowest, setting.highest, usual, setting.perNotch, setting.skew};
    auto* screen = lists.add(new ListScreen(setting.name, range, setting.text, pedal, placeOnPedal));
    screen->setTitle(getTitle() + " " + setting.name);
    const bool hasArrows =
        pedal->lists[placeOnPedal].back.has_value() || pedal->lists[placeOnPedal].next.has_value();
    screen->explain(juce::String(setting.explanation) +
                    (hasArrows ? ".\nUse the arrows to step through, or click the name to open the list."
                               : ".\nClick to choose from the list."));
    screen->setExplicitFocusOrder(getNumChildComponents() + 1);
    addAndMakeVisible(*screen);
}

void EffectControls::setNote(const juce::String& text)
{
    note = text;
    setDescription(note);
    repaint();
}

// JUCE gives the keyboard from a control that goes away to the next one, which would tell the parts of a pedal about
// it. They still know both. Nothing in here gets the keyboard once all of it is hidden.
EffectControls::~EffectControls()
{
    setVisible(false);
}

std::unique_ptr<SliderBox> EffectControls::boxFor(const char* name, const SliderBox::Range& range,
                                                  juce::String (*text)(int), size_t placeOnPedal) const
{
    if (parts != nullptr)
        return parts->boxFor(name, range, text, placeOnPedal);
    if (pedal != nullptr)
        return std::make_unique<PedalSlider>(name, range, text, pedal, placeOnPedal);
    return std::make_unique<SliderBox>(name, range, text);
}

void EffectControls::add(const EffectSetting& setting, const juce::String& title, size_t placeOnPedal)
{
    const auto usual = setting.afterDoubleClick.value_or(setting.read(kind.usual));
    const SliderBox::Range range{setting.lowest, setting.highest, usual, setting.perNotch, setting.skew};
    auto* box = sliders.add(boxFor(setting.name, range, setting.text, placeOnPedal));
    box->setTitle(title);
    waysToChange.add(add(*box, setting.explanation, placeOnPedal));
}

void EffectControls::addChoiceOfBand()
{
    const SliderBox::Range range{1, kind.bandCount, 1};
    choiceOfBand = boxFor("Band", range, [](int number) { return juce::String(number); }, 0);
    choiceOfBand->setTitle(getTitle() + " Band");
    choiceOfBand->onValueChange = [this] { onChooseBand(choiceOfBand->amount() - 1); };
    add(*choiceOfBand, "Which band the sliders beside it show and change", 0);
}

juce::String EffectControls::add(SliderBox& box, const char* explanation, size_t placeOnPedal)
{
    const auto usual = box.getTextFromValue(box.getDoubleClickReturnValue());
    juce::String how;
    if (parts != nullptr) {
        how = parts->howToChange(usual);
    } else {
        const char* way = "";
        if (pedal != nullptr)
            way = pedal->sliders[placeOnPedal].isUpright() ? " up or down" : " left or right";
        how = juce::String("Drag") + way + " to change. Double-click to return to " + usual + ".";
    }
    box.explain(juce::String(explanation) + ".\n" + how);
    box.setExplicitFocusOrder(getNumChildComponents() + 1); // As in the rows, wherever it stands on a pedal.
    addChildComponent(box);
    return how;
}

void EffectControls::add(const EffectButton& button, const juce::String& title, size_t placeOnPedal)
{
    const bool isOneOfSeveral = button.choice.has_value();
    auto* added = buttons.add(
        pedal != nullptr ? new PedalButton(button.text, button.explanation, isOneOfSeveral, pedal, placeOnPedal)
                         : new RackButton(button.text, button.explanation, isOneOfSeveral));
    added->setTitle(title);
    added->setExplicitFocusOrder(getNumChildComponents() + 1);
    if (kind.bandCount > 0)
        addChildComponent(added);
    else
        addAndMakeVisible(added);
}

std::vector<BoxOfSetting> EffectControls::boxes() const
{
    std::vector<BoxOfSetting> all;
    for (const auto& row : kind.rows)
        for (const auto& setting : row.settings)
            all.push_back({*sliders[static_cast<int>(all.size())], kind, setting});
    if (outputVolume)
        all.push_back({*outputVolume, kind, *kind.outputVolume});
    for (auto* each : lists)
        all.push_back({*each, kind, kind.lists[each->placeOnPedal()]});
    return all;
}

std::vector<SliderBox*> EffectControls::allSliders() const
{
    std::vector<SliderBox*> all;
    if (choiceOfBand != nullptr)
        all.push_back(choiceOfBand.get());
    for (auto* each : lists)
        all.push_back(each);
    all.insert(all.end(), sliders.begin(), sliders.end());
    return all;
}

std::vector<ButtonOfSetting> EffectControls::rackButtons() const
{
    std::vector<ButtonOfSetting> all;
    for (const auto& row : kind.rows)
        for (const auto& button : row.buttons)
            all.push_back({*buttons[static_cast<int>(all.size())], button});
    return all;
}

bool EffectControls::isInTurn(const EffectRow& row, const EffectSetting& setting) const
{
    const auto place = static_cast<size_t>(&setting - row.settings.data());
    return (kind.bandCount == 0 || kind.bandOf(place) == band) && setting.isShown(shown);
}

void EffectControls::chooseBand(int chosen)
{
    if (choiceOfBand == nullptr || std::exchange(band, chosen) == chosen)
        return;
    choiceOfBand->showAmount(band + 1);
    if (isHere())
        show(Effect{shown});
}

void EffectControls::show(const Effect& effect)
{
    shown = effect;
    setVisible(isHere());
    if (!isHere()) {
        forgetInput();
        return;
    }
    if (outputVolume)
        outputVolume->showAmount(kind.outputVolume->read(effect));
    if (choiceOfBand != nullptr)
        choiceOfBand->setVisible(true);
    int nextBox = 0, nextButton = 0;
    for (const auto& row : kind.rows) {
        handOverKeyboard(row, nextBox);
        for (const auto& setting : row.settings) {
            const auto& way = waysToChange.getReference(nextBox);
            auto* box = sliders[nextBox++];
            box->setVisible(isInTurn(row, setting));
            if (!box->isVisible())
                box->endDrag();
            box->setEnabled(setting.counts(effect));
            box->showAmount(setting.read(effect));
            if (setting.exactText != nullptr)
                box->showExactly(setting.exactText(effect));
            if (setting.explanationNow != nullptr)
                box->explain(setting.explanationNow(effect) + (setting.counts(effect) ? "\n" + way : juce::String{}));
        }
        handOverButtonKeyboard(row, nextButton);
        for (size_t place = 0; place < row.buttons.size(); ++place) {
            auto* control = buttons[nextButton];
            if (kind.bandCount > 0) {
                const bool visible = kind.bandOf(place) == band;
                if (control->isVisible() != visible) {
                    control->setVisible(visible);
                    if (pedal != nullptr)
                        repaint(around(pedal->buttons[static_cast<const PedalButton*>(control)->placeOnPedal()]));
                }
            }
            light(nextButton++, isLit(row.buttons[place], effect));
        }
    }
    for (auto* each : lists) {
        const auto& setting = kind.lists[each->placeOnPedal()];
        each->setEnabled(setting.counts(effect));
        each->showAmount(setting.read(effect));
        each->showEffectOn(isSwitchedOn(effect));
    }
    if (parts != nullptr)
        parts->show(effect);
}

void EffectControls::handOverButtonKeyboard(const EffectRow& row, int firstButton)
{
    if (kind.bandCount == 0 || row.buttons.empty())
        return;
    const RackButton* leaves = nullptr;
    RackButton* comes = nullptr;
    int next = firstButton;
    for (size_t place = 0; place < row.buttons.size(); ++place) {
        auto* control = buttons[next++];
        if (kind.bandOf(place) == band) {
            control->setToggleState(isLit(row.buttons[place], shown), juce::dontSendNotification);
            comes = control;
        } else if (control->hasKeyboardFocus(true)) {
            leaves = control;
        }
    }
    if (leaves == nullptr || comes == nullptr)
        return;
    comes->setVisible(true);
    comes->grabKeyboardFocus();
}

void EffectControls::light(int number, bool isOn)
{
    auto& button = *buttons[number];
    if (button.getToggleState() == isOn)
        return;
    button.setToggleState(isOn, juce::dontSendNotification);
    if (pedal != nullptr && button.isVisible())
        repaint(around(pedal->buttons[static_cast<const PedalButton&>(button).placeOnPedal()]));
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
        if (isInTurn(row, setting)) {
            box->showAmount(setting.read(shown)); // Before the keyboard comes, because a screen reader says it then.
            box->setEnabled(setting.counts(shown)); // It takes no keyboard while it is grey.
            comes = box;
        } else if (box->hasKeyboardFocus(true)) {
            leaves = box;
        }
    }
    if (leaves == nullptr || comes == nullptr)
        return;
    comes->setVisible(true);
    comes->grabKeyboardFocus();
}

void EffectControls::forgetInput()
{
    if (outputVolume)
        outputVolume->endDrag();
    for (auto* box : allSliders())
        box->endDrag();
    for (auto* each : lists)
        each->forgetInput();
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
        return paintButtons(g);
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    const auto underRows = getLocalBounds().withTrimmedTop(static_cast<int>(kind.rows.size()) * rowHeight());
    // Under four rows, two lines need all the height that is left, or their letters get tiny.
    g.drawFittedText(note, underRows.reduced(2, 0), juce::Justification::centredLeft, 2, 1.0f);
}

// In their order, so that each stands in the shadow of the one above it.
void EffectControls::paintButtons(juce::Graphics& g) const
{
    for (auto* control : buttons) {
        if (!control->isVisible())
            continue;
        const auto& button = pedal->buttons[static_cast<const PedalButton*>(control)->placeOnPedal()];
        if (g.clipRegionIntersects(around(button)))
            pedal->pictureOf(button, control->getToggleState()).draw(g, button.face.getPosition());
    }
}

void EffectControls::resized()
{
    if (pedal != nullptr) {
        if (parts != nullptr) {
            parts->setBounds(getLocalBounds()); // The boxes have their places already.
        } else {
            if (choiceOfBand != nullptr)
                choiceOfBand->setBounds(static_cast<PedalSlider*>(choiceOfBand.get())->place().field);
            for (auto* each : sliders) {
                const auto& slot = static_cast<PedalSlider*>(each)->place();
                // Values below the touch field leave the shelf free to scroll.
                each->setBounds(slot.field.withBottom(std::max(slot.field.getBottom(), slot.value.getBottom())));
            }
        }
        for (auto* button : buttons) {
            const auto place = static_cast<PedalButton*>(button)->placeOnPedal();
            button->setBounds(pedal->buttons[place].field);
        }
        for (auto* each : lists)
            each->setBounds(pedal->lists[each->placeOnPedal()].field);
        return;
    }
    auto area = getLocalBounds();
    if (choiceOfBand != nullptr)
        choiceOfBand->setBounds(area.removeFromTop(rowHeight()).withTrimmedTop(spaceBetweenRows));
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
