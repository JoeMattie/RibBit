// The effects of each four tracks together, in the song that plays: whose sound they change, and that all stays
// together.

#include "synth/engine/SongPlayer.h"
#include "synth/engine/tests/TwoSongsRig.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::twosongs;

namespace {

constexpr int step = 6000; // At 120 beats per minute.
constexpr int late = 144; // 3 ms.
constexpr float rounding = 2e-7f; // The same tracks, added in another order.
constexpr Maximizer calm{.loudness = MaximizerLoudness{0}}; // It only brings a quiet song later.
const TrackFilter onlyHigh{.type = TrackFilter::Type::high, .cutoff = Cutoff{3000}};

Song withGroup(Song song, std::size_t group, const GroupPlaces& effects)
{
    song.trackGroups[group].effects = effects;
    return song;
}

/// In the first places there.
Song withMaster(Song song, const GroupPlaces& effects)
{
    std::ranges::copy(effects, song.masterEffects.begin());
    return song;
}

/// Notes on every track that nothing makes too loud, also not on Master. What each track sends to the first two effects
/// comes back from there.
Song quietSong(int lowestPitch = 50)
{
    Song song = songWithNotes(lowestPitch, Volume{60});
    for (std::size_t track = 0; track < song.tracks.size(); ++track) {
        song.tracks[track].volume = Volume{10};
        song.tracks[track].sends[1] = Volume{track % 3 == 0 ? 30 : 0};
    }
    return song;
}

/// The same, and nothing goes to any effect of the rack.
Song drySong()
{
    Song song = quietSong();
    for (TrackSettings& track : song.tracks)
        track.sends.fill(Volume{0});
    return song;
}

/// Only the notes of these four tracks, or all others.
Song onlyRow(Song song, int row, bool isMeant = true)
{
    for (int other = 0; other < rowCount; ++other)
        if ((other == row) != isMeant)
            for (TrackSlots& track : song.patterns[static_cast<std::size_t>(other)].slots)
                track.fill(Empty{});
    return song;
}

class Playing {
public:
    explicit Playing(const Song& song) : player(std::make_unique<SongPlayer>(sampleRate)) { change(song); }

    void change(const Song& song)
    {
        REQUIRE(findProblem(song) == std::nullopt);
        playable = std::make_unique<PlayableSong>(std::make_shared<const Song>(song));
        player->makeRoomFor(song);
    }

    void play() { player->play(startOfSong(playable->song())); }

    /// The left side of what comes next, in blocks of this length.
    std::vector<float> record(int frames, int framesInBlock = blockFrames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames)), right(left.size());
        const StereoBlock whole{left, right};
        const std::size_t before = allocationsOnThisThread();
        for (int made = 0; made < frames; made += framesInBlock)
            player->render(*playable, whole.part(made, std::min(framesInBlock, frames - made)));
        CHECK(allocationsOnThisThread() == before);
        return left;
    }

    std::unique_ptr<SongPlayer> player;

private:
    std::unique_ptr<PlayableSong> playable;
};

std::vector<float> soundOf(const Song& song, int frames = 6 * step)
{
    Playing playing(song);
    playing.play();
    return playing.record(frames);
}

float difference(const std::vector<float>& one, const std::vector<float>& other)
{
    REQUIRE(one.size() == other.size());
    float most = 0;
    for (std::size_t frame = 0; frame < one.size(); ++frame)
        most = std::max(most, std::abs(one[frame] - other[frame]));
    return most;
}

std::vector<float> sumOf(std::vector<float> sound, const std::vector<float>& other, float share = 1)
{
    for (std::size_t frame = 0; frame < sound.size(); ++frame)
        sound[frame] += share * other[frame];
    return sound;
}

std::vector<float> comingLate(std::vector<float> sound, int frames)
{
    sound.insert(sound.begin(), static_cast<std::size_t>(frames), 0);
    sound.resize(sound.size() - static_cast<std::size_t>(frames));
    return sound;
}

float steepest(const std::vector<float>& sound)
{
    float most = 0;
    for (std::size_t frame = 1; frame < sound.size(); ++frame)
        most = std::max(most, std::abs(sound[frame] - sound[frame - 1]));
    return most;
}

Eq louderAt(int frequency)
{
    Eq eq;
    eq.bands[2] = {.frequency = EqFrequency{frequency}, .gain = EqGain{12}, .q = EqQ{EqQ::lowest}};
    return eq;
}

} // namespace

TEST_CASE("effects of four tracks sound exactly as on Master when nothing else plays")
{
    GroupPlaces effects{};
    SUBCASE("a delay and a filter") { effects = {Delay{.left = EchoSteps{1}, .right = EchoSteps{2}}, onlyHigh}; }
    SUBCASE("a reverb and an EQ") { effects = {Reverb{}, NoEffect{}, louderAt(400)}; }
    SUBCASE("a compressor and tubes")
    {
        effects = {Compressor{.threshold = CompressorThreshold{-36}}, TubeDrive{.drive = TubeDriveAmount{80}}};
    }
    SUBCASE("a pumper with a gate") { effects = {Pumper{}, Gate{.threshold = GateThreshold{-50}}}; }
    SUBCASE("a tremolo") { effects = {Tremolo{.steps = TremoloSteps{3}}}; }
    SUBCASE("two maximizers") { effects = {Maximizer{}, NoEffect{}, NoEffect{}, calm}; }
    const Song dry = onlyRow(drySong(), 2);
    const std::vector<float> expected = soundOf(withMaster(dry, effects));
    REQUIRE(difference(expected, soundOf(dry)) > 0.001f);
    CHECK(soundOf(withGroup(dry, 2, effects)) == expected);
}

TEST_CASE("an effect on four tracks goes by the song exactly as one that each of the four goes through")
{
    Tremolo tremolo{.steps = TremoloSteps{3}, .depth = TremoloDepth{100}};
    Effect effect;
    SUBCASE("a tremolo with Sync") { effect = tremolo; }
    SUBCASE("a tremolo without Sync")
    {
        tremolo.sync = false;
        effect = tremolo;
    }
    SUBCASE("a pumper") { effect = Pumper{.steps = PumperSteps{3}, .depth = PumperDepth{100}}; }
    SUBCASE("a filter with Wobble") { effect = TrackFilter{.wobble = Wobble{60}, .steps = WobbleSteps{3}}; }
    Song dry = drySong();
    dry.tempo = Tempo{Tempo::highest}; // Many steps begin within a block.
    dry.shuffle = Shuffle{Shuffle::highest};
    Song inRack = dry;
    inRack.effects[0] = effect;
    for (std::size_t track = 4; track < 8; ++track)
        inRack.tracks[track].sends[0] = Volume{100};
    const auto soundInLargeBlocks = [](const Song& song) {
        Playing playing(song);
        playing.play();
        return playing.record(6 * step, 4096);
    };
    const std::vector<float> expected = soundInLargeBlocks(inRack);
    REQUIRE(difference(expected, soundInLargeBlocks(dry)) > 0.001f);
    CHECK(difference(soundInLargeBlocks(withGroup(dry, 1, {effect})), expected) <= rounding);
}

TEST_CASE("the effects of four tracks leave all other tracks as they are, and what these four send")
{
    const Song song = quietSong();
    const GroupPlaces effects{Compressor{.threshold = CompressorThreshold{-36}}, onlyHigh};
    const std::size_t row = 1;
    const std::vector<float> plain = soundOf(song);
    const std::vector<float> dry = soundOf(onlyRow(drySong(), row));
    const std::vector<float> changed = soundOf(withGroup(onlyRow(drySong(), row), row, effects));
    REQUIRE(difference(dry, changed) > 0.001f);
    CHECK(difference(soundOf(withGroup(song, row, effects)), sumOf(sumOf(plain, dry, -1), changed)) < 2 * rounding);
}

TEST_CASE("an effect on four tracks without notes changes nothing of the others")
{
    const Song song = onlyRow(quietSong(), 3, false);
    CHECK(difference(soundOf(withGroup(song, 3, {TubeDrive{}, Compressor{}, Reverb{}, Gate{}})), soundOf(song))
        < rounding);
}

TEST_CASE("the volume of four tracks comes after their effects")
{
    Song song = withGroup(onlyRow(drySong(), 0), 0,
        {Compressor{.threshold = CompressorThreshold{-36}}, TubeDrive{.drive = TubeDriveAmount{80}}, Delay{}});
    const std::vector<float> full = soundOf(song);
    song.trackGroups[0].volume = Volume{25};
    CHECK(difference(soundOf(song), sumOf(std::vector<float>(full.size()), full, 0.25f)) < rounding);
}

TEST_CASE("MUTE lets the last echo of four tracks ring out, and nothing comes after it")
{
    const auto recordWith = [](bool isMuted) {
        Song song = withGroup(onlyRow(drySong(), 0), 0, {Delay{.left = EchoSteps{4}, .right = EchoSteps{4}}});
        Playing playing(song);
        playing.play();
        playing.record(2 * step);
        song.trackGroups[0].mute = isMuted;
        playing.change(song);
        return playing.record(40 * step);
    };
    const std::vector<float> muted = recordWith(true);
    const auto loudestIn = [](const std::vector<float>& sound, int from, int to) {
        return loudestSample(std::span(sound).subspan(from * step, (to - from) * step));
    };
    CHECK(loudestIn(muted, 1, 2) < 1e-6f); // The echoes come 4 steps after the notes.
    CHECK(loudestIn(muted, 2, 4) > 0.001f);
    CHECK(loudestIn(muted, 38, 40) < 0.2f * loudestIn(muted, 2, 4));
    CHECK(loudestIn(recordWith(false), 1, 2) > 0.001f);
}

TEST_CASE("everything waits for the group with the most maximizers, and for those on Master after it")
{
    Song song = quietSong();
    int frames = late;
    SUBCASE("one in one group") { song = withGroup(song, 1, {calm}); }
    SUBCASE("one in each of two groups") { song = withGroup(withGroup(song, 0, {calm}), 3, {NoEffect{}, calm}); }
    SUBCASE("two in one group and one in another one")
    {
        song = withGroup(withGroup(song, 0, {calm}), 2, {calm, NoEffect{}, calm});
        frames = 2 * late;
    }
    SUBCASE("one in a group and one on Master")
    {
        song = withGroup(song, 3, {calm});
        song.masterEffects[2] = calm;
        frames = 2 * late;
    }
    SUBCASE("one in a group, and another one that is switched off")
    {
        Maximizer off = calm;
        off.isOn = false;
        song = withGroup(withGroup(song, 3, {calm}), 0, {off, calm});
        frames = 2 * late;
    }
    const auto heard = [](const Song& played) {
        Rig rig(played);
        rig.engine.setMetronome(true);
        rig.engine.play({0, 0});
        rig.sound.hear(rig.engine, 4 * blocksInStep);
        CHECK(rig.engine.delayFrames() == SongPlayer(sampleRate).delayFrames(played));
        return rig.sound.left;
    };
    CHECK(SongPlayer(sampleRate).delayFrames(song) == SongPlayer(sampleRate).delayFrames() + frames);
    CHECK(difference(heard(song), comingLate(heard(quietSong()), frames)) < 2 * rounding);
}

TEST_CASE("nothing clicks when a maximizer comes to a group and goes, and then all is together again")
{
    const Song plain = quietSong();
    Song before = plain;
    int framesBefore = 0;
    SUBCASE("the only one") {}
    SUBCASE("beside one in another group")
    {
        before = withGroup(plain, 3, {calm});
        framesBefore = late;
    }
    SUBCASE("beside two in another group")
    {
        before = withGroup(plain, 3, {calm, calm});
        framesBefore = 2 * late;
    }
    const int framesWith = std::max(framesBefore, late);
    Playing playing(before);
    playing.play();
    std::vector<float> sound = playing.record(step);
    for (const Song& next : {withGroup(before, 1, {calm}), before}) {
        playing.change(next);
        const std::vector<float> more = playing.record(2 * step);
        sound.insert(sound.end(), more.begin(), more.end());
    }
    const std::vector<float> expected = soundOf(plain, 5 * step);
    const auto differenceIn = [&](int frames, int from, int to) {
        const std::vector<float> wanted = comingLate(expected, frames);
        return difference({sound.begin() + from, sound.begin() + to}, {wanted.begin() + from, wanted.begin() + to});
    };
    constexpr int moving = 960 + 2 * 2 * late; // 20 ms, and the longest wait before and after it.
    CHECK(differenceIn(framesBefore, 0, step) < 2 * rounding);
    CHECK(differenceIn(framesWith, step + moving, 3 * step) < 2 * rounding);
    CHECK(differenceIn(framesBefore, 3 * step + moving, 5 * step) < 2 * rounding);
    CHECK(steepest(sound) < 1.1f * steepest(expected));
}

TEST_CASE("blocks of any size give the same sound with effects of four tracks")
{
    Song song = withGroup(quietSong(), 0, {Pumper{.sync = false}, Delay{}, calm});
    song = withGroup(withGroup(song, 1, {Compressor{}, Reverb{}}), 3, {Gate{}, louderAt(900), Maximizer{}, calm});
    const auto inBlocks = [&](std::initializer_list<int> sizes) {
        Playing playing(song);
        playing.play();
        std::vector<float> all;
        const auto goOn = [&](int frames) {
            for (int made = 0; made < frames;)
                for (const int size : sizes) {
                    const std::vector<float> next = playing.record(std::min(size, frames - made), size);
                    all.insert(all.end(), next.begin(), next.end());
                    made += static_cast<int>(next.size());
                }
        };
        goOn(3 * step);
        playing.player->stop();
        goOn(2 * step);
        return all;
    };
    const std::vector<float> expected = inBlocks({480});
    CHECK(inBlocks({37, 501, 1, 128}) == expected);
    CHECK(inBlocks({4096}) == expected);
}

TEST_CASE("a tremolo that comes to four tracks while they play is on time at the next step, in blocks of any size")
{
    Song song = drySong();
    song.tempo = Tempo{Tempo::highest};
    song.shuffle = Shuffle{Shuffle::highest}; // So no two steps that follow each other take the same time.
    const Song changed = withGroup(song, 1, {Tremolo{.steps = TremoloSteps{1}, .depth = TremoloDepth{100}}});
    for (int before = 1000; before < 6000; before += 300) { // One of them is just before a step.
        CAPTURE(before);
        const auto soundIn = [&](int framesInBlock) {
            Playing playing(song);
            playing.play();
            playing.record(before);
            playing.change(changed);
            return playing.record(1500, framesInBlock);
        };
        CHECK(soundIn(4096) == soundIn(37));
    }
}

TEST_CASE("a new Play ends the echoes of four tracks with a fade, also while they wait for a maximizer")
{
    Song song = withGroup(drySong(), 0, {Delay{.volume = Volume{100}}});
    song.tracks[4].sends[0] = Volume{60};
    SUBCASE("nothing is late") {}
    SUBCASE("another group is late") { song = withGroup(song, 2, {calm}); }
    SUBCASE("they are late themselves") { song.trackGroups[0].effects[2] = calm; }
    Playing playing(song);
    playing.play();
    std::vector<float> sound = playing.record(3 * step);
    const float usual = steepest(sound);
    playing.player->stop();
    playing.record(4 * step); // Only echoes are left.
    const std::vector<float> echoes = playing.record(100);
    Song after = song;
    for (Pattern& pattern : after.patterns)
        for (TrackSlots& track : pattern.slots)
            track.fill(Empty{});
    playing.change(after);
    playing.play();
    const std::vector<float> end = playing.record(2 * step);
    REQUIRE(loudestSample(echoes) > 0.0001f);
    CHECK(std::abs(end.front() - echoes.back()) < 0.5f * usual);
    CHECK(steepest(end) < 0.5f * usual);
    CHECK(loudestSample(std::span(end).last(step)) == 0.0f);
}

TEST_CASE("the last note of a song that is left keeps the effects of its four tracks, and waits as before")
{
    Song song = songWithFourPatterns();
    song.instruments[0].controls = {{"release", 2000.0}};
    slotIn(song, 0, {0, 0}) = Note{};
    slotIn(song, 0, {5, 0}) = Note{.pitch = Pitch{67}};
    song.masterVolume = Volume{20};
    song.trackGroups[0].volume = Volume{40};
    song.trackGroups[0].effects = {Compressor{.threshold = CompressorThreshold{-36}}, onlyHigh};
    SUBCASE("on their own") {}
    SUBCASE("with effects on Master after them") { song.masterEffects = {TubeDrive{.drive = TubeDriveAmount{70}}}; }
    SUBCASE("with a maximizer") { song.trackGroups[0].effects[2] = calm; }
    SUBCASE("with a maximizer in another group") { song.trackGroups[1].effects[2] = calm; }
    const auto lastNote = [](const Song& leaving, bool isLeft) {
        Playing playing(leaving);
        playing.play();
        playing.record(step + 480);
        playing.player->stop();
        if (isLeft)
            playing.change(songWithFourPatterns());
        return playing.record(4 * step);
    };
    const std::vector<float> stays = lastNote(song, false);
    const float loudest = loudestSample(stays);
    REQUIRE(loudest > 0.001f);
    REQUIRE(difference(stays, lastNote(withGroup(song, 0, {}), false)) > 0.3f * loudest);
    CHECK(difference(stays, lastNote(song, true)) < 0.01f * loudest);
}

TEST_CASE("each Play out of silence sounds the same with effects of four tracks, and then all of it rests")
{
    Song song = quietSong();
    SUBCASE("a delay and a compressor")
    {
        song = withGroup(song, 0, {Delay{}, Compressor{.release = CompressorRelease{2000}}});
    }
    SUBCASE("maximizers in two groups")
    {
        song = withGroup(withGroup(song, 0, {Maximizer{}}), 2, {calm, Reverb{}, calm});
    }
    song.trackGroups[0].volume = Volume{40};
    Playing playing(song);
    playing.play();
    const std::vector<float> first = playing.record(4 * step);
    playing.player->stop();
    for (int second = 0; second < 60 && !playing.player->isAtRest(); ++second)
        playing.record(8 * step);
    REQUIRE(playing.player->isAtRest());
    CHECK(playing.player->isSilent());
    playing.play();
    CHECK(playing.record(4 * step) == first);
}

TEST_CASE("a song rests like any other when the last effect of four tracks has gone while they sounded")
{
    Song plain = quietSong();
    plain.effects[1] = Reverb{}; // It sounds all the time, also when the maximizer has just gone.
    Playing playing(withGroup(plain, 1, {calm}));
    playing.play();
    playing.record(step);
    playing.change(plain);
    playing.record(2 * step);
    playing.player->stop();
    for (int second = 0; second < 60 && !playing.player->isAtRest(); ++second)
        playing.record(8 * step);
    CHECK(playing.player->isAtRest());
    playing.play();
    CHECK(playing.record(4 * step) == soundOf(plain, 4 * step));
}

TEST_CASE("the player rests after another song has been opened, with and without effects of four tracks in either one")
{
    const Song plain = quietSong(), changed = withGroup(quietSong(), 1, {onlyHigh, calm});
    for (const Song* first : {&plain, &changed})
        for (const Song* second : {&plain, &changed}) {
            CAPTURE((first == &changed));
            CAPTURE((second == &changed));
            Playing playing(*first);
            playing.play();
            playing.record(step);
            Song other = *second;
            other.identity = Identity();
            playing.change(other);
            playing.record(step);
            playing.player->stop();
            for (int count = 0; count < 60 && !playing.player->isAtRest(); ++count)
                playing.record(8 * step);
            CHECK(playing.player->isSilent());
            CHECK(playing.player->isAtRest());
        }
}

TEST_CASE("a note rings on when two songs are opened, also when the first of them is at volume 0 and squashes it")
{
    Song ringing = songWithFourPatterns();
    ringing.instruments[0].controls = {{"release", 2000.0}};
    slotIn(ringing, 0, {0, 0}) = Note{};
    Song silent = songWithFourPatterns();
    const GroupPlaces effects{Compressor{.threshold = CompressorThreshold{-36}}, onlyHigh};
    SUBCASE("four tracks")
    {
        silent.trackGroups[0].volume = Volume{0};
        silent.trackGroups[0].effects = effects;
    }
    SUBCASE("Master")
    {
        silent = withMaster(silent, effects);
        silent.masterVolume = Volume{0};
    }
    Playing playing(ringing);
    playing.play();
    const float loudest = loudestSample(playing.record(step + 480));
    playing.player->stop();
    playing.change(silent);
    playing.record(1920);
    playing.change(songWithFourPatterns());
    const std::vector<float> sound = playing.record(4 * step);
    CHECK(std::ranges::all_of(sound, [&](float sample) { return std::abs(sample) <= loudest; }));
    CHECK(loudestSample(sound) > 0.01f * loudest);
}

TEST_CASE("the effects of four tracks can change while automation notes play")
{
    Song song = quietSong();
    song.patterns[0].automation[{1, 1}].changes = {{"master.volume", 40.0}};
    const Song changed = withGroup(song, 0, {onlyHigh});
    CHECK(soundOf(changed) != soundOf(song));
    Song byHand = changed;
    byHand.patterns[0].automation.clear();
    constexpr int until = step - step / 5; // Then the volume of Master sets out, to be there on its step.
    CHECK(soundOf(changed, until) == soundOf(byHand, until));
}

TEST_CASE("a song sounds the same with automation notes that change nothing, up to each of their steps")
{
    Song song = withGroup(quietSong(), 1, {onlyHigh, Compressor{.threshold = CompressorThreshold{-30}}});
    song.masterEffects = {TubeDrive{}};
    REQUIRE(soundOf(song) != soundOf(withGroup(song, 1, {})));
    Song automated = song;
    for (const int at : {0, 1, 3, 4})
        automated.patterns[0].automation[{1, at}].changes = {{"master.volume", double(song.masterVolume.value())}};
    CHECK(soundOf(automated) == soundOf(song));
}

TEST_CASE("a delay of four tracks has its memory, whatever comes first")
{
    const Song dry = drySong(), song = withGroup(dry, 2, {Delay{.volume = Volume{100}}});
    const auto played = [](LiveEngine& engine) {
        engine.play({0, 0});
        Sound sound;
        sound.hear(engine, 6 * blocksInStep);
        return sound;
    };
    Rig usual(song), plain(dry);
    const Sound expected = played(usual.engine);
    REQUIRE(expected != played(plain.engine));
    LiveEngine engine;
    SUBCASE("the song comes before the sound device")
    {
        engine.setSong(shared(song));
        engine.prepare(sampleRate, blockFrames);
    }
    SUBCASE("a person puts it in later")
    {
        engine.prepare(sampleRate, blockFrames);
        engine.setSong(shared(dry));
        engine.setSong(shared(song));
    }
    CHECK(played(engine) == expected);
}
