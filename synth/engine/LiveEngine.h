#pragma once

#include "core/playback/PlayOrder.h"
#include "synth/engine/HeardValues.h"
#include "synth/engine/Inbox.h"
#include "synth/engine/KeptSound.h"
#include "synth/engine/SoundAhead.h"
#include "synth/engine/SongPlayer.h"
#include "synth/engine/StepTimes.h"
#include "synth/mix/Limiter.h"
#include "synth/mix/StereoBlock.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

namespace iconsequence {

/// What the screen shows of playback.
struct Playhead {
    PlayState state = PlayState::stopped;
    /// The step that plays now, or that played last. The place is empty before the first play(), and while
    /// a column plays on that was taken out of the song.
    PlayPosition position;
    /// Identity::tag() of that column, whether or not the song still has it. 0 before the first play().
    std::uint32_t column = 0;
    /// True while a jump waits for this step to end, so what plays next is not what comes next in the song.
    bool isJumpWaiting = false;
    /// True while a Play waits for the step of the other song to end. The song does not play before that. See
    /// LiveEngine::play().
    bool isTakingOver = false;
    /// Every command up to this number shows in it, and a newer one may too. See LiveEngine::commandsSent().
    std::uint64_t command = 0;

    friend bool operator==(const Playhead&, const Playhead&) = default;
};

/// How the engine's sound goes with the clock. Sound is counted in seconds, from the first that was made.
struct SoundClock {
    /// When the sound would have begun if it had always gone on as it does now, going by the last block.
    /// Without any delay, the sound of second s is heard s seconds after this. It is as exact as the
    /// moments at which the sound device asks for its blocks.
    std::chrono::steady_clock::time_point began;
    double secondsMade = 0;
};

/// Who follows the steps that are played. Each of them gets every step.
enum class StepReader { line, recording, mixer };

/// The link between the app and the sound card.
///
/// Three groups of functions, each for one thread:
///   - prepare(): any thread, while process() is not running, such as in JUCE's prepareToPlay.
///   - process(): the sound thread.
///   - everything else: the screen's thread. None of these ever wait for the sound thread.
///
/// Commands take effect at the beginning of the next block, in the order they were sent. They return
/// false in the rare case that the sound thread is so far behind that no more fit, and the command is
/// then lost. They wait until there is a song, and a block with no samples leaves them waiting.
///
/// Places count in the song that was sent last, as the person sees it. When a later edit moves them, the
/// engine finds them again. It never takes another one instead: what is gone by then is refused.
///
/// Two songs can be open. Then everything here is about the one in view, unless it says something else, and the other
/// one goes on in the background: what plays or sounds in it is heard beside the one in view. See changeSongs(). Only
/// one of them plays at a time. See play().
class LiveEngine {
public:
    using Clock = std::chrono::steady_clock;

    /// Makes room for so many frames of the sound that is heard, so that playSoundBackwards() has something to play.
    /// Before the first prepare(). Without it, nothing is kept.
    void keepSound(std::size_t mostFrames = KeptSound::usualFrames);

    /// Allocates all memory for playing. When it is called again, as for a new sample rate, a song that
    /// plays goes on from the beginning of the current step, and keys that are held down fall silent.
    /// Commands that wait are kept for process().
    /// `mostFrames` is only a hint: process() takes blocks of any size.
    void prepare(double sampleRate, int mostFrames);

    /// Fills a block with sound. Never allocates, locks or waits. Silent before the first setSong().
    /// `now` is the moment when the sound device asked for it. When what the device asked for comes in
    /// several blocks, add the length of the ones before.
    void process(float* left, float* right, int frameCount, Clock::time_point now = Clock::now()) noexcept;

    /// Puts the other song in view. The first call makes room for a second song, which takes a moment and much memory.
    /// Until setSong() gives it one, it is silent, and its commands wait. Nothing that sounds changes.
    void changeSongs();

    /// Sends the song after every edit. Call it from Editor::onChange with Editor::snapshot().
    /// To open another song, call stop() first. The new one is then not heard before the stop.
    void setSong(std::shared_ptr<const Song> song);

    /// Starts at this step at once and cuts off notes that still ring from before. A key that is held
    /// down goes on until the song has a note or a stop on its track. See choosePlayStart().
    /// If the place is deleted before the next block, nothing starts, and takeRefusedJump() tells it.
    ///
    /// While the other song plays, this one takes over from it on the beat. The step that is heard there ends, and this
    /// one comes in with the step that would have come next, also after a jump that waits there. It does so in the
    /// column of `from` and at its own tempo. After the last step, or when the column has no such step, it comes in
    /// with step 1. The other song ends as with stop(). If nothing can play here, it goes on. Until then, stop() takes
    /// the Play back, and so does any play() or stop() for the song that is heard. If that one ends by itself first,
    /// this one starts at `from`.
    bool play(const PlayPosition& from);

    /// While playing, lets the step that plays now end and goes on from this one, in time. If by then the
    /// step is on or after a pattern break, or its place is gone, playback goes on in order.
    /// See takeRefusedJump(). Does nothing while stopped.
    bool jumpTo(const PlayPosition& to);

    /// While playing, lets the step that plays now end and goes on at this place of the playing order,
    /// with the step that comes next: after step 9 comes step 10. If it has no such step to play, step 1
    /// of the next place that can play comes instead, looking from this one on.
    /// If the place is gone by then, playback goes on in order. Does nothing while stopped.
    bool jumpToPlace(int place);

    /// True once after a jump could not happen when its time came. Call it on a timer, from one place only. It never
    /// tells what happened while the song was in the background.
    bool takeRefusedJump();

    bool stop();
    /// The same, but a Play that waits in the other song stays. That one starts at once then.
    bool stopOnlyThis();
    /// Like stop() for the song that is not in view. Does nothing while there is only one.
    bool stopInBackground();
    /// Ends whichever song plays or waits to take over. For a Stop in the song that is still heard while the other one
    /// may have taken over already. One of them having room for a command is enough.
    bool stopBoth();

    /// The group shrinks when some of its places are deleted. When all are, or while there is none, the
    /// place that plays repeats. After an edit, send the song first and then the group again.
    bool setOptions(const PlayOptions& options);

    /// Whether a click is heard on every fourth step while a song plays. Off at first. It belongs to what is heard
    /// here and not to the song in view, so the other one has it too, and no export.
    bool setMetronome(bool isOn);

    /// Whether everything that follows the tempo goes at exactly half of it. Off at first. It can change while the song
    /// plays. The song keeps its tempo, so no export has it. It counts for both songs.
    bool setHalfSpeed(bool isOn);

    /// Backwards, the notes play in the other order, each with its normal sound. Forwards at first. It can change while
    /// the song plays, and the playhead turns around where it is. No export has it. It counts for both songs.
    bool setDirection(PlayDirection direction);

    /// The sound itself runs backwards from now on, as on a tape, with all that was played by hand. It turns round at
    /// the sample that was made last. Keys and previews sound over it as always, and so does the click. What was not
    /// heard lately, or sounds different since a change of the song, comes in as soon as it is worked out. After
    /// setDirection(), it runs on to the left edge of its step. There the notes come back. It counts for both songs.
    bool playSoundBackwards();

    /// Whether playSoundBackwards() may come soon, so that what is missing for it is worked out already. False also
    /// ends that work while the sound runs backwards.
    void prepareSoundBackwards(bool isLikely);

    /// Works out one column of what playSoundBackwards() needs. It takes up to some seconds, but gives up soon when
    /// nobody needs it any more. Call it again and again from one thread that may do that, neither the sound thread nor
    /// the screen's. False when nothing was to do.
    bool workOutSound();

    /// Only this oscillator of its sound is heard from now on, whoever plays the note, or all of them again. Nothing at
    /// first. It belongs to what is heard here and not to the song, so no export has it. Unlike a command it always
    /// arrives, because nobody could see why something is silent. It counts for both songs, which share no sound.
    void setSolo(const std::optional<OscillatorSolo>& solo);

    /// Only this band of its EQ is heard from now on, before its Gain, or all of it again. Live only: never in a song,
    /// Undo, automation notes or an export. Like setSolo(), it always arrives and counts for both songs.
    void setEqSolo(const std::optional<EqBandSolo>& solo);

    /// Auditions this Maximizer's latency-matched dry input at matched loudness, or returns to normal limiting.
    /// Live only: never in a song, Undo, automation notes or an export. Resets to Off on Stop or song switch.
    void setMaximizerCompare(const std::optional<MaximizerCompare>& compare);
    std::optional<MaximizerCompare> maximizerCompare() const;

    /// A person has set this control to the value that the song has already. When an automation note has changed it, it
    /// goes back to that value, until the next automation note. setSong() notices any other value by itself.
    bool keepByHand(const ControlName& control);

    bool hearWrite(const ControlName&, const ControlValue&, bool held);
    void endWrite() { ++inView->gesture; }

    /// A person holds what sounds in a reverb or stutter, or lets it go. It is not in the song, so no export has it. It lasts until
    /// the next automation note about it, and at the longest until Stop, the end of the song or a new Play.
    /// heardValues() says whether it is on. `place` is as in Racks.h.
    bool setFreeze(int place, bool isOn);
    bool setStutterHold(int place, bool isOn);

    /// A slot, or the button of a step, is pressed down or let go. Its notes sound until then, or until
    /// the song needs their tracks. A press while the song plays does nothing, so that it does not disturb
    /// the song. Letting go ends only what the same slot or button started. A slot without a note is silent.
    bool slotDown(int place, SlotPosition position);
    bool slotUp(SlotPosition position);
    bool stepDown(int place, int step);
    bool stepUp(int step);

    /// The same as slotDown(), but lets go by itself after a beat. It goes away when the grid no longer
    /// uses it.
    bool soundSlot(int place, SlotPosition position);

    /// A key of the on-screen keyboard goes down or up. The note sounds on this track at once.
    ///
    /// Live recording says to which visit of the playhead the key belongs. See StepCrossing::visit. When the visit is
    /// still to come, the song leaves the track alone in that step, because the note sounds already. And a key that
    /// goes up sounds until that visit begins.
    bool keyDown(int track, const Note& note, std::optional<std::uint32_t> visit = std::nullopt);
    bool keyUp(int track, std::optional<std::uint32_t> visit = std::nullopt);
    /// In this visit, the song leaves the track alone, but for a key that goes up with it. Each track keeps only the
    /// last one, also from keyDown().
    bool leaveOut(int track, std::uint32_t visit);

    /// The key that sounds on this track plays these pitches from now on, counted from its own, without a new start.
    /// Does nothing when the song or something else has the track by now.
    bool keyChord(int track, const ArpPitches& pitches);

    /// The same for a note that is tried out while the song is edited, but it sounds beside what the track plays and
    /// changes nothing there. It goes through the track's channel of the mixer. play() and stop() end it.
    bool previewDown(int track, const Note& note);
    bool previewUp(int track);

    /// The same as keyUp() and previewUp() for the song in the background. For a key that went up before changeSongs(),
    /// when there was no room for it.
    bool letGoInBackground(int track, Layer layer);

    /// The state, column and step always belong together. See settled().
    Playhead playhead() const { return inView->playhead(); }
    /// The one of the song that is not in view. Stopped while there is only one. Its command counts those of that song.
    Playhead playheadInBackground() const;

    /// How many commands were accepted so far, which is also the number of the last one. A playhead with a
    /// lower number may be from before that command, whatever it looks like.
    std::uint64_t commandsSent() const { return inView->inbox.commandsSent(); }

    /// How many times setSong() was called so far. See HeardValues::news().
    std::uint64_t songsSent() const { return inView->inbox.songsSent(); }

    /// Whether the next so many commands will all be accepted. For commands that must not be sent by halves.
    bool hasRoomFor(int commandCount) const
    {
        return inView->inbox.room() >= static_cast<std::size_t>(commandCount);
    }

    /// True once the sound thread has carried out every command that was accepted, so that playhead()
    /// shows their effect. A jump counts as carried out when it is noted, before the step ends.
    /// Stays false while no sound device asks for sound.
    bool settled() const;

    /// The next step that the playhead crosses, in the order they are played, and as soon as it is worked
    /// out. Empty when there is no new one. Call it from one place only for each reader, after soundClock(). A reader
    /// that does not look for a long time gets only the latest ones.
    std::optional<StepCrossing> nextStepCrossing(StepReader reader = StepReader::line);
    /// The same for the song that is not in view. Not for StepReader::recording, because none goes on there.
    std::optional<StepCrossing> nextStepCrossingInBackground(StepReader reader = StepReader::line);
    SoundClock soundClock() const;

    /// What automation notes have made of the controls of the song in view by now. After a stop they stay as they were
    /// last, until something is played.
    const HeardValues& heardValues() const { return inView->heard; }

    /// The loudest sound since the last call: of the song in view and its tracks, and on the left and the right of all
    /// that is heard. For meters: call it from one place only.
    /// This is from before Volume on the main page, so a meter stays up while a person listens quietly.
    Levels takeLevels();

    /// What comes out of one EQ, filter or pumper of the song in view, for a picture of it. Nothing at first. After
    /// changeSongs(), it is the one in the same place of the other song. Only its functions for the screen are for
    /// here.
    WatchedSound& watchedSound() { return inView->soundsOnScreen.inLargeView; }
    /// The same for the small screen of a pedal, which goes on beside a large view. There is one for each place of the
    /// rack on the shelf, and `number` counts from 0 there.
    WatchedSound& watchedSoundOnPedal(int number) { return inView->soundsOnScreen.onPedal(number); }

    /// Whether a picture shows how much the compressors and the pumpers squash. Nothing is worked out for it before
    /// that. It goes on after changeSongs().
    void watchCompressors(bool areOnScreen) { inView->compressorsOnScreen.watch(areOnScreen); }
    /// How many decibels the compressor or the pumper in each place of the rack and of Master takes away in the song in
    /// view, the most since the last call. 0 for every other effect, for one that is switched off, and after Stop as
    /// soon as the last note is over. It is the whole squashing, also for a track that sends only a small share. A
    /// pumper goes by the song, so it has a number also while no track goes through. When no more sound is made, the
    /// last number stays. Hold it back until it is heard, and call it from one place only.
    SquashOfPlaces takeSquash() { return inView->compressorsOnScreen.take(); }

    /// What goes through one compressor of the song in view, for a picture of it. The same as with watchedSound().
    /// After Stop, nothing more comes as soon as the last note is over.
    WatchedCompressor& watchedCompressor() { return inView->compressorOnScreen; }

    /// The same for how loud the reverb or the amp in each place is by itself, as in LoudnessOfPlaces. After Stop it
    /// goes on until that has ended. One that is switched off is 0 at once, although it still rings out.
    void watchReverbs(bool areOnScreen) { inView->reverbsOnScreen.watch(areOnScreen); }
    LoudnessOfPlaces takeReverbLoudness() { return inView->reverbsOnScreen.take(); }

    /// The same for how far the gate in each place is open, as in OpeningOfPlaces. After Stop it goes on until the door
    /// is shut. One that is switched off is 0 at once.
    void watchGates(bool areOnScreen) { inView->gatesOnScreen.watch(areOnScreen); }
    OpeningOfPlaces takeGateOpenings() { return inView->gatesOnScreen.take(); }

    /// The same for how loud the sound is that goes into the effect in each place, as in LoudnessIntoPlaces. It is only
    /// for the effects with a picture of it, which are those of showsLoudnessIn(). After Stop it goes on until nothing
    /// sounds any more. One that is switched off is 0 at once.
    void watchLoudnessIn(bool isOnScreen) { inView->loudnessInOnScreen.watch(isOnScreen); }
    LoudnessIntoPlaces takeLoudnessIn() { return inView->loudnessInOnScreen.take(); }

    /// The same for where the cutoff of the filter in each place stands, as in CutoffOfPlaces, but always the last one.
    /// After Stop, it goes back to where the settings say as soon as nothing has sounded for 0.2 s.
    void watchCutoffs(bool areOnScreen) { inView->cutoffsOnScreen.watch(areOnScreen); }
    CutoffOfPlaces cutoffsNow() const { return inView->cutoffsOnScreen.look(); }

    /// The last sweep position of each flanger, as in FlangerSweeps.
    void watchFlangerSweeps(bool areOnScreen) { inView->flangerSweepsOnScreen->watch(areOnScreen); }
    FlangerSweeps flangerSweepsNow() const { return inView->flangerSweepsOnScreen->look(); }

    /// The same for each side of what goes into each delay, as in LoudnessIntoDelays. Its echoes come later, and this
    /// does not say when.
    void watchIntoDelays(bool areOnScreen) { inView->delaysOnScreen.watch(areOnScreen); }
    LoudnessIntoDelays takeIntoDelays() { return inView->delaysOnScreen.take(); }

    void stopWatchingStutters() { inView->stuttersOnScreen.stop(); }
    std::optional<StutterPicture> stutterIn(std::size_t place, bool visible)
    {
        return inView->stuttersOnScreen.look(place, visible);
    }

    /// The round of the pumper in one place, as in WatchedRound::Seen. While the song stands still, and while the pumper
    /// is switched off or nobody watches, what came last stays. Hold it back until it is heard, like the others.
    void watchRounds(bool areOnScreen) { inView->roundsOnScreen.watch(areOnScreen); }
    WatchedRound::Seen roundIn(std::size_t place) const { return inView->roundsOnScreen.at(place).look(); }

    /// How far each band of each EQ reacts to its Threshold, from 0 (at rest) to 1 (at full Gain). Hold it back until
    /// it is heard, like the others.
    void watchEqs(bool areOnScreen) { inView->eqsOnScreen.watch(areOnScreen); }
    EqReactionsOfPlaces takeEqReactions() { return inView->eqsOnScreen.take(); }

    /// 3-second short-term K-weighted LUFS of each active Maximizer, or lufsSilent (below -70 LUFS) where silent or
    /// unwatched. Lock-free atomic readout for the pedal screen.
    void watchLufs(bool areOnScreen) { inView->lufsOnScreen.watch(areOnScreen); }
    LufsOfPlaces lufsNow() const { return inView->lufsOnScreen.look(); }

    /// Shoot positions and counts for each bumper of each Distortion pedal. Hold it back until it is heard.
    void watchBumperHits(bool areOnScreen) { inView->bumperHitsOnScreen->watch(areOnScreen); }
    BumperHitsOfPlaces bumperHitsNow() const { return inView->bumperHitsOnScreen->look(); }

    /// Active step index (0..15) per effect place for Tremolo pedals in Steps mode, or tremoloStepInactive (-1).
    void watchTremoloSteps(bool areOnScreen) { inView->tremoloStepsOnScreen.watch(areOnScreen); }
    TremoloStepsOfPlaces tremoloStepsNow() const { return inView->tremoloStepsOnScreen.look(); }

    /// What the tracks send to one delay or reverb of the song in view, for a picture of it, with the length of a step.
    /// The same as with watchedCompressor(), but after Stop it goes on until nothing comes back any more. Pieces of
    /// silence can come even longer, while a compressor with a long Release still lets go.
    WatchedSends& watchedSends() { return inView->sendsOnScreen; }

    /// How many samples late everything comes out, because the limiter looks ahead, and each Maximizer on Master too.
    /// Both songs are equally late. Add it to the delay that the sound card reports. It is 0 before prepare(), and can
    /// change with the sample rate and with every song that process() gets.
    int delayFrames() const { return framesOfDelay.load(std::memory_order_relaxed); }

private:
    /// One of the songs that are open, with everything that plays it. Nothing of it reaches the other one.
    struct OpenSong {
        OpenSong();

        /// Before the first process(), or while it is not running.
        void prepare(double sampleRate);

        // Sound thread.
        /// Takes in what was sent. False while there is nothing to play it with or no song.
        bool look() noexcept;
        /// Takes in what was sent before the next Play or Stop, and says which press that is, or noMorePresses.
        std::uint64_t takeUntilPress() noexcept;
        void takePress(OpenSong* other) noexcept;
        void followScreen(const std::optional<OscillatorSolo>& solo,
            const std::optional<EqBandSolo>& eqSolo,
            std::uint64_t packedCompare) noexcept;
        /// How many samples late its player is by itself.
        int delayFrames() const noexcept { return player->delayFrames(playable->song()); }
        /// From now on, it is as late as the later one of both songs, which can be itself.
        void waitForOther(int delayOfBoth) noexcept;
        /// Begins to play now, with the next step of the other song if that one plays.
        void takeOver(OpenSong* playing) noexcept;
        /// Whether render() would give silence now, and change nothing. Call pass() then.
        bool isAsleep() const { return framesAtRest >= framesUntilSleep; }
        /// Replaces what is in `out`. The click goes there too, unless there is a block for it.
        void render(StereoBlock out, const std::optional<StereoBlock>& clicks) noexcept;
        void pass(int frameCount) noexcept { stepTimes.pass(frameCount); }
        void publish() noexcept;

        // Screen's thread.
        Playhead playhead() const;
        std::optional<StepCrossing> nextStepCrossing(StepReader reader);

        // Never on the sound thread, and only under LiveEngine::preparing.
        void makeRoomFor(const std::shared_ptr<const Song>& song);
        std::shared_ptr<const Song> newestSong; ///< For a player that is made later.

        // Screen's thread only.
        std::shared_ptr<const Song> onScreen;
        PlayOptions sentOptions; ///< Its group counts in onScreen.
        std::uint64_t soundsSent = 0; ///< Songs that sound the same count once.
        std::array<std::deque<StepCrossing>, 3> crossings; ///< For each StepReader.

        // prepare() and the sound thread only.
        std::unique_ptr<SongPlayer> player;
        std::optional<ExtraDelay> untilOther;   ///< Made with the player.
        int framesUntilOther = 0;               ///< How long it waits in there.
        const PlayableSong* playable = nullptr; ///< Since the last look().
        std::optional<Identity> heardSong;
        bool plays = false;                       ///< With the commands that it has taken so far.
        std::optional<PlayerCommand> nextPress;   ///< Only while commands are taken in.
        std::uint64_t newestPress = 0;            ///< Of those that made it play or ended that.
        std::optional<PlayFromStep> waitingPlay;  ///< For the step of the other song to end.
        int framesUntilSleep = 0;
        int framesAtRest = 0;    ///< Since something was sent, played or heard. It stops at framesUntilSleep.
        bool isCounting = false; ///< Whether its StepTimes have begun.
        std::uint64_t seenCompare = 0;

        StepTimes stepTimes;
        Inbox inbox;
        std::atomic<std::uint64_t> gesture{1}; // Release must get through even when the command queue is full.
        HeardValues heard;

        std::atomic<std::uint64_t> packedPlayhead;
        std::atomic<std::uint64_t> commandsCarriedOut{0};
        std::atomic<bool> jumpWasRefused{false};
        std::array<std::atomic<float>, trackCount> trackLevels{};
        std::array<std::atomic<float>, rowCount> groupLevels{};
        std::atomic<float> songLevel{0};
        WatchedSounds soundsOnScreen; ///< Watched only while its song is in view.
        WatchedPlaces compressorsOnScreen; ///< The same.
        WatchedCompressor compressorOnScreen; ///< The same.
        WatchedPlaces reverbsOnScreen; ///< The same.
        WatchedPlaces gatesOnScreen; ///< The same.
        WatchedPlaces loudnessInOnScreen; ///< The same.
        WatchedPlaces cutoffsOnScreen; ///< The same.
        std::unique_ptr<WatchedPlaces> flangerSweepsOnScreen = std::make_unique<WatchedPlaces>();
        WatchedDelays delaysOnScreen; ///< The same.
        WatchedSends sendsOnScreen; ///< The same.
        WatchedStutters stuttersOnScreen;
        WatchedRounds roundsOnScreen; ///< The same.
        WatchedEqs eqsOnScreen; ///< The same.
        WatchedLufs lufsOnScreen; ///< The same.
        std::unique_ptr<WatchedBumperHits> bumperHitsOnScreen = std::make_unique<WatchedBumperHits>();
        WatchedTremoloSteps tremoloStepsOnScreen; ///< The same.

    private:
        void take(const PlayFromStep& play, OpenSong* other) noexcept;
        void take(const StopPlaying& stop, OpenSong* other) noexcept;
        void press(std::uint64_t number, OpenSong* other) noexcept;
    };

    using Songs = std::array<OpenSong*, 2>; ///< Null for one that has nothing to play.

    /// Null while there is only one song.
    OpenSong* inBackground() { return inView == &first ? second.get() : &first; }
    const OpenSong* inBackground() const { return inView == &first ? second.get() : &first; }
    bool sendToAll(const PlayerCommand& command);
    bool turn(const SetDirection& command);
    void send(OpenSong& song, bool soundsTheSame);
    int numberOf(const OpenSong& song) const { return &song == &first ? 0 : 1; }
    bool sound(int place, SlotPosition position, Touch by, std::optional<int> steps = std::nullopt);
    void followGroup(const Song& next);
    static void beginToCount(const Songs& songs) noexcept;
    void keepTogether(const Songs& songs) noexcept;
    void takeCommands(const Songs& songs) noexcept;
    void render(const Songs& songs, StereoBlock out) noexcept;
    static int framesUntilTakeover(const Songs& songs, int most) noexcept;
    void renderPart(const Songs& songs, StereoBlock out) noexcept;
    void renderSongs(Songs songs, StereoBlock out, const std::optional<StereoBlock>& clicks) noexcept;
    void renderBoth(
        OpenSong& one, OpenSong& other, StereoBlock out, const std::optional<StereoBlock>& clicks) noexcept;
    void publishSoundClock(Clock::time_point now, double secondsBefore, double secondsAfter) noexcept;

    OpenSong first;
    std::unique_ptr<OpenSong> second;            ///< Empty until the first changeSongs().
    std::atomic<OpenSong*> heardSecond{nullptr}; ///< The same for the sound thread.
    OpenSong* inView = &first;                   ///< Screen's thread only.

    std::uint64_t presses = 0; ///< Of Play and Stop, in both songs. Screen's thread only.

    // Screen's thread only, for a second song that is made later.
    bool hasMetronome = false;
    bool hasHalfSpeed = false;
    SetDirection heading{PlayDirection::forwards};

    /// So that a song, a second one and another sample rate never come at once. The sound thread stays away from it.
    std::mutex preparing;
    std::optional<double> preparedRate;

    // prepare() and process() only.
    std::optional<Limiter> limiter; ///< For the sum of both, which could be too loud even when neither is.
    std::vector<float> besideLeft, besideRight; ///< One slice of the second song. Made with it.
    std::unique_ptr<KeptSound> kept;            ///< Of the sum of both, before the limiter.
    SoundAhead ahead;                           ///< Knows the songs also without `kept`, but does nothing then.
    std::vector<float> clickLeft, clickRight;   ///< One slice of the metronome, which is not kept.
    int framesLate = 0;                         ///< How late both songs are, without the limiter.

    std::atomic<std::uint64_t> packedSolo{0};
    std::atomic<std::uint64_t> packedEqSolo{0};
    std::atomic<std::uint64_t> packedMaximizerCompare{0};
    std::atomic<int> framesOfDelay{0};
    std::atomic<Clock::rep> soundBegan{0};
    std::atomic<double> secondsMade{0};
    std::atomic<float> leftLevel{0};
    std::atomic<float> rightLevel{0};
};

} // namespace iconsequence
