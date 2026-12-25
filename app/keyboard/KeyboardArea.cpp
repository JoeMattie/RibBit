#include "KeyboardArea.h"

namespace iconsequence {

namespace {

// Two rows of the computer's keyboard laid out like piano keys, starting at a C.
constexpr auto noteLetters = "AWSEDFTGYHUJKOLP;";
constexpr int firstComputerFinger = 100; // Apart from real fingers, so that both can play.

/// The lowest C that is in view.
Pitch firstC(Pitch firstKey)
{
    const int octave = (firstKey.value() - Pitch::lowest + semitonesPerOctave - 1) / semitonesPerOctave;
    return Pitch(Pitch::lowest + octave * semitonesPerOctave);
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

    piano.onTouch = [this](int finger, std::optional<Key> key) { play(finger, key); };
    range.onMove = [this](Pitch middle) { showFrom(middle.value() - semitonesPerOctave); };
    octaveDown.onClick = [this] { showFrom(piano.firstKey().value() - semitonesPerOctave); };
    octaveUp.onClick = [this] { showFrom(piano.firstKey().value() + semitonesPerOctave); };
    write.onClick = [this] { workspace.setWriting(!workspace.isWriting()); };

    computerKeys.onClick = [this] { toggles.setComputerKeysPlayNotes(!toggles.computerKeysPlayNotes()); };
    keys.onDown = [this](const juce::KeyPress& key) { return pressComputerKey(key); };
    keys.onUp = [this](int keyCode) { piano.touch(firstComputerFinger + keyCode, std::nullopt); };

    for (auto* child :
         std::initializer_list<juce::Component*>{&octaveDown, &range, &octaveUp, &computerKeys, &write, &piano})
        addAndMakeVisible(child);

    workspace.addListener(this);
    toggles.addListener(this);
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

void KeyboardArea::play(int finger, std::optional<Key> key)
{
    // The new key first, so that a slide goes straight from note to note.
    const Press press = key ? workspace.pressKey(key->pitch) : Press::none;
    workspace.letGo(std::exchange(presses[finger], press));
}

void KeyboardArea::showFrom(int pitch)
{
    piano.showFrom(pitch);
    showView();
}

void KeyboardArea::showView()
{
    range.show(piano.keysInView());
    octaveDown.setEnabled(piano.canMoveBy(-semitonesPerOctave));
    octaveUp.setEnabled(piano.canMoveBy(semitonesPerOctave));
    piano.showLetters(firstC(piano.firstKey()), toggles.computerKeysPlayNotes() ? noteLetters : "");
}

void KeyboardArea::modeChanged()
{
    write.setOn(workspace.isWriting());
}

void KeyboardArea::togglesChanged()
{
    const bool hasTwoRows = toggles.isOn(Toggle::twoRowKeyboard);
    piano.setLayout(hasTwoRows ? static_cast<const KeyLayout&>(twoRowLayout) : pianoLayout);
    piano.setTitle(hasTwoRows ? "Two rows of keys" : "Piano keys");
    computerKeys.setOn(toggles.computerKeysPlayNotes());
    showView();
}

bool KeyboardArea::pressComputerKey(const juce::KeyPress& key)
{
    if (!toggles.computerKeysPlayNotes() || key.getModifiers().isAnyModifierKeyDown())
        return false;
    const int code = key.getKeyCode();
    if (const int letter = letterIndex(code); letter >= 0) {
        const auto pitch = Pitch::from(firstC(piano.firstKey()).value() + letter);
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
