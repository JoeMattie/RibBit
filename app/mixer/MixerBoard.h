#pragma once

#include "GroupStrip.h"
#include "MasterStrip.h"
#include "TrackStrip.h"
#include "synth/mix/Mixer.h"

#include <map>

namespace iconsequence::mixer {

// The part of the mixer over the grid: the strips of all tracks, of each four of them together and of Master, with the
// names of the places of the rack beside the sends. An outline runs around each four tracks and their strip together,
// and is as wide as that strip behind it. The picture of one effect can take the place of the sends to all
// others, and of the effects of Master and of each four tracks. All FX, above the fader of Master, is the way back from
// it.
class MixerBoard final : public juce::Component {
public:
    MixerBoard();

    void show(const Song&);
    // As long as no track has an amount for an effect, each box of its row says 0%, to show where to drag. This takes the
    // song itself, without what automation has made of it. An amount in any automation note counts too, or the row would
    // come and go while the song plays. Call it before show().
    void findUsedPlaces(const Song&);
    void showMeters(const MeterPlaces&);
    void showPicture(juce::Component&, int place); // Of the effect in this place, which counts as in PlaceOfEffect.h.
    void showAllSends(); // Takes the picture away.
    bool hasFocusAtPicture() const;
    std::function<void()> onWayBack = [] {}; // All FX was pressed.
    void forgetInput();                      // For another song, which a drag or a half typed number was not meant for.

    // Whether the names of the places lead to their effects. They need to only while not all of these are in view.
    void linkNames(bool);
    // Of any rack, by its name beside the sends or by its place above a fader. Empty where no place is in view.
    std::optional<int> placeAt(juce::Point<int>);
    void showDrag(const DraggedEffect*); // Null when it is over.
    std::optional<int> nameWithFocus() const; // Its place, from 0.
    void showRack(Rack); // The column whose effects stand on the shelf gets a frame. FX 1 to 8 have none.
    std::function<void(int place)> onShowEffect = [](int) {}; // Of any rack.
    std::function<void(Rack)> onChooseRack = [](Rack) {}; // By the name of its strip. Also the one that is shown.

    const juce::OwnedArray<TrackStrip>& strips() const { return tracks; }
    const juce::OwnedArray<GroupStrip>& groupStrips() const { return groups; } // From the top row of patterns down.
    MasterStrip& masterStrip() { return master; }
    PlacesOfChain* placesOf(Rack); // Above the fader. Null for FX 1 to 8.

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;

private:
    // Lies over a name that the board or a strip draws.
    class NameLink final : public juce::Button {
    public:
        // Nothing is drawn in the margins, but they can be pressed.
        NameLink(const juce::String& name, const juce::String& whatItDoes, juce::BorderSize<int> marginsToUse);
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

    private:
        const juce::BorderSize<int> margins;
    };

    void addLinkOfStrip(Rack);
    void showWhereToDrag();
    int topOfOutlines() const; // Below a picture, they begin with the names of the tracks.
    int topOfName(int place) const;
    juce::Rectangle<int> areaOfName(int place) const;
    bool isNameShown(int place) const { return picture == nullptr || place == placeOfPicture; }
    void drawName(juce::Graphics&, int place) const;
    const VolumeControl* stripOf(Rack) const; // Null for FX 1 to 8.
    juce::Rectangle<int> frame() const; // Empty for FX 1 to 8.
    void drawOutline(juce::Graphics&, int row) const;
    void placeLinks();

    juce::OwnedArray<TrackStrip> tracks;
    juce::OwnedArray<GroupStrip> groups;
    juce::OwnedArray<NameLink> links;
    std::map<Rack, NameLink> stripLinks;
    bool areNamesLinks = false;
    Rack shownRack = Rack::tracks;
    juce::TextButton wayBack;
    MasterStrip master;
    EffectPlaces shownEffects;
    std::array<bool, effectPlaceCount> isPlaceUsed{};
    juce::Component* picture = nullptr;
    int placeOfPicture = 0;
    std::optional<DraggedEffect> dragged;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixerBoard)
};

} // namespace iconsequence::mixer
