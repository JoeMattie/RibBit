#include "MixerBoard.h"
#include "../look/SilentTrackText.h"
#include "EffectSettings.h"

namespace iconsequence::mixer {

namespace {
constexpr int namesWidth = 72;
constexpr int spaceForNames = namesWidth + VolumeControl::besideStrip; // The first strip begins a little later.
constexpr int spaceUnderPicture = 4;
constexpr float shadeOfGroups = 0.6f; // From the ground of a panel to that of a button.

// Beside the sends. While automation moves the settings of an effect, its name stays as it is.
bool haveSameName(const Effect& one, const Effect& other)
{
    return kindOf(one) == kindOf(other) && isSwitchedOn(one) == isSwitchedOn(other);
}

// Empty for a control that is not the amount of a track.
std::optional<int> placeSentTo(const std::string& control)
{
    // A song can have very many automation notes, and only a few names are worth taking apart.
    if (!control.starts_with("track.") && !control.starts_with("own_track."))
        return {};
    const auto name = ControlName::from(control);
    return name ? placeOfSend(name->setting) : std::nullopt;
}
} // namespace

MixerBoard::NameLink::NameLink(int place) : Button(nameOfPlace(place))
{
    setTitle("Show " + getName());
    setTooltip("Shows the settings of " + getName() + ".");
    setMouseClickGrabsKeyboardFocus(false);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void MixerBoard::NameLink::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    const auto area = getLocalBounds().toFloat().withTrimmedRight(3);
    if (isHovered || isPressed) {
        g.setColour(look::colour::text.withAlpha(isPressed ? 0.2f : 0.1f));
        g.fillRoundedRectangle(area, look::size::corner / 2);
    }
    if (hasKeyboardFocus(false)) {
        g.setColour(look::colour::focus);
        g.drawRoundedRectangle(area.reduced(look::size::focusRing / 2), look::size::corner / 2, look::size::focusRing);
    }
}

MixerBoard::MixerBoard()
{
    setTitle("Mixer");
    setFocusContainerType(FocusContainerType::focusContainer);
    for (int number = 1; number <= trackCount; ++number)
        addAndMakeVisible(tracks.add(new TrackStrip(number)));
    for (int row = 0; row < rowCount; ++row)
        addAndMakeVisible(groups.add(new GroupStrip(row)));
    for (int place = 0; place < effectPlaceCount; ++place) {
        auto* link = links.add(new NameLink(place));
        link->onClick = [this, place] { onShowEffect(place); };
        addChildComponent(link);
    }
    master.explain("Volume of the song, also in exports");
    addAndMakeVisible(master);
    for (const auto rack : allRacks)
        if (auto* places = placesOf(rack))
            places->onShowEffect = [this](int place) { onShowEffect(place); };
    wayBack.setButtonText(juce::String::charToString(0x2039) + "  All FX"); // As on the page of a skin.
    wayBack.setTitle("Back to all effects");
    wayBack.setTooltip("Shows the sends to all effects again.");
    wayBack.setMouseClickGrabsKeyboardFocus(false);
    look::setSmallWords(wayBack);
    wayBack.onClick = [this] { onWayBack(); };
    addChildComponent(wayBack);
}

void MixerBoard::show(const Song& song)
{
    for (int track = 0; track < tracks.size(); ++track) {
        tracks[track]->show(song.tracks[static_cast<size_t>(track)], look::whySilent(song, track));
        tracks[track]->showEffects(song.effects);
    }
    for (int row = 0; row < groups.size(); ++row)
        groups[row]->show(song.trackGroups[static_cast<size_t>(row)]);
    master.show(song.masterVolume);
    master.effects().show(song.masterEffects);
    const auto effectsBefore = std::exchange(shownEffects, song.effects);
    if (!std::ranges::equal(effectsBefore, shownEffects, haveSameName))
        repaint(getLocalBounds().removeFromLeft(spaceForNames));
    showWhereToDrag();
}

void MixerBoard::findUsedPlaces(const Song& song)
{
    isPlaceUsed = {};
    for (const auto& track : song.tracks)
        for (size_t place = 0; place < isPlaceUsed.size(); ++place)
            isPlaceUsed[place] |= track.sends[place].value() > 0;
    for (const auto& pattern : song.patterns)
        for (const auto& [slot, note] : pattern.automation)
            for (const auto& [control, value] : note.changes)
                if (const auto* amount = std::get_if<double>(&value); amount != nullptr && *amount > 0)
                    if (const auto place = placeSentTo(control))
                        isPlaceUsed[static_cast<size_t>(*place)] = true;
}

void MixerBoard::showWhereToDrag()
{
    for (int place = 0; place < effectPlaceCount; ++place) {
        const auto index = static_cast<size_t>(place);
        // What an automation note has made of a control goes on for a while after somebody has deleted the note.
        const auto hasAmount = [place](const auto* track) { return track->sendBoxes()[place]->amount() > 0; };
        const bool isUsed = isPlaceUsed[index] || std::any_of(tracks.begin(), tracks.end(), hasAmount);
        for (auto* track : tracks)
            track->sendBoxes()[place]->showZero(isSwitchedOn(shownEffects[index]) && !isUsed);
    }
}

void MixerBoard::showMeters(const MeterPlaces& places)
{
    for (int track = 0; track < tracks.size(); ++track)
        tracks[track]->showLevel(places.tracks[static_cast<size_t>(track)]);
    for (int row = 0; row < groups.size(); ++row)
        groups[row]->showLevel(places.groups[static_cast<size_t>(row)]);
    master.showLevel(places.master);
}

void MixerBoard::showPicture(juce::Component& pictureToShow, int place)
{
    picture = &pictureToShow;
    placeOfPicture = place;
    addAndMakeVisible(picture);
    wayBack.setVisible(true);
    for (auto* track : tracks)
        track->showOnlySendTo(place);
    for (auto* group : groups)
        group->showPlaces(false);
    master.showPlaces(false);
    resized();
    repaint();
}

void MixerBoard::showAllSends()
{
    removeChildComponent(std::exchange(picture, nullptr));
    wayBack.setVisible(false);
    for (auto* track : tracks)
        track->showOnlySendTo({});
    for (auto* group : groups)
        group->showPlaces(true);
    master.showPlaces(true);
    placeLinks();
    repaint();
}

bool MixerBoard::hasFocusAtPicture() const
{
    return wayBack.hasKeyboardFocus(false) || (picture != nullptr && picture->hasKeyboardFocus(true));
}

std::optional<int> MixerBoard::nameWithFocus() const
{
    for (int place = 0; place < links.size(); ++place)
        if (links[place]->hasKeyboardFocus(false))
            return place;
    return {};
}

void MixerBoard::linkNames(bool areLinks)
{
    areNamesLinks = areLinks;
    placeLinks();
}

void MixerBoard::showRack(Rack rack)
{
    if (rack == shownRack)
        return;
    repaint(frame());
    shownRack = rack;
    repaint(frame());
}

/// In the units that a strip leaves free on both sides. Under a picture, around what is left of the strip.
juce::Rectangle<int> MixerBoard::frame() const
{
    if (shownRack == Rack::tracks)
        return {};
    const int top = picture != nullptr ? TrackStrip::aboveOnlySend : 0;
    const auto row = rowOfGroup(shownRack);
    return (row ? groups[*row]->getBounds() : master.getBounds()).withTop(top);
}

PlacesOfChain* MixerBoard::placesOf(Rack rack)
{
    if (const auto row = rowOfGroup(rack))
        return &groups[*row]->effects();
    return rack == Rack::master ? &master.effects() : nullptr;
}

// Beside a picture stands only the name of its effect.
int MixerBoard::topOfName(int place) const
{
    return TrackStrip::aboveSends + (picture != nullptr ? TrackStrip::aboveOnlySend : place * TrackStrip::sendStep);
}

void MixerBoard::placeLinks()
{
    for (int place = 0; place < links.size(); ++place) {
        links[place]->setVisible(areNamesLinks && (picture == nullptr || place == placeOfPicture));
        links[place]->setBounds(0, topOfName(place), namesWidth, TrackStrip::sendStep - 3);
    }
}

void MixerBoard::forgetInput()
{
    for (auto* track : tracks)
        track->forgetInput();
    for (auto* group : groups)
        group->forgetInput();
    master.forgetInput();
}

void MixerBoard::paint(juce::Graphics& g)
{
    const int top = picture != nullptr ? TrackStrip::aboveOnlySend : 0;
    g.setColour(look::colour::text);
    g.setFont(look::font::label().boldened());
    g.drawText("Track", 0, top, namesWidth, TrackStrip::aboveSends - 1, juce::Justification::centredLeft, false);

    const auto drawName = [&g](const juce::String& text, int y, int x = 0) {
        const juce::Rectangle<int> row{0, y, spaceForNames, TrackStrip::sendStep - 3};
        g.drawText(text, row.withTrimmedLeft(x), juce::Justification::centredLeft, false);
    };
    for (int place = 0; place < effectPlaceCount; ++place) {
        if (picture != nullptr && place != placeOfPicture)
            continue;
        constexpr int widthOfNumber = 31;
        const int y = topOfName(place);
        const auto& effect = shownEffects[static_cast<size_t>(place)];
        const auto name = shortNameOf(effect);
        g.setColour(isSwitchedOn(effect) ? look::colour::text : look::colour::outline);
        g.setFont(look::font::label().boldened());
        drawName(nameOfPlace(place), y);
        g.setFont(look::font::label());
        drawName(name.isEmpty() ? "empty" : isSwitchedOn(effect) ? name : "off", y, widthOfNumber);
    }
    if (picture != nullptr && rackOf(placeOfPicture) != Rack::tracks) {
        g.setColour(look::colour::text);
        g.setFont(look::font::label().boldened());
        drawName(shortNameOfPlace(placeOfPicture), topOfName(placeOfPicture));
    }

    // Each number stands between two faders. The lines show which one it belongs to. After each four tracks comes their
    // strip together, on a lighter ground.
    const auto fill = [&g, top](juce::Colour colour, int x, int width, int bottom) {
        g.setColour(colour);
        g.fillRect(x, top, width, bottom - top);
    };
    for (const auto* track : tracks)
        fill(look::colour::divider, track->getRight() - 1, 1, getHeight());
    for (const auto* group : groups) {
        fill(look::colour::panel.interpolatedWith(look::colour::control, shadeOfGroups), group->getX(),
             group->getWidth(), getHeight());
        fill(look::colour::textQuiet, group->getRight() - 1, 2, getHeight());
    }
}

void MixerBoard::paintOverChildren(juce::Graphics& g)
{
    if (frame().isEmpty() || !g.clipRegionIntersects(frame()))
        return;
    constexpr float thickness = VolumeControl::besideStrip;
    g.setColour(look::colour::active);
    g.drawRoundedRectangle(frame().toFloat().reduced(thickness / 2), look::size::corner, thickness);
}

void MixerBoard::resized()
{
    if (picture != nullptr)
        picture->setBounds(getLocalBounds().withHeight(TrackStrip::aboveOnlySend - spaceUnderPicture));
    placeLinks();
    auto area = getLocalBounds().withTrimmedLeft(namesWidth);
    const auto place = [&area](VolumeControl& control) {
        control.setBounds(area.removeFromLeft(VolumeControl::width));
    };
    for (int track = 0; track < tracks.size(); ++track) {
        place(*tracks[track]);
        if (track % tracksInPattern == tracksInPattern - 1)
            place(*groups[rowOf(track)]);
    }
    const auto aboveFader = area.withHeight(TrackStrip::spaceForSends).withTrimmedTop(TrackStrip::aboveOnlySend);
    wayBack.setBounds(aboveFader.withWidth(VolumeControl::width).reduced(VolumeControl::besideStrip, 2));
    place(master);
}

} // namespace iconsequence::mixer
