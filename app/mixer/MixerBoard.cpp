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
} // namespace

MixerBoard::NameLink::NameLink(int number) : Button("FX " + juce::String(number))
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

MixerBoard::MixerBoard() : master("Master", "Master volume", Song{}.masterVolume)
{
    setTitle("Mixer");
    setFocusContainerType(FocusContainerType::focusContainer);
    for (int number = 1; number <= trackCount; ++number)
        addAndMakeVisible(tracks.add(new TrackStrip(number)));
    for (int place = 0; place < effectPlaceCount; ++place) {
        auto* link = links.add(new NameLink(place + 1));
        link->onClick = [this, place] { onShowEffect(place); };
        addChildComponent(link);
    }
    master.explain("Volume of the song, also in exports");
    addAndMakeVisible(master);
}

void MixerBoard::show(const Song& song)
{
    for (int track = 0; track < tracks.size(); ++track) {
        tracks[track]->show(song.tracks[static_cast<size_t>(track)], look::whySilent(song.tracks, track));
        tracks[track]->showEffects(song.effects);
    }
    master.show(song.masterVolume);
    const auto effectsBefore = std::exchange(shownEffects, song.effects);
    if (!std::ranges::equal(effectsBefore, shownEffects, haveSameName))
        repaint(getLocalBounds().removeFromLeft(namesWidth));
}

void MixerBoard::showMeters(const MeterPlaces& places)
{
    for (int track = 0; track < tracks.size(); ++track)
        tracks[track]->showLevel(places.tracks[static_cast<size_t>(track)]);
    master.showLevel(places.master);
}

void MixerBoard::showPicture(juce::Component& pictureToShow, int place)
{
    picture = &pictureToShow;
    placeOfPicture = place;
    addAndMakeVisible(picture);
    for (auto* track : tracks)
        track->showOnlySendTo(place);
    resized();
    repaint();
}

void MixerBoard::showAllSends()
{
    removeChildComponent(std::exchange(picture, nullptr));
    for (auto* track : tracks)
        track->showOnlySendTo({});
    repaint();
}

void MixerBoard::linkNames(bool areLinks)
{
    for (auto* link : links)
        link->setVisible(areLinks);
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
        const int above = picture != nullptr ? TrackStrip::aboveOnlySend : place * TrackStrip::sendStep;
        const int y = TrackStrip::aboveSends + above;
        const auto& effect = shownEffects[static_cast<size_t>(place)];
        const auto name = shortNameOf(effect);
        g.setColour(isSwitchedOn(effect) ? look::colour::text : look::colour::outline);
        g.setFont(look::font::label().boldened());
        drawName("FX " + juce::String(place + 1), y);
        g.setFont(look::font::label());
        drawName(name.isEmpty() ? "empty" : isSwitchedOn(effect) ? name : "off", y, widthOfNumber);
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
    for (int place = 0; place < links.size(); ++place)
        links[place]->setBounds(0, TrackStrip::aboveSends + place * TrackStrip::sendStep, namesWidth,
                                TrackStrip::sendStep - 3);
    auto area = getLocalBounds().withTrimmedLeft(namesWidth);
    const auto place = [&area](VolumeControl& control) {
        control.setBounds(area.removeFromLeft(VolumeControl::width));
        area.removeFromLeft(spaceBetween);
    };
    for (auto* track : tracks)
        place(*track);
    // Beside the other faders, so that the same height means the same volume on all of them.
    area.removeFromTop(TrackStrip::spaceForSends);
    place(master);
}

} // namespace iconsequence::mixer
