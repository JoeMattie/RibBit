#include "synth/engine/LiveEngine.h"

#include "core/playback/PlaceMemory.h"
#include "synth/mix/ShortFade.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace iconsequence {

namespace {

static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
static_assert(std::atomic<float>::is_always_lock_free);
static_assert(std::atomic<double>::is_always_lock_free);
static_assert(std::atomic<LiveEngine::Clock::rep>::is_always_lock_free);

// A playhead fits in one 64-bit number, so the screen can never read half of an old one and half of a
// new one: 32 bits for the column, 16 for its place in the order, 8 for the step, 1 for a jump that waits, 1 for a
// Play that waits and 6 for the state.
constexpr std::uint64_t notInOrder = 0xffff;
static_assert(mostOrderEntries < notInOrder);

std::uint64_t pack(const Playhead& playhead)
{
    const PlayPosition& position = playhead.position;
    const std::uint64_t place = position.place ? static_cast<std::uint64_t>(*position.place) : notInOrder;
    return static_cast<std::uint64_t>(playhead.column) << 32 | place << 16
        | static_cast<std::uint64_t>(position.step) << 8 | static_cast<std::uint64_t>(playhead.isJumpWaiting) << 7
        | static_cast<std::uint64_t>(playhead.isTakingOver) << 6 | static_cast<std::uint64_t>(playhead.state);
}

Playhead unpack(std::uint64_t packed)
{
    const std::uint64_t place = packed >> 16 & 0xffff;
    Playhead playhead;
    playhead.state = static_cast<PlayState>(packed & 0x3f);
    playhead.isTakingOver = (packed >> 6 & 1) != 0;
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

std::uint64_t packEqSolo(const std::optional<EqBandSolo>& solo)
{
    return solo ? static_cast<std::uint64_t>(solo->effect) << 32 | solo->band : 0;
}

std::optional<EqBandSolo> unpackEqSolo(std::uint64_t packed)
{
    if (packed == 0)
        return std::nullopt;
    return EqBandSolo{static_cast<std::uint32_t>(packed >> 32), static_cast<std::size_t>(packed & 0xffffffff)};
}

std::optional<MaximizerCompare> unpackMaximizerCompare(std::uint64_t packed)
{
    const auto tag = static_cast<std::uint32_t>(packed >> 32);
    if (tag == 0)
        return std::nullopt;
    return MaximizerCompare{tag};
}

constexpr std::size_t mostCrossingsKept = 512;
constexpr int framesAtOnce = 512;         // Of two songs that are added together.
constexpr double secondsUntilSleep = 0.1; // Longer than any fader is on its way.
constexpr auto noMorePresses = std::numeric_limits<std::uint64_t>::max();

void keepLoudest(std::atomic<float>& loudest, float level) noexcept
{
    float before = loudest.load(std::memory_order_relaxed);
    while (before < level && !loudest.compare_exchange_weak(before, level, std::memory_order_relaxed)) {
    }
}

} // namespace

LiveEngine::OpenSong::OpenSong() : packedPlayhead(pack({})) {}

void LiveEngine::OpenSong::prepare(double sampleRate)
{
    auto next = std::make_unique<SongPlayer>(sampleRate, PlayOptions{}, Limiting::byCaller);
    if (player)
        next->carryOnFrom(*player);
    if (newestSong)
        next->makeRoomFor(*newestSong);
    next->showSoundsTo(soundsOnScreen);
    next->showCompressorsTo(compressorsOnScreen);
    compressorOnScreen.prepare(sampleRate);
    next->showCompressorTo(compressorOnScreen);
    next->showReverbsTo(reverbsOnScreen);
    next->showGatesTo(gatesOnScreen);
    next->showLoudnessInTo(loudnessInOnScreen);
    next->showCutoffsTo(cutoffsOnScreen);
    next->showFlangerSweepsTo(*flangerSweepsOnScreen);
    next->showDelaysTo(delaysOnScreen);
    sendsOnScreen.prepare(sampleRate);
    next->showSendsTo(sendsOnScreen);
    next->showStuttersTo(stuttersOnScreen);
    next->showRoundsTo(roundsOnScreen);
    next->showEqsTo(eqsOnScreen);
    next->showLufsTo(lufsOnScreen);
    next->showBumperHitsTo(*bumperHitsOnScreen);
    next->showTremoloStepsTo(tremoloStepsOnScreen);
    next->showHeardOn(&heard);
    player = std::move(next);
    untilOther.emplace(sampleRate, Mixer::mostDelayFrames(sampleRate));
    framesUntilSleep = static_cast<int>(sampleRate * secondsUntilSleep);
    framesAtRest = 0;
    stepTimes.prepare(sampleRate);
    publish();
}

void LiveEngine::OpenSong::makeRoomFor(const std::shared_ptr<const Song>& song)
{
    newestSong = song;
    if (player)
        player->makeRoomFor(*song);
}

bool LiveEngine::OpenSong::look() noexcept
{
    inbox.countCommands();
    playable = inbox.newestSong();
    plays = player && player->state() == PlayState::playing;
    return player && playable;
}

std::uint64_t LiveEngine::OpenSong::takeUntilPress() noexcept
{
    while (!nextPress) {
        const auto command = inbox.nextCommand();
        if (!command)
            return noMorePresses;
        framesAtRest = 0;
        if (std::holds_alternative<PlayFromStep>(*command) || std::holds_alternative<StopPlaying>(*command))
            nextPress = command;
        else
            player->add(*command);
    }
    const auto* play = std::get_if<PlayFromStep>(&*nextPress);
    return play ? play->press : std::get<StopPlaying>(*nextPress).press;
}

void LiveEngine::OpenSong::takePress(OpenSong* other) noexcept
{
    const PlayerCommand command = *std::exchange(nextPress, std::nullopt);
    if (const auto* play = std::get_if<PlayFromStep>(&command))
        take(*play, other);
    else
        take(std::get<StopPlaying>(command), other);
}

void LiveEngine::OpenSong::followScreen(const std::optional<OscillatorSolo>& solo,
    const std::optional<EqBandSolo>& eqSolo,
    std::uint64_t packedCompare) noexcept
{
    player->setGesture(gesture.load(std::memory_order_acquire));
    player->setSolo(solo);
    player->setEqSolo(eqSolo);
    if (std::exchange(seenCompare, packedCompare) != packedCompare) {
        player->setMaximizerCompare(unpackMaximizerCompare(packedCompare));
        framesAtRest = 0;
    }
    if (std::exchange(heardSong, playable->identity()) != playable->identity())
        framesAtRest = 0;
}

/// Only one song plays, and it is the one that was told so last, also when the sound thread hears of both at once.
void LiveEngine::OpenSong::take(const PlayFromStep& play, OpenSong* other) noexcept
{
    waitingPlay.reset();
    if (other && other->newestPress > play.press)
        return;
    press(play.press, other);
    if (other && other->plays) {
        waitingPlay = play;
        return;
    }
    plays = true;
    player->add(play);
}

void LiveEngine::OpenSong::take(const StopPlaying& stop, OpenSong* other) noexcept
{
    waitingPlay.reset();
    if (std::exchange(plays, false))
        press(stop.press, other);
    player->add(stop);
    if (!stop.endsBoth || !other)
        return;
    other->waitingPlay.reset();
    if (std::exchange(other->plays, false))
        other->player->add(stop);
}

/// What a person does with the song that is heard takes back a Play that waits in the other one.
void LiveEngine::OpenSong::press(std::uint64_t number, OpenSong* other) noexcept
{
    newestPress = number;
    if (other && other->waitingPlay && other->waitingPlay->press < number)
        other->waitingPlay.reset();
}

void LiveEngine::OpenSong::takeOver(OpenSong* playing) noexcept
{
    PlayFromStep play = *std::exchange(waitingPlay, std::nullopt);
    if (playing) {
        const Sequencer::NextStep next = playing->player->nextStep(*playing->playable);
        play.from.step = next.step;
        if (play.name)
            play.name->step = next.step;
        play.ticksLate = next.ticksLate;
    }
    framesAtRest = 0;
    player->add(play);
    const bool canPlay = player->framesUntilNextStep(*playable).has_value();
    if (playing && canPlay)
        playing->player->stop();
}

void LiveEngine::OpenSong::waitForOther(int delayOfBoth) noexcept
{
    framesUntilOther = delayOfBoth - delayFrames();
    untilOther->waitFor(framesUntilOther);
}

void LiveEngine::OpenSong::render(StereoBlock out, const std::optional<StereoBlock>& clicks) noexcept
{
    const auto clicksApart = clicks ? std::optional(ClicksApart{*clicks, framesUntilOther}) : std::nullopt;
    const Levels levels = player->render(*playable, out, &stepTimes, inbox.commandsTaken(), clicksApart);
    untilOther->letThrough(out);
    for (std::size_t track = 0; track < trackLevels.size(); ++track)
        keepLoudest(trackLevels[track], levels.tracks[track]);
    for (std::size_t group = 0; group < groupLevels.size(); ++group)
        keepLoudest(groupLevels[group], levels.groups[group]);
    keepLoudest(songLevel, levels.song);
    const bool isAtRest = player->isAtRest() && untilOther->isSilent();
    framesAtRest = isAtRest ? std::min(framesAtRest + out.frames(), framesUntilSleep) : 0;
}

void LiveEngine::OpenSong::publish() noexcept
{
    const auto column = player->playingColumn();
    const Playhead now{.state = player->state(),
        .position = player->position(),
        .column = column ? column->tag() : 0,
        .isJumpWaiting = player->isJumpWaiting(),
        .isTakingOver = waitingPlay.has_value()};
    if (!waitingPlay) // Until it begins, the values are those of the last time.
        heard.publish(inbox.songsTaken(), inbox.commandsTaken());
    packedPlayhead.store(pack(now), std::memory_order_release);
    if (player->takeRefusal())
        jumpWasRefused.store(true, std::memory_order_release);
    // Last, so that whoever sees the count also sees the playhead that belongs to it.
    commandsCarriedOut.store(inbox.commandsTaken(), std::memory_order_release);
}

Playhead LiveEngine::OpenSong::playhead() const
{
    // Read first, so that the state is never older than the number says.
    const std::uint64_t command = commandsCarriedOut.load(std::memory_order_acquire);
    Playhead playhead = unpack(packedPlayhead.load(std::memory_order_acquire));
    playhead.command = command;
    return playhead;
}

void LiveEngine::keepSound(std::size_t mostFrames)
{
    kept = std::make_unique<KeptSound>(mostFrames);
    clickLeft.resize(framesAtOnce);
    clickRight.resize(framesAtOnce);
    first.stepTimes.tell(kept.get(), 0);
    kept->alsoPlayFrom(&ahead.shelf());
}

void LiveEngine::prepare(double sampleRate, int)
{
    const std::scoped_lock lock(preparing);
    preparedRate = sampleRate;
    if (kept) {
        kept->prepare(sampleRate);
        ahead.prepare(sampleRate);
    }
    first.prepare(sampleRate);
    if (second)
        second->prepare(sampleRate);
    limiter.emplace(sampleRate);
    framesOfDelay.store(limiter->delayFrames(), std::memory_order_relaxed);
}

void LiveEngine::changeSongs()
{
    setMaximizerCompare(std::nullopt);
    if (!second) {
        auto made = std::make_unique<OpenSong>();
        made->inbox.send(SetMetronome{hasMetronome});
        made->inbox.send(SetHalfSpeed{hasHalfSpeed});
        made->inbox.send(heading);
        made->stepTimes.tell(kept.get(), 1);
        const std::scoped_lock lock(preparing);
        if (preparedRate)
            made->prepare(*preparedRate);
        besideLeft.resize(framesAtOnce);
        besideRight.resize(framesAtOnce);
        second = std::move(made);
        heardSecond.store(second.get(), std::memory_order_release);
    }
    const auto placeOfCompressor = inView->compressorOnScreen.place();
    const auto placeOfSends = inView->sendsOnScreen.place();
    const bool areCompressorsWatched = inView->compressorsOnScreen.areWatched();
    const bool areReverbsWatched = inView->reverbsOnScreen.areWatched();
    const bool areGatesWatched = inView->gatesOnScreen.areWatched();
    const bool isLoudnessInWatched = inView->loudnessInOnScreen.areWatched();
    const bool areCutoffsWatched = inView->cutoffsOnScreen.areWatched();
    const bool areFlangerSweepsWatched = inView->flangerSweepsOnScreen->areWatched();
    const bool areDelaysWatched = inView->delaysOnScreen.areWatched();
    const bool areRoundsWatched = inView->roundsOnScreen.areWatched();
    const bool areEqsWatched = inView->eqsOnScreen.areWatched();
    const bool areLufsWatched = inView->lufsOnScreen.areWatched();
    const bool areBumperHitsWatched = inView->bumperHitsOnScreen->areWatched();
    const bool areTremoloStepsWatched = inView->tremoloStepsOnScreen.areWatched();
    inView->compressorOnScreen.watch(std::nullopt);
    inView->sendsOnScreen.watch(std::nullopt);
    inView->compressorsOnScreen.watch(false);
    inView->reverbsOnScreen.watch(false);
    inView->gatesOnScreen.watch(false);
    inView->loudnessInOnScreen.watch(false);
    inView->cutoffsOnScreen.watch(false);
    inView->flangerSweepsOnScreen->watch(false);
    inView->delaysOnScreen.watch(false);
    stopWatchingStutters();
    inView->roundsOnScreen.watch(false);
    inView->eqsOnScreen.watch(false);
    inView->lufsOnScreen.watch(false);
    inView->bumperHitsOnScreen->watch(false);
    inView->tremoloStepsOnScreen.watch(false);
    OpenSong* const before = std::exchange(inView, inBackground());
    before->soundsOnScreen.handOverTo(inView->soundsOnScreen);
    inView->compressorOnScreen.watch(placeOfCompressor);
    inView->sendsOnScreen.watch(placeOfSends);
    inView->compressorsOnScreen.watch(areCompressorsWatched);
    inView->reverbsOnScreen.watch(areReverbsWatched);
    inView->gatesOnScreen.watch(areGatesWatched);
    inView->loudnessInOnScreen.watch(isLoudnessInWatched);
    inView->cutoffsOnScreen.watch(areCutoffsWatched);
    inView->flangerSweepsOnScreen->watch(areFlangerSweepsWatched);
    inView->delaysOnScreen.watch(areDelaysWatched);
    inView->roundsOnScreen.watch(areRoundsWatched);
    inView->eqsOnScreen.watch(areEqsWatched);
    inView->lufsOnScreen.watch(areLufsWatched);
    inView->bumperHitsOnScreen->watch(areBumperHitsWatched);
    inView->tremoloStepsOnScreen.watch(areTremoloStepsWatched);
    // What was refused and how loud it was while nobody looked says nothing.
    inView->jumpWasRefused.store(false, std::memory_order_relaxed);
    for (std::atomic<float>& level : inView->trackLevels)
        level.store(0, std::memory_order_relaxed);
    for (std::atomic<float>& level : inView->groupLevels)
        level.store(0, std::memory_order_relaxed);
    inView->songLevel.store(0, std::memory_order_relaxed);
}

void LiveEngine::process(float* left, float* right, int frameCount, Clock::time_point now) noexcept
{
    const auto length = static_cast<std::size_t>(std::max(frameCount, 0));
    const StereoBlock out{{left, length}, {right, length}};
    Songs songs{&first, heardSecond.load(std::memory_order_acquire)};
    for (OpenSong*& song : songs)
        if (song && !song->look())
            song = nullptr;
        else if (song && kept)
            kept->setSound(numberOf(*song), song->inbox.soundNumber());
    const OpenSong* clock = songs[0] ? songs[0] : songs[1];
    if (!clock || length == 0)
        return out.clear();

    beginToCount(songs);
    keepTogether(songs);
    const double secondsBefore = clock->stepTimes.secondsMade();
    render(songs, out);
    for (OpenSong* song : songs) {
        if (song && (song->seenCompare >> 32) != 0 && !song->player->maximizerCompareNow()) {
            std::uint64_t expected = song->seenCompare;
            const std::uint64_t cleared = expected & 0xffffffffu;
            if (packedMaximizerCompare.compare_exchange_strong(
                    expected, cleared, std::memory_order_acq_rel, std::memory_order_acquire))
                song->seenCompare = cleared;
        }
    }
    limiter->process(out);
    keepLoudest(leftLevel, loudestSample(out.left));
    keepLoudest(rightLevel, loudestSample(out.right));
    publishSoundClock(now, secondsBefore, clock->stepTimes.secondsMade());
    // The one that plays comes first, so that nobody sees a takeover in which one has ended and none has begun.
    for (const bool plays : {true, false})
        for (OpenSong* song : songs)
            if (song && (song->player->state() == PlayState::playing) == plays)
                song->publish();
}

/// A song that comes later goes on from the time that the other one has counted, so that both mean the same moments.
void LiveEngine::beginToCount(const Songs& songs) noexcept
{
    const auto before = std::ranges::find_if(songs, [](const OpenSong* song) { return song && song->isCounting; });
    for (OpenSong* song : songs)
        if (song && !std::exchange(song->isCounting, true) && before != songs.end())
            song->stepTimes.countWith((*before)->stepTimes);
}

/// Also while one of them sleeps, so that nothing moves when it plays again.
void LiveEngine::keepTogether(const Songs& songs) noexcept
{
    int latest = 0;
    for (const OpenSong* song : songs)
        if (song)
            latest = std::max(latest, song->delayFrames());
    for (OpenSong* song : songs)
        if (song)
            song->waitForOther(latest);
    framesLate = latest;
    framesOfDelay.store(limiter->delayFrames() + latest, std::memory_order_relaxed);
}

/// A press of Play or Stop in one song can depend on one in the other. So they count in the order in which they came,
/// whichever song they are for.
void LiveEngine::takeCommands(const Songs& songs) noexcept
{
    const auto nextPressOf = [](OpenSong* song) { return song ? song->takeUntilPress() : noMorePresses; };
    for (;;) {
        const std::array numbers{nextPressOf(songs[0]), nextPressOf(songs[1])};
        const std::size_t next = numbers[1] < numbers[0] ? 1 : 0;
        if (numbers[next] == noMorePresses)
            break;
        songs[next]->takePress(songs[1 - next]);
    }
    const auto solo = unpackSolo(packedSolo.load(std::memory_order_acquire));
    const auto eqSolo = unpackEqSolo(packedEqSolo.load(std::memory_order_acquire));
    const auto packedCompare = packedMaximizerCompare.load(std::memory_order_acquire);
    for (OpenSong* song : songs)
        if (song)
            song->followScreen(solo, eqSolo, packedCompare);
}

/// Replaces what is in `out`.
void LiveEngine::render(const Songs& songs, StereoBlock out) noexcept
{
    takeCommands(songs);
    const int mostFrames = kept ? framesAtOnce : out.frames();
    for (int start = 0; start < out.frames();) {
        const int count = framesUntilTakeover(songs, std::min(mostFrames, out.frames() - start));
        renderPart(songs, out.part(start, count));
        start += count;
    }
}

/// How many frames to make, `most` at most, until one song takes over from the other. If its time has come, it does so
/// first.
int LiveEngine::framesUntilTakeover(const Songs& songs, int most) noexcept
{
    const auto waits = std::ranges::find_if(songs, [](const OpenSong* song) { return song && song->waitingPlay; });
    if (waits == songs.end())
        return most;
    OpenSong* playing = waits == songs.begin() ? songs[1] : songs[0];
    const auto framesLeft = playing ? playing->player->framesUntilNextStep(*playing->playable) : std::nullopt;
    if (framesLeft && *framesLeft > 0)
        return static_cast<int>(std::min<std::int64_t>(most, *framesLeft));
    (*waits)->takeOver(framesLeft ? playing : nullptr);
    return most;
}

void LiveEngine::renderPart(const Songs& songs, StereoBlock out) noexcept
{
    if (!kept)
        return renderSongs(songs, out, std::nullopt);
    const StereoBlock clicks = StereoBlock{clickLeft, clickRight}.part(0, out.frames());
    clicks.clear();
    renderSongs(songs, out, clicks);
    const float loudest = kept->process(out, framesLate);
    for (OpenSong* song : songs)
        if (song && song->player->state() == PlayState::playing)
            keepLoudest(song->songLevel, loudest);
    add(out, clicks);
}

/// A song in which nothing happens costs nothing.
void LiveEngine::renderSongs(Songs songs, StereoBlock out, const std::optional<StereoBlock>& clicks) noexcept
{
    for (OpenSong*& song : songs)
        if (song && song->isAsleep())
            std::exchange(song, nullptr)->pass(out.frames());
    if (songs[0] && songs[1])
        renderBoth(*songs[0], *songs[1], out, clicks);
    else if (OpenSong* awake = songs[0] ? songs[0] : songs[1])
        awake->render(out, clicks);
    else
        out.clear();
}

void LiveEngine::renderBoth(
    OpenSong& one, OpenSong& other, StereoBlock out, const std::optional<StereoBlock>& clicks) noexcept
{
    for (int start = 0; start < out.frames();) {
        const int count = std::min(framesAtOnce, out.frames() - start);
        const StereoBlock part = out.part(start, count);
        const StereoBlock beside = StereoBlock{besideLeft, besideRight}.part(0, count);
        const auto clicksOfPart = clicks ? std::optional(clicks->part(start, count)) : std::nullopt;
        one.render(part, clicksOfPart);
        other.render(beside, clicksOfPart);
        add(part, beside);
        start += count;
    }
}

void LiveEngine::setSong(std::shared_ptr<const Song> song)
{
    if (inView->onScreen && inView->onScreen->identity.value != song->identity.value)
        setMaximizerCompare(std::nullopt);
    if (inView->onScreen)
        followGroup(*song);
    const bool isSame = kept && inView->onScreen && soundTheSame(*inView->onScreen, *song);
    inView->onScreen = song;
    {
        const std::scoped_lock lock(preparing);
        inView->makeRoomFor(song);
    }
    send(*inView, isSame);
}

void LiveEngine::send(OpenSong& song, bool soundsTheSame)
{
    if (!soundsTheSame)
        ++song.soundsSent;
    song.inbox.send(PlayableSong(song.onScreen), song.soundsSent);
    ahead.setSong(numberOf(song), song.onScreen, song.soundsSent);
    ahead.setOptions(numberOf(song), song.sentOptions);
}

/// The sound thread may miss a song that is replaced soon, and with it which places of the group were left.
/// So it gets the new ends, and before the song, because it never uses a song without what was sent earlier.
void LiveEngine::followGroup(const Song& next)
{
    PlaceMemory places;
    places.remember(inView->onScreen->order);
    if (!inView->sentOptions.group || places.isUpToDate(next.order))
        return;
    const GroupName before = nameGroup(*inView->onScreen, *inView->sentOptions.group);
    inView->sentOptions.group = places.follow(*inView->sentOptions.group, next.order);
    if (!inView->sentOptions.group)
        return; // The old ends are not found either.
    const GroupName now = nameGroup(next, *inView->sentOptions.group);
    if (now != before)
        inView->inbox.send(SetPlayOptions{.options = inView->sentOptions, .group = now, .isSameGroup = true});
}

bool LiveEngine::play(const PlayPosition& from)
{
    PlayFromStep command{.from = from, .press = ++presses};
    if (inView->onScreen)
        command.name = nameStep(*inView->onScreen, from);
    return inView->inbox.send(command);
}

bool LiveEngine::jumpTo(const PlayPosition& to)
{
    JumpToStep command{to};
    if (inView->onScreen)
        command.name = nameStep(*inView->onScreen, to);
    return inView->inbox.send(command);
}

bool LiveEngine::jumpToPlace(int place)
{
    JumpToPlace command{place};
    if (inView->onScreen)
        command.name = namePlace(*inView->onScreen, place);
    return inView->inbox.send(command);
}

bool LiveEngine::takeRefusedJump()
{
    return inView->jumpWasRefused.exchange(false, std::memory_order_acquire);
}

bool LiveEngine::stop()
{
    setMaximizerCompare(std::nullopt);
    return inView->inbox.send(StopPlaying{++presses});
}

// Older than any press, so it takes none back.
bool LiveEngine::stopOnlyThis()
{
    setMaximizerCompare(std::nullopt);
    return inView->inbox.send(StopPlaying{});
}

bool LiveEngine::stopInBackground()
{
    OpenSong* other = inBackground();
    return !other || other->inbox.send(StopPlaying{++presses});
}

// A song whose queue is full gets no new Play either. So no more than one command reaches it beside its queue, or two
// when the queue is emptied in between. Its player has room for both.
bool LiveEngine::stopBoth()
{
    setMaximizerCompare(std::nullopt);
    StopPlaying stop{++presses};
    if (sendToAll(stop))
        return true;
    stop.endsBoth = true;
    return first.inbox.send(stop) || (second && second->inbox.send(stop));
}

bool LiveEngine::setOptions(const PlayOptions& options)
{
    SetPlayOptions command{options};
    inView->sentOptions = options;
    if (inView->onScreen && options.group) {
        command.group = nameGroup(*inView->onScreen, *options.group);
        inView->sentOptions.group = findGroup(*inView->onScreen, *command.group); // Within the playing order.
    }
    ahead.setOptions(numberOf(*inView), inView->sentOptions);
    return inView->inbox.send(command);
}

/// To each of them or to none.
bool LiveEngine::sendToAll(const PlayerCommand& command)
{
    const bool hasRoom = first.inbox.room() > 0 && (!second || second->inbox.room() > 0);
    return hasRoom && first.inbox.send(command) && (!second || second->inbox.send(command));
}

bool LiveEngine::setMetronome(bool isOn)
{
    const bool isSent = sendToAll(SetMetronome{isOn});
    hasMetronome = isSent ? isOn : hasMetronome;
    return isSent;
}

bool LiveEngine::setHalfSpeed(bool isOn)
{
    const bool isSent = sendToAll(SetHalfSpeed{isOn});
    hasHalfSpeed = isSent ? isOn : hasHalfSpeed;
    return isSent;
}

bool LiveEngine::setDirection(PlayDirection direction)
{
    return turn({direction});
}

bool LiveEngine::playSoundBackwards()
{
    return turn({PlayDirection::backwards, true});
}

bool LiveEngine::turn(const SetDirection& command)
{
    const bool isSent = sendToAll(command);
    heading = isSent ? command : heading;
    prepareSoundBackwards(heading.hasKeptSound);
    return isSent;
}

void LiveEngine::prepareSoundBackwards(bool isLikely)
{
    if (!isLikely)
        ahead.end();
    else if (kept)
        ahead.begin(hasHalfSpeed);
}

bool LiveEngine::workOutSound()
{
    return kept && ahead.workOutNext(kept->missing());
}

void LiveEngine::setSolo(const std::optional<OscillatorSolo>& solo)
{
    const bool isOther = packedSolo.exchange(packSolo(solo), std::memory_order_acq_rel) != packSolo(solo);
    if (!isOther)
        return;
    ahead.setSolo(solo);
    if (!kept)
        return;
    for (OpenSong* song : {&first, second.get()})
        if (song && song->onScreen)
            send(*song, false);
}

void LiveEngine::setEqSolo(const std::optional<EqBandSolo>& solo)
{
    const std::uint64_t next = packEqSolo(solo);
    const bool isOther = packedEqSolo.exchange(next, std::memory_order_acq_rel) != next;
    if (!isOther)
        return;
    ahead.setEqSolo(solo);
    if (!kept)
        return;
    for (OpenSong* song : {&first, second.get()})
        if (song && song->onScreen)
            send(*song, false);
}

void LiveEngine::setMaximizerCompare(const std::optional<MaximizerCompare>& compare)
{
    const std::uint32_t nextTag = compare ? compare->effect : 0;
    std::uint64_t current = packedMaximizerCompare.load(std::memory_order_acquire);
    for (;;) {
        if (static_cast<std::uint32_t>(current >> 32) == nextTag)
            return;
        const std::uint32_t nextSeq = static_cast<std::uint32_t>(current & 0xffffffffu) + 1;
        const std::uint64_t desired = (static_cast<std::uint64_t>(nextTag) << 32) | nextSeq;
        if (packedMaximizerCompare.compare_exchange_weak(
                current, desired, std::memory_order_acq_rel, std::memory_order_acquire))
            break;
    }
    ahead.setMaximizerCompare(compare);
    if (!kept)
        return;
    for (OpenSong* song : {&first, second.get()})
        if (song && song->onScreen)
            send(*song, false);
}

std::optional<MaximizerCompare> LiveEngine::maximizerCompare() const
{
    return unpackMaximizerCompare(packedMaximizerCompare.load(std::memory_order_acquire));
}

bool LiveEngine::hearWrite(const ControlName& control, const ControlValue& value, bool held)
{
    const auto movement = PreparedChange::fromStored(control, value);
    return !movement || inView->inbox.send(WriteControl{*movement, held ? inView->gesture.load() : 0});
}

bool LiveEngine::keepByHand(const ControlName& control)
{
    const auto number = automated::numberOf(control);
    return !number || inView->inbox.send(KeepByHand{*number});
}

bool LiveEngine::setFreeze(int place, bool isOn)
{
    return inView->inbox.send(SetFreeze{place, isOn});
}

bool LiveEngine::setStutterHold(int place, bool isOn)
{
    return inView->inbox.send(SetFreeze{place, isOn, true});
}

bool LiveEngine::slotDown(int place, SlotPosition position)
{
    return sound(place, position, {Touch::Kind::slot, position.step});
}

bool LiveEngine::slotUp(SlotPosition position)
{
    return !isInGrid(position) || inView->inbox.send(LetGoOfNote{position.track, {Touch::Kind::slot, position.step}});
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
        allSent = inView->inbox.send(LetGoOfNote{track, {Touch::Kind::stepButton, step}}) && allSent;
    return allSent;
}

bool LiveEngine::soundSlot(int place, SlotPosition position)
{
    return sound(place, position, {Touch::Kind::slot, position.step}, stepsPerBeat);
}

bool LiveEngine::sound(int place, SlotPosition position, Touch by, std::optional<int> steps)
{
    const bool isInSong = inView->onScreen && place >= 0 && place < static_cast<int>(inView->onScreen->order.size());
    if (!isInSong || !isInGrid(position))
        return true;
    const Column& column = inView->onScreen->order[static_cast<std::size_t>(place)];
    const auto* note = std::get_if<Note>(&slotAt(*inView->onScreen, column, position));
    if (!note)
        return true;
    Note tapped = *note;
    tapped.instrument = instrumentOn(*inView->onScreen, position.track, *note);
    tapped.glide = false; // A tapped note plays as a normal one.
    return inView->inbox.send(SoundNote{position.track, tapped, steps, by});
}

bool LiveEngine::keyDown(int track, const Note& note, std::optional<std::uint32_t> visit)
{
    return inView->inbox.send(SoundNote{std::clamp(track, 0, trackCount - 1), note, std::nullopt, {}, visit});
}

bool LiveEngine::keyUp(int track, std::optional<std::uint32_t> visit)
{
    return inView->inbox.send(LetGoOfNote{std::clamp(track, 0, trackCount - 1), {}, visit});
}

bool LiveEngine::keyChord(int track, const ArpPitches& pitches)
{
    return inView->inbox.send(ChangeChordOfKey{std::clamp(track, 0, trackCount - 1), pitches});
}

bool LiveEngine::leaveOut(int track, std::uint32_t visit)
{
    return inView->inbox.send(LeaveOutStep{std::clamp(track, 0, trackCount - 1), visit});
}

bool LiveEngine::previewDown(int track, const Note& note)
{
    return inView->inbox.send(
        SoundNote{std::clamp(track, 0, trackCount - 1), note, std::nullopt, {.kind = Touch::Kind::preview}});
}

bool LiveEngine::previewUp(int track)
{
    return inView->inbox.send(LetGoOfNote{std::clamp(track, 0, trackCount - 1), {.kind = Touch::Kind::preview}});
}

bool LiveEngine::letGoInBackground(int track, Layer layer)
{
    const auto kind = layer == Layer::preview ? Touch::Kind::preview : Touch::Kind::key;
    OpenSong* other = inBackground();
    return !other || other->inbox.send(LetGoOfNote{std::clamp(track, 0, trackCount - 1), {.kind = kind}});
}

std::optional<StepCrossing> LiveEngine::nextStepCrossing(StepReader reader)
{
    return inView->nextStepCrossing(reader);
}

std::optional<StepCrossing> LiveEngine::nextStepCrossingInBackground(StepReader reader)
{
    OpenSong* other = inBackground();
    return other ? other->nextStepCrossing(reader) : std::nullopt;
}

std::optional<StepCrossing> LiveEngine::OpenSong::nextStepCrossing(StepReader reader)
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

Playhead LiveEngine::playheadInBackground() const
{
    const OpenSong* other = inBackground();
    return other ? other->playhead() : Playhead{};
}

SoundClock LiveEngine::soundClock() const
{
    // Read first, so that every step that starts in this much sound is on its way already.
    const double made = secondsMade.load(std::memory_order_acquire);
    return {Clock::time_point(Clock::duration(soundBegan.load(std::memory_order_acquire))), made};
}

bool LiveEngine::settled() const
{
    return inView->commandsCarriedOut.load(std::memory_order_acquire) == inView->inbox.commandsSent();
}

Levels LiveEngine::takeLevels()
{
    Levels levels;
    for (std::size_t track = 0; track < levels.tracks.size(); ++track)
        levels.tracks[track] = inView->trackLevels[track].exchange(0, std::memory_order_relaxed);
    for (std::size_t group = 0; group < levels.groups.size(); ++group)
        levels.groups[group] = inView->groupLevels[group].exchange(0, std::memory_order_relaxed);
    levels.song = inView->songLevel.exchange(0, std::memory_order_relaxed);
    levels.left = leftLevel.exchange(0, std::memory_order_relaxed);
    levels.right = rightLevel.exchange(0, std::memory_order_relaxed);
    return levels;
}

void LiveEngine::publishSoundClock(Clock::time_point now, double secondsBefore, double secondsAfter) noexcept
{
    const auto soundBefore = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(secondsBefore));
    soundBegan.store((now - soundBefore).time_since_epoch().count(), std::memory_order_release);
    secondsMade.store(secondsAfter, std::memory_order_release);
}

} // namespace iconsequence
