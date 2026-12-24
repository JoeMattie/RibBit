#include "Arranger.h"
#include "Places.h"

#include "core/edit/SongCommands.h"

namespace iconsequence::songs {

namespace {
Error cannot(const char* reason)
{
    return {ErrorKind::refused, reason};
}

juce::String wordsOf(const Error& error)
{
    return juce::String::fromUTF8(error.message.c_str());
}

std::vector<PatternId> idsOf(const std::vector<Pattern>& patterns)
{
    std::vector<PatternId> ids(patterns.size());
    std::ranges::transform(patterns, ids.begin(), &Pattern::id);
    return ids;
}

int sizeOf(const PlaceRange& range)
{
    return range.last - range.first + 1;
}

PatternId neighbour(PatternId pattern, int distance)
{
    return PatternId{static_cast<std::uint32_t>(static_cast<int>(pattern) + distance)};
}
} // namespace

Arranger::Arranger(AppContext& context) : editor(context.editor), workspace(context.workspace) {}

std::optional<juce::String> Arranger::whyNot(Action action) const
{
    if (action == Action::copyGroup)
        return workspace.group() ? std::nullopt : std::optional<juce::String>("Select a group first.");
    const auto planned = plan(action);
    if (!planned)
        return wordsOf(planned.error());
    const auto allowed = editor.check(planned.value().command);
    return allowed ? std::nullopt : std::optional(wordsOf(allowed.error()));
}

void Arranger::perform(Action action, HeldSlider heldButton)
{
    if (action == Action::copyGroup)
        return rememberGroup();
    if (const auto planned = plan(action))
        carryOut(planned.value(), heldButton);
    else
        workspace.say(wordsOf(planned.error()));
}

void Arranger::rememberGroup()
{
    const auto group = workspace.group();
    if (!group)
        return;
    copied = copyPositions(editor.song(), group->first, sizeOf(*group));
}

void Arranger::move(int from, int to)
{
    const auto group = workspace.group();
    const int shown = workspace.shownOrderIndex().value_or(from);
    if (!carryOut({.command = moveInOrder(from, to), .shownPlace = placeAfterMove(shown, from, to)}))
        return;

    // Dropped right beside its group, a position has left it. The Workspace cannot tell that from its neighbour
    // being dragged in.
    if (group && sizeOf(*group) > 1 && contains(*group, from) && !contains(*group, to))
        workspace.setGroup(to < from ? PlaceRange{group->first + 1, group->last}
                                     : PlaceRange{group->first, group->last - 1});
}

void Arranger::songChanged()
{
    // Nothing says that another song was opened. An empty history is the only sign of it.
    if (!editor.canUndo() && !editor.canRedo())
        copied.clear();
}

Result<Arranger::Plan> Arranger::plan(Action action) const
{
    const auto group = workspace.group();
    if (action == Action::remove && group)
        return planToRemove(*group);
    if ((action == Action::pasteClones || action == Action::pasteRepeats) && copied.empty())
        return cannot("Nothing is copied yet. Select a group and press Copy first.");

    const auto shown = workspace.shownOrderIndex();
    if (!shown)
        return cannot("The pattern on screen is not in the song. Tap a position first.");
    const auto pattern = workspace.shownPatternId();
    const int next = *shown + 1;
    const auto playHere = [&](PatternId other) { return Plan{setInOrder(*shown, other), *shown}; };

    switch (action) {
    case Action::addNew:
        return planToAdd(addPattern(next), next, 1);
    case Action::clone:
        return planToAdd(copyPattern(pattern, next), next, 1);
    case Action::repeat:
        return planToAdd(insertInOrder(next, pattern), next, 1);
    case Action::remove:
        return planToRemove({*shown, *shown});
    case Action::numberDown:
        return playHere(neighbour(pattern, -1));
    case Action::numberUp:
        return playHere(neighbour(pattern, 1));
    case Action::pasteClones:
        return planToAdd(pasteAsCopies(copied, next), next, static_cast<int>(copied.size()));
    case Action::pasteRepeats:
        return planToAdd(insertGroupInOrder(next, idsOf(copied)), next, static_cast<int>(copied.size()));
    case Action::copyGroup:
        break;
    }
    return cannot("This does not change the song.");
}

// The last of the new positions is shown, so that pressing the button again carries on from there.
Arranger::Plan Arranger::planToAdd(Command command, int place, int count) const
{
    return {.command = std::move(command), .shownPlace = place + count - 1};
}

// The next position moves into view, or the one before when there is no next one.
Arranger::Plan Arranger::planToRemove(const PlaceRange& range) const
{
    const int count = sizeOf(range);
    const int shown = workspace.shownOrderIndex().value_or(range.first);
    const int shifted = shown - std::clamp(shown - range.first, 0, count);
    const int lastPlace = static_cast<int>(editor.song().order.size()) - count - 1;
    return {.command = removeFromOrder(range.first, count), .shownPlace = std::min(shifted, lastPlace)};
}

bool Arranger::carryOut(const Plan& planned, HeldSlider heldButton)
{
    if (!workspace.change(planned.command, heldButton))
        return false; // The Workspace has said why.
    workspace.showPattern(editor.song().order.at(static_cast<size_t>(planned.shownPlace)), planned.shownPlace);
    return true;
}

} // namespace iconsequence::songs
