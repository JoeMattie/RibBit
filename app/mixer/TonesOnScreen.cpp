#include "TonesOnScreen.h"

namespace iconsequence::mixer {

TonesOnScreen::TonesOnScreen(AppContext& contextToUse, std::optional<int> pedalToUse)
    : context(contextToUse), pedal(pedalToUse)
{
    context.sound.addChangeListener(this);
    askForRate();
}

TonesOnScreen::~TonesOnScreen()
{
    context.sound.removeChangeListener(this);
    watched().watch(std::nullopt); // The panel can close while the view is open.
}

void TonesOnScreen::open(int place)
{
    watched().watch(place);
}

void TonesOnScreen::close()
{
    watched().watch(std::nullopt);
    tones = {};
}

bool TonesOnScreen::update()
{
    return tones.update(watched(), rate, HeardTones::Clock::now(), context.heard.delaySeconds());
}

// The sound device has begun anew, maybe with another sample rate. What came before does not fit to that.
void TonesOnScreen::changeListenerCallback(juce::ChangeBroadcaster*)
{
    askForRate();
    watched().watch(place());
    tones = {};
    onNewDevice();
}

void TonesOnScreen::askForRate()
{
    if (const auto now = context.sound.status().sampleRate; now > 0)
        rate = now;
}

WatchedSound& TonesOnScreen::watched() const
{
    return pedal ? context.engine.watchedSoundOnPedal(*pedal) : context.engine.watchedSound();
}

} // namespace iconsequence::mixer
