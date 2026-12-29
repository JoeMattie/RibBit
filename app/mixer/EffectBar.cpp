#include "EffectBar.h"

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
    const auto* found = kindOf(effect);
    const juce::String newKind = found != nullptr ? found->name : "";
    const auto newName = shortNameOfPlace(newPlace);
    if (newName == place && newKind == kind)
        return;
    place = newName;
    isLongPlace = rowOfGroup(rackOf(newPlace)).has_value();
    kind = newKind;
    shortKind = shortNameOf(effect);
    const auto wholeName = nameOfPlace(newPlace);
    setTitle("Effect: " + wholeName + " " + (kind.isEmpty() ? "empty" : kind));
    setTooltip("The effect that you touched last. Press to bring " + wholeName + " into view.");
    repaint();
}

void EffectBar::NameButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    getLookAndFeel().drawButtonBackground(g, *this, look::colour::control, isHovered, isPressed);
    constexpr int between = 8;
    const auto light = isLongPlace ? look::font::label() : look::font::body(), strong = light.boldened();
    const auto widthIn = [](const juce::Font& font, const juce::String& text) {
        return juce::GlyphArrangement::getStringWidthInt(font, text) + 1;
    };
    const int widthOfPlace = widthIn(strong, place);
    const bool isRoom = widthOfPlace + between + widthIn(light, kind) <= getWidth() - between;
    const auto word = kind.isEmpty() ? juce::String("Empty") : isRoom ? kind : shortKind;
    const int widthOfWord = widthIn(light, word);
    auto words = getLocalBounds().withSizeKeepingCentre(widthOfPlace + between + widthOfWord, getHeight());
    g.setColour(look::colour::text);
    g.setFont(strong);
    g.drawText(place, words.removeFromLeft(widthOfPlace), juce::Justification::centredLeft, false);
    g.setColour(kind.isEmpty() ? look::colour::textQuiet : look::colour::text);
    g.setFont(light);
    g.drawText(word, words.withTrimmedLeft(between), juce::Justification::centredLeft, false);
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
    for (auto* button : std::initializer_list<juce::Button*>{&previous, &name, &next, &previousPreset, &preset,
                                                             &nextPreset, &save, &saveAs})
        addAndMakeVisible(button);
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
    for (auto* button : std::initializer_list<juce::Button*>{&previousPreset, &preset, &nextPreset, &save, &saveAs})
        button->setVisible(!isNaming());
    hotkeys.setVisible(!isNaming());
}

void EffectBar::show(const Song& song, const State& state)
{
    const int place = shown = state.place;
    const auto& effect = effectIn(song, place);
    name.show(place, effect);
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

// JUCE takes the keyboard from a button that goes gray and gives it to nobody.
void EffectBar::allow(juce::Button& button, bool isThereOne)
{
    if (!isThereOne && button.hasKeyboardFocus(false))
        name.grabKeyboardFocus();
    button.setEnabled(isThereOne);
}

void EffectBar::resized()
{
    constexpr int nameWidth = 136, gapInGroup = 4, leftOfPreset = 326, presetWidth = 224;
    constexpr int gapBeforeSave = 9, saveWidth = 60, saveAsWidth = 78;
    auto area = getLocalBounds();
    const auto place = [&area](juce::Component& part, int width) {
        part.setBounds(area.removeFromLeft(width));
        area.removeFromLeft(gapInGroup);
    };
    place(previous, look::size::touchTarget);
    place(name, nameWidth);
    place(next, look::size::touchTarget);
    for (auto* line : {&lineForPreset, &lineForFolder}) // Its messages need the room of the hotkeys as well.
        line->setBounds(area.withTrimmedLeft(look::size::gap));
    hotkeys.setBounds(getLocalBounds().withX(leftOfPreset - KeysField::width).withWidth(KeysField::width));
    area = getLocalBounds().withTrimmedLeft(leftOfPreset);
    place(previousPreset, look::size::touchTarget);
    place(preset, presetWidth);
    place(nextPreset, look::size::touchTarget);
    area.removeFromLeft(gapBeforeSave - gapInGroup);
    place(save, saveWidth);
    place(saveAs, saveAsWidth);
}

} // namespace iconsequence::mixer
