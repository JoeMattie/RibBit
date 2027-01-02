#pragma once

#include "core/model/Racks.h"
#include "core/playback/Sequencer.h"
#include "synth/engine/HeardValues.h"
#include "synth/engine/PlayableSong.h"
#include "synth/mix/Mixer.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace iconsequence {

struct WriteControl {
    PreparedChange movement;
    std::uint64_t gesture; ///< Zero for a single change without a drag.
};

/// The sounds, faders and effects that are heard: those of the song, and over them what automation notes have changed.
/// The song itself never changes through this.
///
/// A change holds until another automation note changes the same control, or until a person does, also by putting
/// another sound into the slot. It also holds for an oscillator that is off, until it is switched on, and for an effect
/// that is gone, until it is back. When an effect moves to another place, its changes go along. A step that does not
/// simply follow the one before it begins with everything as if the song had played from its beginning up to there.
/// Backwards, every step does. Only what a person has changed holds there too, until the playhead comes to another
/// automation note for the same control.
///
/// After the constructor, every function is safe on the sound thread.
class HeardSettings {
public:
    HeardSettings();

    /// Tells the screen of every change from now on, and of its end. Nothing to tell for an export.
    void showOn(HeardValues* screenToUse) { screen = screenToUse; }

    /// Whether any change holds. If not, everything is as the song has it.
    bool hasChanges() const { return changesThatHold > 0; }
    /// The same, but for a Freeze by hand.
    bool hasChangesOfNotes() const;

    /// Takes in the song that plays now, whenever it is another one than before.
    void follow(const PlayableSong& song);

    /// Makes the changes of the step that has just begun. Call follow() first.
    void beginStep(const PlayableSong& song, const Sequencer& sequencer);

    /// Moves the controls that are on their way to an automation note with Glide. `tick` counts from the start of the
    /// column that plays. Call it after beginStep(), and then every now and then.
    void slide(const PlayableSong& song, const Sequencer& sequencer, double tick);

    void setGesture(std::uint64_t gesture);
    void record(const WriteControl&);
    void hearWrites(const PlayableSong& song);
    void endWrites() { writes.clear(); }

    /// A person has set this control to what the song has already. So that is heard again, until the next automation note.
    void keepByHand(std::size_t control);

    /// A person holds what sounds in the effect there, until endFreezes() or the next automation note about it. Unlike
    /// all other changes, it outlasts a jump. Does nothing for a different kind of effect.
    void freezeByHand(int place, const Song& song, bool isStutter);
    /// Release all held reverbs and stutters.
    void endFreezes();

    /// Ends all changes. Call follow() before anything is played.
    void forgetChanges();

    std::span<const InstrumentSound> instruments() const { return sounds; }

    /// Faders and effects.
    struct Mix {
        FaderPlaces faders;
        HeardRack rack;
        HeardGroups groupEffects;
        HeardMaster masterEffects;
    };
    const Mix& mix() const { return heardMix.front().mix; }

    /// The same as it will be when the step after this one begins. Only while playing. Faders and effects take a moment
    /// to get to a new setting, or they would click. So they set out with this a moment before the step, and its notes
    /// begin with the new sound. What changes in a sound itself needs no such time, and a new note has it at once.
    const Mix& mixOfNextStep(const PlayableSong& song, const Sequencer& sequencer);

private:
    struct Change {
        bool holds = false;
        HeardValue value;
        std::optional<float> inSong; ///< To notice when a person changes it. Empty while the oscillator is off.
        bool isByHand = false; ///< A person has changed it, so it does not slide until the next automation note.

        /// Nothing else that a person does is a change here, because the song has it then.
        bool isFreezeByHand() const { return holds && isByHand; }
    };

    /// What plays in each row, or null.
    using Patterns = std::array<const Pattern*, rowCount>;

    /// What automation makes of a control on one step, when the song plays from its beginning up to there.
    struct Standing {
        float value = 0;      ///< Not a number for one that is as the song has it.
        bool hasNote = false; ///< Whether an automation note on this very step says so.
    };
    struct WhereItStands {
        Identity song;
        PlayPosition position;
        Patterns patterns;

        friend bool operator==(const WhereItStands&, const WhereItStands&) = default;
    };

    static Patterns playingPatterns(const PlayableSong& song, const Sequencer& sequencer);
    static Patterns patternsAfter(
        const PlayableSong& song, const Sequencer& sequencer, const Sequencer::StepAfter& after);
    void show(std::size_t control);
    void forgetChangesOfNotes();
    void end(std::size_t control);
    void endByHand(std::size_t control);
    void takeOver(const PlayableSong& song);
    void exchangeEffects(int one, int other);
    void beginColumn(const PlayableSong& song, const Sequencer& sequencer);
    void changeOnStep(const PlayableSong& song, const Sequencer& sequencer, int step);
    void goBack(const PlayableSong& song, const Sequencer& sequencer);
    void workOutStanding(const PlayableSong& song, const Patterns& patterns, const PlayPosition& position);
    bool staysByHand(std::size_t control) const { return changes[control].isByHand && !standing[control].hasNote; }
    bool hasSlidTo(std::size_t control, float value, std::int64_t tick) const;
    bool hasSlidBackTo(std::size_t control, float value, const std::optional<std::int64_t>& tick) const;
    void startComingMixAnew(const PlayableSong& song, const PlayPosition& position);
    void slideComingMix(const PlayableSong& song, const PlayPosition& position, PlayDirection direction);
    void takeComingMixBack(const PlayableSong& song, const Patterns& patterns, const PlayPosition& position);
    void change(std::size_t control, HeardValue value, const PlayableSong& song);
    void endChange(std::size_t control, const PlayableSong& song);
    void write(std::size_t control, HeardValue value);
    void writeSetting(const automated::Setting& setting, float value);
    bool hasOtherWave(std::size_t instrument, std::size_t oscillator) const;
    void writeWave(std::size_t instrument, std::size_t oscillator, const PlayableSong& song);

    std::vector<WriteControl> writes;
    std::uint64_t currentGesture = 1;
    HeardValues* screen = nullptr;
    std::vector<Change> changes; ///< By the numbers in SongAutomation.h.
    std::size_t changesThatHold = 0;
    bool isAnyByHand = false;
    std::optional<Identity> followed;
    EffectIdentities effects; ///< In the last song.

    /// In a loop, changes stay. So a slide that is under way when a loop goes back, or that begins with a column, begins
    /// from what is heard there, whatever the song had when it came there first.
    struct ColumnStart {
        int column = 0; ///< As columnsBegun counts. 0 is none.
        float value = 0;
    };
    std::vector<ColumnStart> slideStarts; ///< By control.

    /// Tells a slide from every other one of its control, also after a change of the song that leaves it alone.
    struct Way {
        float from = 0;
        float to = 0;
        std::int64_t begins = 0;
        std::int64_t ends = 0;
        std::uint64_t call = 0; ///< Of slide(), when it moved the control last. An edit can take a slide out for a while.

        friend bool operator==(const Way&, const Way&) = default;
    };
    std::uint64_t slideCalls = 0;
    /// What has moved a control last, if that was a slide. Only for those that the rack goes by, from firstOfTracks on.
    std::vector<std::optional<Way>> ways;
    static Way wayAlong(const Slide& slide, std::uint64_t call);
    std::optional<Way> wayOf(std::size_t control) const;
    void setWay(std::size_t control, const std::optional<Way>& way);

    // Only for going backwards. It is the same on every visit to a step, so it is worked out once for the mix that sets
    // out for the step and for the step itself.
    std::vector<Standing> standing; ///< By control. Only those of SongAutomation::controls() count.
    std::optional<WhereItStands> whereItStands;

    int columnsBegun = 0;                 ///< Since the song started anew, or has gone backwards.
    std::optional<int> lastPlace;

    std::vector<InstrumentSound> sounds;

    struct MixWithSwitches {
        void takeOver(const Song& song);
        /// Does nothing for a control of an instrument.
        void write(std::size_t control, HeardValue value);
        /// `place` counts as in Racks.h.
        HeardEffect& effectAt(int place);

        Mix mix;
        // Of these two, only MUTE and SOLO count here.
        std::array<TrackSettings, trackCount> switches{};
        std::array<TrackGroupSettings, rowCount> switchesOfGroups{};
    };
    // One of each. They have every setting of every effect in them, so inside of here a player would get too large.
    std::vector<MixWithSwitches> heardMix;
    std::vector<MixWithSwitches> comingMix; ///< The one from mixOfNextStep().
};

} // namespace iconsequence
