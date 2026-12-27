#include "DriveWait.h"

namespace iconsequence {

void DriveWait::begin(const BrowsedDisk& times, bool isQuiet)
{
    says = Says::nothing;
    millisecondsMore = isQuiet ? 0 : times.millisecondsUntilNoAnswer - times.millisecondsUntilReading;
    startTimer(isQuiet ? times.millisecondsUntilNoAnswer : times.millisecondsUntilReading);
}

void DriveWait::end()
{
    stopTimer();
    says = Says::nothing;
}

juce::String DriveWait::text() const
{
    switch (says) {
    case Says::nothing:
        break;
    case Says::reading:
        return juce::String::fromUTF8("Reading\xe2\x80\xa6");
    case Says::noAnswer:
        return "This drive does not answer. You can go on with another folder.";
    }
    return {};
}

void DriveWait::timerCallback()
{
    const auto goesOn = millisecondsMore > 0;
    says = goesOn ? Says::reading : Says::noAnswer;
    goesOn ? startTimer(std::exchange(millisecondsMore, 0)) : stopTimer();
    if (!goesOn && gaveUp)
        gaveUp();
    changed();
}

} // namespace iconsequence
