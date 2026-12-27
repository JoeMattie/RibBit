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
};

const std::vector<Shortcut>& shortcuts()
{
    using Key = juce::KeyPress;
    using Mods = juce::ModifierKeys;
    constexpr auto command = Mods::commandModifier; // Ctrl on Windows, Cmd on a Mac.
    static const std::vector<Shortcut> list{
        {Key{Key::leftKey}, [](Workspace& w) { w.stepBack(); }},
        {Key{Key::rightKey}, [](Workspace& w) { w.stepForward(); }},
        {Key{Key::upKey}, [](Workspace& w) { moveCursorToTrack(w, -1); }},
        {Key{Key::downKey}, [](Workspace& w) { moveCursorToTrack(w, 1); }},
        {Key{Key::deleteKey}, [](Workspace& w) { w.clear(); }},
        {Key{Key::backspaceKey}, [](Workspace& w) { w.eraseToTheLeft(); }},
        {Key{'x', command, 0}, [](Workspace& w) { w.cut(); }},
        {Key{'c', command, 0}, [](Workspace& w) { w.copy(); }},
        {Key{'v', command, 0}, [](Workspace& w) { w.paste(); }},
        {Key{'a', command, 0}, [](Workspace& w) { w.selectAll(); }},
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

bool isArrow(const juce::KeyPress& key)
{
    using Key = juce::KeyPress;
    return key == Key{Key::leftKey} || key == Key{Key::rightKey} || key == Key{Key::upKey} || key == Key{Key::downKey};
}

std::optional<SlotDistance> carryDirectionOf(const juce::KeyPress& key)
{
    using Key = juce::KeyPress;
    const auto isWithShift = [&key](int arrow) { return key == Key{arrow, juce::ModifierKeys::shiftModifier, 0}; };
    if (isWithShift(Key::leftKey))
        return SlotDistance{.steps = -1};
    if (isWithShift(Key::rightKey))
        return SlotDistance{.steps = 1};
    if (isWithShift(Key::upKey))
        return SlotDistance{.tracks = -1};
    if (isWithShift(Key::downKey))
        return SlotDistance{.tracks = 1};
    return std::nullopt;
}

bool handleKey(const juce::KeyPress& key, Workspace& workspace)
{
    for (const auto& shortcut : shortcuts())
        if (key == shortcut.key) {
            shortcut.action(workspace);
            return true;
        }
    return false;
}

} // namespace iconsequence::grid
