#include "MixerPanel.h"

namespace iconsequence {

MixerPanel::MixerPanel(AppContext& contextToUse)
    : context(contextToUse), shownSong(context.editor.song().identity.value)
{
    setTitle("Effects");
    setFocusContainerType(FocusContainerType::focusContainer);

    for (int track = 0; track < trackCount; ++track)
        connectTrack(track);
    connect(board.masterStrip(), [](Volume volume) { return setMasterVolume(volume); });
    for (int place = 0; place < effectPlaceCount; ++place)
        addCard(place);

    context.songChanges.addChangeListener(this);
    showSong();
}

MixerPanel::~MixerPanel()
{
    context.songChanges.removeChangeListener(this);
    endUndoStep(); // The panel can close while a slider is held.
}

void MixerPanel::connectTrack(int track)
{
    const auto settings = [this, track] { return context.editor.song().tracks[static_cast<size_t>(track)]; };
    auto& strip = *board.strips()[track];
    connect(strip, [track](Volume volume) { return setTrackVolume(track, volume); });
    strip.onMute = [this, track, settings] { press(setMuted(track, !settings().mute)); };
    strip.onSolo = [this, track, settings] { press(setSolo(track, !settings().solo)); };
    for (int place = 0; place < effectPlaceCount; ++place) {
        auto* box = strip.sendBoxes()[place];
        connect(*box);
        box->onValueChange = [this, track, place, box] {
            change(*box, setSend(track, place, Volume::clamped(box->amount())));
        };
    }
}

void MixerPanel::addCard(int place)
{
    auto* card = cards.add(new mixer::EffectCard(place + 1));
    for (auto* box : card->boxes())
        connect(*box);
    card->onChange = [this, place](mixer::SliderBox& box, const Effect& effect) {
        change(box, setEffect(place, effect));
    };
    card->onReplace = [this, place](const Effect& effect) { press(setEffect(place, effect)); };
    card->onSwitch = [this, place] {
        press(switchEffect(place, !isSwitchedOn(context.editor.song().effects[static_cast<size_t>(place)])));
    };
    addAndMakeVisible(card);
}

void MixerPanel::connect(mixer::VolumeControl& control, std::function<Command(Volume)> commandFor)
{
    control.onChange = [this, &control, commandFor](Volume volume) { change(control, commandFor(volume)); };
    // A step to undo of its own, also right after the wheel or while another slider is held.
    control.onType = [this, commandFor](Volume volume) { context.workspace.change(commandFor(volume)); };
    control.onGrab = [this] { grab(); };
    control.beforeMove = [this] { showSong(); }; // The news of a change from elsewhere may still be on its way.
    control.onLetGo = [this] { letGo(); };
}

void MixerPanel::connect(mixer::SliderBox& box)
{
    box.onDragStart = [this] { grab(); };
    box.beforeMove = [this] { showSong(); };
    box.onDragEnd = [this] { letGo(); };
}

void MixerPanel::change(const juce::Component& slider, const Command& command)
{
    if (heldSliders == 0) {
        if (turned != &slider)
            endUndoStep();
        turned = &slider;
        startTimer(mixer::VolumeControl::pauseMilliseconds);
    }
    context.workspace.change(command, this);
}

void MixerPanel::press(const Command& command)
{
    if (!context.workspace.isGridHeld()) // While a finger holds the grid, a second one must not change the song.
        context.workspace.change(command);
    showSong(); // A screen reader may have switched the button by itself.
}

void MixerPanel::grab()
{
    if (heldSliders++ == 0)
        endUndoStep();
}

void MixerPanel::letGo()
{
    if (--heldSliders == 0)
        endUndoStep();
}

void MixerPanel::endUndoStep()
{
    stopTimer();
    turned = nullptr;
    context.workspace.letGoOfSlider(this);
}

void MixerPanel::showSong()
{
    const auto& song = context.editor.song();
    if (std::exchange(shownSong, song.identity.value) != song.identity.value) {
        board.forgetInput();
        for (auto* card : cards)
            card->forgetInput();
    }
    board.show(song);
    for (int place = 0; place < cards.size(); ++place)
        cards[place]->show(song.effects[static_cast<size_t>(place)]);
}

void MixerPanel::resized()
{
    constexpr int spaceBetween = 7;
    auto area = getLocalBounds();
    const int width = (area.getWidth() - spaceBetween * (cards.size() - 1)) / cards.size();
    for (auto* card : cards) {
        card->setBounds(area.removeFromLeft(width));
        area.removeFromLeft(spaceBetween);
    }
}

} // namespace iconsequence
