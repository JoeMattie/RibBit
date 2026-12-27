#include "KeyboardArea.h"

#include "../shell/LastInput.h"

#include <algorithm>

namespace iconsequence {

namespace {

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

} // namespace

KeyboardArea::KeyboardArea(AppContext& context, std::function<char32_t(char place)> letterAt)
    : workspace(context.workspace),
      toggles(context.toggles),
      midi(context.midi),
      panels(context.panels),
      letterOnComputer(std::move(letterAt)),
      root("Root", "The note that the scale or chord starts from. Its name is bold", rootNames()),
      scale("Scale or chord", "Its notes are the light keys. All keys go on playing", scaleNames())
{
    setTitle("Keyboard");
    setFocusContainerType(FocusContainerType::focusContainer);

    piano.onTouch = [this](int finger, auto key, const auto& touch) { return play(finger, key, touch); };
    range.onMove = [this](Pitch middle) { showFrom(middle.value() - semitonesPerOctave); };
    octaveDown.onClick = [this] { showFrom(piano.firstKey().value() - semitonesPerOctave); };
    octaveUp.onClick = [this] { showFrom(piano.firstKey().value() + semitonesPerOctave); };
    write.onClick = [this] { workspace.setWriting(!workspace.isWriting()); };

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
        if (toggles.computerKeysPlayNotes())
            noticeKeyboard(); // The key can go up under another letter than it went down.
        isWaitingForRelease = false;
    };

    for (auto* child : std::initializer_list<juce::Component*>{&octaveDown, &range, &root, &scale, &octaveUp,
                                                               &computerKeys, &write, &piano})
        addAndMakeVisible(child);

    workspace.addListener(this);
    toggles.addListener(this);
    midi.addListener(this);
    juce::Desktop::getInstance().addFocusChangeListener(this);
    midiKeyboardsChanged();
    modeChanged();
    togglesChanged();
}

KeyboardArea::~KeyboardArea()
{
    juce::Desktop::getInstance().removeFocusChangeListener(this);
    for (const auto& watched : watchedModals)
        if (watched.component != nullptr)
            watched.component->removeComponentListener(this);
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
                                                : computerKeysLikeAPiano(from);
}

void KeyboardArea::showLetters()
{
    const auto all = keysOfComputer();
    const auto letterFor = [&all](int octaves) {
        return std::ranges::find(all, octaves, &ComputerKey::octaves)->label;
    };
    computerKeys.change(Icon::computerKeys, "Computer", "Computer keys",
                        "Letters on the computer's keyboard play the notes marked on the keys. " + letterFor(-1) +
                            " and " + letterFor(1) + " change the octave");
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
    if (twoRowLayout.setScale(chosen)) {
        piano.repaint();
        range.repaint();
    }
    root.show(chosen.root);
    scale.show(static_cast<int>(chosen.scale));
    root.setVisible(hasTwoRows);
    scale.setVisible(hasTwoRows);
    resized();

    const bool hasLetters = toggles.computerKeysPlayNotes();
    computerKeys.setOn(hasLetters);
    showView();
    noticeKeyboard();
    constexpr int everySecond = 1000;
    if (hasLetters) {
        startTimer(everySecond);
    } else {
        stopTimer();
        letGoOfLetters();
    }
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
    const auto pitch = Pitch::from(number); // 60 is middle C in both.
    if (!pitch)
        return std::nullopt;
    const bool isOnlyInTopRow =
        toggles.isOn(Toggle::twoRowKeyboard) && number > twoRowLayout.wideKeysInView(piano.firstKey()).highest.value();
    return Key(*pitch, isOnlyInTopRow ? KeyRow::top : KeyRow::bottom);
}

bool KeyboardArea::isAway() const
{
    return !LastInput::isAppInFront();
}

bool KeyboardArea::isCovered() const
{
    if (!panels.isPageInReach() || juce::Component::getNumCurrentlyModalComponents() > 0)
        return true;
    const auto* window = getPeer();
    return window != nullptr && !window->isFocused();
}

void KeyboardArea::coverClosed()
{
    lastBlockedAt = workspace.keyClock();
    if (seen == Seen::covered)
        seen = Seen::none;
}

void KeyboardArea::watchModalComponents()
{
    std::erase_if(watchedModals, [](const auto& watched) { return watched.component == nullptr; });
    const int count = juce::Component::getNumCurrentlyModalComponents();
    for (int index = 0; index < count; ++index) {
        auto* modal = juce::Component::getCurrentlyModalComponent(index);
        if (modal == nullptr)
            continue;
        if (std::ranges::any_of(watchedModals, [modal](const auto& watched) {
                return watched.component.getComponent() == modal;
            }))
            continue;
        auto isClosed = std::make_shared<bool>(false);
        watchedModals.push_back({modal, isClosed});
        modal->addComponentListener(this);
        juce::ModalComponentManager::getInstance()->attachCallback(
            modal,
            juce::ModalCallbackFunction::create(
                [self = juce::Component::SafePointer<KeyboardArea>{this}, isClosed](int) {
                    if (self != nullptr && !*isClosed) {
                        *isClosed = true;
                        self->coverClosed();
                    }
                }));
    }
}

void KeyboardArea::look(WaitingKeys::Time now)
{
    const bool away = isAway();
    const bool covered = !away && isCovered();
    const auto* window = getPeer();
    const bool unfocused = window != nullptr && !window->isFocused();
    watchModalComponents();
    if (away) {
        letGoOfAll();
    } else if (covered && unfocused) {
        letGoOfNonMidi();
    }
    if (away || (covered && !unfocused))
        coveredByFocus = false;
    else if (covered && unfocused)
        coveredByFocus = true;
    seen = away ? Seen::away : (covered ? Seen::covered : Seen::none);
    if (seen != Seen::none)
        lastBlockedAt = now;
}

void KeyboardArea::midiKeyboardsChanged()
{
    constexpr int checksPerSecond = 30;
    if (midi.hasKeyboards())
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
    const auto now = workspace.keyClock();
    const auto* window = getPeer();
    if ((window == nullptr || window->isFocused()) && !isAway() && coveredByFocus) {
        coverClosed();
        coveredByFocus = false;
    }
    look(now);
}

void KeyboardArea::componentVisibilityChanged(juce::Component& changed)
{
    for (auto& watched : watchedModals)
        if (watched.component.getComponent() == &changed && !changed.isVisible() && !*watched.isClosed) {
            *watched.isClosed = true;
            coverClosed();
            return;
        }
}

void KeyboardArea::letGoOfNonMidi()
{
    const bool hasNonMidi =
        keys.hasHeld() ||
        std::ranges::any_of(fingers, [](const auto& one) {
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
    if (!toggles.computerKeysPlayNotes() || press.getModifiers().isAnyModifierKeyDown())
        return false;
    noticeKeyboard(); // Or a held key repeats under its new letter, and seems to be another one.
    const auto all = keysOfComputer();
    const auto key = std::ranges::find_if(all, [&press](const auto& one) { return one.isPressedBy(press); });
    if (key == all.end() || isFromNumberPad(press.getKeyCode()))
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
    if (scale.isVisible()) {
        constexpr int rootWidth = 66;
        // In the smallest window, the overview needs 4 pixels for each of its 85 keys and a few for the first dot.
        constexpr int scaleWidth = 124;
        scale.setBounds(top.removeFromRight(scaleWidth + gap).withTrimmedRight(gap));
        root.setBounds(top.removeFromRight(rootWidth + gap).withTrimmedRight(gap));
    }
    range.setBounds(top.reduced(gap, 0));
}

} // namespace iconsequence
