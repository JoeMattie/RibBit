#include "MixerBoard.h"
#include "../look/SilentTrackText.h"
#include "EffectNames.h"
#include "EffectSettings.h"
#include "RackChoice.h"

namespace iconsequence::mixer {

namespace {
constexpr int namesWidth = 72;
constexpr int spaceUnderPicture = 4;
constexpr int lineOfOutline = 2; // Beside, above and below the strips of the tracks.
constexpr int betweenOutlines = 2;
constexpr float cornerOfOutline = look::size::corner + lineOfOutline;

// Beside the sends. While automation moves the settings of an effect, its name stays as it is.
bool haveSameName(const Effect& one, const Effect& other)
{
    return kindOf(one) == kindOf(other) && isSwitchedOn(one) == isSwitchedOn(other);
}

juce::String tooltipOfName(int place, const Effect& effect)
{
    const auto* const kind = kindOf(effect);
    return kind == nullptr ? tooltipAt(place, kind, "Click to go to this place") : tooltipOfLink(place, effect);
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

MixerBoard::NameLink::NameLink(const juce::String& name, const juce::String& whatItDoes,
                               juce::BorderSize<int> marginsToUse)
    : Button(name), margins(marginsToUse)
{
    setTitle("Show " + name);
    setTooltip(whatItDoes);
    setMouseClickGrabsKeyboardFocus(false);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void MixerBoard::NameLink::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    const auto area = margins.subtractedFrom(getLocalBounds()).toFloat();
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
        auto* link = links.add(new NameLink(nameOfPlace(place), tooltipOfName(place, NoEffect{}), {0, 0, 0, 3}));
        link->onClick = [this, place] { onShowEffect(place); };
        addChildComponent(link);
    }
    master.explain("Volume of the song, also in exports");
    addAndMakeVisible(master);
    for (const auto rack : allRacks)
        if (auto* places = placesOf(rack)) {
            places->onShowEffect = [this](int place) { onShowEffect(place); };
            addLinkOfStrip(rack);
        }
    wayBack.setButtonText(juce::String::charToString(0x2039) + "  All FX"); // As on the page of a skin.
    wayBack.setTitle("Back to all effects");
    wayBack.setTooltip("Shows the sends to all effects again.");
    wayBack.setMouseClickGrabsKeyboardFocus(false);
    look::setSmallWords(wayBack);
    wayBack.onClick = [this] { onWayBack(); };
    addChildComponent(wayBack);
}

void MixerBoard::addLinkOfStrip(Rack rack)
{
    const juce::BorderSize<int> margins{lineOfOutline, VolumeControl::besideStrip, 0, VolumeControl::besideStrip};
    const auto added = stripLinks.try_emplace(rack, RackChoice::titleOf(rack), RackChoice::tooltipOf(rack), margins);
    auto& link = added.first->second;
    link.onClick = [this, rack] { onChooseRack(rack); };
    addAndMakeVisible(link);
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
    if (!std::ranges::equal(effectsBefore, shownEffects, haveSameName)) {
        repaint(getLocalBounds().removeFromLeft(namesWidth));
        for (int place = 0; place < links.size(); ++place)
            links[place]->setTooltip(tooltipOfName(place, shownEffects[static_cast<size_t>(place)]));
    }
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

int MixerBoard::topOfOutlines() const
{
    return picture != nullptr ? TrackStrip::aboveOnlySend : 0;
}

/// In the units that a strip leaves free on both sides, and as high as the outlines.
juce::Rectangle<int> MixerBoard::frame() const
{
    const auto* strip = stripOf(shownRack);
    return strip == nullptr ? juce::Rectangle<int>{}
                            : strip->getBounds().withTop(topOfOutlines()).withBottom(getHeight());
}

const VolumeControl* MixerBoard::stripOf(Rack rack) const
{
    if (const auto row = rowOfGroup(rack))
        return groups[*row];
    return rack == Rack::master ? &master : nullptr;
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
    const int aboveName = picture != nullptr ? topOfOutlines() : place * TrackStrip::sendStep;
    return lineOfOutline + TrackStrip::aboveSends + aboveName;
}

juce::Rectangle<int> MixerBoard::areaOfName(int place) const
{
    return {0, topOfName(place), namesWidth, TrackStrip::sendStep - 3};
}

std::optional<int> MixerBoard::placeAt(juce::Point<int> point)
{
    for (int place = 0; place < effectPlaceCount; ++place)
        if (isNameShown(place) && areaOfName(place).contains(point))
            return place;
    for (const auto rack : allRacks)
        if (const auto* places = placesOf(rack))
            if (const auto place = places->placeAt(places->getLocalPoint(this, point)))
                return place;
    return {};
}

void MixerBoard::showDrag(const DraggedEffect* effect)
{
    dragged = effect != nullptr ? std::optional{*effect} : std::nullopt;
    for (const auto rack : allRacks)
        if (auto* places = placesOf(rack))
            places->showDrag(effect);
    repaint(getLocalBounds().removeFromLeft(namesWidth));
}

void MixerBoard::placeLinks()
{
    for (int place = 0; place < links.size(); ++place) {
        links[place]->setVisible(areNamesLinks && isNameShown(place));
        links[place]->setBounds(areaOfName(place));
    }
    for (auto& [rack, link] : stripLinks) {
        const auto& strip = *stripOf(rack);
        auto area = (strip.labelRow() + strip.getPosition()).withTrimmedTop(-lineOfOutline);
        if (picture == nullptr) // Down to the places. Below a picture, the fader can begin right there.
            area.setBottom(strip.getY() + TrackStrip::aboveSends);
        link.setBounds(area);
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
    g.setColour(look::colour::text);
    g.setFont(look::font::label().boldened());
    g.drawText("Track", 0, topOfOutlines() + lineOfOutline, namesWidth, TrackStrip::aboveSends - 1,
               juce::Justification::centredLeft, false);

    for (int place = 0; place < effectPlaceCount; ++place)
        if (isNameShown(place))
            drawName(g, place);
    if (picture != nullptr && rackOf(placeOfPicture) != Rack::tracks) {
        g.setColour(look::colour::text);
        g.setFont(look::font::label().boldened());
        g.drawText(shortNameOfPlace(placeOfPicture), areaOfName(placeOfPicture), juce::Justification::centredLeft,
                   false);
    }
    for (int row = 0; row < groups.size(); ++row)
        drawOutline(g, row);
}

void MixerBoard::drawName(juce::Graphics& g, int place) const
{
    using Role = DraggedEffect::Role;
    constexpr int widthOfNumber = 29, aroundName = 3;
    const auto role = dragged ? dragged->roleOf(place) : Role::none;
    const bool canTake = role == Role::canTake || role == Role::below;
    auto area = areaOfName(place);
    if (canTake) {
        const auto box = area.withTrimmedRight(1).toFloat().reduced(look::size::outline / 2);
        g.setColour(role == Role::below ? look::colour::boxFill : look::colour::panel);
        g.fillRoundedRectangle(box, look::size::corner / 2);
        g.setColour(look::colour::active);
        g.drawRoundedRectangle(box, look::size::corner / 2, look::size::outline);
        area.removeFromLeft(aroundName);
    }
    const auto& effect = shownEffects[static_cast<size_t>(place)];
    const bool isLit = role == Role::below || isSwitchedOn(effect);
    const auto shortName = shortNameOf(effect);
    const auto name = role == Role::below ? dragged->name : shortName.isEmpty() ? "empty" : isLit ? shortName : "off";
    g.setColour((isLit ? look::colour::text : look::colour::outline)
                    .withMultipliedAlpha(role == Role::old ? alphaOfOldPlace : 1.0f));
    g.setFont(look::font::label().boldened());
    g.drawText(nameOfPlace(place), area, juce::Justification::centredLeft, false);
    g.setFont(look::font::label());
    g.drawText(name, area.withTrimmedLeft(widthOfNumber), juce::Justification::centredLeft, false);
}

void MixerBoard::drawOutline(juce::Graphics& g, int row) const
{
    const auto group = groups[row]->getBounds();
    const auto whole = group.withLeft(tracks[row * tracksInPattern]->getX() - lineOfOutline)
                           .withTop(topOfOutlines())
                           .withBottom(getHeight());
    const auto aroundTracks = whole.withRight(group.getX()).reduced(0, lineOfOutline).withTrimmedLeft(lineOfOutline);
    juce::Path shape;
    shape.setUsingNonZeroWinding(false);
    shape.addRoundedRectangle(whole.toFloat(), cornerOfOutline);
    shape.addRoundedRectangle(aroundTracks.toFloat(), look::size::corner);
    g.setColour(look::colour::groupOutline);
    g.fillPath(shape);
}

void MixerBoard::paintOverChildren(juce::Graphics& g)
{
    if (frame().isEmpty() || !g.clipRegionIntersects(frame()))
        return;
    constexpr float half = VolumeControl::besideStrip / 2.0f;
    g.setColour(look::colour::active);
    g.drawRoundedRectangle(frame().toFloat().reduced(half), cornerOfOutline - half, 2 * half);
}

void MixerBoard::resized()
{
    if (picture != nullptr)
        picture->setBounds(getLocalBounds().withHeight(TrackStrip::aboveOnlySend - spaceUnderPicture));
    auto area = getLocalBounds().withTrimmedLeft(namesWidth).withTrimmedTop(lineOfOutline);
    area.removeFromBottom(lineOfOutline + VolumeControl::besideStrip);
    for (int track = 0; track < tracks.size(); ++track) {
        if (track % tracksInPattern == 0)
            area.removeFromLeft(lineOfOutline);
        tracks[track]->setBounds(area.removeFromLeft(TrackStrip::widthOfTrack));
        if (track % tracksInPattern == tracksInPattern - 1) {
            groups[rowOf(track)]->setBounds(area.removeFromLeft(VolumeControl::width));
            area.removeFromLeft(betweenOutlines);
        }
    }
    const auto aboveFader = area.withHeight(TrackStrip::spaceForSends).withTrimmedTop(TrackStrip::aboveOnlySend);
    wayBack.setBounds(aboveFader.withWidth(VolumeControl::width).reduced(VolumeControl::besideStrip, 2));
    master.setBounds(area.removeFromLeft(VolumeControl::width));
    placeLinks();
}

} // namespace iconsequence::mixer
