#include "MixerBoard.h"
#include "../look/SilentTrackText.h"
#include "EffectSettings.h"
#include "RackChoice.h"
#include "RaisedDeck.h"
#include "core/playback/SilentTracks.h"

namespace iconsequence::mixer {

namespace {
constexpr int columnBesideSends = 70;
constexpr int spaceUnderPicture = 4;
constexpr int lineOfOutline = 2; // Beside, above and below the strips of the tracks.
constexpr int betweenOutlines = 2;
constexpr float cornerOfOutline = look::size::corner + lineOfOutline;

// The moulding belongs to the shared plate, so it stays light under a dimmed strip.
void paintTrackRim(juce::Graphics& g, const TrackStrip& track, bool first)
{
    const auto bounds = track.getBounds().toFloat();
    const auto left = bounds.getX();
    const auto right = bounds.getRight();
    const auto base = bounds.getBottom();
    const auto top = first ? track.plateVerticalInParent().getStart() : base - 5.0f;
    const auto outer = first ? left - lineOfOutline : left;
    if (!g.clipRegionIntersects(juce::Rectangle<float>::leftTopRightBottom(outer, top, right, base + 0.5f)
                                    .getSmallestIntegerContainer()))
        return;

    juce::Path rim;
    rim.startNewSubPath(left, top);
    if (first)
        rim.lineTo(left, base - 5.0f);
    rim.cubicTo(left + 2.0f, base - 2.0f, left + 9.0f, base, left + 17.0f, base);
    rim.lineTo(right - 5.0f, base);
    rim.quadraticTo(right - 1.0f, base, right, base - 5.0f);
    rim.lineTo(right, base + 0.5f);
    rim.lineTo(left + (first ? 0.5f : 0.0f), base + 0.5f);
    if (first)
        rim.quadraticTo(outer, base - 0.5f, outer, base - 3.5f);
    rim.lineTo(outer, top);
    rim.closeSubPath();
    g.fillPath(rim);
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
    const auto watchGlow = [this](VolumeControl& strip) {
        strip.setOnRimGlowChanged([this](juce::Rectangle<int> dirty) {
            repaint(dirty.expanded(static_cast<int>(std::ceil(RaisedDeck::glowPad))));
        });
    };
    const auto watchSwitches = [this](SwitchedStrip& strip) {
        strip.onNewLight = [this, &strip] {
            repaint(strip.getBounds().expanded(static_cast<int>(std::ceil(RaisedDeck::switchGlowPad))));
        };
    };
    for (int number = 1; number <= trackCount; ++number) {
        auto* track = tracks.add(new TrackStrip(number));
        watchGlow(*track);
        watchSwitches(*track);
        addAndMakeVisible(track);
    }
    for (int row = 0; row < rowCount; ++row) {
        auto* group = groups.add(new GroupStrip(row));
        watchGlow(*group);
        watchSwitches(*group);
        addAndMakeVisible(group);
    }
    addAndMakeVisible(besideSends);
    master.explain("Volume of the song, also in exports");
    watchGlow(master);
    addAndMakeVisible(master);
    for (const auto rack : allRacks)
        addColumn(rack);
    wayBack.setButtonText(juce::String::charToString(0x2039) + "  All FX"); // As on the page of a skin.
    wayBack.setTitle("Back to all effects");
    wayBack.setTooltip("Shows the sends to all effects again.");
    wayBack.setMouseClickGrabsKeyboardFocus(false);
    look::setSmallWords(wayBack);
    wayBack.onClick = [this] { onWayBack(); };
    addChildComponent(wayBack);
    sends.setTitle(sends.getButtonText());
    sends.setTooltip("Show channel sends or return to the previous view.");
    sends.setMouseClickGrabsKeyboardFocus(false);
    sends.setToggleState(true, juce::dontSendNotification);
    look::setSmallWords(sends);
    sends.onClick = [this] { onToggleSends(); };
    addAndMakeVisible(sends);
}

void MixerBoard::addColumn(Rack rack)
{
    auto& places = placesOf(rack);
    places.onShowEffect = [this](int place) { onShowEffect(place); };
    places.onNewLight = [this, rack] { repaint(columnOf(rack).expanded(GlassSign::reach)); };
    if (auto* strip = stripOf(rack))
        strip->addMouseListener(this, false);
    const juce::BorderSize<int> margins{lineOfOutline, VolumeControl::besideStrip, 0, VolumeControl::besideStrip};
    const auto added = headings.try_emplace(rack, RackChoice::titleOf(rack), RackChoice::tooltipOf(rack), margins);
    auto& heading = added.first->second;
    heading.onClick = [this, rack] { onChooseRack(rack); };
    addAndMakeVisible(heading);
}

void MixerBoard::show(const Song& song)
{
    for (int track = 0; track < tracks.size(); ++track) {
        tracks[track]->show(song.tracks[static_cast<size_t>(track)], look::whySilent(song, track));
        tracks[track]->showEffects(song);
    }

    // Individual mutes leave the group strip alone, but a solo on any member keeps its group in the mix.
    auto members = song.tracks;
    for (auto& member : members)
        member.mute = false;
    const auto silent = silentTracks(members, song.trackGroups);
    for (int row = 0; row < groups.size(); ++row) {
        groups[row]->show(song.trackGroups[static_cast<size_t>(row)]);
        const auto first = silent.begin() + row * tracksInPattern;
        groups[row]->setDimmed(std::all_of(first, first + tracksInPattern, [](bool value) { return value; }));
    }
    master.show(song.masterVolume);
    master.effects().show(song.masterEffects);
    besideSends.show(song.effects);
    shownEffects = song.effects;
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

void MixerBoard::setLayout(MixerLayout next)
{
    if (std::exchange(shown, next) != next)
        showParts();
}

void MixerBoard::showParts()
{
    const auto place = picture != nullptr ? std::optional{placeOfPicture} : std::nullopt;
    besideSends.showOnly(place);
    if (picture != nullptr)
        picture->setVisible(!isCompact());
    const bool faders = !displayOnly();
    for (auto& [rack, heading] : headings)
        heading.setVisible(faders);
    sends.setVisible(faders);
    wayBack.setVisible(shown == MixerLayout::full && picture != nullptr);
    sends.setToggleState(!isCompact() && picture == nullptr, juce::dontSendNotification);
    besideSends.setVisible(shown == MixerLayout::full);
    for (auto* track : tracks) {
        track->setVisible(faders);
        track->setCompact(isCompact());
        track->showOnlySendTo(place);
    }
    for (auto* group : groups) {
        group->setVisible(faders);
        group->setCompact(isCompact());
        group->showPlaces(!isCompact() && picture == nullptr);
    }
    master.setVisible(faders);
    master.setCompact(isCompact());
    master.showPlaces(!isCompact() && picture == nullptr);
    resized();
    repaint();
}

void MixerBoard::showPicture(juce::Component& pictureToShow, int place)
{
    picture = &pictureToShow;
    placeOfPicture = place;
    addChildComponent(picture);
    showParts();
}

void MixerBoard::showAllSends()
{
    removeChildComponent(std::exchange(picture, nullptr));
    showParts();
}

bool MixerBoard::hasFocusAtPicture() const
{
    return wayBack.hasKeyboardFocus(false) || (picture != nullptr && picture->hasKeyboardFocus(true));
}

bool MixerBoard::hasFocusAtPlaces()
{
    return std::ranges::any_of(allRacks, [this](Rack rack) { return placesOf(rack).hasKeyboardFocus(true); });
}

void MixerBoard::showRack(Rack rack)
{
    if (rack == shownRack)
        return;
    repaint(columnOf(shownRack));
    shownRack = rack;
    repaint(columnOf(shownRack));
}

int MixerBoard::topOfOutlines() const
{
    return !isCompact() && picture != nullptr ? TrackStrip::aboveOnlySend : 0;
}

VolumeControl* MixerBoard::stripOf(Rack rack)
{
    if (const auto row = rowOfGroup(rack))
        return groups[*row];
    return rack == Rack::master ? &master : nullptr;
}

PlacesOfChain& MixerBoard::placesOf(Rack rack)
{
    if (const auto row = rowOfGroup(rack))
        return groups[*row]->effects();
    return rack == Rack::master ? master.effects() : besideSends;
}

juce::Rectangle<int> MixerBoard::columnOf(Rack rack)
{
    const auto* strip = stripOf(rack);
    const auto column = strip != nullptr ? strip->getBounds() : getLocalBounds().withWidth(columnBesideSends);
    return column.withTop(topOfOutlines()).withBottom(getHeight());
}

juce::Rectangle<int> MixerBoard::headingOf(Rack rack)
{
    if (const auto* strip = stripOf(rack))
        return strip->labelRow() + strip->getPosition();
    return {0, topOfOutlines() + lineOfOutline, columnBesideSends, TrackStrip::aboveSends - 1};
}

juce::Rectangle<int> MixerBoard::nameBesidePicture() const
{
    if (isCompact() || picture == nullptr || rackOf(placeOfPicture) == Rack::tracks)
        return {};
    return besideSends.getBounds().removeFromBottom(TrackStrip::sendStep);
}

std::optional<Rack> MixerBoard::rackAt(juce::Point<int> point)
{
    const auto found = std::ranges::find_if(allRacks, [&](Rack rack) { return columnOf(rack).contains(point); });
    return found != allRacks.end() ? std::optional{*found} : std::nullopt;
}

/// The places, the faders and the buttons keep their own presses, so this is only for what lies between them.
void MixerBoard::mouseUp(const juce::MouseEvent& event)
{
    if (displayOnly())
        return;
    const auto here = event.getEventRelativeTo(this);
    const auto pressed = here.getMouseDownPosition(), released = here.getPosition();
    if (const auto name = nameBesidePicture(); name.contains(pressed)) {
        if (name.contains(released))
            onShowEffect(placeOfPicture);
        return;
    }
    const auto rack = rackAt(pressed);
    if (rack && rack == rackAt(released))
        onChooseRack(*rack);
}

std::optional<int> MixerBoard::placeAt(juce::Point<int> point)
{
    for (const auto rack : allRacks) {
        const auto& places = placesOf(rack);
        if (const auto place = places.placeAt(places.getLocalPoint(this, point)))
            return place;
    }
    return {};
}

void MixerBoard::showDrag(const DraggedEffect* effect)
{
    for (const auto rack : allRacks)
        placesOf(rack).showDrag(effect);
}

void MixerBoard::placeHeadings()
{
    for (auto& [rack, heading] : headings) {
        auto area = headingOf(rack).withTrimmedTop(-lineOfOutline);
        if (!isCompact() && picture == nullptr) // Down to the places. Below a picture, the fader can begin right there.
            area.setBottom(besideSends.getY());
        heading.setBounds(area);
    }
}

void MixerBoard::forgetInput()
{
    for (auto* track : tracks)
        track->forgetInput();
    for (auto* group : groups)
        group->forgetInput();
    master.forgetInput();
    besideSends.closeList();
}

void MixerBoard::paint(juce::Graphics& g)
{
    if (displayOnly())
        return;
    if (const auto heading = headingOf(Rack::tracks); g.clipRegionIntersects(heading)) {
        g.setColour(look::colour::text);
        g.setFont(look::font::heading());
        g.drawText("FX SENDS", heading, juce::Justification::centred, false);
    }
    if (const auto name = nameBesidePicture(); !name.isEmpty() && g.clipRegionIntersects(name)) {
        g.setFont(look::font::label().boldened());
        g.drawText(shortNameOfPlace(placeOfPicture), name, juce::Justification::centred, false);
    }
    const auto clip = g.getClipBounds();
    const auto plateY = master.plateVerticalInParent();
    const bool onlyInsideOpaqueDeck =
        !plateY.isEmpty() && static_cast<float>(clip.getY()) >= plateY.getStart() + 2.0f &&
        static_cast<float>(clip.getBottom()) <= plateY.getEnd() - 6.0f;
    if (!onlyInsideOpaqueDeck)
        for (int row = 0; row < groups.size(); ++row)
            drawOutline(g, row);
    drawDecks(g);
}

void MixerBoard::drawDecks(juce::Graphics& g) const
{
    const auto plateY = master.plateVerticalInParent();
    if (plateY.isEmpty())
        return;
    const float deckTop = plateY.getStart();
    const float deckHeight = plateY.getLength();

    // Hand-painted raised chassis plates aligned flush to the upper group/strip borders and Master's active outline.
    for (int row = 0; row < groups.size(); ++row) {
        const float groupLeft = static_cast<float>(tracks[row * tracksInPattern]->getX() - lineOfOutline);
        const float groupRight = static_cast<float>(groups[row]->getRight());
        RaisedDeck::paintGroupPlate(g, {groupLeft, deckTop, groupRight - groupLeft, deckHeight});
    }
    const float masterLeft = static_cast<float>(master.getX()) + 1.5f;
    const float masterRight = static_cast<float>(master.getRight()) - 2.0f;
    RaisedDeck::paintMasterPlate(g, {masterLeft, deckTop, masterRight - masterLeft, deckHeight});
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
    if (displayOnly())
        return;
    for (const auto* track : tracks)
        RaisedDeck::paintRimGlow(g, track->faderFrameInParent(), track->meterLevel());
    for (const auto* group : groups)
        RaisedDeck::paintRimGlow(g, group->faderFrameInParent(), group->meterLevel());
    RaisedDeck::paintRimGlow(g, master.faderFrameInParent(), master.meterLevel());

    for (const auto rack : allRacks)
        paintLightOf(placesOf(rack), g);
    for (auto* track : tracks)
        paintSwitchLightOf(*track, g);
    for (auto* group : groups)
        paintSwitchLightOf(*group, g);

    // Match the grey plastic in mixer-group-plate.png.
    g.setColour(juce::Colour{0xff5f6a79});
    for (int i = 0; i < tracks.size(); ++i)
        paintTrackRim(g, *tracks[i], i % tracksInPattern == 0);

    const auto frame = columnOf(shownRack);
    if (!g.clipRegionIntersects(frame))
        return;
    constexpr float half = VolumeControl::besideStrip / 2.0f;
    g.setColour(look::colour::active);
    g.drawRoundedRectangle(frame.toFloat().reduced(half), cornerOfOutline - half, 2 * half);
}

void MixerBoard::paintSwitchLightOf(SwitchedStrip& strip, juce::Graphics& g)
{
    const auto area = strip.getBounds();
    if (!g.clipRegionIntersects(area.expanded(static_cast<int>(std::ceil(RaisedDeck::switchGlowPad)))))
        return;
    const juce::Graphics::ScopedSaveState atBoard{g};
    g.setOrigin(area.getPosition());
    strip.paintLight(g);
}

void MixerBoard::paintLightOf(PlacesOfChain& places, juce::Graphics& g)
{
    const auto area = getLocalArea(&places, places.getLocalBounds());
    if (!places.isVisible() || !g.clipRegionIntersects(area.expanded(GlassSign::reach)))
        return;
    const juce::Graphics::ScopedSaveState atBoard{g};
    g.setOrigin(area.getPosition());
    places.paintLight(g);
}

void MixerBoard::resized()
{
    if (picture != nullptr)
        picture->setBounds(displayOnly() ? getLocalBounds()
                                         : getLocalBounds().withHeight(TrackStrip::aboveOnlySend - spaceUnderPicture));
    besideSends.setBounds(TrackStrip::areaOfSends(columnBesideSends).translated(0, lineOfOutline));
    sends.setBounds(VolumeControl::besideStrip, isCompact() ? TrackStrip::aboveSends + 8 : besideSends.getBottom() + 8,
                    columnBesideSends - 2 * VolumeControl::besideStrip, look::size::touchTarget);
    auto area = getLocalBounds().withTrimmedLeft(columnBesideSends + betweenOutlines).withTrimmedTop(lineOfOutline);
    area.removeFromBottom(lineOfOutline);
    for (int track = 0; track < tracks.size(); ++track) {
        if (track % tracksInPattern == 0)
            area.removeFromLeft(lineOfOutline);
        tracks[track]->setBounds(area.removeFromLeft(TrackStrip::widthOfTrack));
        if (track % tracksInPattern == tracksInPattern - 1) {
            groups[rowOf(track)]->setBounds(area.removeFromLeft(VolumeControl::width));
            area.removeFromLeft(betweenOutlines);
        }
    }
    const juce::Rectangle<int> aboveFader{area.getX(), TrackStrip::aboveOnlySend, VolumeControl::width,
                                          TrackStrip::spaceAboveDeck - 2 - TrackStrip::aboveOnlySend};
    wayBack.setBounds(aboveFader.reduced(VolumeControl::besideStrip, 0));
    master.setBounds(area.removeFromLeft(VolumeControl::width));
    placeHeadings();
}

} // namespace iconsequence::mixer
