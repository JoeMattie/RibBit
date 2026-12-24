// STUB: Workspace will get goToPlace, group, setGroup and say under these names, and the engine will get
// LiveEngine::jumpToPlace and a loop over a group. Then this class goes, and its users take the Workspace.
// Missing until then: Loop repeats one pattern, even when a group is selected.
#pragma once

#include "../controls/Workspace.h"
#include "Places.h"

namespace iconsequence {
struct AppContext;
}

namespace iconsequence::songs {

// The part of the song strip's state that playback needs to know about.
class SongPlaces final {
public:
    explicit SongPlaces(AppContext&);

    // A position was tapped: shows its pattern. While playing, playback moves there when the step now playing
    // ends, and keeps its place in the pattern. Ends the group, unless the position lies in it.
    void goToPlace(int place);

    // The selected group. It follows its positions when the order changes.
    std::optional<PlaceRange> group() const { return selected.in(editor.song().order); }
    void setGroup(std::optional<PlaceRange> places) { selected = {places, editor.song().order}; }

    // The places that Loop repeats. Empty when it is off.
    std::optional<PlaceRange> looped() const;

    // The place that is heard now. Empty when nothing plays, or when what plays is no longer in the song.
    std::optional<int> playingPlace() const;

    // Tells the person why something did not happen.
    void say(const juce::String& message) const { onMessage(message); }
    std::function<void(const juce::String&)> onMessage = [](const juce::String&) {};

private:
    void jumpTo(int place) const;

    Editor& editor;
    LiveEngine& engine;
    Workspace& workspace;

    FollowedPlaces selected;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongPlaces)
};

} // namespace iconsequence::songs
