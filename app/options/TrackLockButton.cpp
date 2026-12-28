#include "TrackLockButton.h"
#include "../files/Question.h"
#include "core/edit/TrackLockCommands.h"

#include <algorithm>
#include <cstddef>
#include <set>

namespace iconsequence {

namespace {

bool hasNotes(const Song& song)
{
    return std::ranges::any_of(song.patterns, [](const Pattern& pattern) {
        return std::ranges::any_of(pattern.slots, [](const auto& track) {
            return std::ranges::any_of(track, [](const Slot& slot) { return std::holds_alternative<Note>(slot); });
        });
    });
}

/// Not all patterns, because a copy can take the number of an empty one that stands nowhere.
std::size_t countInOrder(const Song& song)
{
    std::set<PatternId> found;
    for (const Column& column : song.order)
        for (const auto& pattern : column.patterns)
            if (pattern)
                found.insert(*pattern);
    return found.size();
}

void switchOn(Workspace& workspace)
{
    workspace.change(switchTrackLockOn(makeNewSong().instruments.front()));
}

void switchOff(Workspace& workspace, const Editor& editor)
{
    const auto before = countInOrder(editor.song());
    if (!workspace.change(switchTrackLockOff()))
        return;
    if (const auto copies = static_cast<int>(countInOrder(editor.song()) - before); copies > 0)
        workspace.say(juce::String{copies} + (copies == 1 ? " pattern was" : " patterns were") +
                      " copied, so that each row keeps its instruments.");
}

} // namespace

TrackLockButton::TrackLockButton(AppContext& context)
    : ToolButton(Icon::trackLock, "Instrument Track Lock Mode", "Instrument Track Lock Mode",
                 "Track 1 plays instrument 1, track 2 instrument 2, and so on up to 16. Saved with the song"),
      editor(context.editor),
      songChanges(context.songChanges)
{
    // A question closes the drawer, and this button with it. So nothing here uses the button.
    onClick = unlessDragging(context.workspace, [&workspace = context.workspace, &song = editor, &desk = context.desk] {
        if (song.song().trackLock)
            return switchOff(workspace, song);
        if (!hasNotes(song.song()))
            return switchOn(workspace);
        desk.askAboutSong(questions::switchTrackLockOn(notesThatTrackLockChanges(song.song())),
                          {[&workspace] { switchOn(workspace); }});
    });
    songChanges.addChangeListener(this);
    setOn(editor.song().trackLock);
}

TrackLockButton::~TrackLockButton()
{
    songChanges.removeChangeListener(this);
}

void TrackLockButton::changeListenerCallback(juce::ChangeBroadcaster*)
{
    setOn(editor.song().trackLock);
}

} // namespace iconsequence
