#include "KeyboardArea.h"

#include "../controls/TypedNumber.h"
#include "../shell/LastInput.h"

#include <algorithm>

namespace iconsequence {

namespace {

constexpr int computerKeysWidth = 124;

// Apart from real fingers and from each other, so that all can play together.
constexpr int firstComputerFinger = 100;
constexpr int firstMidiFinger = 1 << 24; // No key of the computer has such a high code.
constexpr int midiChannels = 16;
constexpr int midiNumbers = 128;

/// Each key of each MIDI keyboard is a finger of its own, also when two of them play the same note.
int fingerOfMidi(int keyboard, int channel, int number)
{
    return firstMidiFinger + (keyboard * midiChannels + channel - 1) * midiNumbers + number;
}

/// The lowest C that is in view.
Pitch firstC(Pitch firstKey)
{
    const int octave = (firstKey.value() - Pitch::lowest + semitonesPerOctave - 1) / semitonesPerOctave;
    return Pitch(Pitch::lowest + octave * semitonesPerOctave);
}

juce::StringArray rootNames()
{
    juce::StringArray names;
    for (int semitone = 0; semitone < semitonesPerOctave; ++semitone)
        names.add(piano::noteNameOf(Pitch(Pitch::lowest + semitone)));
    return names;
}

juce::StringArray scaleNames()
{
    juce::StringArray names;
    for (const ScaleInfo& info : scaleTable())
        names.add(info.label);
    return names;
}

/// A number that somebody types is modal as well, but it covers nothing.
bool isMenuOpen()
{
    for (int index = 0; index < juce::Component::getNumCurrentlyModalComponents(); ++index)
        if (dynamic_cast<const TypedNumber*>(juce::Component::getCurrentlyModalComponent(index)) == nullptr)
            return true;
    return false;
}

} // namespace

KeyboardArea::KeyboardArea(AppContext& context, std::function<char32_t(char place)> letterAt)
    : workspace(context.workspace),
      toggles(context.toggles),
      midi(context.midi),
      panels(context.panels),
      letterOnComputer(std::move(letterAt)),
      root("Root", "The note that the scale or chord starts from. Its name is bold", rootNames()),
      scale("Scale or chord", "Its notes are the light keys", scaleNames())
{
    setTitle("Keyboard");
    setFocusContainerType(FocusContainerType::focusContainer);

    piano.onTouch = [this](int finger, auto key, const auto& touch) { return play(finger, key, touch); };
    range.onMove = [this](Pitch middle) { showFrom(middle.value() - semitonesPerOctave); };
    octaveDown.onClick = [this] { showFrom(piano.firstKey().value() - semitonesPerOctave); };
    octaveUp.onClick = [this] { showFrom(piano.firstKey().value() + semitonesPerOctave); };
    octaveDown.keyNow = [this] { return keyAtPlace('[', letterOnComputer).label; };
    octaveUp.keyNow = [this] { return keyAtPlace(']', letterOnComputer).label; };
    write.onClick = [this] { workspace.setWriting(!workspace.isWriting()); };

    scaleOnly.onClick = [this] {
        scaleOnly.setOn(!scaleOnly.getToggleState());
        togglesChanged();
    };
    root.onChoose = [this](int note) {
        toggles.setRootAndScale({.root = note, .scale = toggles.rootAndScale().scale});
    };
    scale.onChoose = [this](int choice) {
        toggles.setRootAndScale({.root = toggles.rootAndScale().root, .scale = static_cast<Scale>(choice)});
    };

    computerKeys.onClick = [this] { toggles.setComputerKeysPlayNotes(!toggles.computerKeysPlayNotes()); };
    keys.onDown = [this](const juce::KeyPress& key) { return pressComputerKey(key); };
    keys.onUp = [this](int keyCode) {
        piano.lift(firstComputerFinger + keyCode);
        if (noticeKeyboard())
            isWaitingForRelease = true; // It counts as up only because the new keyboard does not have its letter.
    };
    keys.onRelease = [this] {
        noticeKeyboard(); // The key can go up under another letter than it went down.
        isWaitingForRelease = false;
    };

    for (auto* child : std::initializer_list<juce::Component*>{&octaveDown, &range, &root, &scale, &scaleOnly,
                                                               &octaveUp, &computerKeys, &write, &piano})
        addAndMakeVisible(child);

    workspace.addListener(this);
    toggles.addListener(this);
    midi.addListener(this);
    juce::Desktop::getInstance().addFocusChangeListener(this);
    midiKeyboardsChanged();
    modeChanged();
    togglesChanged();
    constexpr int everySecond = 1000;
    startTimer(everySecond);
}

KeyboardArea::~KeyboardArea()
{
    juce::Desktop::getInstance().removeFocusChangeListener(this);
    midi.removeListener(this);
    toggles.removeListener(this);
    workspace.removeListener(this);
    for (const auto& [finger, held] : fingers)
        workspace.letGo(held.press);
}

/// Returns the key that the finger holds now.
std::optional<Key> KeyboardArea::play(int finger, std::optional<Key> key, const KeyTouch& touch)
{
    HeldKey& held = fingers[finger];
    // The new key first, so that a slide goes straight from note to note.
    const Press press = key ? workspace.pressKey(key->pitch, held.press, touch) : Press::none;
    if (press != held.press) {
        const HeldKey before = std::exchange(held, {press, press != Press::none ? key : std::nullopt});
        workspace.letGo(before.press, touch.when);
    }
    return held.key;
}

void KeyboardArea::showFrom(int pitch)
{
    piano.showFrom(pitch);
    showView();
}

void KeyboardArea::showView()
{
    const bool hasTwoRows = toggles.isOn(Toggle::twoRowKeyboard);
    range.show(hasTwoRows ? static_cast<const KeyLayout&>(twoRowLayout) : pianoLayout, piano.firstKey());
    octaveDown.setEnabled(piano.canMoveBy(-semitonesPerOctave));
    octaveUp.setEnabled(piano.canMoveBy(semitonesPerOctave));
    showLetters();
}

std::vector<ComputerKey> KeyboardArea::keysOfComputer() const
{
    const Pitch from = firstC(piano.firstKey());
    return toggles.isOn(Toggle::twoRowKeyboard) ? computerKeysForTwoRows(from, letterOnComputer)
                                                : computerKeysLikeAPiano(from, letterOnComputer);
}

void KeyboardArea::showLetters()
{
    const auto all = keysOfComputer();
    const auto letterFor = [&all](int octaves) {
        return std::ranges::find(all, octaves, &ComputerKey::octaves)->label;
    };
    computerKeys.change(Icon::computerKeys, "Computer Keys", "Computer keys",
                        "Letters on the computer's keyboard play the notes marked on the keys. " + letterFor(-1) +
                            " and " + letterFor(1) + " change the octave, also while this is off");
    piano.showLetters(toggles.computerKeysPlayNotes() ? all : std::vector<ComputerKey>{});
}

/// Somebody can choose another keyboard at any time. Asking is simpler than each system's own message about it.
/// Returns whether it is another one than before.
bool KeyboardArea::noticeKeyboard()
{
    const auto now = computerKeysForTwoRows(Pitch(Pitch::lowest), letterOnComputer);
    if (std::exchange(knownKeyboard, now) == now)
        return false;
    // The system never says that a held letter went up when its key has another letter by then.
    if (letGoOfLetters())
        isWaitingForRelease = true;
    showLetters();
    return true;
}

void KeyboardArea::modeChanged()
{
    write.setOn(workspace.isWriting());
    write.setEnabled(workspace.side() == PatternSide::notes); // Keys write nothing on the back.
}

void KeyboardArea::togglesChanged()
{
    const bool hasTwoRows = toggles.isOn(Toggle::twoRowKeyboard);
    const KeyLayout& wanted = hasTwoRows ? static_cast<const KeyLayout&>(twoRowLayout) : pianoLayout;
    if (!piano.hasLayout(wanted) && piano.hasHeldKeys())
        workspace.holdTogether(); // Another layout lets go of all keys.
    if (piano.setLayout(wanted))
        letGoOfLetters(); // Or a letter that is still held would keep its shortcuts from others.
    piano.setTitle(hasTwoRows ? "Two rows of keys" : "Piano keys");
    const auto chosen = toggles.rootAndScale();
    if (twoRowLayout.setScale(chosen, scaleOnly.getToggleState())) {
        piano.repaint();
        range.refresh();
    }
    root.show(chosen.root);
    scale.show(static_cast<int>(chosen.scale));
    root.setVisible(hasTwoRows);
    scale.setVisible(hasTwoRows);
    scaleOnly.setVisible(hasTwoRows);
    resized();

    const bool hasLetters = toggles.computerKeysPlayNotes();
    computerKeys.setOn(hasLetters);
    showView();
    noticeKeyboard();
    if (!hasLetters)
        letGoOfLetters();
}

/// A MIDI keyboard plays the keys on the screen, as one more finger for each of its keys. What it adds is how hard each
/// was hit, and when: the screen can be busy for a moment before it hears of it.
void KeyboardArea::midiCame(int keyboard, const juce::MidiMessage& message, std::chrono::microseconds age)
{
    const auto now = workspace.keyClock();
    look(now);
    if (message.isAllNotesOff() || message.isAllSoundOff())
        return letGoOfMidi(keyboard);
    if (!message.isNoteOnOrOff())
        return;
    const int number = message.getNoteNumber();
    const int finger = fingerOfMidi(keyboard, message.getChannel(), number);
    const auto when = now - age;
    piano.lift(finger, {.when = when}); // Also before a new hit, in case nobody said that it went up.
    if (!message.isNoteOn() || !midiHitCounts(age, when))
        return;
    if (const auto key = keyOfMidi(number))
        piano.touch(finger, key, {.velocity = Velocity(message.getVelocity()), .when = when});
}

void KeyboardArea::letGoOfMidi(int keyboard)
{
    const int first = fingerOfMidi(keyboard, 1, 0);
    const int last = fingerOfMidi(keyboard, midiChannels, midiNumbers - 1);
    const auto isHeldHere = [&](const auto& one) {
        return one.first >= first && one.first <= last && one.second.press != Press::none;
    };
    if (std::ranges::any_of(fingers, isHeldHere))
        workspace.holdTogether();
    for (int finger = first; finger <= last; ++finger)
        piano.lift(finger);
}

/// The only place that decides what a key of a MIDI keyboard plays. Empty when it plays nothing.
std::optional<Key> KeyboardArea::keyOfMidi(int number) const
{
    if (toggles.isOn(Toggle::twoRowKeyboard))
        return TwoRowLayout::keyOfMidi(number, piano.firstKey());
    return Pitch::from(number); // 60 is middle C in both.
}

bool KeyboardArea::isAway() const
{
    return !LastInput::isAppInFront();
}

bool KeyboardArea::isCovered() const
{
    return !panels.isPageInReach() || isMenuOpen() || !keys.isInFront();
}

void KeyboardArea::coverClosed()
{
    lastBlockedAt = workspace.keyClock();
}

void KeyboardArea::look(WaitingKeys::Time now)
{
    const bool isAwayNow = isAway();
    if (std::exchange(wasAway, isAwayNow) && !isAwayNow)
        midi.tryRefusedAgain();
    if (isAwayNow)
        letGoOfAll();
    else if (!keys.isInFront())
        letGoOfNonMidi();
    if (isAwayNow || isCovered())
        lastBlockedAt = now;
}

void KeyboardArea::midiKeyboardsChanged()
{
    constexpr int checksPerSecond = 50; // JUCE's timers come some milliseconds late, and 30 have to be left.
    if (midi.hasKeyboards() || midi.problem().isNotEmpty())
        watchForBehind.startTimerHz(checksPerSecond);
    else
        watchForBehind.stopTimer();
}

bool KeyboardArea::midiHitCounts(std::chrono::microseconds age, WaitingKeys::Time when) const
{
    if (isAway() || isCovered())
        return false;
    if (age > std::chrono::seconds{1})
        return false;
    return !lastBlockedAt || when >= *lastBlockedAt;
}

/// Windows can take a finger away from a window that goes behind, and then nobody says that it went up.
void KeyboardArea::globalFocusChanged(juce::Component*)
{
    look(workspace.keyClock());
}

void KeyboardArea::letGoOfNonMidi()
{
    const bool hasNonMidi = keys.hasHeld() || std::ranges::any_of(fingers, [](const auto& one) {
                                return one.first < firstMidiFinger && one.second.press != Press::none;
                            });
    if (!hasNonMidi)
        return;
    workspace.holdTogether();
    letGoOfLetters();
    piano.letGoOfAllBefore(firstMidiFinger);
}

/// Returns whether one was held.
bool KeyboardArea::letGoOfLetters()
{
    if (!keys.hasHeld())
        return false;
    workspace.holdTogether();
    return keys.letGoOfAll();
}

void KeyboardArea::letGoOfAll()
{
    if (keys.hasHeld() || piano.hasHeldKeys())
        workspace.holdTogether();
    letGoOfLetters();
    piano.letGoOfAll();
}

void KeyboardArea::keyStaysSilent(Press press)
{
    for (auto& [finger, held] : fingers)
        if (held.press == press) {
            held = {};
            piano.silence(finger);
        }
}

bool KeyboardArea::pressComputerKey(const juce::KeyPress& press)
{
    if (press.getModifiers().isAnyModifierKeyDown())
        return false;
    noticeKeyboard(); // Or a held key repeats under its new letter, and seems to be another one.
    const auto all = keysOfComputer();
    const auto key = std::ranges::find_if(all, [&press](const auto& one) { return one.isPressedBy(press); });
    if (key == all.end() || isFromNumberPad(press.getKeyCode()))
        return false;
    if (key->octaves == 0 && !toggles.computerKeysPlayNotes())
        return false;
    if (isWaitingForRelease)
        return true;
    if (key->octaves != 0)
        showFrom(piano.firstKey().value() + key->octaves * semitonesPerOctave);
    else
        piano.touch(firstComputerFinger + press.getKeyCode(), key->plays);
    return true;
}

void KeyboardArea::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

juce::Component& KeyboardArea::entryButtons()
{
    int x = 0;
    const auto place = [&](ToolButton& button, int width) {
        entryStrip.addAndMakeVisible(button);
        button.setBounds(x, 0, width, look::size::touchTarget);
        x += width + look::size::gap;
    };
    place(write, 90);
    place(computerKeys, computerKeysWidth);
    place(octaveDown, 72);
    place(octaveUp, 72);
    entryStrip.setSize(x - look::size::gap, look::size::touchTarget);
    return entryStrip;
}

void KeyboardArea::resized()
{
    constexpr int buttonWidth = 60;
    constexpr int gap = 4;
    auto area = getLocalBounds();
    auto top = area.removeFromTop(look::size::touchTarget);
    area.removeFromTop(gap);
    piano.setBounds(area);

    if (write.getParentComponent() == this) {
        write.setBounds(top.removeFromRight(buttonWidth + gap).withTrimmedLeft(gap));
        computerKeys.setBounds(top.removeFromRight(computerKeysWidth + gap).withTrimmedLeft(gap));
        octaveDown.setBounds(top.removeFromLeft(buttonWidth));
        octaveUp.setBounds(top.removeFromRight(buttonWidth));
    }
    if (scale.isVisible()) {
        constexpr int rootWidth = 66;
        // In the smallest window, the overview needs 4 pixels for each of its 85 keys and a few for the first dot.
        constexpr int scaleWidth = 124;
        scaleOnly.setBounds(top.removeFromRight(buttonWidth + gap).withTrimmedRight(gap));
        scale.setBounds(top.removeFromRight(scaleWidth + gap).withTrimmedRight(gap));
        root.setBounds(top.removeFromRight(rootWidth + gap).withTrimmedRight(gap));
    }
    range.setBounds(top.reduced(gap, 0));
}

} // namespace iconsequence
