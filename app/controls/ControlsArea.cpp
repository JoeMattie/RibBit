#include "ControlsArea.h"
#include "../options/OptionsArea.h"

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
        g.drawFittedText(text, getLocalBounds().reduced(besideText, 2), juce::Justification::centredLeft, 2);
    }

    /// Whether one line holds all of the text with its letters as wide as usual.
    bool fitsInOneLine(int width) const
    {
        return juce::GlyphArrangement::getStringWidth(look::font::body(), text) <=
               static_cast<float>(width - 2 * besideText);
    }

private:
    static constexpr int besideText = 12;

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
      volume(contextToUse),
      mixer(contextToUse),
      keysField(std::make_unique<KeysField>(contextToUse.panels)),
      message(std::make_unique<Message>())
{
    setTitle("Controls");
    setFocusContainerType(FocusContainerType::focusContainer);

    connectNumbers();
    connectRecord();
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
    connect(slower, [this] { workspace.change(setTempo(Tempo::clamped(tempo.value() - 1))); });
    connect(faster, [this] { workspace.change(setTempo(Tempo::clamped(tempo.value() + 1))); });
    slower.setRepeatSpeed(400, 60);
    faster.setRepeatSpeed(400, 60);
    tempo.onChange = [this](int value) { workspace.change(setTempo(Tempo::clamped(value)), tempo.heldSlider()); };
    shuffle.onChange = [this](int value) {
        workspace.change(setShuffle(Shuffle::clamped(value)), shuffle.heldSlider());
    };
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

void ControlsArea::connectRecord()
{
    record.setLampColour(look::colour::ribbitRed);
    connect(record, [this] { workspace.setRecordOn(!workspace.isRecordOn()); });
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

    const bool canEdit = !workspace.isHalfDone();
    const bool canSelect = canEdit && !workspace.cursorFollows();
    const bool showsNotes = workspace.side() == PatternSide::notes;
    const auto isGliding = canSelect ? workspace.glideAtCursor() : std::nullopt;
    record.setEnabled(showsNotes);
    velocity.setEnabled(canEdit && showsNotes);
    glide.setEnabled(isGliding.has_value());
    glide.setOn(isGliding.value_or(false));

    paste.setEnabled(canEdit && workspace.canPaste());
    for (auto* button : {&cut, &copy, &selectTrack, &selectAll})
        button->setEnabled(canSelect);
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

/// A short one, as after most Saves, leaves Tempo in reach. None ever covers Volume.
void ControlsArea::placeMessage()
{
    const auto upToGlide = velocity.getBounds().withRight(glide.getRight());
    const auto upToTempo = velocity.getBounds().withRight(tempo.getRight());
    message->setBounds(message->fitsInOneLine(upToGlide.getWidth()) ? upToGlide : upToTempo);
}

void ControlsArea::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

void ControlsArea::resized()
{
    constexpr int button = 60;
    constexpr int narrow = 48;
    auto area = getLocalBounds().reduced(look::size::gap, 6);
    mixer.setBounds(area.removeFromRight(93)); // As tall as both rows.
    const auto top = area.removeFromTop(look::size::touchTarget);
    const auto bottom = area.removeFromBottom(look::size::touchTarget);

    placeRow(top, {{2, {{&velocity, 240}, {&glide, button}}},
                   {317, {{&tempo, 200}}},
                   {540, {{&volume, 195}, {&record, button}}}});
    constexpr int leftOfCut = 29;
    keysField->setBounds(bottom.withX(0).withWidth(leftOfCut));
    placeRow(bottom, {{leftOfCut, {{&cut, 56}, {&copy, 56}, {&paste, 56}}},
                      {243, {{&shuffle, 164}, {&slower, narrow}, {&faster, narrow}}},
                      {539, {{&selectTrack, 56}, {&selectAll, 56}, {&dragAction, 76}, {&options, button}}}});
    placeMessage();
}

} // namespace iconsequence
