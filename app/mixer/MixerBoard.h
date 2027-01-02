#pragma once

#include "GroupStrip.h"
#include "MasterStrip.h"
#include "TrackStrip.h"
#include "synth/mix/Mixer.h"

#include <map>

namespace iconsequence::mixer {

// The part of the mixer over the grid: the strips of all tracks, of each four of them together and of Master, with FX 1
// to 8 beside the sends. An outline runs around each four tracks and their strip together, and is as wide as that strip
// behind it. The picture of one effect can take the place of the sends to all others, and of the effects of Master and
// of each four tracks. All FX, above the fader of Master, is the way back from it.
//
// Each rack has a column: FX 1 to 8 at the left end, each other one its strip. All six work alike. A place leads to its
// effect or to the list of effects. The heading, and all that is free in the column, lead to the rack.
class MixerBoard final : public juce::Component {
public:
    MixerBoard();

    void show(const Song&);
    // As long as no track has an amount for an effect, each box of its row says 0%, to show where to drag. This takes the
    // song itself, without what automation has made of it. An amount in any automation note counts too, or the row would
    // come and go while the song plays. Call it before show().
    void findUsedPlaces(const Song&);
    void showMeters(const MeterPlaces&);
    void showPicture(juce::Component&, std::optional<int> place); // No effect place for the automation graph.
    void setLayout(MixerLayout);
    bool isCompact() const { return shown == MixerLayout::faders; }
    bool displayOnly() const { return shown == MixerLayout::display; }
    void showAllSends(); // Takes the picture away.
    bool hasFocusAtPicture() const;
    std::function<void()> onWayBack = [] {}; // All FX was pressed.
    void forgetInput(); // For another song, which a drag or a half typed number was not meant for.

    std::optional<int> placeAt(juce::Point<int>); // Of any rack. Empty where no place is in view.
    void showDrag(const DraggedEffect*);          // Null when it is over.
    bool hasFocusAtPlaces();
    void showRack(Rack); // The column whose effects stand on the shelf gets a frame.
    std::function<void(int place)> onShowEffect = [](int) {}; // Of any rack.
    std::function<void(Rack)> onChooseRack = [](Rack) {}; // By its column. Also the one that is shown.

    const juce::OwnedArray<TrackStrip>& strips() const { return tracks; }
    const juce::OwnedArray<GroupStrip>& groupStrips() const { return groups; } // From the top row of patterns down.
    MasterStrip& masterStrip() { return master; }
    PlacesOfChain& placesOf(Rack);

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override; // Also on the strips themselves, beside all that they hold.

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

    bool showsGraph() const { return picture && !placeOfPicture; }
    bool pictureAlone() const { return displayOnly() && picture != nullptr; }
    void showParts();
    void addColumn(Rack);
    void showWhereToDrag();
    int topOfOutlines() const; // Below a picture, they begin with the names of the tracks.
    VolumeControl* stripOf(Rack); // Null for FX 1 to 8.
    juce::Rectangle<int> columnOf(Rack); // As high as the outlines.
    juce::Rectangle<int> headingOf(Rack);
    // Of its effect, in the column of FX 1 to 8. Empty for one of these, because its place stands there itself.
    juce::Rectangle<int> nameBesidePicture() const;
    std::optional<Rack> rackAt(juce::Point<int>);
    void drawOutline(juce::Graphics&, int row) const;
    void paintFaderLights(juce::Graphics&);
    void drawDecks(juce::Graphics&) const;
    void paintLightOf(PlacesOfChain&, juce::Graphics&);
    void paintSwitchLightOf(SwitchedStrip&, juce::Graphics&);
    void placeHeadings();

    juce::OwnedArray<TrackStrip> tracks;
    juce::OwnedArray<GroupStrip> groups;
    std::map<Rack, NameLink> headings;
    Rack shownRack = Rack::tracks;
    juce::TextButton wayBack;
    PlacesOfChain besideSends{Rack::tracks};
    MasterStrip master;
    EffectPlaces shownEffects;
    std::array<bool, effectPlaceCount> isPlaceUsed{};
    juce::Component* picture = nullptr;
    MixerLayout shown = MixerLayout::full;
    std::optional<int> placeOfPicture;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixerBoard)
};

} // namespace iconsequence::mixer
