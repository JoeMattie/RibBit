#pragma once

#include "core/model/Instrument.h"
#include "core/model/Values.h"
#include "core/support/MapCount.h"

#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace iconsequence {

// An automation note stands on the back of a pattern. When the song gets to its step, it gives new values to a few
// controls. Everything else stays as it was. A change holds until another automation note changes the same control, and
// it never gets into the settings of the song.

/// The new values, by the names of the controls. A name is never used for something else, because song files hold it:
///
///   instrument.6.cutoff       a setting of instrument 6, by its name in the file: the id in ControlTable.h. It belongs to
///                             the first oscillator or, such as glide_time, to the whole sound.
///   instrument.6.oscillator.2.cutoff   the same for one of its other oscillators, 2 to 4
///   track.3.volume            the fader of track 3, from 0 to 100, and track.3.mute and track.3.solo, "on" or "off"
///   track.3.send_5            what track 3 sends to FX 5, from 0 to 100, whatever effect stands there
///   group.2.volume            the same for the second four tracks together, and group.2.mute and group.2.solo
///   master.volume             from 0 to 100
///   effect.5.filter.cutoff    a setting of the filter in FX 5, by its names in EffectControls.h. While something else
///                             stands there, it does nothing.
///   effect.4.eq.band.2.gain   the same for a band of the EQ in FX 4, 1 to 5
///   master.effect.2.eq.on     the same for an effect of Master, in its places 1 to 4
///   group.2.effect.1.eq.on    the same for the second four tracks together, in their places 1 to 4
///   own_instrument.2.cutoff   the same for the second of the four tracks that the pattern stands on, and for the
///   own_track.2.volume        instrument with the number of that track. These go along to another row.
///   own_group.volume          and for these four tracks together, also own_group.effect.1.eq.on
///
/// Numbers count from 1, as on screen. The own ones are for Instrument Track Lock Mode. A name that this app does not
/// know comes from a newer one. It is kept, and does nothing.
using ControlChanges = std::map<std::string, ControlValue>;

struct AutomationNote {
    ControlChanges changes;
    /// The controls slide to the new values and get there on this step. The slide begins at the last automation note
    /// before it that changes the same control, also in an earlier column. When there is none, it begins at the start of
    /// this column, with the setting of the song. A choice, a pitch of the arpeggiator, MUTE and SOLO do not slide. They
    /// change on this step.
    bool glide = false;
    MapCount mapCount{};

    friend bool operator==(const AutomationNote&, const AutomationNote&) = default;
};

/// What a name in ControlChanges says.
struct ControlName {
    enum class Owner {
        instrument, track, master, ownInstrument, ownTrack, effect, masterEffect, trackGroup, ownTrackGroup,
        groupEffect, ownGroupEffect
    };

    Owner owner = Owner::master;
    /// Of the instrument, the track, the row of four tracks or the place of the effect, from 1. For the own ones, it
    /// counts in the pattern. 0 for the master and for the four tracks of the pattern together.
    int number = 0;
    std::string setting; ///< Only that of an effect can have dots, as in "band.2.gain".
    int oscillator = 1; ///< Of an instrument, 1 to 4. Settings of the whole sound stand with the first.
    std::string kind{}; ///< Of an effect, such as "filter". It may be one that this app does not have.
    int group = 0;      ///< Of an effect of four tracks together, the number of their row from 1. Otherwise 0.

    /// Empty when the name has another form. There is only one way to write each name, so two different names never mean
    /// the same thing. The setting may still be one that this app does not have. A few settings of an instrument have no
    /// name, such as Chord and Roll, because automation notes cannot change them.
    static std::optional<ControlName> from(std::string_view text);
    std::string text() const;

    /// Of any rack.
    bool isOfEffect() const;

    /// A setting of an effect, by its names in EffectControls.h. The places of all racks count as in Racks.h.
    static ControlName ofEffect(int place, std::string_view kind, std::string_view setting);
    /// The way back. Empty for the name of anything else, and for an own one, which has a place only in a row.
    std::optional<int> placeOfEffect() const;

    /// What an own name means while the pattern plays in this row, which counts from 0. Other names stay as they are.
    ControlName inRow(int row) const;
    /// The way back: the own name, when the control belongs to a track of this row, to the instrument of one, or to all
    /// four tracks or an effect of them.
    ControlName ownOf(int row) const;
    bool isOwn() const;

    friend bool operator==(const ControlName&, const ControlName&) = default;
};

/// What a send is called as a setting of a track: "send_5" for FX 5, the place that counts 4 from 0.
std::string nameOfSend(int place);
/// The way back. Empty for every other setting.
std::optional<int> placeOfSend(std::string_view setting);

} // namespace iconsequence
