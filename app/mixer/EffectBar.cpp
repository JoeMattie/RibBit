#include "EffectBar.h"
#include "EffectNames.h"

namespace iconsequence::mixer {

namespace {
/// Nothing at the end of its rack. The buttons beside the shelf lead to the others.
std::optional<int> nextInRack(int place, int direction)
{
    const int next = place + direction;
    return isPlaceOfEffect(next) && rackOf(next) == rackOf(place) ? std::optional{next} : std::nullopt;
}

// The keyboard stays on an arrow, so a screen reader would not say where it led.
void sayNameOf(const juce::Button& button)
{
    juce::AccessibilityHandler::postAnnouncement(button.getTitle(),
                                                 juce::AccessibilityHandler::AnnouncementPriority::medium);
}
} // namespace

EffectBar::NameButton::NameButton() : Button({}) {}

void EffectBar::NameButton::show(int newPlace, const Effect& effect)
{
    const auto* const kind = kindOf(effect);
    const auto newPlaceName = shortNameOfPlace(newPlace);
    const auto newNames = kind != nullptr ? bothNamesOf(*kind) : juce::String{};
    if (newPlaceName == place && newNames == names)
        return;
    place = newPlaceName;
    names = newNames;
    const auto wholeName = nameOfPlace(newPlace);
    setTitle("Effect: " + wholeName + " " + (names.isEmpty() ? "empty" : names));
    setTooltip(tooltipAt(newPlace, kind,
                         "The effect that you touched last. Press to bring " + wholeName + " into view."));
    repaint();
}

void EffectBar::NameButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    getLookAndFeel().drawButtonBackground(g, *this, look::colour::control, isHovered, isPressed);
    constexpr int margin = 8, aboveAndBelow = 4, heightOfPlace = 15;
    auto area = getLocalBounds().reduced(margin, aboveAndBelow);
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    g.drawText(place, area.removeFromTop(heightOfPlace), juce::Justification::centred, false);
    if (names.isEmpty()) {
        g.setFont(look::font::body());
        g.drawText("Empty", area, juce::Justification::centred, false);
        return;
    }
    // Smaller letters rather than half a name.
    juce::AttributedString words;
    for (const auto& font : {look::font::body(), look::font::label(), look::font::tiny()}) {
        words = look::strongBeforeBracket(names, font, look::colour::text);
        if (look::widthOf(words) <= area.getWidth())
            break;
    }
    words.draw(g, area.withSizeKeepingCentre(look::widthOf(words), area.getHeight()).toFloat());
}

EffectBar::EffectBar(PanelHost& panels, const NamesInList& namesOfPresets)
    : hotkeys(panels),
      lineForPreset(namesOfPresets, NameEntry::Names::sounds),
      lineForFolder(namesOfPresets, NameEntry::Names::folders)
{
    setTitle("Effect");
    setFocusContainerType(FocusContainerType::focusContainer);
    previous.onClick = [this] { step(*before); };
    name.onClick = [this] { onGoTo(shown); };
    next.onClick = [this] { step(*after); };
    previousPreset.onClick = [this] { stepPreset(-1); };
    preset.onClick = [this] { onPreset(); };
    nextPreset.onClick = [this] { stepPreset(1); };
    save.setTitle("Save preset"); // The song has a Save too.
    save.setTooltip("Keeps your changes in your own preset. One of Defaults asks for a name first.");
    save.onClick = [this] { onSave(); };
    saveAs.setTitle("Save preset as");
    saveAs.setTooltip("Keeps these settings under a name, in a folder of your own");
    saveAs.onClick = [this] { onSaveAs(); };
    lineForPreset.onClose = [this] { lineHasClosed(namesPreset); };
    lineForFolder.onClose = [this] { lineHasClosed(namesFolder); };
    for (auto* button : std::initializer_list<juce::Button*>{&previous, &name, &next, &goal, &previousPreset,
                                                             &preset, &nextPreset, &save, &saveAs})
        addAndMakeVisible(button);
    addChildComponent(mix);
    addAndMakeVisible(hotkeys);
    addChildComponent(lineForPreset);
    addChildComponent(lineForFolder);
}

void EffectBar::step(int place)
{
    onGoTo(place);
    sayNameOf(name);
}

void EffectBar::stepPreset(int direction)
{
    onStepPreset(direction);
    sayNameOf(preset);
}

NameEntry& EffectBar::openLineForPreset()
{
    namesPreset = true;
    namesFolder = false;
    showLine();
    return lineForPreset;
}

// What is hidden cannot keep the keyboard, and JUCE would give it to an arrow, where Return goes on to the next effect.
void EffectBar::lineHasClosed(bool& namesIt)
{
    const bool hadKeyboard = lineForPreset.hasKeyboardFocus(true) || lineForFolder.hasKeyboardFocus(true);
    namesIt = false;
    showLine();
    if (isNaming())
        lineForPreset.takeKeyboard();
    else if (hadKeyboard)
        focusPreset();
    onNamingEnd();
}

NameEntry& EffectBar::openLineForFolder()
{
    namesFolder = true;
    showLine();
    return lineForFolder;
}

void EffectBar::closeLines()
{
    if (!isNaming())
        return;
    const bool hadKeyboard = lineForPreset.hasKeyboardFocus(true) || lineForFolder.hasKeyboardFocus(true);
    namesPreset = namesFolder = false;
    showLine();
    if (hadKeyboard)
        name.grabKeyboardFocus();
}

std::optional<SoundFolder> EffectBar::folderToSaveIn() const
{
    return namesPreset ? lineForPreset.folderToSaveIn() : std::nullopt;
}

void EffectBar::listChanged()
{
    if (namesPreset)
        lineForPreset.listChanged();
    if (namesFolder)
        lineForFolder.listChanged();
}

void EffectBar::showLine()
{
    lineForFolder.setVisible(namesFolder);
    lineForPreset.setVisible(namesPreset && !namesFolder);
    if (isNaming())
        mix.forgetInput();
    goal.setVisible(!isNaming() && showsGoal);
    if (volume != nullptr)
        volume->setVisible(!isNaming());
    mix.setVisible(!isNaming() && showsMix);
    for (auto* button :
         std::initializer_list<juce::Button*>{&previousPreset, &preset, &nextPreset, &save, &saveAs})
        button->setVisible(!isNaming());
    hotkeys.setVisible(!isNaming());
    resized();
}

void EffectBar::addVolume(int place, const EffectKind& kind, SliderBox& box)
{
    volumes.emplace(std::pair{place, &kind}, &box);
    addChildComponent(box);
}

void EffectBar::show(const Song& song, const State& state)
{
    const int place = shown = state.place;
    const auto& effect = effectIn(song, place);
    name.show(place, effect);
    goal.show(song, place);
    allow(goal, goal.hasChoice());
    const auto found = volumes.find({place, kindOf(effect)});
    auto* output = found == volumes.end() ? nullptr : found->second;
    const bool wantsMix = showsRowMix(effect, place);
    const bool wantsGoal = rackOf(place) == Rack::tracks || !wantsMix;
    if (output != volume || showsMix != wantsMix || showsGoal != wantsGoal) {
        if (volume != nullptr && output != volume) {
            volume->endDrag();
            volume->setVisible(false);
        }
        volume = output;
        showsMix = wantsMix;
        showsGoal = wantsGoal;
        const bool focusMix = !showsGoal && goal.hasKeyboardFocus(false);
        if (!showsMix && mix.hasKeyboardFocus(true))
            name.grabKeyboardFocus();
        showLine();
        if (focusMix && mix.isShowing())
            mix.grabKeyboardFocus();
    }
    before = nextInRack(place, -1);
    after = nextInRack(place, 1);
    allow(previous, before.has_value());
    allow(next, after.has_value());
    preset.showName(state.preset, state.isListOpen ? "Shows the effects again" : "Shows all presets to choose from");
    preset.setToggleState(state.isListOpen, juce::dontSendNotification);
    allow(preset, kindOf(effect) != nullptr);
    allow(saveAs, kindOf(effect) != nullptr);
    allow(save, state.canSave);
    for (auto* arrow : {&previousPreset, &nextPreset})
        allow(*arrow, state.canStep);
}

void EffectBar::showMix(const Song& song, int place)
{
    mix.show(song, place);
}

// JUCE takes the keyboard from a button that goes gray and gives it to nobody.
void EffectBar::allow(juce::Button& button, bool isThereOne)
{
    if (!isThereOne && button.hasKeyboardFocus(false))
        name.grabKeyboardFocus();
    button.setEnabled(isThereOne);
}

void EffectBar::resized()
{
    constexpr int gapInGroup = 4, leftOfPreset = 422, presetWidth = 128;
    constexpr int gapBeforeSave = 9, saveWidth = 60, saveAsWidth = 78;
    auto area = getLocalBounds();
    const auto place = [&area](juce::Component& part, int width) {
        part.setBounds(area.removeFromLeft(width));
        area.removeFromLeft(gapInGroup);
    };
    place(previous, look::size::touchTarget);
    place(name, isNaming() ? 136 : 197); // The messages of the line need more room than the names of an effect.
    place(next, look::size::touchTarget);
    for (auto* line : {&lineForPreset, &lineForFolder}) // They need that of the hotkeys as well.
        line->setBounds(area.withTrimmedLeft(look::size::gap));
    const auto boxBounds = getLocalBounds()
                               .withX(leftOfPreset - KeysField::width - GoalButton::width)
                               .withWidth(GoalButton::width);
    goal.setBounds(boxBounds);
    if (!showsGoal)
        mix.setBounds(boxBounds);
    hotkeys.setBounds(getLocalBounds().withX(leftOfPreset - KeysField::width).withWidth(KeysField::width));
    area = getLocalBounds().withTrimmedLeft(leftOfPreset);
    if (showsMix && showsGoal)
        place(mix, EffectMixBox::width);
    if (volume != nullptr)
        place(*volume, 142);
    place(previousPreset, look::size::touchTarget);
    place(preset, presetWidth);
    place(nextPreset, look::size::touchTarget);
    area.removeFromLeft(gapBeforeSave - gapInGroup);
    place(save, saveWidth);
    place(saveAs, saveAsWidth);
}

} // namespace iconsequence::mixer
