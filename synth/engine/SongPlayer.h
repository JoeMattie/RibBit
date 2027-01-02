#pragma once

#include "core/playback/Sequencer.h"
#include "core/playback/SongNames.h"
#include "synth/engine/HeardSettings.h"
#include "synth/engine/Metronome.h"
#include "synth/engine/PlayableSong.h"
#include "synth/engine/StepTimes.h"
#include "synth/engine/Synth.h"
#include "synth/mix/Mixer.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <variant>
#include <vector>

namespace iconsequence {

/// Something to do at the beginning of the next block. SongPlayer has a function for each.
///
/// The song may be edited before that. So a command from the screen also names what it means, and then
/// the name counts. Without one, places count in the song that the next block plays.
struct PlayFromStep {
    PlayPosition from;
    std::optional<StepName> name = {};
    std::optional<int> ticksLate = {}; ///< When it goes on in the beat of another song. See Sequencer::play().
    std::uint64_t press = 0;           ///< With two songs, which of all presses of Play and Stop it was.
};
struct JumpToStep {
    PlayPosition to;
    std::optional<StepName> name = {};
};
struct JumpToPlace {
    int place;
    std::optional<Identity> name = {};
};
struct StopPlaying {
    std::uint64_t press = 0; ///< See PlayFromStep.
    bool endsBoth = false;   ///< See LiveEngine::stopBoth().
};
struct SetPlayOptions {
    PlayOptions options;
    std::optional<GroupName> group = {};
    bool isSameGroup = false; ///< The group from before, which an edit has given other ends.
};
/// What a person holds down to hear a note outside the song.
struct Touch {
    enum class Kind { key, slot, stepButton, preview };

    Kind kind = Kind::key;
    int step = 0; ///< Of the slot or the button.

    friend bool operator==(const Touch&, const Touch&) = default;
};
/// While the song plays, only a key and a preview sound. A key takes its track over, and a preview sounds beside it.
struct SoundNote {
    int track;
    Note note;
    std::optional<int> steps;
    Touch by = {};
    std::optional<std::uint32_t> visit = {}; ///< The one in which the song leaves the track to a key.
};
/// Does nothing when something else has started a note on the track since.
struct LetGoOfNote {
    int track;
    Touch by = {};
    std::optional<std::uint32_t> visit = {}; ///< The one that ends the note of a key. At once when it has begun.
};
/// More keys belong to the one that sounds on this track. Does nothing when no key does.
struct ChangeChordOfKey {
    int track;
    ArpPitches chord;
};
struct SetMetronome {
    bool isOn;
};
struct SetHalfSpeed {
    bool isOn;
};
struct SetDirection {
    PlayDirection direction;
    bool hasKeptSound = false; ///< Backwards, the sound comes from a KeptSound and not from the notes.
};
/// In this visit, the song leaves the track alone.
struct LeaveOutStep {
    int track;
    std::uint32_t visit;
};
/// A person has set a control to the value that the song has already, so no other song comes that says so.
struct KeepByHand {
    std::size_t control; ///< By the numbers in SongAutomation.h.
};
/// A person holds what sounds in the reverb or stutter in this place, or lets it go. See Racks.h for the places.
struct SetFreeze {
    int place;
    bool isOn;
    bool isStutter = false;
};
using PlayerCommand = std::variant<PlayFromStep,
    JumpToStep,
    JumpToPlace,
    StopPlaying,
    SetPlayOptions,
    SoundNote,
    LetGoOfNote,
    ChangeChordOfKey,
    LeaveOutStep,
    SetMetronome,
    SetHalfSpeed,
    SetDirection,
    KeepByHand,
    WriteControl,
    SetFreeze>;

/// Plays a song into memory: sequencer, synth and mixer together. The live engine and the exporters
/// both use it, so an exported song sounds like the one in the app. Only the live engine turns on the click of
/// the metronome, half speed, another direction, the solo of an oscillator and a Freeze by hand, so an export never has
/// them.
///
/// It uses no threads or locks. After the constructor, every function is safe on the sound thread, as
/// long as no more than mostWaiting commands are given between two blocks.
///
/// Commands wait for the next block that has any samples. There, each one adds its note events to the
/// block's list, in the order the commands came, and the notes of the song follow. When it is told to
/// start and then to stop or start again at the same moment, only the last one of these is heard.
class SongPlayer {
public:
    static constexpr std::size_t mostWaiting = 1024;

    explicit SongPlayer(double sampleRate, PlayOptions options = {}, Limiting limiting = Limiting::byMixer);

    /// See HeardSettings. Call it while nothing is rendered.
    void setGesture(std::uint64_t gesture) { heard.setGesture(gesture); }
    void showHeardOn(HeardValues* screen) { heard.showOn(screen); }

    /// Allocates what the effects of the groups and of Master in this song need. Without it, a delay or a reverb there
    /// is not heard. Call it before render() gets the song. The sound thread may go on meanwhile. See
    /// EffectChain::makeRoomFor().
    void makeRoomFor(const Song& song) { mixer.makeRoomFor(song); }

    /// Goes on with the song where another player is, for a change of sample rate. See
    /// Sequencer::carryOnFrom(). Notes that sound now are not taken over.
    void carryOnFrom(const SongPlayer& old);

    void add(const PlayerCommand& command) { waiting.push_back(command); }

    /// Starts at this step. Notes that still ring from before are cut off, except the one that sound()
    /// started without a number of steps, until letGo() comes: a key that is held goes on.
    void play(const PlayPosition& from) { add(PlayFromStep{from}); }
    void stop() { add(StopPlaying{}); }

    /// See Sequencer.
    void jumpTo(const PlayPosition& to) { add(JumpToStep{to}); }
    void jumpToPlace(int place) { add(JumpToPlace{place}); }

    /// True once after a jump could not happen when its time came, or a named play when its place or
    /// pattern was gone.
    bool takeRefusal();

    void setOptions(const PlayOptions& options) { add(SetPlayOptions{options}); }

    /// Sounds a note outside the pattern, on this track. It sounds until letGo(), until the song starts
    /// or stops a note on the track, or for this many steps if a number is given.
    void sound(int track, const Note& note, std::optional<int> steps = std::nullopt)
    {
        add(SoundNote{track, note, steps});
    }

    /// Lets go of the note that sound() started. Does nothing once the song has taken the track over.
    void letGo(int track) { add(LetGoOfNote{track}); }

    /// Only this oscillator of its sound is heard from the next render() on, or all of them again.
    void setSolo(const std::optional<OscillatorSolo>& solo) { synth.setSolo(solo); }

    /// Only this band of its EQ is heard from the next render() on, or all of it again. Live only, never in exports.
    void setEqSolo(const std::optional<EqBandSolo>& solo) { eqSolo = solo; }

    /// Auditions this Maximizer's latency-matched dry input at matched loudness, or returns to normal limiting.
    /// Live only: never in a song, Undo, automation notes or exports. Resets on Stop or song switch.
    void setMaximizerCompare(const std::optional<MaximizerCompare>& compare) { maximizerCompare = compare; }
    std::optional<MaximizerCompare> maximizerCompareNow() const { return maximizerCompare; }

    /// What comes out of each EQ and filter on screen goes there too. It has to last as long as the player.
    void showSoundsTo(WatchedSounds& watched) { watchedSounds = &watched; }
    /// The same for how much each compressor squashes.
    void showCompressorsTo(WatchedPlaces& watched) { watchedCompressors = &watched; }
    /// And for what goes through the one that is on screen.
    void showCompressorTo(WatchedCompressor& watched) { watchedCompressor = &watched; }
    /// And for how loud each reverb and each amp is.
    void showReverbsTo(WatchedPlaces& watched) { watchedReverbs = &watched; }
    /// And for how far each gate is open.
    void showGatesTo(WatchedPlaces& watched) { watchedGates = &watched; }
    /// And for how loud the sound is that goes into each effect with a picture of it.
    void showLoudnessInTo(WatchedPlaces& watched) { watchedLoudnessIn = &watched; }
    /// And for where the cutoff of each filter stands.
    void showCutoffsTo(WatchedPlaces& watched) { watchedCutoffs = &watched; }
    /// And for the sweep of each flanger.
    void showFlangerSweepsTo(WatchedPlaces& watched) { watchedFlangerSweeps = &watched; }
    /// And for how loud the sound is that goes into each delay.
    void showDelaysTo(WatchedDelays& watched) { watchedDelays = &watched; }
    /// And for what the tracks send to the delay or the reverb that is on screen.
    void showSendsTo(WatchedSends& watched) { watchedSends = &watched; }

    void showStuttersTo(WatchedStutters& watched) { watchedStutters = &watched; }

    /// And for the round of each pumper.
    void showRoundsTo(WatchedRounds& watched) { watchedRounds = &watched; }
    /// And for how far each band of each EQ is reacting to its Threshold.
    void showEqsTo(WatchedEqs& watched) { watchedEqs = &watched; }
    /// And for the 3-second short-term LUFS of each Maximizer.
    void showLufsTo(WatchedLufs& watched) { watchedLufs = &watched; }
    /// And for Shoot-mode bumper hits of each Distortion pedal.
    void showBumperHitsTo(WatchedBumperHits& watched) { watchedBumperHits = &watched; }
    /// And for the active step playhead of each Tremolo in Steps mode.
    void showTremoloStepsTo(WatchedTremoloSteps& watched) { watchedTremoloSteps = &watched; }

    /// Replaces what is in `out`, which may be of any length.
    /// `times` learns when each step plays. `lastCommand` is the number of the last command from add().
    /// The click of the metronome is added to the block of `clicks` if there is one, which is as long as `out`.
    Levels render(const PlayableSong& song,
        StereoBlock out,
        StepTimes* times = nullptr,
        std::uint64_t lastCommand = 0,
        const std::optional<ClicksApart>& clicks = std::nullopt);

    /// Carries out the commands that wait, and says in how many frames the next step begins. Empty while nothing plays.
    /// What is added after this still counts from the beginning of the next render(), which has to be for this song.
    std::optional<std::int64_t> framesUntilNextStep(const PlayableSong& song);
    /// Which step that is. Only while playing.
    Sequencer::NextStep nextStep(const PlayableSong& song) const { return sequencer.nextStep(song.song()); }

    /// The state and the step after the last render().
    PlayState state() const { return sequencer.state(); }
    const PlayPosition& position() const { return sequencer.position(); }

    /// See Sequencer::playingColumn().
    std::optional<Identity> playingColumn() const { return sequencer.playingColumn(); }
    bool isJumpWaiting() const { return sequencer.isJumpWaiting(); }
    /// True once every note has faded out and the last echo is over.
    bool isSilent() const { return synth.isSilent() && mixer.isSilent(); }
    /// Whether nothing plays, sounds or is held. When it stays like that for a while, also the last fader has arrived,
    /// and render() changes nothing any more until there is a command or another song.
    bool isAtRest() const;

    /// An export skips the delay of the sends, groups, Master and limiter at the beginning.
    int delayFrames(const Song& song) const
    {
        return mixer.delayFrames(rackOf(song), groupEffectsOf(song), chainOf(song.masterEffects));
    }
    /// After the first render, include any switches set by opening automation.
    int heardDelayFrames(const Song& song) const
    {
        if (!heard.hasChanges())
            return delayFrames(song);
        const auto& mix = heard.mix();
        return mixer.delayFrames(mix.rack, mix.groupEffects, mix.masterEffects);
    }
    /// Those of the limiter alone. They are still to come when isSilent() turns true.
    int delayFrames() const { return mixer.limiterDelayFrames(); }

private:
    /// What sound() started on a track, for as long as the song has not taken the track over.
    enum class Sounding {
        nothing,
        newNote, ///< Not heard yet.
        heldNote,
        shortTap ///< Let go before it was heard. It is released once it has sounded for a moment.
    };
    struct SoundedNote {
        Sounding state = Sounding::nothing;
        std::optional<int> framesLeft = {}; ///< Until it is released by itself, from the start of the slice.
        Touch by = {};
        bool isRecorded = false; ///< Then a glide note of the song carries it on, and does not take its track over.
        bool isLetGo = false;    ///< It sounds on only until a step begins.

        bool isHeldKey() const { return state != Sounding::nothing && !framesLeft && !isLetGo; }
    };

    void beginSlice(const Song& song);
    void carryOutWaiting(const Song& song);
    void giveGroupsTheirNewestEnds(const Song& song);
    void carryOut(const PlayFromStep& command, const Song& song);
    void carryOut(const StopPlaying& command, const Song& song);
    void carryOut(const JumpToStep& command, const Song& song);
    void carryOut(const JumpToPlace& command, const Song& song);
    void carryOut(const SetPlayOptions& command, const Song& song);
    void carryOut(const SoundNote& command, const Song& song);
    void carryOut(const LetGoOfNote& command, const Song& song);
    void carryOut(const ChangeChordOfKey& command, const Song& song);
    void carryOut(const LeaveOutStep& command, const Song& song);
    void carryOut(const SetMetronome& command, const Song& song);
    void carryOut(const SetHalfSpeed& command, const Song& song);
    void carryOut(const SetDirection& command, const Song& song);
    void carryOut(const WriteControl& command, const Song&) { heard.record(command); }
    void carryOut(const KeepByHand& command, const Song& song);
    void carryOut(const SetFreeze& command, const Song& song);
    void letSequencerAct(const Song& song);
    void leaveNotes();
    void returnToNotes(const Song& song);
    void noticeOtherSong(const Song& song);
    void beginWithSavedSettings();
    int framesOfSlice(const PlayableSong& song, int framesLeft) const;
    Levels renderSlice(const PlayableSong& song,
        StereoBlock out,
        StepTimes* times,
        std::uint64_t lastCommand,
        const std::optional<ClicksApart>& clicks);
    bool followAutomation(const PlayableSong& song, int frameCount, bool stepHasBegun);
    std::optional<PlaceInPattern> placeSince(const PlayableSong& song, int framesAgo) const;
    MixSettings mixToHear(const PlayableSong& song, int frameCount, bool isAutomated);
    SidechainNotes notesFor(const MixSettings& settings, const Song& song, int frameCount);
    WatchedPlaces* compressorsToShow() const;
    bool hasNotes() const
    {
        return (sequencer.state() == PlayState::playing && !hasKeptSound) || !synth.isSilent();
    }
    void releaseSounded(std::size_t firstSongEvent, int frameCount);
    void releaseSounded(Layer layer, int track, std::size_t firstSongEvent, int frameCount);
    SoundedNote& soundedOn(Layer layer, int track);
    void endPreviews(const decltype(NoteEvent::action)& how);

    double sampleRate;
    Sequencer sequencer;
    Synth synth;
    Mixer mixer;
    TrackBuffers buffers;
    TrackBuffers earlierBuffers; ///< For what still sounds of a song that was open before.
    WatchedSounds* watchedSounds = nullptr;
    WatchedPlaces* watchedCompressors = nullptr;
    WatchedCompressor* watchedCompressor = nullptr;
    WatchedPlaces* watchedReverbs = nullptr;
    WatchedPlaces* watchedGates = nullptr;
    WatchedPlaces* watchedLoudnessIn = nullptr;
    WatchedPlaces* watchedCutoffs = nullptr;
    WatchedPlaces* watchedFlangerSweeps = nullptr;
    WatchedDelays* watchedDelays = nullptr;
    WatchedSends* watchedSends = nullptr;
    WatchedStutters* watchedStutters = nullptr;
    WatchedRounds* watchedRounds = nullptr;
    WatchedEqs* watchedEqs = nullptr;
    WatchedLufs* watchedLufs = nullptr;
    WatchedBumperHits* watchedBumperHits = nullptr;
    WatchedTremoloSteps* watchedTremoloSteps = nullptr;
    HeardSettings heard; ///< Only for a song with automation.
    std::uint32_t stepSeen = 0; ///< As Sequencer::stepsStarted() counts.
    int framesInStep = 0; ///< Since the step began that plays now. 0 while nothing plays.
    bool wasPlaying = false; ///< In the last slice.
    std::uint32_t playsBegun = 0;
    std::array<StepAhead, SidechainNotes::mostAhead> stepsAhead; ///< Room for the last slice.
    int framesAhead; ///< So long before a step, effects set out for what it changes. Faders and sends are quicker.
    Metronome metronome;
    std::optional<Identity> playedSong;
    int framesOfCut = 0; ///< So long the notes that leaveNotes() has cut still go into the effects, which end then.
    int sliceFrames; ///< So few that no more than one step starts in a slice, as StepTimes needs it.
    std::vector<PlayerCommand> waiting;
    bool sliceHasBegun = false; ///< Then `events` already has some for the next one.
    bool startOrStopFollows = false; ///< Later in the same list.
    bool playWasRefused = false;
    bool hasKeptSound = false; ///< Then the notes of the song are not heard here.
    std::optional<PlayDirection> returnsTo; ///< The notes come back at the left edge of the step that plays.
    std::vector<NoteEvent> events;
    std::array<SoundedNote, trackCount> sounded;
    std::array<SoundedNote, trackCount> previews;
    std::optional<EqBandSolo> eqSolo;
    std::optional<MaximizerCompare> maximizerCompare;
};

} // namespace iconsequence
