#include "synth/engine/LiveEngine.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

namespace {

static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
static_assert(std::atomic<float>::is_always_lock_free);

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
    player = std::make_unique<SongPlayer>(sampleRate);
    player->setOptions(optionsOnScreen);
    publishPlayhead();
}

void LiveEngine::process(float* left, float* right, int frameCount) noexcept
{
    const auto length = static_cast<std::size_t>(std::max(frameCount, 0));
    const StereoBlock out{{left, length}, {right, length}};

    // Commands come first. A song that was sent before a command is then always in place for it.
    std::uint64_t carriedOut = commandsCarriedOut.load(std::memory_order_relaxed);
    for (; const auto command = commands.pop(); ++carriedOut)
        if (player)
            carryOut(*command);

    const PlayableSong* song = songs.newest();
    if (player && song)
        publishLevels(player->render(*song, out));
    else
        out.clear();

    if (player)
        publishPlayhead();
    // Last, so that whoever sees the count also sees the playhead that belongs to it.
    commandsCarriedOut.store(carriedOut, std::memory_order_release);
}

void LiveEngine::setSong(std::shared_ptr<const Song> song)
{
    songOnScreen = song;
    songs.publish(PlayableSong(std::move(song)));
}

bool LiveEngine::play(const PlayPosition& from)
{
    return send(Play{from});
}

bool LiveEngine::jumpTo(const PlayPosition& to)
{
    return send(JumpTo{to});
}

bool LiveEngine::stop()
{
    return send(StopPlaying{});
}

bool LiveEngine::setOptions(PlayOptions options)
{
    optionsOnScreen = options;
    return send(SetOptions{options});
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
    return send(LetGo{std::clamp(track, 0, trackCount - 1)});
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
    return unpack(packedPlayhead.load(std::memory_order_acquire));
}

bool LiveEngine::settled() const
{
    return commandsCarriedOut.load(std::memory_order_acquire) == commandsSent;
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

bool LiveEngine::send(const Command& command)
{
    const bool accepted = commands.push(command);
    if (accepted)
        ++commandsSent;
    return accepted;
}

void LiveEngine::carryOut(const Command& command) noexcept
{
    if (const auto* start = std::get_if<Play>(&command))
        player->play(start->from);
    else if (const auto* jump = std::get_if<JumpTo>(&command))
        player->jumpTo(jump->to);
    else if (std::holds_alternative<StopPlaying>(command))
        player->stop();
    else if (const auto* change = std::get_if<SetOptions>(&command))
        player->setOptions(change->options);
    else if (const auto* sound = std::get_if<SoundNote>(&command))
        player->sound(sound->track, sound->note, sound->steps);
    else if (const auto* letGo = std::get_if<LetGo>(&command))
        player->letGo(letGo->track);
}

void LiveEngine::publishPlayhead() noexcept
{
    packedPlayhead.store(pack(player->state(), player->position()), std::memory_order_release);
}

void LiveEngine::publishLevels(const Levels& levels) noexcept
{
    for (std::size_t track = 0; track < trackLevels.size(); ++track)
        keepLoudest(trackLevels[track], levels.tracks[track]);
    keepLoudest(leftLevel, levels.left);
    keepLoudest(rightLevel, levels.right);
}

} // namespace iconsequence
