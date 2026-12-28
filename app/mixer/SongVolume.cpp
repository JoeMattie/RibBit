#include "SongVolume.h"
#include "../controls/NumberControl.h"

namespace iconsequence {

namespace {
/// Jumps to a click. That one can be the first of a double-click, which is one step to undo as a whole. So a click
/// leaves the step open, and what comes next tells whether it is over.
class JumpingSlider final : public mixer::VolumeSlider {
public:
    explicit JumpingSlider(std::function<void()> whenStepIsOver)
        : VolumeSlider(LinearHorizontal, Song{}.masterVolume), stepIsOver(std::move(whenStepIsOver))
    {
        setMouseClickGrabsKeyboardFocus(false);
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (isPressFromOther(event))
            return;
        followsClick = event.getNumberOfClicks() > 1;
        if (!followsClick)
            stepIsOver();
        VolumeSlider::mouseDown(event);
    }

    void mouseDrag(const juce::MouseEvent& event) override
    {
        if (isFromOther(event))
            return;
        if (event.mouseWasDraggedSinceMouseDown() && std::exchange(followsClick, false))
            stepIsOver(); // That was a click, and this is a drag.
        VolumeSlider::mouseDrag(event);
    }

    void mouseUp(const juce::MouseEvent& event) override
    {
        VolumeSlider::mouseUp(event);
        if (event.mouseWasDraggedSinceMouseDown() && !isFromOther(event))
            stepIsOver();
    }

private:
    std::function<void()> stepIsOver;
    bool followsClick = false; // Quickly, and in the same place.
};
} // namespace

SongVolume::SongVolume(AppContext& contextToUse)
    : VolumeControl("Volume", "Volume", std::make_unique<JumpingSlider>([this] { endUndoStep(); })),
      context(contextToUse),
      shownSong(context.editor.song().identity.value)
{
    const juce::String what = "Volume of the whole song, the same as Master in the mixer, from 0 to 100%";
    slider->setTooltip(what);
    number.setTooltip(what + ". Click to type");
    number.setFont(look::font::readout());

    onChange = [this](Volume volume) { change(volume); };
    onStay = [this](Volume volume) {
        if (context.workspace.isArmed() && !context.workspace.valueInNote(mixer::masterVolume()))
            change(volume);
    };
    onType = [this](Volume volume) { context.workspace.moveControl(mixer::masterVolume(), mixer::toStore(volume)); };
    onGrab = [this] {
        isHeld = true;
        stopTimer();
    };
    onTakeOutOfNote = [this] { context.workspace.takeOutOfNote(mixer::masterVolume(), this); };
    beforeMove = [this] { showSong(); }; // The news of a change from elsewhere may still be on its way.
    onLetGo = [this] {
        isHeld = false;
        endUndoStepAfterPause();
    };

    context.songChanges.addChangeListener(this);
    showSong();
}

SongVolume::~SongVolume()
{
    context.songChanges.removeChangeListener(this);
    slider->onDragEnd = nullptr; // JUCE can still call it while it deletes a slider that a hand holds.
    endUndoStep();
}

void SongVolume::change(Volume volume)
{
    if (!isHeld)
        endUndoStepAfterPause(); // The wheel.
    context.workspace.moveControl(mixer::masterVolume(), mixer::toStore(volume), this);
}

void SongVolume::endUndoStepAfterPause()
{
    startTimer(juce::jmax(pauseMilliseconds, juce::MouseEvent::getDoubleClickTimeout()));
}

void SongVolume::endUndoStep()
{
    stopTimer();
    context.workspace.letGoOfSlider(this);
}

void SongVolume::showSong()
{
    const auto& song = context.workspace.songOnControls();
    const int armings = context.workspace.armings();
    const bool isOtherSong = std::exchange(shownSong, song.identity.value) != song.identity.value;
    if (std::exchange(shownArmings, armings) != armings || isOtherSong)
        forgetInput();
    show(song.masterVolume);
    showInNote(context.workspace.valueInNote(mixer::masterVolume()).has_value());
}

void SongVolume::paint(juce::Graphics& g)
{
    NumberControl::paintName(g, getName(), number.getBounds());
}

void SongVolume::resized()
{
    NumberControl::place(getLocalBounds(), number, *slider);
}

} // namespace iconsequence
