#include "KeyboardArea.h"

#include "../controls/TypedNumber.h"
#include "../shell/LastInput.h"

#include <algorithm>

namespace iconsequence {

namespace {

constexpr std::string_view padPlaces = "ZXCVBNM,ASDFGHJK";
constexpr int firstPadNote = 36;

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

std::vector<ChoiceButton::Choice> rootNames()
{
    std::vector<ChoiceButton::Choice> names;
    for (int semitone = 0; semitone < semitonesPerOctave; ++semitone)
        names.push_back({piano::noteNameOf(Pitch(Pitch::lowest + semitone)), {}});
    return names;
}

std::vector<ChoiceButton::Choice> scaleNames()
{
    std::vector<ChoiceButton::Choice> names;
    for (const ScaleInfo& info : scaleTable())
        names.push_back({info.label, info.group});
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

InstrumentPads::InstrumentPads()
{
    setTitle("Instrument pads");
    int number = 0;
    for (auto& pad : buttons) {
        pad.setButtonText(juce::String(++number));
        pad.setTitle("Pad " + pad.getButtonText());
        pad.setMouseClickGrabsKeyboardFocus(false);
        pad.setTriggeredOnMouseDown(true); // Keep the gate open when a drag leaves the pad.
        addAndMakeVisible(pad);
    }
}

WithRightClick<juce::TextButton>& InstrumentPads::button(PadNumber number)
{
    return buttons.at(static_cast<std::size_t>(number.value() - 1));
}

void InstrumentPads::setHeld(PadNumber number, bool down)
{
    auto& pad = buttons.at(static_cast<std::size_t>(number.value() - 1));
    pad.state.isDown = down;
    pad.repaint();
}

void InstrumentPads::setLetter(PadNumber number, const juce::String& letter)
{
    auto& pad = buttons.at(static_cast<std::size_t>(number.value() - 1));
    pad.state.letter = letter;
    pad.repaint();
}

void InstrumentPads::show(const Song& song)
{
    int number = 0;
    for (auto& pad : buttons) {
        const auto instrument = song.padInstrument(PadNumber{++number});
        const auto* sound = instrument ? song.findInstrument(*instrument) : nullptr;
        pad.colour = sound ? std::optional(look::instrumentColour(song, *instrument)) : std::nullopt;
        pad.setDescription(sound ? juce::String::fromUTF8(sound->name.c_str()) : juce::String("Empty"));
        pad.setTooltip(pad.getTitle() + ". " + pad.getDescription()
                       + (song.trackLock ? "" : ". Right-click to assign an instrument."));
    }
    repaint();
}

void InstrumentPads::Pad::paintButton(juce::Graphics& g, bool hovered, bool down)
{
    down = down || state.isDown;
    const auto face = down ? look::colour::active : look::colour::control;
    getLookAndFeel().drawButtonBackground(g, *this, face, hovered, down);
    auto area = getLocalBounds().reduced(7, 4);
    auto top = area.removeFromTop(20);
    g.setColour(down ? look::colour::textOnActive : colour.value_or(look::colour::outline));
    g.fillRoundedRectangle(top.removeFromLeft(4).toFloat().reduced(0.0f, 2.0f), 2.0f);
    g.setFont(look::font::readout());
    g.setColour(down ? look::colour::textOnActive : look::colour::text);
    g.drawText(getButtonText(), top.withTrimmedLeft(5), juce::Justification::centredLeft);
    if (state.letter.isNotEmpty()) {
        g.setFont(look::font::label());
        drawComputerKey(g, state.letter, top.removeFromRight(20).toFloat());
    }
    g.setFont(look::font::body());
    if (!colour && !down)
        g.setColour(look::colour::textQuiet);
    g.drawText(getDescription(), area, juce::Justification::centredLeft);
}

void InstrumentPads::resized()
{
    constexpr int columns = trackCount / 2;
    for (int i = 0; i < trackCount; ++i) {
        const int column = i % columns;
        const int row = 1 - i / columns;
        const int x = column * getWidth() / columns;
        const int y = row * getHeight() / 2;
        const int right = (column + 1) * getWidth() / columns;
        const int bottom = (row + 1) * getHeight() / 2;
        const juce::Rectangle<int> cell{x, y, right - x, bottom - y};
        buttons.at(static_cast<std::size_t>(i)).setBounds(cell.reduced(3));
    }
}

class KeyboardArea::SnapButton final : public ToolButton {
public:
    explicit SnapButton(Workspace& target)
        : ToolButton("", "Rec Snap", "Rec Snap", "Round live notes to the nearest step or fraction"),
          workspace(target)
    {
        onClick = [this] { tray.isVisible() ? select(highlighted) : open(); };
        for (std::size_t i = 0; i < options.size(); ++i) {
            auto& button = options[i];
            button = std::make_unique<Option>(snapIntervals[i]);
            button->setBounds(static_cast<int>(i) * width, 0, width, look::size::touchTarget);
            button->setWantsKeyboardFocus(false);
            button->onClick = [this, i] { select(i); };
            tray.addAndMakeVisible(*button);
        }
        tray.setSize(width * static_cast<int>(options.size()), look::size::touchTarget);
    }

    struct Tray final : juce::Component {
        void paint(juce::Graphics& g) override { g.fillAll(look::colour::page); }
    } tray;

private:
    static constexpr int width = 54;
    struct Option final : ToolButton {
        explicit Option(SnapInterval choice)
            : ToolButton("", choice.label, juce::String("Snap ") + choice.label), interval(choice)
        {
        }

        void paintButton(juce::Graphics& g, bool hovered, bool down) override
        {
            ToolButton::paintButton(g, hovered, down);
            const int cells = std::max(interval.steps, interval.divisions);
            const int cell = 40 / cells;
            const int start = (getWidth() - cells * cell) / 2;
            for (int i = 0; i < cells; ++i) {
                const auto ink = getToggleState() ? look::colour::textOnActive : look::colour::text;
                g.setColour(i < interval.steps ? ink : ink.withAlpha(0.3f));
                g.fillRect(start + i * cell, 11, cell - 1, 10);
            }
        }

        SnapInterval interval;
    };

    Workspace& workspace;
    std::array<std::unique_ptr<Option>, snapIntervals.size()> options;
    std::size_t highlighted = 0;

    void paintButton(juce::Graphics& g, bool hovered, bool down) override
    {
        paintBody(g, hovered, down);
        auto area = getLocalBounds().reduced(3, 4);
        g.setColour(look::colour::text);
        g.setFont(look::font::label());
        g.drawText(getButtonText(), area.removeFromBottom(14), juce::Justification::centred);
        g.setFont(look::font::readout());
        g.drawText(snapIntervals.at(static_cast<std::size_t>(workspace.recSnap())).label, area,
                   juce::Justification::centred);
    }

    void highlight(std::size_t index)
    {
        highlighted = index;
        for (std::size_t i = 0; i < options.size(); ++i)
            options[i]->setOn(i == index);
    }

    void open()
    {
        highlight(static_cast<std::size_t>(workspace.recSnap()));
        tray.setVisible(true);
        tray.toFront(false);
        grabKeyboardFocus();
    }

    void select(std::size_t index)
    {
        workspace.setRecSnap(static_cast<RecSnap>(index));
        tray.setVisible(false);
        repaint();
    }

    void mouseDown(const juce::MouseEvent&) override { onClick(); }

    void mouseDrag(const juce::MouseEvent& event) override
    {
        const auto point = event.getEventRelativeTo(&tray).getPosition();
        if (tray.getLocalBounds().contains(point))
            highlight(static_cast<std::size_t>(point.x / width));
    }

    void mouseUp(const juce::MouseEvent& event) override
    {
        if (!tray.isVisible())
            return;
        if (getLocalBounds().contains(event.getPosition()))
            return;
        const auto point = event.getEventRelativeTo(&tray).getPosition();
        if (tray.getLocalBounds().contains(point))
            select(static_cast<std::size_t>(point.x / width));
        else
            tray.setVisible(false);
    }

    void focusLost(FocusChangeType cause) override
    {
        tray.setVisible(false);
        ToolButton::focusLost(cause);
    }

    bool keyPressed(const juce::KeyPress& key) override
    {
        using KeyPress = juce::KeyPress;
        if (!tray.isVisible())
            return ToolButton::keyPressed(key);
        if (key == KeyPress::escapeKey)
            tray.setVisible(false);
        else if (key == KeyPress::returnKey || key == KeyPress::spaceKey)
            select(highlighted);
        else if (key == KeyPress::leftKey || key == KeyPress::upKey)
            highlight(highlighted == 0 ? 0 : highlighted - 1);
        else if (key == KeyPress::rightKey || key == KeyPress::downKey)
            highlight(std::min(highlighted + 1, options.size() - 1));
        else
            return false;
        return true;
    }
};

KeyboardArea::KeyboardArea(AppContext& context, std::function<char32_t(char place)> letterAt)
    : app(context),
      workspace(context.workspace),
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

    addChildComponent(pads);
    for (int i = 0; i < trackCount; ++i) {
        const PadNumber number{i + 1};
        auto& button = pads.button(number);
        button.rightClick.action = [this, number] {
            if (!app.editor.song().trackLock)
                choosePadInstrument(number);
            return true;
        };
        button.onStateChange = [this, number, &button] {
            if (button.isDown())
                hitPad(number.value(), number);
            else
                releasePad(number.value());
        };
    }
    showPads.onClick = [this] {
        letGoOfAll();
        showPads.setOn(!showPads.getToggleState());
        if (toggles.isOn(Toggle::twoRowKeyboard))
            toggles.set(Toggle::twoRowKeyboard, false);
        else
            togglesChanged();
    };
    keytar.onClick = [this] { toggles.set(Toggle::twoRowKeyboard, !toggles.isOn(Toggle::twoRowKeyboard)); };
    computerKeys.onClick = [this] { toggles.setComputerKeysPlayNotes(!toggles.computerKeysPlayNotes()); };
    keys.onDown = [this](const juce::KeyPress& key) { return pressComputerKey(key); };
    keys.onUp = [this](int keyCode) {
        releasePad(firstComputerFinger + keyCode);
        piano.lift(firstComputerFinger + keyCode);
        if (noticeKeyboard())
            isWaitingForRelease = true; // It counts as up only because the new keyboard does not have its letter.
    };
    keys.onRelease = [this] {
        noticeKeyboard(); // The key can go up under another letter than it went down.
        isWaitingForRelease = false;
    };

    for (auto* child : std::initializer_list<juce::Component*>{&octaveDown, &range, &root, &scale, &scaleOnly,
                                                               &octaveUp, &keytar, &computerKeys, &showPads, &piano})
        addAndMakeVisible(child);

    app.songChanges.addChangeListener(this);
    workspace.addListener(this);
    toggles.addListener(this);
    midi.addListener(this);
    juce::Desktop::getInstance().addFocusChangeListener(this);
    midiKeyboardsChanged();
    togglesChanged();
    constexpr int everySecond = 1000;
    startTimer(everySecond);
}

KeyboardArea::~KeyboardArea()
{
    juce::Desktop::getInstance().removeFocusChangeListener(this);
    midi.removeListener(this);
    toggles.removeListener(this);
    app.songChanges.removeChangeListener(this);
    workspace.removeListener(this);
    for (const auto press : padPresses)
        if (press != Press::none)
            workspace.letGo(press);
    for (const auto& [finger, held] : fingers)
        workspace.letGo(held.press);
}

void KeyboardArea::changeListenerCallback(juce::ChangeBroadcaster*)
{
    if (pads.isVisible())
        pads.show(app.editor.song());
}

void KeyboardArea::choosePadInstrument(PadNumber pad)
{
    const auto& song = app.editor.song();
    const auto current = song.padInstrument(pad);
    juce::PopupMenu menu;
    int n = 0;
    for (const auto& instrument : song.instruments) {
        const auto label = juce::String(++n) + ". " + juce::String::fromUTF8(instrument.name.c_str());
        menu.addItem(n, label, true, current == InstrumentNumber{n});
    }
    const auto options = juce::PopupMenu::Options{}.withTargetComponent(&pads.button(pad));
    menu.showMenuAsync(options, [area = SafePointer<KeyboardArea>{this}, pad, id = song.identity.value](int item) {
        if (area && item > 0 && area->app.editor.song().identity.value == id && !area->app.editor.song().trackLock)
            area->workspace.change(assignPad(pad, InstrumentNumber{item}));
    });
}

void KeyboardArea::hitPad(int finger, PadNumber number, const KeyTouch& touch)
{
    if (padFingers.contains(finger))
        return;
    auto& press = padPresses.at(static_cast<std::size_t>(number.value() - 1));
    if (press == Press::none)
        press = workspace.pressPad(number, Pitch{60}, touch);
    if (press == Press::none)
        return;
    padFingers.emplace(finger, number);
    pads.setHeld(number, true);
    workspace.targetPadSound(number);
}

void KeyboardArea::releasePad(int finger, const KeyTouch& touch)
{
    const auto held = padFingers.extract(finger);
    if (!held)
        return;
    const auto number = held.mapped();
    // A second device may still be holding the same pad.
    if (std::ranges::any_of(padFingers, [number](const auto& pair) { return pair.second == number; }))
        return;
    pads.setHeld(number, false);
    auto& press = padPresses.at(static_cast<std::size_t>(number.value() - 1));
    workspace.letGo(std::exchange(press, Press::none), touch.when);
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
    if (pads.isVisible()) {
        std::vector<ComputerKey> result;
        for (const char place : padPlaces)
            result.push_back(keyAtPlace(place, letterOnComputer));
        for (const char place : {'[', ']'}) {
            result.push_back(keyAtPlace(place, letterOnComputer));
            result.back().octaves = place == '[' ? -1 : 1;
        }
        return result;
    }
    const Pitch from = firstC(piano.firstKey());
    return toggles.isOn(Toggle::twoRowKeyboard) ? computerKeysForTwoRows(from, letterOnComputer, twoRowLayout)
                                                : computerKeysLikeAPiano(from, letterOnComputer);
}

void KeyboardArea::showLetters()
{
    const auto all = keysOfComputer();
    const auto letterFor = [&all](int octaves) {
        return std::ranges::find(all, octaves, &ComputerKey::octaves)->label;
    };
    computerKeys.change(Icon::computerKeys, "", "Computer keys",
                        "Letters on the computer's keyboard play the notes marked on the keys. " + letterFor(-1) +
                            " and " + letterFor(1) + " change the octave, also while this is off");
    if (pads.isVisible()) {
        for (int i = 0; i < trackCount; ++i) {
            const auto& label = all.at(static_cast<std::size_t>(i)).label;
            pads.setLetter(PadNumber{i + 1}, toggles.computerKeysPlayNotes() ? label : juce::String{});
        }
        return;
    }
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

KeyboardArea::PlayingState KeyboardArea::playingState() const
{
    using Surface = PlayingState::Surface;
    const auto surface = pads.isVisible() ? Surface::pads : showsPiano() ? Surface::piano : Surface::keytar;
    return {surface, toggles.computerKeysPlayNotes(), workspace.instrument(), workspace.targetedPad(),
            workspace.songsShown()};
}

void KeyboardArea::restorePlayingState(const PlayingState& state)
{
    using Surface = PlayingState::Surface;
    if (state.surface == Surface::piano)
        showPiano();
    else if (state.surface == Surface::keytar)
        toggles.set(Toggle::twoRowKeyboard, true);
    else if (!pads.isVisible())
        showPads.onClick();
    toggles.setComputerKeysPlayNotes(state.computerKeys);
    if (workspace.songsShown() != state.song)
        return;
    if (!app.editor.song().trackLock && workspace.instrument() != state.instrument)
        workspace.setInstrument(state.instrument);
    workspace.targetPadSound(state.pad);
}

void KeyboardArea::showPiano()
{
    if (showPads.getToggleState())
        showPads.onClick();
    else
        toggles.set(Toggle::twoRowKeyboard, false);
}

void KeyboardArea::togglesChanged()
{
    const bool wasPiano = showsPiano();
    const bool hasTwoRows = toggles.isOn(Toggle::twoRowKeyboard);
    if (hasTwoRows && showPads.getToggleState()) {
        letGoOfAll();
        showPads.setOn(false);
    }
    keytar.setOn(hasTwoRows);
    pads.setVisible(showPads.getToggleState());
    piano.setVisible(!pads.isVisible());
    if (pads.isVisible())
        pads.show(app.editor.song());
    else
        workspace.targetPadSound(std::nullopt);
    const auto chosen = toggles.rootAndScale();
    const auto anchor = piano.keysInView().lowest;
    const bool changed = hasTwoRows ? twoRowLayout.setScale(chosen, scaleOnly.getToggleState())
                                    : pianoLayout.setScale(chosen);
    const KeyLayout& wanted = hasTwoRows ? static_cast<const KeyLayout&>(twoRowLayout) : pianoLayout;
    if (!piano.hasLayout(wanted) && piano.hasHeldKeys())
        workspace.holdTogether(); // Another layout lets go of all keys.
    if (piano.setLayout(wanted))
        letGoOfLetters(); // Or a letter that is still held would keep its shortcuts from others.
    piano.setTitle(hasTwoRows ? "Two rows of keys" : "Piano keys");
    if (changed) {
        if (!hasTwoRows)
            piano.showFrom(firstC(anchor).value());
        piano.repaint();
    }
    root.show(chosen.root);
    scale.show(static_cast<int>(chosen.scale));
    root.setVisible(!pads.isVisible());
    scale.setVisible(!pads.isVisible());
    scaleOnly.setVisible(hasTwoRows);
    resized();

    const bool hasLetters = toggles.computerKeysPlayNotes();
    computerKeys.setOn(hasLetters);
    showView();
    if (changed)
        range.refresh();
    noticeKeyboard();
    if (!hasLetters)
        letGoOfLetters();
    if (wasPiano != showsPiano() && onSurfaceChange)
        onSurfaceChange();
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
    releasePad(finger, {.when = when});
    piano.lift(finger, {.when = when}); // Also before a new hit, in case nobody said that it went up.
    if (!message.isNoteOn() || !midiHitCounts(age, when))
        return;
    if (pads.isVisible()) {
        if (const auto pad = PadNumber::from(number - firstPadNote + 1))
            hitPad(finger, *pad, {.velocity = Velocity(message.getVelocity()), .when = when});
        return;
    }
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
    auto firstPad = padFingers.lower_bound(first);
    if (std::ranges::any_of(fingers, isHeldHere) || (firstPad != padFingers.end() && firstPad->first <= last))
        workspace.holdTogether();
    while (firstPad != padFingers.end() && firstPad->first <= last)
        releasePad((firstPad++)->first);
    for (int finger = first; finger <= last; ++finger)
        piano.lift(finger);
}

/// The only place that decides what a key of a MIDI keyboard plays. Empty when it plays nothing.
std::optional<Key> KeyboardArea::keyOfMidi(int number) const
{
    if (toggles.isOn(Toggle::twoRowKeyboard))
        return twoRowLayout.keyOfMidi(number, piano.firstKey());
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
    if (!hasNonMidi && (padFingers.empty() || padFingers.begin()->first >= firstMidiFinger))
        return;
    workspace.holdTogether();
    letGoOfLetters();
    piano.letGoOfAllBefore(firstMidiFinger);
    while (!padFingers.empty() && padFingers.begin()->first < firstMidiFinger)
        releasePad(padFingers.begin()->first);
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
    if (keys.hasHeld() || piano.hasHeldKeys() || !padFingers.empty())
        workspace.holdTogether();
    letGoOfLetters();
    piano.letGoOfAll();
    while (!padFingers.empty())
        releasePad(padFingers.begin()->first);
}

void KeyboardArea::keyStaysSilent(Press press)
{
    for (int i = 0; i < trackCount; ++i) {
        auto& active = padPresses.at(static_cast<std::size_t>(i));
        if (active == press) {
            active = Press::none;
            const PadNumber number{i + 1};
            pads.setHeld(number, false);
            std::erase_if(padFingers, [number](const auto& pair) { return pair.second == number; });
        }
    }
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
    else if (pads.isVisible())
        hitPad(firstComputerFinger + press.getKeyCode(), PadNumber{static_cast<int>(key - all.begin()) + 1});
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
    place(octaveDown, 72);
    place(octaveUp, 72);
    entryStrip.setSize(x - look::size::gap, look::size::touchTarget);

    // Moving the octave buttons to the synth strip makes room beside the key overview.
    recSnap = std::make_unique<SnapButton>(workspace);
    addAndMakeVisible(*recSnap);
    addChildComponent(recSnap->tray);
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
    pads.setBounds(area);

    if (computerKeys.getParentComponent() == this) {
        showPads.setBounds(top.removeFromRight(look::size::touchTarget + gap).withTrimmedLeft(gap));
        computerKeys.setBounds(top.removeFromRight(look::size::touchTarget + gap).withTrimmedLeft(gap));
        keytar.setBounds(top.removeFromRight(look::size::touchTarget + gap).withTrimmedLeft(gap));
        octaveDown.setBounds(top.removeFromLeft(buttonWidth));
        octaveUp.setBounds(top.removeFromRight(buttonWidth));
    }
    if (recSnap) {
        recSnap->setBounds(top.removeFromRight(86).withTrimmedLeft(gap));
        recSnap->tray.setTopRightPosition(top.getRight(), top.getY());
    }
    if (scale.isVisible()) {
        constexpr int rootWidth = 66;
        // In the smallest window, the overview needs 4 pixels for each of its 85 keys and a few for the first dot.
        constexpr int scaleWidth = 124;
        if (scaleOnly.isVisible())
            scaleOnly.setBounds(top.removeFromRight(buttonWidth + gap).withTrimmedRight(gap));
        scale.setBounds(top.removeFromRight(scaleWidth + gap).withTrimmedRight(gap));
        root.setBounds(top.removeFromRight(rootWidth + gap).withTrimmedRight(gap));
    }
    range.setBounds(top.reduced(gap, 0));
}

} // namespace iconsequence
