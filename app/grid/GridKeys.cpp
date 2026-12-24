#include "GridKeys.h"

namespace iconsequence::grid {

namespace {
void moveCursorToTrack(Workspace& workspace, int distance)
{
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
        {Key{Key::backspaceKey}, [](Workspace& w) { w.clear(); }},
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

bool handleKey(const juce::KeyPress& key, Workspace& workspace)
{
    for (const auto& shortcut : shortcuts())
        if (key == shortcut.key) {
            shortcut.action(workspace);
            return true;
        }
    return false;
}

bool isStepKey(const juce::KeyPress& key)
{
    return key == juce::KeyPress{juce::KeyPress::leftKey} || key == juce::KeyPress{juce::KeyPress::rightKey};
}

bool isStepKeyDown()
{
    return juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::leftKey) ||
           juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::rightKey);
}

} // namespace iconsequence::grid
