#include "MixerPanel.h"
#include "../look/SilentTrackText.h"

namespace iconsequence {

namespace {
constexpr int spaceBetween = 4;

Volume usualMasterVolume()
{
    return Song{}.masterVolume;
}

ControlName ofTrack(int track, const char* setting)
{
    return {.owner = ControlName::Owner::track, .number = track + 1, .setting = setting};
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
        const auto settings = [this, track]() -> const TrackSettings& {
            return context.workspace.songOnControls().tracks[static_cast<size_t>(track)];
        };
        auto* strip = tracks.add(new mixer::TrackStrip(track + 1));
        add(*strip, ofTrack(track, "volume"));
        strip->onMute = [this, track, settings] { press(ofTrack(track, "mute"), !settings().mute); };
        strip->onSolo = [this, track, settings] { press(ofTrack(track, "solo"), !settings().solo); };
    }
    add(master, mixer::masterVolume());

    context.songChanges.addChangeListener(this);
    showSong();
}

MixerPanel::~MixerPanel()
{
    context.songChanges.removeChangeListener(this);
    endUndoStep(); // The panel can close while a fader is held.
}

void MixerPanel::add(mixer::VolumeControl& control, const ControlName& name)
{
    control.onChange = [this, &control, name](Volume volume) { change(control, name, volume); };
    control.onStay = [this, &control, name](Volume volume) {
        if (context.workspace.isArmed() && !context.workspace.valueInNote(name))
            change(control, name, volume);
    };
    // A step to undo of its own, also right after the wheel or while another fader is held.
    control.onType = [this, name](Volume volume) { context.workspace.moveControl(name, mixer::toStore(volume)); };
    control.onTakeOutOfNote = [this, name] { context.workspace.takeOutOfNote(name, this); };
    control.onGrab = [this] { grab(); };
    control.beforeMove = [this] { showSong(); }; // The news of a change from elsewhere may still be on its way.
    control.onLetGo = [this] { letGo(); };
    addAndMakeVisible(control);
}

void MixerPanel::change(mixer::VolumeControl& control, const ControlName& name, Volume volume)
{
    if (heldFaders == 0) {
        if (turned != &control)
            endUndoStep();
        turned = &control;
        startTimer(mixer::VolumeControl::pauseMilliseconds);
    }
    context.workspace.moveControl(name, mixer::toStore(volume), this);
}

void MixerPanel::press(const ControlName& name, bool isOn)
{
    if (!context.workspace.isGridHeld()) // While a finger holds the grid, a second one must not change the song.
        context.workspace.moveControl(name, std::string{isOn ? "on" : "off"});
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
    const auto& song = context.workspace.songOnControls();
    const int armings = context.workspace.armings();
    const bool isOtherSong = std::exchange(shownSong, song.identity.value) != song.identity.value;
    if (std::exchange(shownArmings, armings) != armings || isOtherSong) {
        for (auto* track : tracks)
            track->forgetInput();
        master.forgetInput();
    }
    const auto isInNote = [this](const ControlName& name) { return context.workspace.valueInNote(name).has_value(); };
    for (int track = 0; track < trackCount; ++track) {
        tracks[track]->show(song.tracks[static_cast<size_t>(track)], look::whySilent(song.tracks, track));
        tracks[track]->showInNote(isInNote(ofTrack(track, "volume")));
        tracks[track]->showSwitchesInNote(isInNote(ofTrack(track, "mute")), isInNote(ofTrack(track, "solo")));
    }
    master.show(song.masterVolume);
    master.showInNote(isInNote(mixer::masterVolume()));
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
