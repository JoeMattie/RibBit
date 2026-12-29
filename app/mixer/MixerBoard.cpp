#include "MixerBoard.h"
#include "../look/SilentTrackText.h"
#include "EffectSettings.h"

namespace iconsequence::mixer {

namespace {
constexpr int spaceBetween = 4;
constexpr int namesWidth = 75;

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
    setTooltip("Slides to the settings of " + getName() + ".");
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
    for (int place = 0; place < effectPlaceCount; ++place) {
        auto* link = links.add(new NameLink(place));
        link->onClick = [this, place] { onShowEffect(place); };
        addChildComponent(link);
    }
    master.explain("Volume of the song, also in exports");
    master.onShowEffect = [this](int place) { onShowEffect(place); };
    addAndMakeVisible(master);
    wayBack.setButtonText(wordsOfWayBack());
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
        tracks[track]->show(song.tracks[static_cast<size_t>(track)], look::whySilent(song.tracks, track));
        tracks[track]->showEffects(song.effects);
    }
    master.show(song.masterVolume);
    master.showEffects(song.masterEffects);
    const auto effectsBefore = std::exchange(shownEffects, song.effects);
    if (!std::ranges::equal(effectsBefore, shownEffects, haveSameName))
        repaint(getLocalBounds().removeFromLeft(namesWidth));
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
    master.showLevel(places.master);
}

void MixerBoard::showPicture(juce::Component& pictureToShow, int place, bool hasWayBack)
{
    picture = &pictureToShow;
    placeOfPicture = place;
    addAndMakeVisible(picture);
    wayBack.setVisible(hasWayBack);
    for (auto* track : tracks)
        track->showOnlySendTo(place);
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
    master.showPlaces(true);
    placeLinks();
    repaint();
}

bool MixerBoard::hasFocusAtPicture() const
{
    return wayBack.hasKeyboardFocus(false) || (picture != nullptr && picture->hasKeyboardFocus(true));
}

void MixerBoard::linkNames(bool areLinks)
{
    areNamesLinks = areLinks;
    placeLinks();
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
    master.forgetInput();
}

void MixerBoard::paint(juce::Graphics& g)
{
    const auto drawName = [&g](const juce::String& text, int y, int x = 0) {
        g.drawText(text, x, y, namesWidth - x, TrackStrip::sendStep - 3, juce::Justification::centredLeft, false);
    };
    for (int place = 0; place < effectPlaceCount; ++place) {
        if (picture != nullptr && place != placeOfPicture)
            continue;
        constexpr int widthOfNumber = 34;
        const int y = topOfName(place);
        const auto& effect = shownEffects[static_cast<size_t>(place)];
        const auto name = shortNameOf(effect);
        g.setColour(isSwitchedOn(effect) ? look::colour::text : look::colour::outline);
        g.setFont(look::font::label().boldened());
        drawName(nameOfPlace(place), y);
        g.setFont(look::font::label());
        drawName(name.isEmpty() ? "empty" : isSwitchedOn(effect) ? name : "off", y, widthOfNumber);
    }
    if (picture != nullptr && isOnMaster(placeOfPicture)) {
        g.setColour(look::colour::text);
        g.setFont(look::font::label().boldened());
        drawName(nameOfPlace(placeOfPicture), topOfName(placeOfPicture));
    }

    // Each number stands between two faders. The lines show which one it belongs to, and the bright ones which tracks
    // belong together.
    for (int index = 0; index < tracks.size(); ++index) {
        const bool endsGroup = (index + 1) % tracksInPattern == 0;
        const int thickness = endsGroup ? 2 : 1;
        g.setColour(endsGroup ? look::colour::textQuiet : look::colour::divider);
        const int top = picture != nullptr ? TrackStrip::aboveOnlySend : 0;
        g.fillRect(tracks[index]->getRight() + (spaceBetween - thickness) / 2, top, thickness, getHeight() - top);
    }
}

void MixerBoard::resized()
{
    if (picture != nullptr)
        picture->setBounds(getLocalBounds().withHeight(TrackStrip::aboveOnlySend - spaceBetween));
    placeLinks();
    auto area = getLocalBounds().withTrimmedLeft(namesWidth);
    const auto place = [&area](VolumeControl& control) {
        control.setBounds(area.removeFromLeft(VolumeControl::width));
        area.removeFromLeft(spaceBetween);
    };
    for (auto* track : tracks)
        place(*track);
    const auto aboveFader = area.withHeight(TrackStrip::spaceForSends).withTrimmedTop(TrackStrip::aboveOnlySend);
    wayBack.setBounds(aboveFader.withWidth(VolumeControl::width).reduced(0, 2));
    place(master);
}

} // namespace iconsequence::mixer
