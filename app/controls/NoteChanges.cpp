#include "NoteChanges.h"

namespace iconsequence {

namespace {
constexpr int besideText = 10, titleHeight = 24, rowHeight = 29, removeWidth = 38;
} // namespace

class NoteChanges::Row final : public juce::Component, public juce::SettableTooltipClient {
public:
    Row(const ChangeText& change, std::function<void()> takeOut) : text(change)
    {
        const auto words = inOneLine(text);
        setTitle(words);
        setTooltip(words); // All of it, also when the name is too long for the row.
        remove.setTitle("Take out " + text.control);
        remove.setTooltip("Takes this out of the note. The control stays then as it was");
        remove.setMouseClickGrabsKeyboardFocus(false);
        remove.onClick = std::move(takeOut);
        if (text.name)
            addAndMakeVisible(remove);
    }

    void paint(juce::Graphics& g) override
    {
        auto area = getLocalBounds().withTrimmedLeft(besideText).withTrimmedRight(removeWidth + 6);
        g.setFont(look::font::body());
        const auto widthOfValue = juce::GlyphArrangement::getStringWidthInt(look::font::body(), text.value);
        g.setColour(text.remark.isEmpty() ? look::colour::active : look::colour::textQuiet);
        g.drawText(text.value, area.removeFromRight(juce::jmin(widthOfValue + 2, area.getWidth() / 2)),
                   juce::Justification::centredRight);
        g.setColour(look::colour::text);
        g.drawFittedText(text.control, area.withTrimmedRight(6), juce::Justification::centredLeft, 1);
    }

    void resized() override { remove.setBounds(getLocalBounds().removeFromRight(removeWidth).reduced(0, 1)); }

private:
    ChangeText text;
    juce::TextButton remove{juce::String::charToString(0x00d7)}; // A multiplication sign.
};

NoteChanges::NoteChanges(Workspace& workspaceToUse) : workspace(workspaceToUse)
{
    setTitle("This note changes");
    setFocusContainerType(FocusContainerType::focusContainer);
    viewport.setViewedComponent(&list, false);
    viewport.setScrollBarsShown(true, false);
    viewport.setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::nonHover);
    addAndMakeVisible(viewport);
    refresh();
}

/// Nothing but the changes of the note decides about the rows, so that a drag of a control does not take away a button
/// that somebody presses.
void NoteChanges::refresh()
{
    const auto contents = workspace.shownContents(workspace.cursor());
    const auto* found = std::get_if<AutomationNote>(&contents);
    const auto now = found ? std::optional(*found) : std::nullopt;
    auto words = textOf(now ? now->changes : ControlChanges{}, workspace.songWithNote());
    const bool isOther = now != note || words != changes;
    note = now;
    changes = std::move(words);
    if (std::exchange(shownHint, hint()) != shownHint || isOther)
        repaint();
    if (!isOther)
        return;
    rows.clear();
    for (const auto& change : changes) {
        // A moment later, because the row that is pressed goes away.
        auto takeOut = [safe = SafePointer{this}, name = change.name] {
            juce::MessageManager::callAsync([safe, name] {
                if (safe != nullptr && name && !safe->workspace.isDragging())
                    safe->workspace.takeOutOfNoteAtCursor(*name);
            });
        };
        list.addAndMakeVisible(rows.add(new Row(change, std::move(takeOut))));
    }
    placeRows();
}

juce::String NoteChanges::hint() const
{
    if (!note)
        return "Tap a slot and press Add note. An automation note changes the sound when the song gets there.";
    if (!note->changes.empty())
        return {};
    if (workspace.isArmed())
        return "Nothing yet. Move any control, such as Cutoff or a track's volume. Only that goes into the note.";
    return "Nothing yet. Press Arm this note, and then move any control.";
}

void NoteChanges::paint(juce::Graphics& g)
{
    g.setColour(look::colour::page);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), look::size::corner);
    auto area = getLocalBounds().reduced(besideText, 4);
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    g.drawText(note ? "This note changes" : "Automation", area.removeFromTop(titleHeight - 4),
               juce::Justification::centredLeft);
    g.setColour(look::colour::text);
    g.setFont(look::font::body());
    constexpr int mostLines = 4;
    g.drawFittedText(shownHint, area, juce::Justification::topLeft, mostLines);
}

void NoteChanges::resized()
{
    viewport.setBounds(getLocalBounds().withTrimmedTop(titleHeight).withTrimmedBottom(2));
    placeRows();
}

void NoteChanges::placeRows()
{
    viewport.setVisible(!rows.isEmpty());
    const int height = rowHeight * rows.size();
    const int width = viewport.getWidth() - (height > viewport.getHeight() ? viewport.getScrollBarThickness() : 0);
    list.setSize(width, height);
    for (int index = 0; index < rows.size(); ++index)
        rows[index]->setBounds(0, index * rowHeight, width, rowHeight);
}

} // namespace iconsequence
