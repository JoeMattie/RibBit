#include "ControlsArea.h"
#include "../options/OptionsArea.h"

#include <algorithm>
#include <vector>

namespace iconsequence {

namespace {

struct Cell {
    juce::Component* component;
    int width;
};
struct Group {
    int x; // Where its first control begins.
    std::vector<Cell> cells;
};

void placeRow(juce::Rectangle<int> row, const std::vector<Group>& groups)
{
    constexpr int gapInGroup = 4;
    for (const Group& group : groups) {
        auto place = row.withLeft(group.x);
        for (const Cell& cell : group.cells) {
            cell.component->setBounds(place.removeFromLeft(cell.width));
            place.removeFromLeft(gapInGroup);
        }
    }
}

} // namespace

class ControlsArea::Message final : public juce::Component, private juce::Timer {
public:
    Message()
    {
        setTitle("Message");
        setAlwaysOnTop(true);
    }

    void say(const juce::String& newText)
    {
        constexpr int shortestTime = 5000, timeForEachLetter = 80; // In milliseconds, for slow readers.
        text = newText;
        setDescription(text);
        setVisible(true);
        repaint();
        startTimer(juce::jmax(shortestTime, timeForEachLetter * text.length()));
        juce::AccessibilityHandler::postAnnouncement(text, juce::AccessibilityHandler::AnnouncementPriority::medium);
    }

    void takeBack(const juce::String& oldText)
    {
        if (text == oldText)
            hide();
    }

    void paint(juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced(look::size::outline);
        g.setColour(look::colour::panel);
        g.fillRect(getLocalBounds());
        g.setColour(look::colour::warning);
        g.drawRoundedRectangle(area, look::size::corner, look::size::outline);
        g.setFont(look::font::body());
        g.drawFittedText(text, getLocalBounds().reduced(besideText, 2), juce::Justification::centredLeft, lines);
    }

    /// Whether its lines hold all of the text with the letters as wide as usual. A line ends only between two words.
    bool fitsIn(int width) const
    {
        const auto isTooLong = [room = static_cast<float>(width - 2 * besideText)](const juce::String& words) {
            return juce::GlyphArrangement::getStringWidth(look::font::body(), words) > room;
        };
        int linesNeeded = 1;
        juce::String line;
        for (const auto& word : juce::StringArray::fromTokens(text, " ", {})) {
            if (isTooLong(word))
                return false;
            const auto longer = line.isEmpty() ? word : line + " " + word;
            linesNeeded += isTooLong(longer) ? 1 : 0;
            line = isTooLong(longer) ? word : longer;
        }
        return linesNeeded <= lines;
    }

private:
    static constexpr int besideText = 12;
    static constexpr int lines = 2;

    void mouseDown(const juce::MouseEvent&) override { hide(); }
    void timerCallback() override { hide(); }

    void hide()
    {
        stopTimer();
        setVisible(false);
    }

    juce::String text;
};

/// Only the pointer uses it, or a finger that is held on it. A click does nothing, so nobody leaves the keys on by
/// accident. Who cannot see them hears each key at its button.
class ControlsArea::KeysField final : public juce::Component {
public:
    explicit KeysField(PanelHost& panelsToUse) : panels(panelsToUse) { setAccessible(false); }

    void paint(juce::Graphics& g) override
    {
        const auto drawn = getLocalBounds().withTrimmedLeft(4).withWidth(21).toFloat();
        if (isMouseOver()) {
            g.setColour(look::colour::control);
            g.fillRoundedRectangle(drawn, look::size::corner);
        }
        g.setColour(isMouseOver() ? look::colour::active : look::colour::outline);
        constexpr int keysInRow = 3;
        constexpr float keySize = 4.6f, step = 5.7f;
        const auto keys = drawn.withSizeKeepingCentre(2 * step + keySize, 2 * step + keySize);
        for (int key = 0; key < keysInRow * keysInRow; ++key) {
            const juce::Point place{static_cast<float>(key % keysInRow), static_cast<float>(key / keysInRow)};
            g.fillRoundedRectangle(keys.withSize(keySize, keySize) + place * step, 1.1f);
        }
    }

private:
    void mouseEnter(const juce::MouseEvent&) override { showKeys(true); }
    void mouseExit(const juce::MouseEvent&) override { showKeys(false); }
    void showKeys(bool areShown)
    {
        panels.showHotkeys(areShown);
        repaint();
    }

    PanelHost& panels;
};

ControlsArea::ControlsArea(AppContext& contextToUse)
    : context(contextToUse),
      workspace(contextToUse.workspace),
      arm(contextToUse.workspace),
      volume(contextToUse.listeningVolume),
      mixer(contextToUse),
      keysField(std::make_unique<KeysField>(contextToUse.panels)),
      message(std::make_unique<Message>())
{
    setTitle("Controls");
    setFocusContainerType(FocusContainerType::focusContainer);

    connectNumbers();
    connectRecord();
    connectBack();
    connectNoteTools();
    connectOptions();
    addAndMakeVisible(volume);
    addAndMakeVisible(mixer);
    addAndMakeVisible(*keysField);
    addChildComponent(*message);

    workspace.addListener(this);
    context.songChanges.addChangeListener(this);
    refresh();
}

ControlsArea::~ControlsArea()
{
    context.songChanges.removeChangeListener(this);
    workspace.removeListener(this);
    for (auto* number : {&tempo, &shuffle, &velocity})
        number->endRunOfWheel();
}

void ControlsArea::connect(ToolButton& button, std::function<void()> action)
{
    button.onClick = std::move(action);
    addAndMakeVisible(button);
}

void ControlsArea::connectEdit(ToolButton& button, std::function<void()> action)
{
    connect(button, unlessDragging(workspace, std::move(action)));
}

void ControlsArea::connectNumbers()
{
    connect(slower, [this] { changeSpeed(setTempo(Tempo::clamped(tempo.value() - 1))); });
    connect(faster, [this] { changeSpeed(setTempo(Tempo::clamped(tempo.value() + 1))); });
    slower.setRepeatSpeed(400, 60);
    faster.setRepeatSpeed(400, 60);
    tempo.onChange = [this](int value) { changeSpeed(setTempo(Tempo::clamped(value)), tempo.heldSlider()); };
    shuffle.onChange = [this](int value) { changeSpeed(setShuffle(Shuffle::clamped(value)), shuffle.heldSlider()); };
    velocity.onChange = [this](int value) {
        if (workspace.isDragging())
            velocity.show(workspace.velocity().value());
        else
            workspace.setVelocity(Velocity::clamped(value), velocity.heldSlider());
    };
    velocity.onTakeBack = [this](int valueBefore) {
        if (!workspace.isDragging())
            workspace.takeBackVelocity(Velocity::clamped(valueBefore), velocity.heldSlider());
    };
    for (auto* number : {&tempo, &shuffle, &velocity}) {
        number->onLetGo = [this, number] { workspace.letGoOfSlider(number); };
        addAndMakeVisible(number);
    }
}

void ControlsArea::changeSpeed(const Command& command, HeldSlider slider)
{
    if (workspace.refusesWhileArmed())
        refresh(); // The slider shows again what the song has.
    else
        workspace.change(command, slider);
}

void ControlsArea::connectRecord()
{
    record.setLampColour(&look::Skin::ribbitRed);
    connect(record, [this] { workspace.setRecordOn(!workspace.isRecordOn()); });
}

void ControlsArea::connectBack()
{
    automation.setLitColours(&look::Skin::automation, &look::Skin::textOnAutomation);
    connectEdit(automation, [this] {
        const bool showsNotes = workspace.side() == PatternSide::notes;
        workspace.showSide(showsNotes ? PatternSide::automation : PatternSide::notes);
    });
    addChildComponent(arm);
}

void ControlsArea::connectNoteTools()
{
    connectEdit(glide, [this] {
        if (const auto isGliding = workspace.glideAtCursor())
            workspace.setGlideAtCursor(!*isGliding);
    });
    connectEdit(cut, [this] { workspace.cut(); });
    connectEdit(copy, [this] { workspace.copy(); });
    connectEdit(paste, [this] { workspace.paste(); });
    connectEdit(selectTrack, [this] { workspace.selectTrack(); });
    connectEdit(selectAll, [this] { workspace.selectAll(); });
    for (const auto& [button, letter] : {std::pair{&cut, "X"}, {&copy, "C"}, {&paste, "V"}, {&selectAll, "A"}})
        button->keyNow = [key = withCommandKey(letter)] { return key; };
    connect(dragAction, [this] {
        workspace.setDragAction(workspace.dragAction() == DragAction::move ? DragAction::copy : DragAction::move);
    });
}

void ControlsArea::connectOptions()
{
    options.setOn(false);
    connect(options, [this] {
        if (context.panels.isDrawerOpen())
            context.panels.closeDrawer();
        else
            context.panels.openDrawer(options, std::make_unique<OptionsArea>(context));
    });
}

void ControlsArea::refresh()
{
    const Song& song = context.editor.song();
    tempo.show(song.tempo.value());
    slower.setEnabled(song.tempo > Tempo(Tempo::lowest));
    faster.setEnabled(song.tempo < Tempo(Tempo::highest));
    shuffle.show(song.shuffle.value());
    velocity.show(workspace.velocity().value());
    record.setOn(workspace.isRecordOn());
    refreshDragAction();

    const bool canEdit = workspace.canEditNotes();
    const bool canSelect = canEdit && !workspace.cursorFollows();
    const bool showsNotes = workspace.side() == PatternSide::notes;
    const auto isGliding = canSelect ? workspace.glideAtCursor() : std::nullopt;
    record.setEnabled(showsNotes);
    automation.setOn(!showsNotes);
    automation.setEnabled(canEdit);
    velocity.setVisible(showsNotes);
    velocity.setEnabled(canEdit);
    arm.setVisible(!showsNotes);
    arm.refresh();
    glide.setEnabled(isGliding.has_value());
    glide.setOn(isGliding.value_or(false));

    paste.setEnabled(canEdit && workspace.canPaste());
    for (auto* button : {&cut, &copy, &selectTrack, &selectAll})
        button->setEnabled(canSelect);
    if (message->isVisible())
        placeMessage(); // The side can be another one now.
}

/// What a hand has begun here was meant for the song that was in view before.
void ControlsArea::letGoOfSong()
{
    for (auto* number : {&tempo, &shuffle, &velocity})
        number->forgetInput();
    for (auto* button : {&slower, &faster})
        button->endPress();
}

/// Velocity is the one of another note now, so what the wheel does there is a step of its own.
void ControlsArea::showOtherNote()
{
    velocity.endRunOfWheel();
    refresh();
}

void ControlsArea::refreshDragAction()
{
    if (workspace.dragAction() == DragAction::move)
        dragAction.change(Icon::dragMoves, "Drag: Move", "Dragging moves notes and patterns",
                          "Press to make dragging copy them");
    else
        dragAction.change(Icon::dragCopies, "Drag: Copy", "Dragging copies notes and patterns",
                          "Press to make dragging move them");
}

void ControlsArea::messageToShow(const juce::String& text)
{
    message->say(text);
    placeMessage();
}

void ControlsArea::messageToTakeBack(const juce::String& text)
{
    message->takeBack(text);
}

/// In the first of these places that holds all of it, and never over Record, Volume or Tempo. On the back it can be
/// about Arm or Automation, so it leaves the upper row free, unless a panel lies over the lower one. A panel with a row
/// of its own there holds the message in that, or it would lie behind the panel.
void ControlsArea::placeMessage()
{
    const auto from = [](const juce::Component& first, const juce::Component& last) {
        return first.getBounds().withRight(last.getRight());
    };
    const bool isOnBack = workspace.side() == PatternSide::automation;
    auto* row = isOnBack ? context.panels.rowOverControls() : nullptr;
    auto& holder = row != nullptr ? *row : static_cast<juce::Component&>(*this);
    if (message->getParentComponent() != &holder)
        holder.addChildComponent(*message);
    const auto placesInRow = [&] {
        const auto all = row->getLocalBounds();
        return std::vector{all.withLeft(row->getLocalPoint(this, cut.getPosition()).x), all};
    };
    const auto places =
        row != nullptr ? placesInRow()
        : isOnBack && !context.panels.coversLowerRow()
            ? std::vector{from(shuffle, faster), from(cut, faster)}
            : std::vector{from(velocity, glide), from(velocity, automation), from(selectTrack, automation)};
    const auto fitting =
        std::ranges::find_if(places, [this](const auto& place) { return message->fitsIn(place.getWidth()); });
    message->setBounds(fitting != places.end() ? *fitting : places.back());
}

void ControlsArea::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

void ControlsArea::resized()
{
    constexpr int button = 60, tool = 56;
    constexpr int inBlock = 72; // For the word Automation. Slower and Faster are as wide as the two above them.
    constexpr int number = NumberControl::numberWidth + 115; // So all four sliders are equally long.
    auto area = getLocalBounds().reduced(look::size::gap, 6);
    mixer.setBounds(area.removeFromRight(93)); // As tall as both rows.
    const auto top = area.removeFromTop(look::size::touchTarget);
    const auto bottom = area.removeFromBottom(look::size::touchTarget);

    constexpr int leftOfCut = 29;
    constexpr int numbers = 281, block = 468, lastNumbers = 624; // Where these begin in both rows.
    placeRow(top, {{area.getX(), {{&record, button}, {&selectTrack, tool}, {&selectAll, tool}, {&dragAction, 77}}},
                   {numbers, {{&velocity, number}}},
                   {block, {{&glide, inBlock}, {&automation, inBlock}}},
                   {lastNumbers, {{&volume, number}}}});
    placeRow(bottom, {{leftOfCut, {{&cut, tool}, {&copy, tool}, {&paste, tool}, {&options, button}}},
                      {numbers, {{&shuffle, number}}},
                      {block, {{&slower, inBlock}, {&faster, inBlock}}},
                      {lastNumbers, {{&tempo, number}}}});
    arm.setBounds(velocity.getBounds());
    keysField->setBounds(bottom.withX(0).withWidth(leftOfCut));
    placeMessage();
}

} // namespace iconsequence
