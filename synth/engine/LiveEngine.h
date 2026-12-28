#pragma once

#include "core/playback/PlayOrder.h"
#include "synth/engine/HeardValues.h"
#include "synth/engine/Inbox.h"
#include "synth/engine/SongPlayer.h"
#include "synth/engine/StepTimes.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>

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
enum class StepReader { line, recording };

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
class LiveEngine {
public:
    using Clock = std::chrono::steady_clock;

    LiveEngine();

    /// Allocates all memory for playing. When it is called again, as for a new sample rate, a song that
    /// plays goes on from the beginning of the current step, and keys that are held down fall silent.
    /// Commands that wait are kept for process().
    /// `mostFrames` is only a hint: process() takes blocks of any size.
    void prepare(double sampleRate, int mostFrames);

    /// Fills a block with sound. Never allocates, locks or waits. Silent before the first setSong().
    /// `now` is the moment when the sound device asked for it. When what the device asked for comes in
    /// several blocks, add the length of the ones before.
    void process(float* left, float* right, int frameCount, Clock::time_point now = Clock::now()) noexcept;

    /// Sends the song after every edit. Call it from Editor::onChange with Editor::snapshot().
    /// To open another song, call stop() first. The new one is then not heard before the stop.
    void setSong(std::shared_ptr<const Song> song);

    /// Starts at this step at once and cuts off notes that still ring from before. A key that is held
    /// down goes on until the song has a note or a stop on its track. See choosePlayStart().
    /// If the place is deleted before the next block, nothing starts, and takeRefusedJump() tells it.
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

    /// True once after a jump could not happen when its time came. Call it on a timer, from one place only.
    bool takeRefusedJump();

    bool stop();

    /// The group shrinks when some of its places are deleted. When all are, or while there is none, the
    /// place that plays repeats. After an edit, send the song first and then the group again.
    bool setOptions(const PlayOptions& options);

    /// Whether a click is heard on every fourth step while the song plays. Off at first. It belongs to what is heard
    /// here and not to the song, so no export has it.
    bool setMetronome(bool isOn);

    /// Whether everything that follows the tempo goes at exactly half of it. Off at first. It can change while the song
    /// plays. The song keeps its tempo, so no export has it.
    bool setHalfSpeed(bool isOn);

    /// Only this oscillator of its sound is heard from now on, whoever plays the note, or all of them again. Nothing at
    /// first. It belongs to what is heard here and not to the song, so no export has it. Unlike a command it always
    /// arrives, because nobody could see why something is silent.
    void setSolo(const std::optional<OscillatorSolo>& solo);

    /// A person has set this control to the value that the song has already. When an automation note has changed it, it
    /// goes back to that value, until the next automation note. setSong() notices any other value by itself.
    bool keepByHand(const ControlName& control);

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

    /// The state, column and step always belong together. See settled().
    Playhead playhead() const;

    /// How many commands were accepted so far, which is also the number of the last one. A playhead with a
    /// lower number may be from before that command, whatever it looks like.
    std::uint64_t commandsSent() const { return inbox.commandsSent(); }

    /// How many times setSong() was called so far. See HeardValues::news().
    std::uint64_t songsSent() const { return inbox.songsSent(); }

    /// Whether the next so many commands will all be accepted. For commands that must not be sent by halves.
    bool hasRoomFor(int commandCount) const { return inbox.room() >= static_cast<std::size_t>(commandCount); }

    /// True once the sound thread has carried out every command that was accepted, so that playhead()
    /// shows their effect. A jump counts as carried out when it is noted, before the step ends.
    /// Stays false while no sound device asks for sound.
    bool settled() const;

    /// The next step that the playhead crosses, in the order they are played, and as soon as it is worked
    /// out. Empty when there is no new one. Call it from one place only for each reader, after soundClock(). A reader
    /// that does not look for a long time gets only the latest ones.
    std::optional<StepCrossing> nextStepCrossing(StepReader reader = StepReader::line);
    SoundClock soundClock() const;

    /// What automation notes have made of the controls by now. After a stop they stay as they were last, until something
    /// is played.
    const HeardValues& heardValues() const { return heard; }

    /// The loudest sound since the last call. For meters: call it from one place only.
    /// This is the song, from before Volume on the main page, so a meter of it stays up while a person listens quietly.
    Levels takeLevels();

    /// How many samples late everything comes out, because the limiter looks ahead. Add it to the delay
    /// that the sound card reports. It is 0 before prepare() and changes with the sample rate.
    int delayFrames() const { return framesOfDelay.load(std::memory_order_relaxed); }

private:
    bool sound(int place, SlotPosition position, Touch by, std::optional<int> steps = std::nullopt);
    void followGroup(const Song& next);
    void publishPlayhead() noexcept;
    void publishSoundClock(Clock::time_point now, double secondsBefore) noexcept;
    void publishLevels(const Levels& levels) noexcept;

    // Screen's thread only.
    std::shared_ptr<const Song> songOnScreen;
    PlayOptions sentOptions; ///< Its group counts in songOnScreen.
    std::array<std::deque<StepCrossing>, 2> crossings; ///< For each StepReader.

    HeardValues heard;
    std::unique_ptr<SongPlayer> player; // prepare() and process() only.
    StepTimes stepTimes;
    Inbox inbox;

    std::atomic<std::uint64_t> packedPlayhead;
    std::atomic<std::uint64_t> packedSolo{0};
    std::atomic<std::uint64_t> commandsCarriedOut{0};
    std::atomic<int> framesOfDelay{0};
    std::atomic<Clock::rep> soundBegan{0};
    std::atomic<double> secondsMade{0};
    std::atomic<bool> jumpWasRefused{false};
    std::array<std::atomic<float>, trackCount> trackLevels{};
    std::atomic<float> songLevel{0};
    std::atomic<float> leftLevel{0};
    std::atomic<float> rightLevel{0};
};

} // namespace iconsequence
