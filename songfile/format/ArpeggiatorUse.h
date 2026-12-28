#pragma once

#include "core/model/Song.h"
#include "songfile/format/SoundRules.h"

#include <bitset>

namespace iconsequence {

// The first release with an arpeggiator left its settings out of a file while they were untouched, and the speed was
// 4 per step then. So that is what a file without them means wherever the arpeggiator can be heard, for good. Where
// nobody can hear it, they are those of a new sound. So a new song without an arpeggiator needs no newer version
// number, and the sounds of an old one are still those that come with the app.

/// The instruments of a song whose arpeggiator can be heard although their own Arp is off: an arp note plays them, or
/// an automation note switches Arp on. All of them count when a note does not say which one it means.
class ArpeggiatorUse {
public:
    explicit ArpeggiatorUse(const Song& song);

    /// The number counts from 1.
    bool has(int instrument) const { return isAnywhere || instruments.test(static_cast<std::size_t>(instrument)); }

private:
    std::bitset<InstrumentNumber::highest + 1> instruments;
    bool isAnywhere = false;
};

/// Adds the settings of the arpeggiator that the file left out. `isPlayed` is what ArpeggiatorUse says. It is false for
/// a sound that does not belong to an instrument.
void fillArpeggiator(ControlValues& settings, const SoundRules& rules, bool isPlayed);

} // namespace iconsequence
