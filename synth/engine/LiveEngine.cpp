#include "synth/engine/LiveEngine.h"

#include "core/playback/PlaceMemory.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

namespace {

static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
static_assert(std::atomic<float>::is_always_lock_free);
static_assert(std::atomic<double>::is_always_lock_free);
static_assert(std::atomic<LiveEngine::Clock::rep>::is_always_lock_free);

// A playhead fits in one 64-bit number, so the screen can never read half of an old one and half of a
// new one: 32 bits for the column, 16 for its place in the order, 8 for the step, 1 for a jump that waits
// and 7 for the state.
constexpr std::uint64_t notInOrder = 0xffff;
static_assert(mostOrderEntries < notInOrder);

std::uint64_t pack(const Playhead& playhead)
{
    const PlayPosition& position = playhead.position;
    const std::uint64_t place = position.place ? static_cast<std::uint64_t>(*position.place) : notInOrder;
    return static_cast<std::uint64_t>(playhead.column) << 32 | place << 16
        | static_cast<std::uint64_t>(position.step) << 8 | static_cast<std::uint64_t>(playhead.isJumpWaiting) << 7
        | static_cast<std::uint64_t>(playhead.state);
}

Playhead unpack(std::uint64_t packed)
{
    const std::uint64_t place = packed >> 16 & 0xffff;
    Playhead playhead;
    playhead.state = static_cast<PlayState>(packed & 0x7f);
    playhead.isJumpWaiting = (packed >> 7 & 1) != 0;
    playhead.column = static_cast<std::uint32_t>(packed >> 32);
    if (place != notInOrder)
        playhead.position.place = static_cast<int>(place);
    playhead.position.step = static_cast<int>(packed >> 8 & 0xff);
    return playhead;
}

// The same for a solo: 32 bits for the sound, whose tag is never 0, and 32 for the oscillator. 0 stands for none.
std::uint64_t packSolo(const std::optional<OscillatorSolo>& solo)
{
    return solo ? static_cast<std::uint64_t>(solo->sound) << 32 | solo->oscillator : 0;
}

std::optional<OscillatorSolo> unpackSolo(std::uint64_t packed)
{
    if (packed == 0)
        return std::nullopt;
    return OscillatorSolo{static_cast<std::uint32_t>(packed >> 32), static_cast<std::size_t>(packed & 0xffffffff)};
}

constexpr std::size_t mostCrossingsKept = 512;

void keepLoudest(std::atomic<float>& loudest, float level) noexcept
{
    float before = loudest.load(std::memory_order_relaxed);
    while (before < level && !loudest.compare_exchange_weak(before, level, std::memory_order_relaxed)) {
    }
}

} // namespace

LiveEngine::LiveEngine() : packedPlayhead(pack({})) {}

void LiveEngine::prepare(double sampleRate, int)
{
    auto next = std::make_unique<SongPlayer>(sampleRate);
    if (player)
        next->carryOnFrom(*player);
    next->showHeardOn(&heard);
    player = std::move(next);
    framesOfDelay.store(player->delayFrames(), std::memory_order_relaxed);
    stepTimes.prepare(sampleRate);
    publishPlayhead();
}

void LiveEngine::process(float* left, float* right, int frameCount, Clock::time_point now) noexcept
{
    const auto length = static_cast<std::size_t>(std::max(frameCount, 0));
    const StereoBlock out{{left, length}, {right, length}};
    inbox.countCommands();
    const PlayableSong* song = inbox.newestSong();
    if (!player || !song || length == 0)
        return out.clear();

    while (const auto command = inbox.nextCommand())
        player->add(*command);
    player->setSolo(unpackSolo(packedSolo.load(std::memory_order_acquire)));
    const double secondsBefore = stepTimes.secondsMade();
    publishLevels(player->render(*song, out, &stepTimes, inbox.commandsTaken()));
    heard.publish(inbox.songsTaken(), inbox.commandsTaken());
    publishSoundClock(now, secondsBefore);
    publishPlayhead();
    if (player->takeRefusal())
        jumpWasRefused.store(true, std::memory_order_release);
    // Last, so that whoever sees the count also sees the playhead that belongs to it.
    commandsCarriedOut.store(inbox.commandsTaken(), std::memory_order_release);
}

void LiveEngine::setSong(std::shared_ptr<const Song> song)
{
    if (songOnScreen)
        followGroup(*song);
    songOnScreen = song;
    inbox.send(PlayableSong(std::move(song)));
}

/// The sound thread may miss a song that is replaced soon, and with it which places of the group were left.
/// So it gets the new ends, and before the song, because it never uses a song without what was sent earlier.
void LiveEngine::followGroup(const Song& next)
{
    PlaceMemory places;
    places.remember(songOnScreen->order);
    if (!sentOptions.group || places.isUpToDate(next.order))
        return;
    const GroupName before = nameGroup(*songOnScreen, *sentOptions.group);
    sentOptions.group = places.follow(*sentOptions.group, next.order);
    if (!sentOptions.group)
        return; // The old ends are not found either.
    const GroupName now = nameGroup(next, *sentOptions.group);
    if (now != before)
        inbox.send(SetPlayOptions{.options = sentOptions, .group = now, .isSameGroup = true});
}

bool LiveEngine::play(const PlayPosition& from)
{
    PlayFromStep command{from};
    if (songOnScreen)
        command.name = nameStep(*songOnScreen, from);
    return inbox.send(command);
}

bool LiveEngine::jumpTo(const PlayPosition& to)
{
    JumpToStep command{to};
    if (songOnScreen)
        command.name = nameStep(*songOnScreen, to);
    return inbox.send(command);
}

bool LiveEngine::jumpToPlace(int place)
{
    JumpToPlace command{place};
    if (songOnScreen)
        command.name = namePlace(*songOnScreen, place);
    return inbox.send(command);
}

bool LiveEngine::takeRefusedJump()
{
    return jumpWasRefused.exchange(false, std::memory_order_acquire);
}

bool LiveEngine::stop()
{
    return inbox.send(StopPlaying{});
}

bool LiveEngine::setOptions(const PlayOptions& options)
{
    SetPlayOptions command{options};
    sentOptions = options;
    if (songOnScreen && options.group) {
        command.group = nameGroup(*songOnScreen, *options.group);
        sentOptions.group = findGroup(*songOnScreen, *command.group); // Within the playing order.
    }
    return inbox.send(command);
}

bool LiveEngine::setMetronome(bool isOn)
{
    return inbox.send(SetMetronome{isOn});
}

bool LiveEngine::setHalfSpeed(bool isOn)
{
    return inbox.send(SetHalfSpeed{isOn});
}

void LiveEngine::setSolo(const std::optional<OscillatorSolo>& solo)
{
    packedSolo.store(packSolo(solo), std::memory_order_release);
}

bool LiveEngine::keepByHand(const ControlName& control)
{
    const auto number = automated::numberOf(control);
    return !number || inbox.send(KeepByHand{*number});
}

bool LiveEngine::slotDown(int place, SlotPosition position)
{
    return sound(place, position, {Touch::Kind::slot, position.step});
}

bool LiveEngine::slotUp(SlotPosition position)
{
    return !isInGrid(position) || inbox.send(LetGoOfNote{position.track, {Touch::Kind::slot, position.step}});
}

bool LiveEngine::stepDown(int place, int step)
{
    bool allSent = true;
    for (int track = 0; track < trackCount; ++track)
        allSent = sound(place, {track, step}, {Touch::Kind::stepButton, step}) && allSent;
    return allSent;
}

bool LiveEngine::stepUp(int step)
{
    bool allSent = true;
    for (int track = 0; track < trackCount; ++track)
        allSent = inbox.send(LetGoOfNote{track, {Touch::Kind::stepButton, step}}) && allSent;
    return allSent;
}

bool LiveEngine::soundSlot(int place, SlotPosition position)
{
    return sound(place, position, {Touch::Kind::slot, position.step}, stepsPerBeat);
}

bool LiveEngine::sound(int place, SlotPosition position, Touch by, std::optional<int> steps)
{
    const bool isInSong = songOnScreen && place >= 0 && place < static_cast<int>(songOnScreen->order.size());
    if (!isInSong || !isInGrid(position))
        return true;
    const Column& column = songOnScreen->order[static_cast<std::size_t>(place)];
    const auto* note = std::get_if<Note>(&slotAt(*songOnScreen, column, position));
    if (!note)
        return true;
    Note tapped = *note;
    tapped.instrument = instrumentOn(*songOnScreen, position.track, *note);
    tapped.glide = false; // A tapped note plays as a normal one.
    return inbox.send(SoundNote{position.track, tapped, steps, by});
}

bool LiveEngine::keyDown(int track, const Note& note, std::optional<std::uint32_t> visit)
{
    return inbox.send(SoundNote{std::clamp(track, 0, trackCount - 1), note, std::nullopt, {}, visit});
}

bool LiveEngine::keyUp(int track, std::optional<std::uint32_t> visit)
{
    return inbox.send(LetGoOfNote{std::clamp(track, 0, trackCount - 1), {}, visit});
}

bool LiveEngine::keyChord(int track, const ArpPitches& pitches)
{
    return inbox.send(ChangeChordOfKey{std::clamp(track, 0, trackCount - 1), pitches});
}

bool LiveEngine::leaveOut(int track, std::uint32_t visit)
{
    return inbox.send(LeaveOutStep{std::clamp(track, 0, trackCount - 1), visit});
}

bool LiveEngine::previewDown(int track, const Note& note)
{
    return inbox.send(
        SoundNote{std::clamp(track, 0, trackCount - 1), note, std::nullopt, {.kind = Touch::Kind::preview}});
}

bool LiveEngine::previewUp(int track)
{
    return inbox.send(LetGoOfNote{std::clamp(track, 0, trackCount - 1), {.kind = Touch::Kind::preview}});
}

std::optional<StepCrossing> LiveEngine::nextStepCrossing(StepReader reader)
{
    while (const auto crossing = stepTimes.next()) {
        for (auto& waiting : crossings) {
            if (waiting.size() == mostCrossingsKept)
                waiting.pop_front();
            waiting.push_back(*crossing);
        }
    }
    auto& waiting = crossings.at(static_cast<std::size_t>(reader));
    if (waiting.empty())
        return std::nullopt;
    const StepCrossing next = waiting.front();
    waiting.pop_front();
    return next;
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
    return commandsCarriedOut.load(std::memory_order_acquire) == inbox.commandsSent();
}

Levels LiveEngine::takeLevels()
{
    Levels levels;
    for (std::size_t track = 0; track < trackLevels.size(); ++track)
        levels.tracks[track] = trackLevels[track].exchange(0, std::memory_order_relaxed);
    levels.song = songLevel.exchange(0, std::memory_order_relaxed);
    levels.left = leftLevel.exchange(0, std::memory_order_relaxed);
    levels.right = rightLevel.exchange(0, std::memory_order_relaxed);
    return levels;
}

void LiveEngine::publishPlayhead() noexcept
{
    const auto column = player->playingColumn();
    const Playhead now{.state = player->state(),
        .position = player->position(),
        .column = column ? column->tag() : 0,
        .isJumpWaiting = player->isJumpWaiting()};
    packedPlayhead.store(pack(now), std::memory_order_release);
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
    keepLoudest(songLevel, levels.song);
    keepLoudest(leftLevel, levels.left);
    keepLoudest(rightLevel, levels.right);
}

} // namespace iconsequence
