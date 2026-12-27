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

struct Shortcut {
    juce::KeyPress key;
    void (*action)(Workspace&);
    bool needsChosenSlots = false; ///< As its button does, see Workspace::cursorFollows().
};

const std::vector<Shortcut>& shortcuts()
{
    using Key = juce::KeyPress;
    using Mods = juce::ModifierKeys;
    constexpr auto command = Mods::commandModifier; // Ctrl on Windows, Cmd on a Mac.
    static const std::vector<Shortcut> list{
        {Key{Key::leftKey}, [](Workspace& w) { w.stepBack(); }, true},
        {Key{Key::rightKey}, [](Workspace& w) { w.stepForward(); }, true},
        {Key{Key::upKey}, [](Workspace& w) { moveCursorToTrack(w, -1); }},
        {Key{Key::downKey}, [](Workspace& w) { moveCursorToTrack(w, 1); }},
        {Key{Key::deleteKey}, [](Workspace& w) { w.clear(); }, true},
        {Key{Key::backspaceKey}, [](Workspace& w) { w.eraseToTheLeft(); }, true},
        {Key{'x', command, 0}, [](Workspace& w) { w.cut(); }, true},
        {Key{'c', command, 0}, [](Workspace& w) { w.copy(); }, true},
        {Key{'v', command, 0}, [](Workspace& w) { w.paste(); }},
        {Key{'a', command, 0}, [](Workspace& w) { w.selectAll(); }, true},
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
            if (!shortcut.needsChosenSlots || !workspace.cursorFollows())
                shortcut.action(workspace);
            return true;
        }
    return false;
}

} // namespace iconsequence::grid
