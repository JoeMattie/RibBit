#include "synth/engine/LiveEngine.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

namespace {

static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
static_assert(std::atomic<float>::is_always_lock_free);
static_assert(std::atomic<double>::is_always_lock_free);
static_assert(std::atomic<LiveEngine::Clock::rep>::is_always_lock_free);

// A playhead fits in one 64-bit number, so the screen can never read half of an old one and half of a
// new one: 32 bits for the pattern, 16 for the place in the order, 8 for the step and 8 for the state.
constexpr std::uint64_t notInOrder = 0xffff;
static_assert(mostOrderEntries < notInOrder);

std::uint64_t pack(PlayState state, const PlayPosition& position)
{
    const std::uint64_t orderIndex =
        position.orderIndex ? static_cast<std::uint64_t>(*position.orderIndex) : notInOrder;
    return static_cast<std::uint64_t>(position.pattern) << 32 | orderIndex << 16
        | static_cast<std::uint64_t>(position.step) << 8 | static_cast<std::uint64_t>(state);
}

Playhead unpack(std::uint64_t packed)
{
    const std::uint64_t orderIndex = packed >> 16 & 0xffff;
    Playhead playhead;
    playhead.state = static_cast<PlayState>(packed & 0xff);
    playhead.position.pattern = static_cast<PatternId>(packed >> 32);
    if (orderIndex != notInOrder)
        playhead.position.orderIndex = static_cast<int>(orderIndex);
    playhead.position.step = static_cast<int>(packed >> 8 & 0xff);
    return playhead;
}

void keepLoudest(std::atomic<float>& loudest, float level) noexcept
{
    float before = loudest.load(std::memory_order_relaxed);
    while (before < level && !loudest.compare_exchange_weak(before, level, std::memory_order_relaxed)) {
    }
}

} // namespace

LiveEngine::LiveEngine() : packedPlayhead(pack(PlayState::stopped, {})) {}

void LiveEngine::prepare(double sampleRate, int)
{
    auto next = std::make_unique<SongPlayer>(sampleRate, optionsInUse);
    if (player)
        next->carryOnFrom(*player);
    player = std::move(next);
    stepTimes.prepare(sampleRate);
    publishPlayhead();
}

void LiveEngine::process(float* left, float* right, int frameCount, Clock::time_point now) noexcept
{
    const auto length = static_cast<std::size_t>(std::max(frameCount, 0));
    const StereoBlock out{{left, length}, {right, length}};
    // Counted before the song is fetched. A song that was sent before a command is then always in place for it.
    const std::size_t commandCount = commands.waiting();
    const PlayableSong* song = songs.newest();
    if (!player || !song || length == 0)
        return out.clear();

    for (std::size_t taken = 0; taken < commandCount; ++taken) {
        const auto command = commands.pop();
        if (const auto* change = std::get_if<SetPlayOptions>(&*command))
            optionsInUse = change->options;
        player->add(*command);
    }
    const std::uint64_t lastCommand = commandsCarriedOut.load(std::memory_order_relaxed) + commandCount;
    const double secondsBefore = stepTimes.secondsMade();
    publishLevels(player->render(*song, out, &stepTimes, lastCommand));
    publishSoundClock(now, secondsBefore);
    publishPlayhead();
    // Last, so that whoever sees the count also sees the playhead that belongs to it.
    commandsCarriedOut.store(lastCommand, std::memory_order_release);
}

void LiveEngine::setSong(std::shared_ptr<const Song> song)
{
    songOnScreen = song;
    songs.publish(PlayableSong(std::move(song)));
}

bool LiveEngine::play(const PlayPosition& from)
{
    return send(PlayFromStep{from});
}

bool LiveEngine::jumpTo(const PlayPosition& to)
{
    return send(JumpToStep{to});
}

bool LiveEngine::stop()
{
    return send(StopPlaying{});
}

bool LiveEngine::setOptions(PlayOptions options)
{
    return send(SetPlayOptions{options});
}

bool LiveEngine::soundSlot(PatternId id, SlotPosition position)
{
    const Pattern* pattern = songOnScreen ? songOnScreen->findPattern(id) : nullptr;
    if (!pattern || !isInGrid(position))
        return true;
    const auto* note = std::get_if<Note>(&pattern->at(position));
    return !note || send(SoundNote{position.track, *note, stepsPerBeat});
}

bool LiveEngine::soundStep(PatternId pattern, int step)
{
    bool allSent = true;
    for (int track = 0; track < trackCount; ++track)
        allSent = soundSlot(pattern, {track, step}) && allSent;
    return allSent;
}

bool LiveEngine::keyDown(int track, const Note& note, Clock::time_point)
{
    return send(SoundNote{std::clamp(track, 0, trackCount - 1), note, std::nullopt});
}

bool LiveEngine::keyUp(int track, Clock::time_point)
{
    return send(LetGoOfNote{std::clamp(track, 0, trackCount - 1)});
}

bool LiveEngine::setRecording(bool)
{
    return true;
}

std::vector<RecordedSlot> LiveEngine::takeRecorded()
{
    return {};
}

Playhead LiveEngine::playhead() const
{
    // Read first, so that the state is never older than the number says.
    const std::uint64_t command = commandsCarriedOut.load(std::memory_order_acquire);
    Playhead playhead = unpack(packedPlayhead.load(std::memory_order_acquire));
    playhead.command = command;
    return playhead;
}

SoundClock LiveEngine::soundClock() const
{
    // Read first, so that every step that starts in this much sound is on its way already.
    const double made = secondsMade.load(std::memory_order_acquire);
    return {Clock::time_point(Clock::duration(soundBegan.load(std::memory_order_acquire))), made};
}

bool LiveEngine::settled() const
{
    return commandsCarriedOut.load(std::memory_order_acquire) == sentCount;
}

Levels LiveEngine::takeLevels()
{
    Levels levels;
    for (std::size_t track = 0; track < trackLevels.size(); ++track)
        levels.tracks[track] = trackLevels[track].exchange(0, std::memory_order_relaxed);
    levels.left = leftLevel.exchange(0, std::memory_order_relaxed);
    levels.right = rightLevel.exchange(0, std::memory_order_relaxed);
    return levels;
}

bool LiveEngine::send(const PlayerCommand& command)
{
    const bool accepted = commands.push(command);
    if (accepted)
        ++sentCount;
    return accepted;
}

void LiveEngine::publishPlayhead() noexcept
{
    packedPlayhead.store(pack(player->state(), player->position()), std::memory_order_release);
}

void LiveEngine::publishSoundClock(Clock::time_point now, double secondsBefore) noexcept
{
    const auto soundBefore = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(secondsBefore));
    soundBegan.store((now - soundBefore).time_since_epoch().count(), std::memory_order_release);
    secondsMade.store(stepTimes.secondsMade(), std::memory_order_release);
}

void LiveEngine::publishLevels(const Levels& levels) noexcept
{
    for (std::size_t track = 0; track < trackLevels.size(); ++track)
        keepLoudest(trackLevels[track], levels.tracks[track]);
    keepLoudest(leftLevel, levels.left);
    keepLoudest(rightLevel, levels.right);
}

} // namespace iconsequence
