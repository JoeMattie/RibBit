#include "MixerPanel.h"
#include "../look/SilentTrackText.h"

namespace iconsequence {

namespace {
constexpr int spaceBetween = 4;

// The wheel and the arrow keys have no end that anyone hears of. A pause this long is taken for one.
constexpr int pauseMilliseconds = 500;

Volume usualMasterVolume()
{
    return Song{}.masterVolume;
}
} // namespace

MixerPanel::MixerPanel(AppContext& contextToUse)
    : context(contextToUse),
      shownSong(context.editor.song().identity.value),
      master("Master", "Master volume", usualMasterVolume())
{
    setTitle("Mixer");
    setFocusContainerType(FocusContainerType::focusContainer);

    for (int track = 0; track < trackCount; ++track) {
        const auto settings = [this, track] { return context.editor.song().tracks[static_cast<size_t>(track)]; };
        auto* strip = tracks.add(new mixer::TrackStrip(track + 1));
        add(*strip, [track](Volume volume) { return setTrackVolume(track, volume); });
        strip->onMute = [this, track, settings] { press(setMuted(track, !settings().mute)); };
        strip->onSolo = [this, track, settings] { press(setSolo(track, !settings().solo)); };
    }
    add(master, [](Volume volume) { return setMasterVolume(volume); });

    context.songChanges.addChangeListener(this);
    showSong();
}

MixerPanel::~MixerPanel()
{
    context.songChanges.removeChangeListener(this);
    endUndoStep(); // The panel can close while a fader is held.
}

void MixerPanel::add(mixer::VolumeControl& control, std::function<Command(Volume)> commandFor)
{
    control.onChange = [this, &control, commandFor](Volume volume) { change(control, commandFor(volume)); };
    // A step to undo of its own, also right after the wheel or while another fader is held.
    control.onType = [this, commandFor](Volume volume) { context.workspace.change(commandFor(volume)); };
    control.onGrab = [this] { grab(); };
    control.beforeMove = [this] { showSong(); }; // The news of a change from elsewhere may still be on its way.
    control.onLetGo = [this] { letGo(); };
    addAndMakeVisible(control);
}

void MixerPanel::change(mixer::VolumeControl& control, const Command& command)
{
    if (heldFaders == 0) {
        if (turned != &control)
            endUndoStep();
        turned = &control;
        startTimer(pauseMilliseconds);
    }
    context.workspace.change(command, this);
}

void MixerPanel::press(const Command& command)
{
    if (!context.workspace.isDragging()) // While a finger holds the grid, a second one must not change the song.
        context.workspace.change(command);
    showSong(); // A screen reader may have switched the button by itself.
}

void MixerPanel::grab()
{
    if (heldFaders++ == 0)
        endUndoStep();
}

void MixerPanel::letGo()
{
    if (--heldFaders == 0)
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
        for (auto* track : tracks)
            track->forgetInput();
        master.forgetInput();
    }
    for (int track = 0; track < trackCount; ++track)
        tracks[track]->show(song.tracks[static_cast<size_t>(track)], look::whySilent(song.tracks, track));
    master.show(song.masterVolume);
}

void MixerPanel::paint(juce::Graphics& g)
{
    // Each number stands between two faders. The lines show which one it belongs to, and the bright ones which tracks
    // belong together.
    for (int index = 0; index < tracks.size(); ++index) {
        const bool endsGroup = (index + 1) % tracksInPattern == 0;
        const int thickness = endsGroup ? 2 : 1;
        g.setColour(endsGroup ? look::colour::textQuiet : look::colour::divider);
        g.fillRect(tracks[index]->getRight() + (spaceBetween - thickness) / 2, 0, thickness, getHeight());
    }
}

void MixerPanel::resized()
{
    auto area = getLocalBounds();
    const auto place = [&area](mixer::VolumeControl& control) {
        control.setBounds(area.removeFromLeft(mixer::VolumeControl::width));
        area.removeFromLeft(spaceBetween);
    };
    for (auto* track : tracks)
        place(*track);
    place(master);
}

} // namespace iconsequence
