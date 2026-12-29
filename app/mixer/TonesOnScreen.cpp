#include "TonesOnScreen.h"

namespace iconsequence::mixer {

TonesOnScreen::TonesOnScreen(AppContext& contextToUse) : context(contextToUse)
{
    context.sound.addChangeListener(this);
    askForRate();
}

TonesOnScreen::~TonesOnScreen()
{
    context.sound.removeChangeListener(this);
    context.engine.watchedSound().watch(std::nullopt); // The panel can close while the view is open.
}

void TonesOnScreen::open(int place)
{
    context.engine.watchedSound().watch(place);
}

void TonesOnScreen::close()
{
    context.engine.watchedSound().watch(std::nullopt);
    tones = {};
}

bool TonesOnScreen::update()
{
    return tones.update(context.engine.watchedSound(), rate, HeardTones::Clock::now(), context.heard.delaySeconds());
}

// The sound device has begun anew, maybe with another sample rate. What came before does not fit to that.
void TonesOnScreen::changeListenerCallback(juce::ChangeBroadcaster*)
{
    askForRate();
    auto& watched = context.engine.watchedSound();
    watched.watch(watched.place());
    tones = {};
    onNewDevice();
}

void TonesOnScreen::askForRate()
{
    if (const auto now = context.sound.status().sampleRate; now > 0)
        rate = now;
}

} // namespace iconsequence::mixer
