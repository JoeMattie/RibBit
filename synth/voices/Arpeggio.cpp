#include "synth/voices/Arpeggio.h"

#include <cmath>

namespace iconsequence {

namespace {

constexpr std::array boxes{Control::arpeggio2, Control::arpeggio3, Control::arpeggio4, Control::arpeggio5};
static_assert(1 + boxes.size() == ArpPitches::count);

} // namespace

void Arpeggio::start(const Note& note, const OscillatorSound& sound)
{
    *this = {};
    own = note.arp;
    aimAt(sound);
}

void Arpeggio::slideTo(const Note& note)
{
    for (std::size_t place = 0; place < wanted.count; ++place)
        slideFrom.semitones[place] = semitones(place);
    slideFrom.count = wanted.count;
    slid = 0;
    own = note.arp;
}

void Arpeggio::aimAt(const OscillatorSound& sound)
{
    if (stays)
        return;
    wanted = wantedFrom(sound);
    isTogether = sound.chosenAmount(Control::arpeggioSpeed) == 0;
    if (!takesTurns())
        turn = 0;
}

Arpeggio::Pitches Arpeggio::wantedFrom(const OscillatorSound& sound) const
{
    Pitches found;
    const auto add = [&](double semitones) { found.semitones[found.count++] = semitones; };
    if (own) {
        for (std::size_t place = 0; place < ArpPitches::count; ++place)
            if (const auto semitones = own->at(place))
                add(*semitones);
    } else if (sound.choice<bool>(Control::arpeggio)) {
        add(0); // The root.
        for (const Control box : boxes)
            if (const auto semitones = static_cast<double>(sound[box]); !isOff(controlInfo(box), semitones))
                add(semitones);
    }
    return found;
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
    return wanted.count > 0 ? semitones(static_cast<std::size_t>(turn % wanted.count)) : 0;
}

bool takesTurns(const Note& note, const OscillatorSound& sound)
{
    Arpeggio pitches;
    pitches.start(note, sound);
    return pitches.takesTurns();
}

} // namespace iconsequence
