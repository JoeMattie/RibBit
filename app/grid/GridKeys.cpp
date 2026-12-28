#include "GridKeys.h"

namespace iconsequence::grid {

namespace {
void moveCursorToTrack(Workspace& workspace, int distance)
{
    if (workspace.isSelecting())
        return workspace.moveSecondCorner({.tracks = distance});
    auto cursor = workspace.cursor();
    cursor.track = juce::jlimit(0, trackCount - 1, cursor.track + distance);
    workspace.select(SlotRect::single(cursor));
}

/// As the button that does the same.
enum class Needs {
    nothing,
    grid,       ///< See Workspace::isGridCovered().
    chosenSlots ///< And the grid. See Workspace::cursorFollows().
};

bool isThere(Needs needs, const Workspace& workspace)
{
    if (needs == Needs::nothing)
        return true;
    return !workspace.isGridCovered() && (needs == Needs::grid || !workspace.cursorFollows());
}

struct Shortcut {
    juce::KeyPress key;
    void (*action)(Workspace&);
    Needs needs = Needs::nothing;
};

const std::vector<Shortcut>& shortcuts()
{
    using Key = juce::KeyPress;
    using Mods = juce::ModifierKeys;
    constexpr auto command = Mods::commandModifier; // Ctrl on Windows, Cmd on a Mac.
    static const std::vector<Shortcut> list{
        {Key{Key::leftKey}, [](Workspace& w) { w.stepBack(); }, Needs::chosenSlots},
        {Key{Key::rightKey}, [](Workspace& w) { w.stepForward(); }, Needs::chosenSlots},
        {Key{Key::upKey}, [](Workspace& w) { moveCursorToTrack(w, -1); }, Needs::grid},
        {Key{Key::downKey}, [](Workspace& w) { moveCursorToTrack(w, 1); }, Needs::grid},
        {Key{Key::deleteKey}, [](Workspace& w) { w.clear(); }, Needs::chosenSlots},
        {Key{Key::backspaceKey}, [](Workspace& w) { w.eraseToTheLeft(); }, Needs::chosenSlots},
        {Key{'x', command, 0}, [](Workspace& w) { w.cut(); }, Needs::chosenSlots},
        {Key{'c', command, 0}, [](Workspace& w) { w.copy(); }, Needs::chosenSlots},
        {Key{'v', command, 0}, [](Workspace& w) { w.paste(); }, Needs::grid},
        {Key{'a', command, 0}, [](Workspace& w) { w.selectAll(); }, Needs::chosenSlots},
        {Key{'z', command, 0}, [](Workspace& w) { w.undo(); }},
        {Key{'y', command, 0}, [](Workspace& w) { w.redo(); }},
        {Key{'z', command | Mods::shiftModifier, 0}, [](Workspace& w) { w.redo(); }},
    };
    return list;
}
} // namespace

bool isShortcut(const juce::KeyPress& key)
{
    return std::ranges::find(shortcuts(), key, &Shortcut::key) != shortcuts().end();
}

std::optional<SlotDistance> directionOfArrow(const juce::KeyPress& key)
{
    using Key = juce::KeyPress;
    if (key == Key{Key::upKey})
        return SlotDistance{.tracks = -1};
    if (key == Key{Key::downKey})
        return SlotDistance{.tracks = 1};
    if (key == Key{Key::leftKey})
        return SlotDistance{.steps = -1};
    if (key == Key{Key::rightKey})
        return SlotDistance{.steps = 1};
    return std::nullopt;
}

std::optional<SlotDistance> directionToCarry(const juce::KeyPress& key)
{
    const bool isShiftAlone = key.getModifiers() == juce::ModifierKeys{juce::ModifierKeys::shiftModifier};
    return isShiftAlone ? directionOfArrow(juce::KeyPress{key.getKeyCode()}) : std::nullopt;
}

bool handleKey(const juce::KeyPress& key, Workspace& workspace)
{
    for (const auto& shortcut : shortcuts())
        if (key == shortcut.key) {
            if (isThere(shortcut.needs, workspace))
                shortcut.action(workspace);
            return true;
        }
    return false;
}

} // namespace iconsequence::grid
