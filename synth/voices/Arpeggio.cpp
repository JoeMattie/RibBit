#include "synth/voices/Arpeggio.h"

#include <cmath>

namespace iconsequence {

namespace {

constexpr std::array boxes{
    Control::arpeggio1, Control::arpeggio2, Control::arpeggio3, Control::arpeggio4, Control::arpeggio5};
static_assert(boxes.size() == ArpPitches::count);

double pitchesPerStep(const PlayedControls& controls)
{
    const auto speed = controls.choice<std::size_t>(Control::arpeggioSpeed);
    return controlInfo(Control::arpeggioSpeed).choices[speed].amount;
}

} // namespace

void Arpeggio::start(const Note& note, const PlayedControls& controls)
{
    own = note.arp;
    wanted = wantedFrom(controls);
    slideFrom = {};
    slid = 1;
    isTogether = pitchesPerStep(controls) == 0;
    passed.start();
}

void Arpeggio::slideTo(const Note& note)
{
    for (std::size_t place = 0; place < wanted.count; ++place)
        slideFrom.semitones[place] = semitones(place);
    slideFrom.count = wanted.count;
    slid = 0;
    own = note.arp;
}

void Arpeggio::aimAt(const PlayedControls& controls, double framesPerStep)
{
    const bool hadNone = wanted.count == 0;
    wanted = wantedFrom(controls);
    const double speed = pitchesPerStep(controls);
    isTogether = speed == 0;
    if (hadNone || isTogether)
        passed.start(); // Taking turns again, they begin with the first one.
    passed.setSpeed(speed / framesPerStep);
}

Arpeggio::Pitches Arpeggio::wantedFrom(const PlayedControls& controls) const
{
    Pitches found;
    if (!own && controls[Control::arpeggio] == 0)
        return found;
    for (std::size_t place = 0; place < boxes.size(); ++place) {
        const double set = controls[boxes[place]];
        const bool isLeftOut = own ? !own->at(place) : isOff(controlInfo(boxes[place]), set);
        if (!isLeftOut)
            found.semitones[found.count++] = own ? *own->at(place) : set;
    }
    return found;
}

int Arpeggio::framesUntilNext() const
{
    return wanted.count > 1 && !isTogether ? passed.framesUntil(passed.passed() + 1) : longestTick;
}

void Arpeggio::moveOn(int frames)
{
    if (!isTogether)
        passed.move(frames);
}

double Arpeggio::semitones(std::size_t place) const
{
    if (place >= wanted.count)
        return 0;
    const double to = wanted.semitones[place];
    return place < slideFrom.count ? std::lerp(slideFrom.semitones[place], to, slid) : to;
}

double Arpeggio::semitones() const
{
    return wanted.count > 0 ? semitones(static_cast<std::size_t>(passed.passed()) % wanted.count) : 0;
}

} // namespace iconsequence
