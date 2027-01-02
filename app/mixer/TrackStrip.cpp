#include "TrackStrip.h"
#include "EffectNames.h"

namespace iconsequence::mixer {

void SilentSign::paint(juce::Graphics& g)
{
    look::drawSilentSign(g, getLocalBounds().toFloat(), look::colour::text);
}

std::unique_ptr<juce::AccessibilityHandler> SilentSign::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::image);
}

TrackStrip::TrackStrip(int number)
    : SwitchedStrip({}, "Track " + juce::String(number), TrackSettings{}.volume, "this track",
                    "tracks on solo",
                    static_cast<RaisedDeck::ChannelSlot>((number - 1) % tracksInPattern)),
      writeTrack(number)
{
    writeTrack.setTitle("Write on track " + juce::String(number));
    writeTrack.setToggleable(true);
    writeTrack.setMouseClickGrabsKeyboardFocus(false);
    addAndMakeVisible(writeTrack);
    addSends();
    silentSign.setInterceptsMouseClicks(false, false);
    addChildComponent(silentSign);
}

void TrackStrip::TrackNumber::paintButton(juce::Graphics& g, bool hovered, bool pressed)
{
    const auto badge = getLocalBounds().withSizeKeepingCentre(24, getHeight() - 2).toFloat();
    if (getToggleState() || pressed) {
        g.setColour(look::colour::active);
        g.fillRoundedRectangle(badge, 3.0f);
    } else if (hovered || hasKeyboardFocus(false)) {
        g.setColour(look::colour::outline);
        g.drawRoundedRectangle(badge, 3.0f, 1.0f);
    }
    g.setColour(getToggleState() || pressed ? look::colour::textOnActive : look::colour::text);
    g.setFont(look::font::heading());
    g.drawText(getButtonText(), getLocalBounds(), juce::Justification::centred, false);
}

void TrackStrip::addSends()
{
    for (int place = 1; place <= effectPlaceCount; ++place) {
        const auto textOf = [](int amount) { return juce::String(amount) + "%"; };
        auto* box = sends.add(new SliderBox("", {Volume::lowest, Volume::highest, 0}, textOf));
        box->setTitle(getTitle() + " send to FX " + juce::String(place));
        explainSend(place - 1);
        addAndMakeVisible(box);
    }
}

void TrackStrip::explainSend(int place)
{
    const auto [kind, whatTracksDo] = shownEffects[static_cast<size_t>(place)];
    const juce::String note{whatTracksDo};
    sends[place]->setEnabled(kind != nullptr);
    sends[place]->explain(tooltipAt(place, kind,
                                    sends[place]->getTitle() + ", from 0 to 100%. " +
                                        (note.isEmpty() ? note : note + ". ") +
                                        "Drag to change. Double-click to return to 0%."));
}

void TrackStrip::show(const TrackSettings& settings, const juce::String& whySilent)
{
    VolumeControl::show(settings.volume);
    for (int place = 0; place < sends.size(); ++place)
        sends[place]->showAmount(settings.sends[static_cast<size_t>(place)].value());
    showSwitches(settings.mute, settings.solo);

    // Screen readers say it on the track, and again on the sign itself.
    setDescription(whySilent);
    silentSign.setTitle(whySilent);
    silentSign.setTooltip(whySilent);
    writeTrack.setTooltip(writeTrack.getTitle() + " at the current step" +
                          (whySilent.isEmpty() ? juce::String{} : ". " + whySilent));
    silentSign.setVisible(whySilent.isNotEmpty());
    setDimmed(whySilent.isNotEmpty());
}

void TrackStrip::showEffects(const Song& song)
{
    for (int place = 0; place < sends.size(); ++place) {
        const auto index = static_cast<size_t>(place);
        const Shown now{kindOf(song.effects[index]), whatTracksDoIn(song, place)};
        if (std::exchange(shownEffects[index], now) != now)
            explainSend(place);
    }
}

void TrackStrip::showOnlySendTo(std::optional<int> place)
{
    onlyPlace = place;
    for (int index = 0; index < sends.size(); ++index) {
        sends[index]->setVisible(!isCompact && (!onlyPlace || index == *onlyPlace));
        if (!sends[index]->isVisible())
            sends[index]->endDrag();
    }
    placeLabel(onlyPlace ? aboveOnlySend : 0);
    resized();
}

void TrackStrip::forgetInput()
{
    VolumeControl::forgetInput();
    for (auto* send : sends)
        send->endDrag();
}

void TrackStrip::resized()
{
    constexpr int spaceBetweenSends = 3;
    const int step = areaOfSends(getWidth(), getHeight()).getHeight() / effectPlaceCount;
    for (int place = 0; place < sends.size(); ++place) {
        const int above = place == onlyPlace ? aboveOnlySend : place * step;
        sends[place]->setBounds(besideStrip, aboveSends + above, getWidth() - 2 * besideStrip,
                                std::max(0, step - spaceBetweenSends));
    }
    SwitchedStrip::resized();
    writeTrack.setBounds(labelRow());
    silentSign.setBounds(labelRow().withX(1).withWidth(14)); // Leave room for the write highlight.
}

} // namespace iconsequence::mixer
