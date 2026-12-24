#include "KeyboardArea.h"

namespace iconsequence {

namespace {

// Two rows of the computer's keyboard laid out like piano keys, starting at a C.
constexpr auto noteLetters = "AWSEDFTGYHUJKOLP;";
constexpr int firstComputerFinger = 100; // Apart from real fingers, so that both can play.

/// The lowest C that is in view.
Pitch firstC(int firstWhiteKey)
{
    const int octave = (firstWhiteKey + piano::whiteKeysPerOctave - 1) / piano::whiteKeysPerOctave;
    return piano::pitchOfWhiteKey(octave * piano::whiteKeysPerOctave);
}

int letterIndex(int keyCode)
{
    return juce::String(noteLetters)
        .indexOfChar(juce::CharacterFunctions::toUpperCase(static_cast<juce::juce_wchar>(keyCode)));
}

} // namespace

KeyboardArea::KeyboardArea(AppContext& context) : workspace(context.workspace), toggles(context.toggles)
{
    setTitle("Keyboard");
    setFocusContainerType(FocusContainerType::focusContainer);

    piano.onTouch = [this](int finger, std::optional<Pitch> key, Piano::Moment when) { play(finger, key, when); };
    range.onMove = [this](int key) { showFrom(key); };
    octaveDown.onClick = [this] { showFrom(piano.firstWhiteKey() - piano::whiteKeysPerOctave); };
    octaveUp.onClick = [this] { showFrom(piano.firstWhiteKey() + piano::whiteKeysPerOctave); };
    write.onClick = [this] { workspace.setWriting(!workspace.isWriting()); };

    computerKeys.onClick = [this] { toggles.setComputerKeysPlayNotes(!toggles.computerKeysPlayNotes()); };
    keys.onDown = [this](const juce::KeyPress& key) { return pressComputerKey(key); };
    keys.onUp = [this](int keyCode) { piano.touch(firstComputerFinger + keyCode, std::nullopt); };

    for (auto* child :
         std::initializer_list<juce::Component*>{&octaveDown, &range, &octaveUp, &computerKeys, &write, &piano})
        addAndMakeVisible(child);

    workspace.addListener(this);
    toggles.addListener(this);
    showFrom(piano.firstWhiteKey());
    modeChanged();
    togglesChanged();
}

KeyboardArea::~KeyboardArea()
{
    toggles.removeListener(this);
    workspace.removeListener(this);
    for (const auto& [finger, press] : presses)
        workspace.letGo(press);
}

void KeyboardArea::play(int finger, std::optional<Pitch> key, Piano::Moment when)
{
    // The new key first, so that a slide goes straight from note to note.
    const Press press = key ? workspace.pressKey(*key, when) : Press::none;
    workspace.letGo(std::exchange(presses[finger], press), when);
}

void KeyboardArea::showFrom(int firstWhiteKey)
{
    piano.setFirstWhiteKey(firstWhiteKey);
    range.show(piano.firstWhiteKey());
    togglesChanged();
    octaveDown.setEnabled(piano.firstWhiteKey() > 0);
    octaveUp.setEnabled(piano.firstWhiteKey() < piano::lastFirstKey);
}

void KeyboardArea::modeChanged()
{
    write.setOn(workspace.isWriting());
}

void KeyboardArea::togglesChanged()
{
    const bool isOn = toggles.computerKeysPlayNotes();
    computerKeys.setOn(isOn);
    piano.showLetters(firstC(piano.firstWhiteKey()), isOn ? noteLetters : "");
}

bool KeyboardArea::pressComputerKey(const juce::KeyPress& key)
{
    if (!toggles.computerKeysPlayNotes() || key.getModifiers().isAnyModifierKeyDown())
        return false;
    const int code = key.getKeyCode();
    if (const int letter = letterIndex(code); letter >= 0) {
        const auto pitch = Pitch::from(firstC(piano.firstWhiteKey()).value() + letter);
        piano.touch(firstComputerFinger + code, pitch);
        return true;
    }
    if (key.isKeyCode('Z') || key.isKeyCode('z'))
        octaveDown.onClick();
    else if (key.isKeyCode('X') || key.isKeyCode('x'))
        octaveUp.onClick();
    else
        return false;
    return true;
}

void KeyboardArea::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

void KeyboardArea::resized()
{
    constexpr int buttonWidth = 60;
    constexpr int gap = 4;
    auto area = getLocalBounds();
    auto top = area.removeFromTop(look::size::touchTarget);
    area.removeFromTop(gap);
    piano.setBounds(area);

    write.setBounds(top.removeFromRight(buttonWidth + gap).withTrimmedLeft(gap));
    computerKeys.setBounds(top.removeFromRight(buttonWidth + gap).withTrimmedLeft(gap));
    octaveDown.setBounds(top.removeFromLeft(buttonWidth));
    octaveUp.setBounds(top.removeFromRight(buttonWidth));
    range.setBounds(top.reduced(gap, 0));
}

} // namespace iconsequence
