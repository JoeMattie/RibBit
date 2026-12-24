#include "SongPlaces.h"

namespace iconsequence::songs {

SongPlaces::SongPlaces(AppContext& context)
    : editor(context.editor), engine(context.engine), workspace(context.workspace)
{
}

void SongPlaces::goToPlace(int place)
{
    if (const auto chosen = group(); chosen && !chosen->contains(place))
        setGroup(std::nullopt);
    if (workspace.isPlaying())
        jumpTo(place);
    workspace.showPattern(editor.song().order.at(static_cast<size_t>(place)), place);
}

std::optional<PlaceRange> SongPlaces::looped() const
{
    constexpr bool engineLoopsGroups = false;
    if (!workspace.isLooping())
        return std::nullopt;
    if (const auto places = group(); places && engineLoopsGroups)
        return places;
    const auto place = workspace.isPlaying() ? playingPlace() : workspace.shownOrderIndex();
    return place ? std::optional(PlaceRange{*place, *place}) : std::nullopt;
}

std::optional<int> SongPlaces::playingPlace() const
{
    const auto playhead = workspace.playhead();
    const auto& order = editor.song().order;
    if (!workspace.isPlaying() || !playhead.orderIndex || *playhead.orderIndex >= std::ssize(order))
        return std::nullopt;
    // The order may have changed a moment ago. The engine finds the place again at its next step.
    const bool isStillThere = order[static_cast<size_t>(*playhead.orderIndex)] == playhead.pattern;
    return isStillThere ? playhead.orderIndex : std::nullopt;
}

// Which step comes next, and what plays when the pattern has no such step, are questions for the core.
void SongPlaces::jumpTo(int place) const
{
    const auto& song = editor.song();
    const PlayPosition samePlace{.pattern = song.order.at(static_cast<size_t>(place)),
                                 .orderIndex = place,
                                 .step = engine.playhead().position.step + 1};
    auto fromItsStart = samePlace;
    fromItsStart.step = 0;
    const auto target = canPlay(song, samePlace)
                            ? samePlace
                            : firstPlayable(song, fromItsStart, {.loopPattern = workspace.isLooping()});
    if (target)
        engine.jumpTo(*target);
}

} // namespace iconsequence::songs
